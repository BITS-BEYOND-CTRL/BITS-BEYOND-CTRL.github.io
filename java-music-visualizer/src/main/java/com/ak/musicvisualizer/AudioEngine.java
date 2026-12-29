package com.ak.musicvisualizer;

import javax.sound.sampled.*;
import java.io.File;
import java.io.IOException;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Streams audio (file or demo synth) to the speakers while feeding a
 * mono analysis buffer the visualizer reads from. WAV/AIFF/AU via Java Sound.
 */
public final class AudioEngine {
    public static final int FFT_SIZE = 2048;
    private final double[] ring = new double[FFT_SIZE];
    private volatile int ringPos;
    private volatile double sampleRate = DemoSynth.SAMPLE_RATE;
    private volatile String trackName = "Demo track (procedural synth)";
    private final AtomicBoolean playing = new AtomicBoolean(false);
    private volatile boolean paused;
    private volatile double volume = 0.8;
    private Thread thread;
    private SourceDataLine line;

    public boolean isPlaying() { return playing.get() && !paused; }
    public boolean isPaused() { return paused; }
    public String trackName() { return trackName; }
    public double sampleRate() { return sampleRate; }
    public void setVolume(double v) { volume = Math.max(0, Math.min(1, v)); }

    public synchronized void playDemo() { start(null); }

    public synchronized void playFile(File file) throws IOException, UnsupportedAudioFileException {
        // validate up front so the UI can show a clean error
        try (AudioInputStream in = AudioSystem.getAudioInputStream(file)) { /* ok */ }
        trackName = file.getName();
        start(file);
    }

    private void start(File file) {
        stopInternal();
        if (file == null) trackName = "Demo track (procedural synth)";
        paused = false;
        playing.set(true);
        thread = new Thread(() -> run(file), "audio-engine");
        thread.setDaemon(true);
        thread.start();
    }

    public synchronized void togglePause() { if (playing.get()) paused = !paused; }

    public synchronized void stop() { stopInternal(); }

    private void stopInternal() {
        playing.set(false);
        paused = false;
        if (line != null) { try { line.stop(); line.close(); } catch (Exception ignored) {} line = null; }
        if (thread != null) { thread.interrupt(); thread = null; }
    }

    private void run(File file) {
        try {
            if (file == null) runDemo(); else runFile(file);
        } catch (Exception e) {
            // headless / no audio device: keep analysis alive silently for demo
            if (file == null) runSilentDemo();
        } finally {
            if (!paused) playing.set(false);
        }
    }

    private SourceDataLine openLine(float rate) throws LineUnavailableException {
        AudioFormat fmt = new AudioFormat(rate, 16, 2, true, false);
        line = AudioSystem.getSourceDataLine(fmt);
        line.open(fmt, 16384);
        line.start();
        return line;
    }

    private void runDemo() throws LineUnavailableException {
        sampleRate = DemoSynth.SAMPLE_RATE;
        SourceDataLine out = openLine(DemoSynth.SAMPLE_RATE);
        DemoSynth synth = new DemoSynth();
        byte[] buf = new byte[4096];
        long frame = 0;
        while (playing.get()) {
            if (paused) { sleep(40); continue; }
            for (int i = 0; i < buf.length / 4; i++) {
                double t = (frame++) / (double) DemoSynth.SAMPLE_RATE;
                double s = synth.sample(t) * volume;
                push(s);
                short v = (short) (s * 32767);
                buf[i * 4] = (byte) v; buf[i * 4 + 1] = (byte) (v >> 8);
                buf[i * 4 + 2] = (byte) v; buf[i * 4 + 3] = (byte) (v >> 8);
            }
            out.write(buf, 0, buf.length);
        }
    }

    /** No sound card (CI/headless): still animate from the synth in real time. */
    private void runSilentDemo() {
        sampleRate = DemoSynth.SAMPLE_RATE;
        DemoSynth synth = new DemoSynth();
        long start = System.nanoTime();
        while (playing.get()) {
            if (!paused) {
                double t = (System.nanoTime() - start) / 1e9;
                for (int i = 0; i < 512; i++) push(synth.sample(t + i / (double) DemoSynth.SAMPLE_RATE));
            }
            sleep(12);
        }
    }

    private void runFile(File file) throws Exception {
        try (AudioInputStream raw = AudioSystem.getAudioInputStream(file)) {
            AudioFormat base = raw.getFormat();
            AudioFormat pcm = new AudioFormat(AudioFormat.Encoding.PCM_SIGNED,
                    base.getSampleRate(), 16, base.getChannels(),
                    base.getChannels() * 2, base.getSampleRate(), false);
            sampleRate = base.getSampleRate();
            try (AudioInputStream in = AudioSystem.getAudioInputStream(pcm, raw)) {
                SourceDataLine out = openLine(base.getSampleRate());
                byte[] buf = new byte[8192];
                int channels = Math.max(1, base.getChannels());
                int read;
                while (playing.get() && (read = in.read(buf)) > 0) {
                    while (paused && playing.get()) sleep(40);
                    if (!playing.get()) break;
                    for (int i = 0; i + 1 < read; i += 2 * channels) {
                        double mono = 0;
                        for (int c = 0; c < channels; c++) {
                            int idx = i + c * 2;
                            short v = (short) ((buf[idx] & 0xff) | (buf[idx + 1] << 8));
                            mono += v / 32768.0;
                            short scaled = (short) (v * volume);
                            buf[idx] = (byte) scaled; buf[idx + 1] = (byte) (scaled >> 8);
                        }
                        push(mono / channels);
                    }
                    out.write(buf, 0, read);
                }
                out.drain();
            }
        }
    }

    private void push(double s) {
        ring[ringPos] = s;
        ringPos = (ringPos + 1) % FFT_SIZE;
    }

    /** Latest FFT_SIZE mono samples, oldest first. */
    public double[] snapshot() {
        double[] out = new double[FFT_SIZE];
        int p = ringPos;
        for (int i = 0; i < FFT_SIZE; i++) out[i] = ring[(p + i) % FFT_SIZE];
        return out;
    }

    private static void sleep(long ms) {
        try { Thread.sleep(ms); } catch (InterruptedException e) { Thread.currentThread().interrupt(); }
    }
}
