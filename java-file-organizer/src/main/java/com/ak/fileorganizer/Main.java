package com.ak.fileorganizer;

import java.awt.GraphicsEnvironment;
import java.nio.file.*;
import java.util.*;

/**
 * Java File Organizer — tidy any messy folder in seconds.
 *
 * Usage (flags may come before or after the folder):
 *   java -jar file-organizer.jar                 -> GUI (if display available)
 *   java -jar file-organizer.jar preview <dir>   -> dry-run, moves nothing
 *   java -jar file-organizer.jar organize <dir> [--recursive] [--rule pdf=Study]
 *   java -jar file-organizer.jar organize --recursive --rule=pdf=Study <dir>
 *   java -jar file-organizer.jar undo <dir>      -> reverse last organize
 *   java -jar file-organizer.jar stats <dir>     -> category summary
 */
public class Main {

    /** Parsed CLI: folder + flags, in whatever order the user typed them. */
    record CliArgs(Path dir, boolean recursive, Map<String, String> rules) {}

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

        CliArgs cli;
        try {
            cli = parseCli(Arrays.copyOfRange(args, 1, args.length));
        } catch (IllegalArgumentException e) {
            System.out.println(e.getMessage());
            printHelp();
            return;
        }
        Path dir = cli.dir();
        boolean recursive = cli.recursive();
        Organizer organizer = new Organizer(cli.rules());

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
                if (r.manifest() != null) {
                    System.out.println("Undo anytime:  undo " + dir);
                } else {
                    System.out.println("Nothing to move — folder already organized.");
                }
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

    /**
     * Flags anywhere: --recursive, --rule pdf=Study and --rule=pdf=Study.
     * The first non-flag argument is the folder.
     */
    static CliArgs parseCli(String[] args) {
        Path dir = null;
        boolean recursive = false;
        Map<String, String> rules = new HashMap<>();
        for (int i = 0; i < args.length; i++) {
            String arg = args[i];
            if (arg.equals("--recursive") || arg.equals("-r")) {
                recursive = true;
            } else if (arg.equals("--rule")) {
                if (i + 1 >= args.length) {
                    throw new IllegalArgumentException("--rule needs a value like pdf=Study");
                }
                putRule(rules, args[++i]);
            } else if (arg.startsWith("--rule=")) {
                putRule(rules, arg.substring("--rule=".length()));
            } else if (arg.startsWith("--")) {
                throw new IllegalArgumentException("Unknown flag: " + arg);
            } else if (dir == null) {
                dir = Path.of(arg).toAbsolutePath();
            } else {
                throw new IllegalArgumentException("Unexpected extra argument: " + arg);
            }
        }
        if (dir == null) throw new IllegalArgumentException("Missing folder argument.");
        return new CliArgs(dir, recursive, rules);
    }

    private static void putRule(Map<String, String> rules, String spec) {
        String[] kv = spec.split("=", 2);
        if (kv.length != 2 || kv[0].isBlank() || kv[1].isBlank()) {
            throw new IllegalArgumentException(
                    "Bad --rule '" + spec + "' (expected like pdf=Study)");
        }
        rules.put(kv[0].trim(), kv[1].trim());
    }

    /**
     * Parse a GUI-style rules field: "pdf=Study, epub=Books" (comma or
     * semicolon separated). Blank input means no custom rules.
     */
    static Map<String, String> parseRuleSpec(String spec) {
        Map<String, String> rules = new HashMap<>();
        if (spec == null || spec.isBlank()) return rules;
        for (String part : spec.split("[,;]")) {
            if (!part.isBlank()) putRule(rules, part.trim());
        }
        return rules;
    }

    private static void printStats(Organizer organizer, List<Organizer.PlannedMove> plan) {
        System.out.println("Summary:");
        organizer.stats(plan).forEach((cat, v) ->
                System.out.printf("  %-12s %4d files  %s%n", cat, v[0], Organizer.humanSize(v[1])));
    }

    private static void printHelp() {
        System.out.println("""
                Java File Organizer — tidy any messy folder in seconds.

                Usage (flags may come before or after the folder):
                  preview  <folder> [--recursive] [--rule pdf=Study]
                  organize <folder> [--recursive] [--rule=pdf=Study]
                  undo     <folder>
                  stats    <folder>
                  (no args)  launch GUI

                Categories: Images, Documents, Audio, Video, Archives, Code, Apps, Others.
                Preview moves nothing. Organize writes an undo manifest.""");
    }
}
