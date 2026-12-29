package com.ak.fileorganizer;

import java.io.IOException;
import java.nio.file.*;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.*;
import java.util.stream.Collectors;
import java.util.stream.Stream;

/**
 * Core engine: scan, preview (dry-run), organize, undo.
 * Every organize run writes a manifest so it can be undone exactly.
 */
public class Organizer {

    public record PlannedMove(Path source, Path target, String category, long size) {}
    public record Result(int moved, int skipped, List<PlannedMove> moves, Path manifest) {}

    private final Map<String, String> customRules;

    public Organizer() { this(Map.of()); }
    public Organizer(Map<String, String> customRules) {
        this.customRules = new HashMap<>();
        customRules.forEach((k, v) -> this.customRules.put(
                k.toLowerCase(Locale.ROOT).replace(".", ""), v));
    }

    /** Files directly in dir (or recursively), excluding our own category folders at top level. */
    public List<Path> scan(Path dir, boolean recursive) throws IOException {
        if (!Files.isDirectory(dir)) throw new IllegalArgumentException("Not a folder: " + dir);
        Set<String> categoryFolders = Arrays.stream(Category.values())
                .map(Category::folder).collect(Collectors.toSet());
        categoryFolders.addAll(customRules.values());
        try (Stream<Path> walk = recursive ? Files.walk(dir) : Files.list(dir)) {
            return walk.filter(Files::isRegularFile)
                    .filter(p -> {
                        Path parent = p.getParent();
                        // Skip files already inside a category folder directly under dir
                        return !(parent != null && dir.equals(parent.getParent())
                                && categoryFolders.contains(parent.getFileName().toString()));
                    })
                    .filter(p -> !p.getFileName().toString().startsWith(".file-organizer"))
                    .sorted()
                    .collect(Collectors.toList());
        }
    }

    /** Dry-run plan: where every file would go. Nothing is moved. */
    public List<PlannedMove> preview(Path dir, boolean recursive) throws IOException {
        List<PlannedMove> plan = new ArrayList<>();
        Set<Path> claimed = new HashSet<>();
        for (Path file : scan(dir, recursive)) {
            String folder = Category.folderFor(file.getFileName().toString(), customRules);
            Path targetDir = dir.resolve(folder);
            Path target = uniqueTarget(targetDir, file.getFileName().toString(), claimed);
            claimed.add(target);
            plan.add(new PlannedMove(file, target, folder, Files.size(file)));
        }
        return plan;
    }

    /** Move files per plan, write undo manifest, return result. */
    public Result organize(Path dir, boolean recursive) throws IOException {
        List<PlannedMove> plan = preview(dir, recursive);
        List<PlannedMove> done = new ArrayList<>();
        int skipped = 0;
        for (PlannedMove move : plan) {
            try {
                Files.createDirectories(move.target().getParent());
                Files.move(move.source(), move.target());
                done.add(move);
            } catch (IOException e) {
                skipped++;
            }
        }
        Path manifest = writeManifest(dir, done);
        return new Result(done.size(), skipped, done, manifest);
    }

    /** Undo the most recent organize run in dir using its manifest. */
    public int undo(Path dir) throws IOException {
        Path manifest = latestManifest(dir);
        if (manifest == null) return 0;
        int restored = 0;
        List<String> lines = Files.readAllLines(manifest);
        for (int i = lines.size() - 1; i >= 0; i--) {
            String line = lines.get(i);
            if (line.isBlank() || line.startsWith("#")) continue;
            String[] parts = line.split("\t", 2);
            if (parts.length != 2) continue;
            Path from = Path.of(parts[0]); // original
            Path to = Path.of(parts[1]);   // organized location
            if (Files.exists(to) && !Files.exists(from)) {
                Files.createDirectories(from.getParent());
                Files.move(to, from);
                restored++;
            }
        }
        Files.deleteIfExists(manifest);
        return restored;
    }

    /** Category -> [count, totalBytes] summary for a plan. */
    public Map<String, long[]> stats(List<PlannedMove> plan) {
        Map<String, long[]> map = new TreeMap<>();
        for (PlannedMove m : plan) {
            long[] v = map.computeIfAbsent(m.category(), k -> new long[2]);
            v[0]++;
            v[1] += m.size();
        }
        return map;
    }

    static Path uniqueTarget(Path targetDir, String fileName, Set<Path> claimed) {
        Path candidate = targetDir.resolve(fileName);
        if (!Files.exists(candidate) && !claimed.contains(candidate)) return candidate;
        String ext = Category.extensionOf(fileName);
        String base = ext.isEmpty() ? fileName
                : fileName.substring(0, fileName.length() - ext.length() - 1);
        for (int i = 1; ; i++) {
            String name = ext.isEmpty() ? base + " (" + i + ")"
                    : base + " (" + i + ")." + ext;
            candidate = targetDir.resolve(name);
            if (!Files.exists(candidate) && !claimed.contains(candidate)) return candidate;
        }
    }

    private Path writeManifest(Path dir, List<PlannedMove> done) throws IOException {
        String stamp = LocalDateTime.now().format(DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss"));
        Path manifest = dir.resolve(".file-organizer-" + stamp + ".manifest");
        List<String> lines = new ArrayList<>();
        lines.add("# Java File Organizer undo manifest — original<TAB>organized");
        for (PlannedMove m : done) {
            lines.add(m.source().toAbsolutePath() + "\t" + m.target().toAbsolutePath());
        }
        Files.write(manifest, lines);
        return manifest;
    }

    private Path latestManifest(Path dir) throws IOException {
        try (Stream<Path> list = Files.list(dir)) {
            return list.filter(p -> p.getFileName().toString().startsWith(".file-organizer-")
                            && p.getFileName().toString().endsWith(".manifest"))
                    .max(Comparator.comparing(p -> p.getFileName().toString()))
                    .orElse(null);
        }
    }

    public static String humanSize(long bytes) {
        if (bytes < 1024) return bytes + " B";
        String[] units = {"KB", "MB", "GB", "TB"};
        double size = bytes;
        int unit = -1;
        while (size >= 1024 && unit < units.length - 1) { size /= 1024; unit++; }
        return String.format(Locale.ROOT, "%.1f %s", size, units[unit]);
    }
}
