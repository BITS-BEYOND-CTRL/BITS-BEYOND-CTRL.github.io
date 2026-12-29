package com.ak.fileorganizer;

import java.nio.file.*;
import java.util.*;

/** Plain-Java test harness (no JUnit dependency). Exits non-zero on failure. */
public class OrganizerTest {
    static int passed = 0, failed = 0;

    static void check(String name, boolean condition) {
        if (condition) { passed++; System.out.println("PASS " + name); }
        else { failed++; System.out.println("FAIL " + name); }
    }

    public static void main(String[] args) throws Exception {
        // Category mapping
        check("jpg -> Images", Category.folderFor("photo.JPG", null).equals("Images"));
        check("pdf -> Documents", Category.folderFor("notes.pdf", null).equals("Documents"));
        check("mp3 -> Audio", Category.folderFor("song.mp3", null).equals("Audio"));
        check("mp4 -> Video", Category.folderFor("clip.mp4", null).equals("Video"));
        check("zip -> Archives", Category.folderFor("backup.zip", null).equals("Archives"));
        check("java -> Code", Category.folderFor("Main.java", null).equals("Code"));
        check("unknown -> Others", Category.folderFor("data.xyz", null).equals("Others"));
        check("no ext -> Others", Category.folderFor("README", null).equals("Others"));
        check("custom rule wins", Category.folderFor("jee.pdf", Map.of("pdf", "Study")).equals("Study"));
        check("humanSize KB", Organizer.humanSize(2048).equals("2.0 KB"));

        // End-to-end: preview moves nothing, organize moves, undo restores
        Path dir = Files.createTempDirectory("organizer-test");
        Files.writeString(dir.resolve("a.jpg"), "img");
        Files.writeString(dir.resolve("b.pdf"), "doc");
        Files.writeString(dir.resolve("c.mp3"), "audio");
        Files.writeString(dir.resolve("d.xyz"), "misc");
        Path sub = Files.createDirectory(dir.resolve("nested"));
        Files.writeString(sub.resolve("e.png"), "nested-img");

        Organizer org = new Organizer();
        var plan = org.preview(dir, false);
        check("preview finds 4 top-level files", plan.size() == 4);
        check("preview moves nothing", Files.exists(dir.resolve("a.jpg")));
        check("recursive preview finds 5", org.preview(dir, true).size() == 5);

        var result = org.organize(dir, false);
        check("organized 4", result.moved() == 4 && result.skipped() == 0);
        check("image moved", Files.exists(dir.resolve("Images/a.jpg")));
        check("doc moved", Files.exists(dir.resolve("Documents/b.pdf")));
        check("audio moved", Files.exists(dir.resolve("Audio/c.mp3")));
        check("other moved", Files.exists(dir.resolve("Others/d.xyz")));
        check("manifest written", Files.exists(result.manifest()));
        check("re-scan skips category folders", org.scan(dir, false).isEmpty());

        // Duplicate name handling
        Files.writeString(dir.resolve("a.jpg"), "second");
        var result2 = org.organize(dir, false);
        check("duplicate renamed, not overwritten",
                Files.exists(dir.resolve("Images/a (1).jpg"))
                        && Files.readString(dir.resolve("Images/a.jpg")).equals("img"));

        int restored = org.undo(dir);
        check("undo restores latest run", restored == 1 && Files.exists(dir.resolve("a.jpg")));

        // Stats
        var stats = org.stats(org.preview(dir, true));
        check("stats has Images", stats.containsKey("Images"));

        // --- Regression tests for the review round ---

        // 1. Two organize runs back-to-back keep separate undo manifests
        Path dir2 = Files.createTempDirectory("organizer-manifests");
        Files.writeString(dir2.resolve("one.jpg"), "1");
        var run1 = org.organize(dir2, false);
        Files.writeString(dir2.resolve("two.jpg"), "2");
        var run2 = org.organize(dir2, false);
        check("same-second runs get distinct manifests",
                run1.manifest() != null && run2.manifest() != null
                        && !run1.manifest().equals(run2.manifest())
                        && Files.exists(run1.manifest()) && Files.exists(run2.manifest()));
        check("undo newest, then older manifest still there",
                org.undo(dir2) == 1 && Files.exists(dir2.resolve("two.jpg"))
                        && Files.exists(run1.manifest()));
        check("undo older run too",
                org.undo(dir2) == 1 && Files.exists(dir2.resolve("one.jpg")));
        check("undo removes empty category folder it created",
                !Files.exists(dir2.resolve("Images")));

        // 2. Recursive scan must not pull files out of nested category folders
        Path dir3 = Files.createTempDirectory("organizer-recursive");
        Files.createDirectories(dir3.resolve("Images/2024"));
        Files.writeString(dir3.resolve("Images/2024/keep.jpg"), "keep");
        Files.writeString(dir3.resolve("Images/top.jpg"), "top");
        Path inbox = Files.createDirectory(dir3.resolve("inbox"));
        Files.writeString(inbox.resolve("new.png"), "new");
        var recPlan = org.preview(dir3, true);
        check("recursive skips nested category files",
                recPlan.size() == 1
                        && recPlan.get(0).source().getFileName().toString().equals("new.png"));
        org.organize(dir3, true);
        check("nested category file untouched",
                Files.exists(dir3.resolve("Images/2024/keep.jpg")));

        // 3. Empty organize writes no manifest and does not break undo chaining
        Path dir4 = Files.createTempDirectory("organizer-empty");
        Files.writeString(dir4.resolve("x.pdf"), "x");
        var realRun = org.organize(dir4, false);
        var emptyRun = org.organize(dir4, false);
        check("empty run moves 0, manifest null",
                emptyRun.moved() == 0 && emptyRun.manifest() == null);
        check("undo after empty run restores real run",
                org.undo(dir4) == 1 && Files.exists(dir4.resolve("x.pdf")));
        check("undo removed created Documents folder",
                !Files.exists(dir4.resolve("Documents")));

        // Undo keeps a category folder that existed before the run
        Path dir5 = Files.createTempDirectory("organizer-keepdir");
        Files.createDirectory(dir5.resolve("Images"));
        Files.writeString(dir5.resolve("y.jpg"), "y");
        org.organize(dir5, false);
        org.undo(dir5);
        check("pre-existing category folder kept after undo",
                Files.isDirectory(dir5.resolve("Images")));

        // 4. Duplicate renaming preserves extension casing
        Path dir6 = Files.createTempDirectory("organizer-case");
        Files.writeString(dir6.resolve("PHOTO.JPG"), "first");
        org.organize(dir6, false);
        Files.writeString(dir6.resolve("PHOTO.JPG"), "second");
        org.organize(dir6, false);
        check("duplicate keeps .JPG casing",
                Files.exists(dir6.resolve("Images/PHOTO (1).JPG")));

        // 5. CLI flags in any order; --rule with space or =
        var cli1 = Main.parseCli(new String[]{"--recursive", dir.toString()});
        check("flag before folder", cli1.recursive()
                && cli1.dir().equals(dir.toAbsolutePath()));
        var cli2 = Main.parseCli(new String[]{dir.toString(), "--rule", "pdf=Study"});
        check("--rule with space", cli2.rules().equals(Map.of("pdf", "Study")));
        var cli3 = Main.parseCli(new String[]{"--rule=pdf=Study", "--recursive", dir.toString()});
        check("--rule= before folder", cli3.recursive()
                && cli3.rules().equals(Map.of("pdf", "Study")));
        boolean badRule = false;
        try { Main.parseCli(new String[]{dir.toString(), "--rule"}); }
        catch (IllegalArgumentException e) { badRule = true; }
        check("--rule without value rejected", badRule);
        check("GUI rule spec parses",
                Main.parseRuleSpec("pdf=Study, epub=Books")
                        .equals(Map.of("pdf", "Study", "epub", "Books")));
        check("blank rule spec empty", Main.parseRuleSpec("  ").isEmpty());

        System.out.printf("%n%d passed, %d failed%n", passed, failed);
        if (failed > 0) System.exit(1);
    }
}
