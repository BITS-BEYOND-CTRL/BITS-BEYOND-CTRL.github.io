# 🦀 Ferris Life

[![Rust Game of Life](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/rust-game-of-life.yml/badge.svg?branch=main)](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/rust-game-of-life.yml)

Conway's Game of Life in **pure Rust with zero dependencies** — no crates,
nothing to download beyond the Rust toolchain. It animates in your terminal
with true-colour, age-tinted cells (newborns glow pale gold, elders cool to
rust) in a Ferris Amber theme, and also runs headless for scripting.

![Ferris Life — Gosper glider gun after 75 generations](docs/screenshot.svg)

## Features

- **Animated terminal UI** — pause, single-step, speed control, live
  generation/population header, wrap-around (torus) or dead-wall borders
- **9 classic patterns** on keys `1`–`9`: glider, blinker, toad, beacon,
  lightweight spaceship, pulsar, R-pentomino, acorn and the Gosper glider gun
- **Deterministic random soup** — same `--seed`, same soup, every run
  (hand-rolled xorshift64* RNG, no `rand` crate)
- **Load your own patterns** — LifeWiki `.rle` files and plaintext `.cells`
  files (examples in [`examples/`](examples/))
- **Headless mode** — run N generations and get population/peak statistics
  plus exact cycle detection (still life, oscillator period, or extinction)
- **Export** the final grid as ASCII, binary PPM (P6) or SVG
- **Ageing cells** — survivors grow older and change colour, so stable
  structures and fresh births are easy to tell apart
- Built-in `--self-test` plus a 27-test `cargo test` suite

## Build & run

### Linux / macOS

```bash
bash build.sh
./game-of-life
```

### Windows

```bat
build.bat
game-of-life.exe
```

### Cargo (any platform)

```bash
cargo run --release
```

Requires a stable Rust toolchain (edition 2021). There are no dependencies,
so the build works fully offline once Rust is installed.

## Terminal keys

| Key | Action |
| --- | --- |
| `Space` / `P` | Pause / resume |
| `N` | Step one generation |
| `R` | New random soup (next seed) |
| `1`–`9` | Load a classic pattern |
| `+` / `-` | Faster / slower |
| `W` | Toggle wrap-around ⇄ walls |
| `C` | Clear the grid |
| `Q` / `Esc` | Quit |

## Headless examples

```bash
# Gosper glider gun, 90 generations, with statistics
./game-of-life --pattern glider-gun --width 90 --height 50 --generations 90

# Random soup, reproducible from the seed
./game-of-life --pattern soup --seed 42 --density 0.22 --generations 200

# Load a LifeWiki pattern and export an SVG snapshot
./game-of-life --file examples/gosper-glider-gun.rle --generations 75 --svg gun.svg

# Pulsar: cycle detection reports "period 3 oscillator"
./game-of-life --pattern pulsar --generations 10

# ASCII frame of a glider
./game-of-life --file examples/glider.rle --width 20 --height 12 --generations 8 --ascii
```

Run `./game-of-life --help` for every flag. Flags accept both
`--seed 42` and `--seed=42` forms; invalid combinations fail with a clear
error instead of being silently ignored.

## How it works

- `src/life.rs` — the engine: B3/S23 rules, toroidal or walled borders,
  per-cell ageing, seeded soup, exact state snapshots for cycle detection
- `src/patterns.rs` — built-in patterns plus RLE and `.cells` parsers
- `src/render.rs` — ASCII, ANSI true-colour, PPM (P6) and SVG renderers
- `src/main.rs` — CLI parsing, headless runner, terminal UI (raw mode via
  `stty` on Unix, so still zero crates)

## Test

```bash
cargo test --release
./game-of-life --self-test
```

27 unit tests cover the rules (block, blinker, glider translation, wrap vs
walls), soup determinism, ageing, every built-in pattern's population, RLE /
`.cells` parsing (including garbage rejection), renderers and CLI validation.
CI runs the same checks on every push touching this project; the workflow
lives at the repository root in `.github/workflows/rust-game-of-life.yml`.

## Notes

- The terminal UI needs a Unix-like terminal for raw-mode keys (Linux,
  macOS, Git Bash, WSL). Everywhere else, headless mode works the same.
- Built by [Nilesh Bugalia](https://bits-beyond-ctrl.github.io/) (Ak), Bikaner.
  MIT licensed.
