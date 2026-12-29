# Crimson Ray Tracer

A small path tracer written in pure **C++17 with zero dependencies** — no
graphics libraries, no image libraries, just the standard library and a
compiler. It renders diffuse, metal and glass spheres on an infinite plane,
antialiased by jittered multi-sampling, gamma-corrected, and written out as a
PPM image.

![Crimson Ray Tracer sample render](docs/screenshot.svg)

*Actual output of `./raytracer --width 320 --samples 64` (320×180, 64
samples/pixel): a crimson diffuse sphere, a hollow glass sphere and a gold
metal sphere on a dark red plane.*

## Features

- **Geometry** — spheres (including a negative-radius hollow glass shell) and
  an infinite plane, behind a common `Hittable` interface
- **Materials**
  - `Diffuse` — Lambertian matte reflection
  - `Metal` — reflection with adjustable fuzz (0 = perfect mirror)
  - `Glass` — refraction with Schlick's Fresnel approximation and total
    internal reflection
- **Antialiasing** — jittered multi-sampling per pixel (`--samples`)
- **Gamma correction** — gamma-2 (`sqrt`) applied before quantising to 0–255
- **Recursive ray bouncing** with a configurable depth limit and a 0.001
  epsilon to avoid shadow acne
- **Deterministic output** — fixed default RNG seed, so the same command
  always produces the same image (`--seed` to change it)
- **PPM (P3) output** — viewable in most image viewers, or convert with
  ImageMagick/ffmpeg: `convert render.ppm render.png`
- **Built-in self-test** — 56 assertions covering vector maths,
  reflection/refraction, sphere/plane intersection, materials, camera,
  gamma conversion and CLI parsing

## Build

### Linux / macOS

```bash
bash build.sh
```

### Windows

Requires g++ (MinGW-w64) on `PATH`:

```bat
build.bat
```

### CMake (any platform)

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build   # runs the self-test
```

Or compile by hand:

```bash
g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src/main.cpp -o raytracer
```

## Run

```bash
./raytracer --self-test                                  # 56/56 checks
./raytracer                                              # 640x360, 32 spp -> render.ppm
./raytracer --width 800 --samples 64 --output crimson.ppm
./raytracer --width 320 --samples 16 --depth 8 --seed 7 --output small.ppm
./raytracer --help
```

| Flag | Meaning | Default |
|---|---|---|
| `--width N` | Image width in pixels (height = width × 9/16) | `640` |
| `--samples N` | Samples per pixel (antialiasing quality) | `32` |
| `--depth N` | Maximum ray bounces | `16` |
| `--seed N` | RNG seed for reproducible renders | `42` |
| `--output FILE`, `-o` | PPM output path | `render.ppm` |
| `--self-test` | Run built-in assertions and exit | — |
| `--help`, `-h` | Show usage | — |

More samples = less noise, linearly more time. The sample above
(320×180 @ 64 spp) renders in about a second on a typical laptop CPU.

## How it works

For each pixel the renderer fires `--samples` rays through jittered points
inside the pixel. Each ray is tested against every object; the closest hit's
material decides how the ray scatters (diffuse bounce, metal reflection, or
glass refraction/reflection) and what colour it is attenuated by. Rays that
miss everything sample a crimson sky gradient. Bouncing recurses until
`--depth`, the samples are averaged, gamma-corrected, and written as PPM.

```
include/
  vec3.h       Vec3 / Point3 / Color, dot/cross, reflect, refract, RNG
  ray.h        Ray (origin + direction, point at t)
  interval.h   [min, max] interval for hit ranges and clamping
  hittable.h   Hittable interface, Sphere, Plane, HittableList
  material.h   Material interface, Diffuse, Metal, Glass
  camera.h     Pinhole camera (look-from / look-at / up, vertical FOV)
src/
  main.cpp     Scene, renderer, PPM writer, CLI, self-test
examples/
  crimson-sample.ppm   Sample render (320×180, 64 spp)
docs/
  screenshot.svg       The same render, embedded for this README
```

## CI

`.github/workflows/cpp-ray-tracer.yml` builds with g++ on Ubuntu, runs the
self-test and a smoke render. It is written for a repository where this
project lives in a `cpp-ray-tracer/` folder (path filters and working
directory are set accordingly).

## Limitations / next steps

- Single-threaded; a thread pool over image rows is the obvious speedup
- PPM only — PNG output would need an encoder (deliberately no dependencies)
- No textures, lights-as-objects, BVH acceleration or depth of field yet
