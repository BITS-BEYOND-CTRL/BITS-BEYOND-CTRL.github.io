# Java Music Visualizer ♪

A desktop music visualizer written in **pure Java (17+)** — Swing UI, Java Sound
playback, and a hand-rolled FFT. **Zero dependencies, no build tool needed.**

![Java Music Visualizer](docs/screenshot.svg)

> Animated demo: run `java -jar java-music-visualizer.jar --demo-gif docs/demo.gif`

## Run it

```bash
./build.sh          # compiles + packages java-music-visualizer.jar
java -jar java-music-visualizer.jar            # demo track plays instantly
java -jar java-music-visualizer.jar song.wav   # or your own WAV / AIFF / AU file
```

Windows: `build.bat` then the same `java -jar` commands.

No audio file handy? A **procedural demo track** (Am–F–C–G pads, bass, kick,
hats, lead arp — synthesized sample-by-sample in `DemoSynth`) plays on launch,
so the bars dance immediately.

## Features

- **Real FFT analysis** — iterative Cooley–Tukey FFT (2048-point, Hann window)
  collapsed into 64 log-spaced frequency bands (30 Hz – 16 kHz)
- **3 visual modes** — spectrum **Bars** with peak caps + reflections,
  layered **Wave**form, and an **Orbit** ring with a bass-reactive core
- **3 themes** — Ultraviolet, Solar Flare, Deep Ocean (press `T`)
- **Particles + breathing glow** that react to bass energy
- **Playback** — open WAV/AIFF/AU, play/pause, volume slider
- **Keyboard** — `Space` pause · `M` mode · `T` theme
- **Headless rendering** — `--screenshot out.png`, `--demo-gif out.gif`,
  `--self-test` (FFT/synth checks, used in CI-style verification)

## How it works

```
AudioEngine ──streams──▶ SourceDataLine (speakers)
     │
     └──mono ring buffer──▶ Fft.magnitudes() ──▶ Fft.logBands() ──▶ VisualizerPanel (60 fps)
```

- `AudioEngine` decodes audio to 16-bit PCM, streams it, and taps a mono
  copy into a 2048-sample ring buffer.
- `Fft` is a dependency-free radix-2 FFT; magnitudes are log-compressed so
  quiet detail still moves.
- `VisualizerPanel` smooths bands (fast attack, slow fall), tracks peak caps,
  and paints with Java2D gradients/antialiasing.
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
synth bounds/energy, and input validation.

## Notes

- MP3 isn't supported by stock Java Sound — convert to WAV first
  (e.g. `ffmpeg -i song.mp3 song.wav`).
- Built by [Nilesh Bugalia](https://bits-beyond-ctrl.github.io/) (Ak), Bikaner.
  MIT licensed.
