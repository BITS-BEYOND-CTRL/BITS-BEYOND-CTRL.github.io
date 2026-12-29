# Java File Organizer

Tidy any messy folder in seconds — a Java desktop + CLI tool that sorts files
into category folders, with a safe preview first and one-click undo.

Built by **Nilesh Bugalia (Ak)**, freelancer from Bikaner, Rajasthan.
Part of my Java project series. No external dependencies — pure JDK 17+.

## Features

- **Preview before anything moves** — dry-run plan with file, destination, size
- **8 categories** — Images, Documents, Audio, Video, Archives, Code, Apps, Others
- **Undo** — every non-empty organize run writes its own manifest (millisecond + sequence name, never overwritten); undo restores exact original paths and removes empty category folders it created
- **Duplicate-safe** — `a.jpg` + `a.jpg` becomes `a.jpg` + `a (1).jpg` (extension casing preserved: `PHOTO (1).JPG`), never overwrites
- **Custom rules** — `--rule pdf=Study` or `--rule=pdf=Study` sends PDFs to your own folder; GUI has a Rules field (`pdf=Study, epub=Books`)
- **Recursive mode** — include subfolders, skip already-organized category folders at any depth
- **Stats** — per-category file counts and total size
- **GUI + CLI** — Swing desktop app (teal theme, background workers so it never freezes) or terminal commands; flags work before or after the folder

## Quick start

```bash
./build.sh
java -jar file-organizer.jar                 # GUI
java -jar file-organizer.jar preview ~/Downloads
java -jar file-organizer.jar organize ~/Downloads
java -jar file-organizer.jar undo ~/Downloads
java -jar file-organizer.jar stats ~/Downloads
java -jar file-organizer.jar organize ~/Downloads --recursive --rule pdf=Study
java -jar file-organizer.jar organize --recursive --rule=pdf=Study ~/Downloads
```

## Tests

```bash
./test.sh
```

Plain-Java test harness (no JUnit dependency): category mapping, preview,
organize, duplicate renaming, undo, recursive scan, stats, plus regression
tests for manifest collisions, nested category folders, empty-run undo
chaining, extension casing and CLI flag order.

A ready-to-use CI workflow (`.github/workflows/java-file-organizer.yml` in
this folder) runs `bash build.sh && bash test.sh` on every push once copied
to the repository root. Windows build: `build.bat`.

## How it works

`Category` maps extensions to folders. `Organizer` scans, plans unique
targets, moves files and records an undo manifest
(`.file-organizer-<timestamp>.manifest`) in the organized folder.
`Main` is the CLI entry point; `Gui` is the Swing front end over the
same engine — no duplicated logic.

## Honest note

New project, built for learning and real daily use (Downloads folder,
anyone?). No fake users or stats — feedback welcome.
