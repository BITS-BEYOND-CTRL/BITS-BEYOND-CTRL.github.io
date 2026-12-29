# Changelog

## Unreleased

- Fix signed-overflow UB in the star-field hash (cast before multiplying).
- Fix `totalEnergy()` potential-energy sign for upward (positive) gravity.
- CLI: value-less flags reject `--flag=value`; `--animate`/`--out-dir` no
  longer skip `--out`/`--svg` — every requested output runs.
- SVG colours: `rgbCss()` with rounded channels (was `hexColor` + dead alpha).
- CI badge in README; removed duplicate nested workflow copy.
- Self-test: 43 assertions.

## 1.0.0 — 2026-12-29

- Initial release: pure C++17 particle simulator, zero dependencies.
- Physics: gravity, drag, emitters, bounds collisions with restitution and
  floor friction, capped trails, softened central attractor.
- Presets: fountain, fireworks, galaxy (nebula violet/magenta/cyan theme).
- Deterministic xoshiro256** RNG — same seed, same checksum, any platform.
- Headless renderers: PPM single frame + frame sequences, SVG, terminal
  ASCII (optional ANSI colour) and ASCII animation.
- `--self-test`: 40 assertions (energy, bounds, count, determinism, render).
- Build: `build.sh`, `build.bat`, CMake + CTest, GitHub Actions workflow.
