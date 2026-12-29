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
 * Every non-empty organize run writes a manifest so it can be undone exactly.
 */
public class Organizer {

    public record PlannedMove(Path source, Path target, String category, long size) {}
    /** manifest is null when nothing was moved (empty run writes no manifest). */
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
        Path root = dir.toAbsolutePath().normalize();
        Set<String> categoryFolders = Arrays.stream(Category.values())
                .map(Category::folder).collect(Collectors.toSet());
        categoryFolders.addAll(customRules.values());
        try (Stream<Path> walk = recursive ? Files.walk(root) : Files.list(root)) {
            return walk.filter(Files::isRegularFile)
                    .filter(p -> {
                        // Skip anything already inside a category folder under dir,
                        // at any depth (Images/a.jpg and Images/2024/a.jpg alike).
                        Path rel = root.relativize(p.toAbsolutePath().normalize());
                        return !(rel.getNameCount() > 1
                                && categoryFolders.contains(rel.getName(0).toString()));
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
            Path targetDir = dir.toAbsolutePath().normalize().resolve(folder);
            Path target = uniqueTarget(targetDir, file.getFileName().toString(), claimed);
            claimed.add(target);
            plan.add(new PlannedMove(file, target, folder, Files.size(file)));
        }
        return plan;
    }

    /** Move files per plan, write undo manifest, return result. */
    public Result organize(Path dir, boolean recursive) throws IOException {
        Path root = dir.toAbsolutePath().normalize();
        List<PlannedMove> plan = preview(root, recursive);
        List<PlannedMove> done = new ArrayList<>();
        Set<Path> createdDirs = new LinkedHashSet<>();
        int skipped = 0;
        for (PlannedMove move : plan) {
            try {
                // Remember folders this run creates so undo can remove them if empty.
                for (Path d = move.target().getParent();
                     d != null && d.startsWith(root) && !d.equals(root);
                     d = d.getParent()) {
                    if (!Files.exists(d)) createdDirs.add(d);
                }
                Files.createDirectories(move.target().getParent());
                Files.move(move.source(), move.target());
                done.add(move);
            } catch (IOException e) {
                skipped++;
            }
        }
        // Empty run: write no manifest, so undo still reaches the previous real run.
        Path manifest = done.isEmpty() ? null : writeManifest(root, done, createdDirs);
        return new Result(done.size(), skipped, done, manifest);
    }

    /** Undo the most recent organize run in dir using its manifest. */
    public int undo(Path dir) throws IOException {
        Path manifest = latestManifest(dir);
        if (manifest == null) return 0;
        int restored = 0;
        List<Path> createdDirs = new ArrayList<>();
        List<String> lines = Files.readAllLines(manifest);
        for (int i = lines.size() - 1; i >= 0; i--) {
            String line = lines.get(i);
            if (line.isBlank()) continue;
            if (line.startsWith("#dir\t")) {
                createdDirs.add(Path.of(line.substring(5)));
                continue;
            }
            if (line.startsWith("#")) continue;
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
        // Remove category folders this run created, deepest first, only if now empty.
        createdDirs.sort(Comparator.comparingInt(Path::getNameCount).reversed());
        for (Path d : createdDirs) {
            try {
                if (Files.isDirectory(d)) {
                    try (Stream<Path> entries = Files.list(d)) {
                        if (entries.findAny().isEmpty()) Files.delete(d);
                    }
                }
            } catch (IOException ignored) {
                // Leave the folder behind rather than fail the undo.
            }
        }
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
        // Preserve original extension casing: PHOTO.JPG -> PHOTO (1).JPG
        int dot = fileName.lastIndexOf('.');
        boolean hasExt = dot > 0 && dot < fileName.length() - 1;
        String base = hasExt ? fileName.substring(0, dot) : fileName;
        String ext = hasExt ? fileName.substring(dot + 1) : "";
        for (int i = 1; ; i++) {
            String name = ext.isEmpty() ? base + " (" + i + ")"
                    : base + " (" + i + ")." + ext;
            candidate = targetDir.resolve(name);
            if (!Files.exists(candidate) && !claimed.contains(candidate)) return candidate;
        }
    }

    private Path writeManifest(Path dir, List<PlannedMove> done, Set<Path> createdDirs)
            throws IOException {
        List<String> lines = new ArrayList<>();
        lines.add("# Java File Organizer undo manifest — original<TAB>organized");
        for (Path d : createdDirs) lines.add("#dir\t" + d.toAbsolutePath());
        for (PlannedMove m : done) {
            lines.add(m.source().toAbsolutePath() + "\t" + m.target().toAbsolutePath());
        }
        // Millisecond stamp + sequence suffix + CREATE_NEW: two runs in the
        // same second (or millisecond) can never overwrite each other's undo.
        String stamp = LocalDateTime.now()
                .format(DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss-SSS"));
        for (int seq = 0; ; seq++) {
            Path manifest = dir.resolve(String.format(Locale.ROOT,
                    ".file-organizer-%s-%03d.manifest", stamp, seq));
            try {
                Files.write(manifest, lines, StandardOpenOption.CREATE_NEW);
                return manifest;
            } catch (FileAlreadyExistsException e) {
                // Same-millisecond run claimed this name; try next sequence.
            }
        }
    }

    private Path latestManifest(Path dir) throws IOException {
        try (Stream<Path> list = Files.list(dir)) {
            return list.filter(p -> p.getFileName().toString().startsWith(".file-organizer-")
                            && p.getFileName().toString().endsWith(".manifest"))
                    .max(Comparator
                            .comparing((Path p) -> {
                                try { return Files.getLastModifiedTime(p); }
                                catch (IOException e) {
                                    return java.nio.file.attribute.FileTime.fromMillis(0);
                                }
                            })
                            .thenComparing(p -> p.getFileName().toString()))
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
