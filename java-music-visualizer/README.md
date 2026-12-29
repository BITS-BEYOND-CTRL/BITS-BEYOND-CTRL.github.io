# Java Music Visualizer ♪

[![Java Music Visualizer CI](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/java-music-visualizer.yml/badge.svg?branch=main)](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/actions/workflows/java-music-visualizer.yml)

A desktop music visualizer written in **pure Java (17+)** — Swing UI, Java Sound
playback, and a hand-rolled FFT. **Zero dependencies, no build tool needed.**

![Java Music Visualizer demo — Bars morphing into Orbit](docs/demo.gif)

*Animated demo (Bars → Orbit), regenerated any time with
`java -jar java-music-visualizer.jar --demo-gif docs/demo.gif`.*

## Run it

```bash
./build.sh          # compiles + packages java-music-visualizer.jar
java -jar java-music-visualizer.jar            # demo track plays instantly
java -jar java-music-visualizer.jar song.wav   # or your own WAV / AIFF / AU file
java -jar java-music-visualizer.jar --mic      # live microphone / audio-in
```

Windows: `build.bat` then the same `java -jar` commands.

No audio file handy? A **procedural demo track** (Am–F–C–G pads, bass, kick,
hats, lead arp — synthesized sample-by-sample in `DemoSynth`) plays on launch,
so the bars dance immediately.

## Features

- **Real FFT analysis** — iterative Cooley–Tukey FFT (2048-point, Hann window)
  collapsed into 64 log-spaced frequency bands (30 Hz – 9 kHz)
- **3 visual modes** — spectrum **Bars** with peak caps + reflections,
  layered **Wave**form, and an **Orbit** ring with a bass-reactive core
- **3 themes** — Ultraviolet, Solar Flare, Deep Ocean (press `T`)
- **Particles + breathing glow** that react to bass energy
- **Live mic / audio-in** — `TargetDataLine` capture (still zero dependencies):
  reacts to music in the room, or to Spotify/YouTube if a loopback /
  stereo-mix device is your default input. Capture only, no feedback.
- **Playback** — open WAV/AIFF/AU, **drag-and-drop** a file onto the window,
  play/pause, volume slider (bars tap the unscaled signal, so low volume
  still dances), **progress bar** `01:12 / 03:45`, **loop toggle**
- **Fullscreen** — `F` / `F11` hides header + controls, `Esc` exits
- **Keyboard** — `Space` pause · `M` mode · `T` theme · `F` fullscreen · `L` loop
- **Smooth pause** — bars and peak caps decay to zero instead of freezing
- **Headless rendering** — `--screenshot out.png`, `--demo-gif out.gif`,
  `--self-test` (FFT/synth checks, run in CI on every push)

## How it works

```
AudioEngine ──streams──▶ SourceDataLine (speakers)
     │
     └──mono ring buffer──▶ Fft.magnitudes() ──▶ Fft.logBands() ──▶ VisualizerPanel (60 fps)
```

- `AudioEngine` decodes audio to 16-bit PCM, streams it, and taps a mono
  copy into a 2048-sample ring buffer.
- `Fft` is a dependency-free radix-2 FFT with **precomputed Hann + twiddle
  tables** (zero trig per frame) and reused scratch buffers; magnitudes are
  log-compressed so quiet detail still moves.
- `VisualizerPanel` smooths bands (fast attack, slow fall), tracks peak caps,
  and paints from **256-entry colour lookup tables** with reused shapes —
  near-zero per-frame allocation. Particles advance in `update(dt)`, so
  motion is frame-rate independent.
- The speaker buffer is 4 KB (~23 ms stereo) for tight beat sync.
- `DemoSynth.sample(t)` is a pure function of time — the same code feeds the
  speakers, the screenshot renderer, and the demo GIF.

## Project layout

```
src/main/java/com/ak/musicvisualizer/
  Main.java            UI + CLI (--screenshot / --demo-gif / --self-test)
  AudioEngine.java     playback + analysis tap
  Fft.java             FFT + log-band mapping
  VisualizerPanel.java bars / wave / orbit rendering, themes
  DemoSynth.java       procedural demo track
  SelfTest.java        dependency-free tests
build.sh / build.bat   compile + jar (javac only)
```

## Test

```bash
./build.sh
java -jar java-music-visualizer.jar --self-test
```

Checks FFT peak detection (440 Hz sine), silence handling, band mapping,
synth bounds/energy, mono/stereo line formats, progress-time formatting,
loop toggle, mic format, cached-FFT consistency, pause decay, and the
drag-and-drop file filter. CI runs the same check on every push that
touches this project: the workflow lives at the repository root,
[`.github/workflows/java-music-visualizer.yml`](https://github.com/BITS-BEYOND-CTRL/BITS-BEYOND-CTRL.github.io/blob/main/.github/workflows/java-music-visualizer.yml)
(build + `--self-test` on Temurin JDK 21).

## Notes

- MP3 isn't supported by stock Java Sound — convert to WAV first
  (e.g. `ffmpeg -i song.mp3 song.wav`).
- Built by [Nilesh Bugalia](https://bits-beyond-ctrl.github.io/) (Ak), Bikaner.
  MIT licensed.
