# C++ Particle Simulator — Nebula

[![C++ Particle Simulator](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/cpp-particle-simulator.yml/badge.svg?branch=main)](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/cpp-particle-simulator.yml)

A deterministic particle physics simulator in **pure C++17 with zero
dependencies** — gravity, emitters, bounds collisions, trails and a central
attractor, rendered headlessly to PPM/SVG images or live in your terminal as
ASCII. Violet → magenta → cyan nebula theme.

Built by **Nilesh Bugalia (Ak)**, freelancer from Bikaner, Rajasthan.

![Nebula fireworks, rendered by the simulator itself](docs/screenshot.svg)

*The screenshot above is real output: `./particle-sim --preset fireworks
--seed 42 --steps 200 --particles 1400 --svg docs/screenshot.svg`*

## Presets

| Preset | What happens |
|---|---|
| `fountain` | Continuous emitter at the floor, gravity arc, bouncing spray |
| `fireworks` | Periodic radial bursts, drag, falling trails, one hue family per burst |
| `galaxy` | Seeded spiral disk orbiting a softened central attractor |

## Quick start

```bash
bash build.sh                                   # g++ or clang++, C++17
./particle-sim                                  # ASCII preview (fountain)
./particle-sim --preset fireworks --out out/fireworks.ppm
./particle-sim --preset galaxy --seed 7 --ascii --color
./particle-sim --preset fountain --animate 300 --color
./particle-sim --self-test
```

Windows: `build.bat` (needs g++/clang++ on PATH, e.g. MinGW-w64/MSYS2).
CMake works too:

```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build
```

## Usage

```
--preset NAME        fountain | fireworks | galaxy   (default fountain)
--seed N             RNG seed; same seed = same run  (default 42)
--particles N        particle budget / cap           (default 2200)
--steps N            warm-up steps before frame 1    (default 240)
--dt SECONDS         timestep                        (default 1/60)
--gravity G          override gravity (y acceleration, e.g. -22)
--drag D             override drag coefficient
--restitution R      override bounce restitution 0..1
--trail N            trail points kept per particle

--out FILE.ppm       render one PPM image (binary P6)
--frames N --out-dir DIR
                     render N PPM frames (frame_0000.ppm, ...) — stitch
                     them into a video with ffmpeg if you like
--steps-per-frame N  sim steps between frames        (default 2)
--width N --height N image size                      (default 960x540)
--svg FILE.svg       render one SVG image
--ascii              terminal ASCII frame
--ascii-width N --ascii-height N                     (default 100x36)
--color              ANSI violet/magenta/cyan ASCII
--animate N          play N ASCII frames in the terminal
--self-test          physics/render assertions, exit 0 on pass
--help, --version
```

Value flags accept `--flag value` or `--flag=value`; value-less flags
(`--ascii`, `--color`, `--self-test`) reject `--flag=value`. Outputs
combine: `--out`, `--svg`, `--out-dir` and `--animate` all run if given. Invalid values exit with
code 2 and a message saying what was expected. Every run prints a stats
line (`preset=… alive=… spawned=… checksum=…`); in ASCII mode it goes to
stderr so piped frames stay clean.

Examples:

```bash
# 4-second fireworks clip as frames, then a GIF via ffmpeg (optional)
./particle-sim --preset fireworks --frames 120 --out-dir out/frames
ffmpeg -framerate 30 -i out/frames/frame_%04d.ppm out/fireworks.gif

# Low-gravity fountain, longer trails
./particle-sim --gravity -6 --trail 40 --out out/moon-fountain.ppm
```

## How it works

- **`src/simulation.{hpp,cpp}`** — the physics core. World is 100×60 units,
  y pointing up. Semi-implicit Euler integration, exponential drag,
  bounds collision with restitution + floor friction + micro-bounce
  settling, continuous emitters with fractional spawn accumulation,
  periodic radial bursts, and a softened central attractor
  (`a = G·r / (r² + s²)^1.5`) for the galaxy. Each particle keeps a capped
  trail history.
- **Determinism** — a hand-rolled xoshiro256** RNG (splitmix64-seeded)
  instead of `std::uniform_real_distribution`, whose output is not
  guaranteed identical across standard libraries. Same seed ⇒ identical
  checksum on any platform.
- **`src/render.{hpp,cpp}`** — headless renderers sharing one state:
  a float framebuffer with additive Gaussian splats, nebula gradient +
  hash-star background and soft-shoulder tonemapping for PPM; circles +
  trail polylines for SVG; density-mapped ASCII with optional ANSI colour.
- **`src/main.cpp`** — CLI parsing/validation and the `--self-test` suite.

## Tests

```bash
./particle-sim --self-test
```

43 assertions, no test framework needed: RNG determinism/range, free-fall
energy conservation (KE+PE within 1%), elastic-bounce energy, floor
collision restitution/friction exactness, emitter rate × time = count,
particle cap, dead-particle removal, and for **every preset** over 10
simulated seconds — bounds, finiteness, population, budget, same-seed
checksum equality and different-seed inequality — plus galaxy orbital
radius sanity and render checks (non-blank, colour gradation, ASCII shape).

CI runs on every push touching this project: the workflow at the
repository root (`.github/workflows/cpp-particle-simulator.yml`) runs
`bash build.sh` + `--self-test` + a sample render.

## Honest note

New project, built for learning C++ properly — real physics, real tests,
no fake stats or users. The integrator is semi-implicit Euler (stable and
fast, not symplectic-perfect), PPM is the only raster format because it
needs no image library, and the galaxy is a stylised disk, not an N-body
simulation. Feedback welcome.
