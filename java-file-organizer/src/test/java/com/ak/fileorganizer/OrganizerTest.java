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

        System.out.printf("%n%d passed, %d failed%n", passed, failed);
        if (failed > 0) System.exit(1);
    }
}
