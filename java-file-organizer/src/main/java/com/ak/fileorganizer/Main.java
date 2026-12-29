package com.ak.fileorganizer;

import java.awt.GraphicsEnvironment;
import java.nio.file.*;
import java.util.*;

/**
 * Java File Organizer — tidy any messy folder in seconds.
 *
 * Usage:
 *   java -jar file-organizer.jar                 -> GUI (if display available)
 *   java -jar file-organizer.jar preview <dir>   -> dry-run, moves nothing
 *   java -jar file-organizer.jar organize <dir> [--recursive] [--rule pdf=Study]
 *   java -jar file-organizer.jar undo <dir>      -> reverse last organize
 *   java -jar file-organizer.jar stats <dir>     -> category summary
 */
public class Main {
    public static void main(String[] args) throws Exception {
        if (args.length == 0) {
            if (GraphicsEnvironment.isHeadless()) {
                printHelp();
            } else {
                Gui.launch();
            }
            return;
        }
        String command = args[0].toLowerCase(Locale.ROOT);
        if (command.equals("help") || command.equals("--help")) { printHelp(); return; }
        if (args.length < 2) { printHelp(); return; }

        Path dir = Path.of(args[1]).toAbsolutePath();
        boolean recursive = Arrays.asList(args).contains("--recursive");
        Map<String, String> rules = parseRules(args);
        Organizer organizer = new Organizer(rules);

        switch (command) {
            case "preview" -> {
                List<Organizer.PlannedMove> plan = organizer.preview(dir, recursive);
                System.out.println("Preview for " + dir + " (" + plan.size() + " files, nothing moved)");
                for (Organizer.PlannedMove m : plan) {
                    System.out.printf("  %-40s -> %s/  (%s)%n",
                            m.source().getFileName(), m.category(),
                            Organizer.humanSize(m.size()));
                }
                printStats(organizer, plan);
            }
            case "organize" -> {
                Organizer.Result r = organizer.organize(dir, recursive);
                System.out.println("Organized " + r.moved() + " files"
                        + (r.skipped() > 0 ? ", skipped " + r.skipped() : "")
                        + " in " + dir);
                printStats(organizer, r.moves());
                System.out.println("Undo anytime:  undo " + dir);
            }
            case "undo" -> {
                int restored = organizer.undo(dir);
                System.out.println(restored > 0
                        ? "Restored " + restored + " files to their original places."
                        : "Nothing to undo in " + dir);
            }
            case "stats" -> printStats(organizer, organizer.preview(dir, recursive));
            default -> printHelp();
        }
    }

    private static void printStats(Organizer organizer, List<Organizer.PlannedMove> plan) {
        System.out.println("Summary:");
        organizer.stats(plan).forEach((cat, v) ->
                System.out.printf("  %-12s %4d files  %s%n", cat, v[0], Organizer.humanSize(v[1])));
    }

    private static Map<String, String> parseRules(String[] args) {
        Map<String, String> rules = new HashMap<>();
        for (String arg : args) {
            if (arg.startsWith("--rule=")) {
                String[] kv = arg.substring(7).split("=", 2);
                if (kv.length == 2) rules.put(kv[0], kv[1]);
            }
        }
        return rules;
    }

    private static void printHelp() {
        System.out.println("""
                Java File Organizer — tidy any messy folder in seconds.

                Usage:
                  preview  <folder> [--recursive] [--rule=pdf=Study]
                  organize <folder> [--recursive] [--rule=pdf=Study]
                  undo     <folder>
                  stats    <folder>
                  (no args)  launch GUI

                Categories: Images, Documents, Audio, Video, Archives, Code, Apps, Others.
                Preview moves nothing. Organize writes an undo manifest.""");
    }
}
