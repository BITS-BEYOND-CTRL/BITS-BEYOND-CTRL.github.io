package com.ak.musicvisualizer;

import javax.sound.sampled.*;
import java.io.File;
import java.io.IOException;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Streams audio (file, demo synth, or live microphone / audio-in) while
 * feeding a mono analysis buffer the visualizer reads from.
 * WAV/AIFF/AU + mic capture via stock Java Sound — zero dependencies.
 *
 * Analysis always taps the UNSCALED signal, so turning the volume down
 * does not flatten the bars (file and demo behave the same).
 */
public final class AudioEngine {
    public static final int FFT_SIZE = 2048;
    /** Small speaker buffer (~23 ms stereo / ~46 ms mono at 44.1 kHz)
     *  so bass hits line up tightly with what you hear. */
    static final int LINE_BUFFER_BYTES = 4096;

    public enum Source { DEMO, FILE, MIC }

    private final double[] ring = new double[FFT_SIZE];
    private volatile int ringPos;
    private volatile double sampleRate = DemoSynth.SAMPLE_RATE;
    private volatile String trackName = "Demo track (procedural synth)";
    private volatile Source source = Source.DEMO;
    /** Cancellation token of the current playback thread; each start() gets its own. */
    private volatile AtomicBoolean active;
    private volatile boolean paused;
    private volatile double volume = 0.8;
    private volatile boolean loop;
    /** Seconds; duration < 0 means endless/live (demo, mic, unknown length). */
    private volatile double positionSeconds;
    private volatile double durationSeconds = -1;
    private Thread thread;
    private SourceDataLine line;
    private TargetDataLine micLine;

    public boolean isPlaying() { AtomicBoolean a = active; return a != null && a.get() && !paused; }
    public boolean isPaused() { return paused; }
    public boolean isLoop() { return loop; }
    public void setLoop(boolean loop) { this.loop = loop; }
    public String trackName() { return trackName; }
    public Source source() { return source; }
    public double sampleRate() { return sampleRate; }
    public double positionSeconds() { return positionSeconds; }
    public double durationSeconds() { return durationSeconds; }
    public void setVolume(double v) { volume = Math.max(0, Math.min(1, v)); }

    /** mm:ss (h:mm:ss past an hour); negative/NaN renders as --:--. */
    public static String formatTime(double seconds) {
        if (Double.isNaN(seconds) || seconds < 0) return "--:--";
        long s = (long) seconds;
        if (s >= 3600) return String.format("%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
        return String.format("%02d:%02d", s / 60, s % 60);
    }

    public synchronized void playDemo() { start(Source.DEMO, null); }

    public synchronized void playFile(File file) throws IOException, UnsupportedAudioFileException {
        // validate up front so the UI can show a clean error
        try (AudioInputStream in = AudioSystem.getAudioInputStream(file)) { /* ok */ }
        trackName = file.getName();
        start(Source.FILE, file);
    }

    /**
     * Live microphone / audio-in: the visualizer reacts to music in the
     * room, or to Spotify/YouTube if the OS routes a loopback/stereo-mix
     * device as the default input. Capture only — nothing is played back,
     * so there is no feedback howl.
     */
    public synchronized void playMic() throws LineUnavailableException {
        // probe up front so the UI can show a clean error if no input exists
        TargetDataLine probe = AudioSystem.getTargetDataLine(micFormat());
        probe.close();
        trackName = "Microphone / audio-in (live)";
        start(Source.MIC, null);
    }

    /** Capture format: 44.1 kHz, 16-bit, mono (analysis is mono anyway). */
    static AudioFormat micFormat() {
        return new AudioFormat(DemoSynth.SAMPLE_RATE, 16, 1, true, false);
    }

    private void start(Source src, File file) {
        stopInternal();
        source = src;
        if (src == Source.DEMO) trackName = "Demo track (procedural synth)";
        paused = false;
        positionSeconds = 0;
        durationSeconds = -1;
        // Fresh token per thread: a dying thread can only cancel itself,
        // never the track that replaced it.
        AtomicBoolean token = new AtomicBoolean(true);
        active = token;
        thread = new Thread(() -> run(src, file, token), "audio-engine");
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
        if (micLine != null) { try { micLine.stop(); micLine.close(); } catch (Exception ignored) {} micLine = null; }
        if (thread != null) { thread.interrupt(); thread = null; }
    }

    private void run(Source src, File file, AtomicBoolean token) {
        try {
            switch (src) {
                case DEMO -> runDemo(token);
                case FILE -> runFile(file, token);
                case MIC -> runMic(token);
            }
        } catch (Exception e) {
            // headless / no audio device: keep analysis alive silently for demo
            // (only if this thread is still the current one)
            if (src == Source.DEMO && token.get()) runSilentDemo(token);
            else if (active == token) trackName = trackName + " (audio device unavailable)";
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
        out.open(fmt, LINE_BUFFER_BYTES);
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
                double s = synth.sample(t);
                push(s); // unscaled: bars keep moving at low volume
                short v = (short) (s * volume * 32767);
                buf[i * 4] = (byte) v; buf[i * 4 + 1] = (byte) (v >> 8);
                buf[i * 4 + 2] = (byte) v; buf[i * 4 + 3] = (byte) (v >> 8);
            }
            positionSeconds = frame / (double) DemoSynth.SAMPLE_RATE;
            out.write(buf, 0, buf.length);
        }
    }

    /** No sound card (CI/headless): still animate from the synth in real time. */
    private void runSilentDemo(AtomicBoolean token) {
        sampleRate = DemoSynth.SAMPLE_RATE;
        DemoSynth synth = new DemoSynth();
        long start = System.nanoTime();
        long pausedTotal = 0, pauseStart = 0;
        while (token.get()) {
            if (paused) {
                if (pauseStart == 0) pauseStart = System.nanoTime();
            } else {
                if (pauseStart != 0) { pausedTotal += System.nanoTime() - pauseStart; pauseStart = 0; }
                double t = (System.nanoTime() - start - pausedTotal) / 1e9;
                positionSeconds = t;
                for (int i = 0; i < 512; i++) push(synth.sample(t + i / (double) DemoSynth.SAMPLE_RATE));
            }
            sleep(12);
        }
    }

    private void runMic(AtomicBoolean token) throws LineUnavailableException {
        AudioFormat fmt = micFormat();
        sampleRate = fmt.getSampleRate();
        TargetDataLine in = AudioSystem.getTargetDataLine(fmt);
        in.open(fmt, LINE_BUFFER_BYTES * 2);
        synchronized (this) {
            // A superseded thread must not steal the shared line reference.
            if (active == token) micLine = in;
        }
        if (active != token) { in.close(); return; }
        in.start();
        byte[] buf = new byte[4096];
        long frames = 0;
        try {
            while (token.get()) {
                if (paused) { in.flush(); sleep(40); continue; }
                int read = in.read(buf, 0, buf.length);
                if (read <= 0) { sleep(5); continue; }
                for (int i = 0; i + 1 < read; i += 2) {
                    short v = (short) ((buf[i] & 0xff) | (buf[i + 1] << 8));
                    push(v / 32768.0);
                    frames++;
                }
                positionSeconds = frames / fmt.getSampleRate();
            }
        } finally {
            try { in.stop(); in.close(); } catch (Exception ignored) {}
        }
    }

    private void runFile(File file, AtomicBoolean token) throws Exception {
        // Loop toggle: reopen the file each pass until stopped/replaced.
        do {
            positionSeconds = 0;
            try (AudioInputStream raw = AudioSystem.getAudioInputStream(file)) {
                AudioFormat base = raw.getFormat();
                int channels = Math.max(1, base.getChannels());
                AudioFormat pcm = new AudioFormat(AudioFormat.Encoding.PCM_SIGNED,
                        base.getSampleRate(), 16, channels,
                        channels * 2, base.getSampleRate(), false);
                sampleRate = base.getSampleRate();
                long totalFrames = raw.getFrameLength();
                durationSeconds = totalFrames > 0 ? totalFrames / base.getSampleRate() : -1;
                try (AudioInputStream in = AudioSystem.getAudioInputStream(pcm, raw)) {
                    // Line must match the file's channel count, or mono plays at 2x speed.
                    SourceDataLine out = openLine(base.getSampleRate(), channels, token);
                    byte[] buf = new byte[8192];
                    long framesRead = 0;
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
                                mono += v / 32768.0; // unscaled tap, like the demo
                                short scaled = (short) (v * volume);
                                buf[idx] = (byte) scaled; buf[idx + 1] = (byte) (scaled >> 8);
                            }
                            push(mono / channels);
                            framesRead++;
                        }
                        positionSeconds = framesRead / base.getSampleRate();
                        out.write(buf, 0, read);
                    }
                    if (token.get()) out.drain();
                }
            }
        } while (loop && token.get());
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
