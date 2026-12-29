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
    /** Cancellation token of the current playback thread; each start() gets its own. */
    private volatile AtomicBoolean active;
    private volatile boolean paused;
    private volatile double volume = 0.8;
    private Thread thread;
    private SourceDataLine line;

    public boolean isPlaying() { AtomicBoolean a = active; return a != null && a.get() && !paused; }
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
        // Fresh token per thread: a dying thread can only cancel itself,
        // never the track that replaced it.
        AtomicBoolean token = new AtomicBoolean(true);
        active = token;
        thread = new Thread(() -> run(file, token), "audio-engine");
        thread.setDaemon(true);
        thread.start();
    }

    public synchronized void togglePause() {
        AtomicBoolean a = active;
        if (a != null && a.get()) paused = !paused;
    }

    public synchronized void stop() { stopInternal(); }

    private void stopInternal() {
        AtomicBoolean a = active;
        if (a != null) a.set(false);
        active = null;
        paused = false;
        if (line != null) { try { line.stop(); line.close(); } catch (Exception ignored) {} line = null; }
        if (thread != null) { thread.interrupt(); thread = null; }
    }

    private void run(File file, AtomicBoolean token) {
        try {
            if (file == null) runDemo(token); else runFile(file, token);
        } catch (Exception e) {
            // headless / no audio device: keep analysis alive silently for demo
            // (only if this thread is still the current one)
            if (file == null && token.get()) runSilentDemo(token);
        } finally {
            // Only clear shared state if no newer track has taken over.
            if (active == token) active = null;
        }
    }

    /** 16-bit PCM line format preserving the source channel count (mono stays mono). */
    static AudioFormat lineFormat(float rate, int channels) {
        return new AudioFormat(rate, 16, Math.max(1, channels), true, false);
    }

    private synchronized SourceDataLine openLine(float rate, int channels, AtomicBoolean token)
            throws LineUnavailableException {
        AudioFormat fmt = lineFormat(rate, channels);
        SourceDataLine out = AudioSystem.getSourceDataLine(fmt);
        out.open(fmt, 16384);
        out.start();
        // A superseded thread must not steal the shared line reference.
        if (active == token) line = out; else { out.stop(); out.close(); }
        return out;
    }

    private void runDemo(AtomicBoolean token) throws LineUnavailableException {
        sampleRate = DemoSynth.SAMPLE_RATE;
        SourceDataLine out = openLine(DemoSynth.SAMPLE_RATE, 2, token);
        DemoSynth synth = new DemoSynth();
        byte[] buf = new byte[4096];
        long frame = 0;
        while (token.get()) {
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
    private void runSilentDemo(AtomicBoolean token) {
        sampleRate = DemoSynth.SAMPLE_RATE;
        DemoSynth synth = new DemoSynth();
        long start = System.nanoTime();
        while (token.get()) {
            if (!paused) {
                double t = (System.nanoTime() - start) / 1e9;
                for (int i = 0; i < 512; i++) push(synth.sample(t + i / (double) DemoSynth.SAMPLE_RATE));
            }
            sleep(12);
        }
    }

    private void runFile(File file, AtomicBoolean token) throws Exception {
        try (AudioInputStream raw = AudioSystem.getAudioInputStream(file)) {
            AudioFormat base = raw.getFormat();
            int channels = Math.max(1, base.getChannels());
            AudioFormat pcm = new AudioFormat(AudioFormat.Encoding.PCM_SIGNED,
                    base.getSampleRate(), 16, channels,
                    channels * 2, base.getSampleRate(), false);
            sampleRate = base.getSampleRate();
            try (AudioInputStream in = AudioSystem.getAudioInputStream(pcm, raw)) {
                // Line must match the file's channel count, or mono plays at 2x speed.
                SourceDataLine out = openLine(base.getSampleRate(), channels, token);
                byte[] buf = new byte[8192];
                int read;
                while (token.get() && (read = in.read(buf)) > 0) {
                    while (paused && token.get()) sleep(40);
                    if (!token.get()) break;
                    for (int i = 0; i + 1 < read; i += 2 * channels) {
                        double mono = 0;
                        for (int c = 0; c < channels; c++) {
                            int idx = i + c * 2;
                            if (idx + 1 >= read) break;
                            short v = (short) ((buf[idx] & 0xff) | (buf[idx + 1] << 8));
                            mono += v / 32768.0;
                            short scaled = (short) (v * volume);
                            buf[idx] = (byte) scaled; buf[idx + 1] = (byte) (scaled >> 8);
                        }
                        push(mono / channels);
                    }
                    out.write(buf, 0, read);
                }
                if (token.get()) out.drain();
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
