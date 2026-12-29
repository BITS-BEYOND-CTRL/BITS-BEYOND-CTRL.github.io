# 🐍 Emerald Snake

[![C++ Snake Game](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/cpp-snake-game.yml/badge.svg?branch=main)](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/cpp-snake-game.yml)

A classic Snake game for the terminal, written in **pure C++17 with zero
dependencies** — no game engine, no ncurses, nothing to install beyond a C++
compiler. It renders with ANSI colours in an emerald theme and runs on
Linux, macOS, and Windows.

![Emerald Snake preview](docs/screenshot.svg)

## Features

- **WASD and arrow-key controls** (vim `HJKL` works too), with input
  buffering so fast cornering never reverses the snake into itself
- **Food, growth and scoring** — each ◆ is worth 10 points and one segment;
  food always spawns on a free cell, and filling the whole board wins
- **Persistent high score** in `snake_highscore.txt` (plain text, next to
  where you launch the game — delete it to reset your record)
- **5 speed levels**, switchable mid-game with `1`–`5` or `+`/`-`; the game
  also gradually speeds up as you eat
- **Two modes** — *Walls* (the border is deadly) and *Wrap* (you re-enter on
  the far side), toggleable live with `M`
- **Pause** with `P` or Space, **restart** with `R`, **quit** with `Q`/`Esc`
- Adjustable board size, and a built-in `--self-test` suite (61 assertions)
  covering movement, growth, collisions, wrap, food spawning and more

## Build & run

### Linux / macOS

```bash
bash build.sh
./snake
```

### Windows (MinGW)

```bat
build.bat
snake.exe
```

### CMake (any platform)

```bash
cmake -S . -B build
cmake --build build
./build/snake
```

Any C++17 compiler works — the game logic is header-only, so a single
translation unit (`src/main.cpp`) is all that gets compiled.

## Controls

| Key | Action |
| --- | --- |
| `W` `A` `S` `D` / arrow keys | Move (also `H` `J` `K` `L`) |
| `P` or Space | Pause / resume |
| `M` | Toggle Walls ⇄ Wrap mode |
| `1`–`5`, `+`, `-` | Set / raise / lower speed level |
| `R` | Restart |
| `Q` or `Esc` | Quit |

## Options

```text
./snake --wrap             edges wrap around (default: walls kill you)
./snake --walls            hitting the border ends the game (default)
./snake --speed 5          starting speed level, 1 (relaxed) to 5 (blazing)
./snake --width 32         board width in cells  (10–60, default 24)
./snake --height 20        board height in cells (8–40,  default 16)
./snake --highscore PATH   high-score file (default snake_highscore.txt)
./snake --self-test        run the game-logic test suite and exit
./snake --help             show help
```

The game needs an interactive terminal; `--self-test` and `--help` work
anywhere (that's what CI runs).

## Self-test

```bash
./snake --self-test
# Emerald Snake self-test
#   ok   starts three segments long
#   ...
# PASS: 61 passed, 0 failed
```

The suite uses real checks (not `assert`, so it still runs in optimised
builds) over the exact logic the game uses: movement, turning and
reversal protection, growth and scoring, wall/self collision, wrap mode,
food spawning across 200 seeds (including near-full and full boards),
pause, speed levels, and high-score file round-trips. It exits non-zero
on any failure, so it drops straight into CI — see
`.github/workflows/cpp-snake-game.yml`.

## Project structure

```text
cpp-snake-game/
├── include/snake/game.hpp   # all game rules (header-only, OS-free)
├── src/main.cpp             # terminal front-end: raw input + ANSI render
├── src/self_test.hpp        # --self-test assertion suite
├── docs/screenshot.svg      # preview artwork
├── build.sh / build.bat     # one-command builds
└── CMakeLists.txt           # CMake build + ctest entry
```

The split is deliberate: `game.hpp` knows nothing about terminals, so the
same rules drive the game, the tests, and any future front-end (GUI, web,
embedded) without changes.
