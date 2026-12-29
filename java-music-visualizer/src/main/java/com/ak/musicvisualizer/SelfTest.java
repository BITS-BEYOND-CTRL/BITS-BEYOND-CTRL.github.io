package com.ak.musicvisualizer;

/** Dependency-free checks: FFT peak detection, band mapping, synth bounds. */
public final class SelfTest {
    public static int run() {
        int failures = 0;
        // 1) pure 440 Hz sine -> spectrum peak at the right bin
        int n = AudioEngine.FFT_SIZE, rate = 44100;
        double[] sine = new double[n];
        for (int i = 0; i < n; i++) sine[i] = Math.sin(2 * Math.PI * 440 * i / rate);
        double[] mag = Fft.magnitudes(sine);
        int peak = 0;
        for (int i = 1; i < mag.length; i++) if (mag[i] > mag[peak]) peak = i;
        double peakHz = peak * rate / (double) n;
        failures += check("FFT peak near 440Hz (got " + Math.round(peakHz) + "Hz)", Math.abs(peakHz - 440) < 25);

        // 2) silence -> near-zero bands; loud sine -> strong band somewhere
        double[] silent = Fft.logBands(Fft.magnitudes(new double[n]), rate, 64);
        double maxSilent = 0; for (double v : silent) maxSilent = Math.max(maxSilent, v);
        failures += check("silence stays silent", maxSilent < 0.01);
        double[] loud = Fft.logBands(mag, rate, 64);
        double maxLoud = 0; for (double v : loud) maxLoud = Math.max(maxLoud, v);
        failures += check("440Hz sine lights a band (" + String.format("%.2f", maxLoud) + ")", maxLoud > 0.5);
        failures += check("64 bands", loud.length == 64);

        // 3) demo synth: bounded, non-silent, deterministic
        DemoSynth a = new DemoSynth(), b = new DemoSynth();
        double energy = 0; boolean bounded = true, deterministic = true;
        for (int i = 0; i < rate * 4; i++) {
            double t = i / (double) rate;
            double s = a.sample(t);
            if (Math.abs(s) > 1) bounded = false;
            if (i % 997 == 0 && Math.abs(s - b.sample(t)) > 0.2) deterministic = false; // noise hat differs slightly
            energy += s * s;
        }
        failures += check("synth bounded [-1,1]", bounded);
        failures += check("synth audible (rms " + String.format("%.3f", Math.sqrt(energy / (rate * 4))) + ")",
                Math.sqrt(energy / (rate * 4)) > 0.05);
        failures += check("synth deterministic-ish", deterministic);

        // 4) FFT rejects non-power-of-two
        boolean threw = false;
        try { Fft.magnitudes(new double[100]); } catch (IllegalArgumentException e) { threw = true; }
        failures += check("FFT rejects bad length", threw);

        // 5) line format preserves channel count (mono must not play at 2x speed)
        failures += check("mono line stays mono",
                AudioEngine.lineFormat(44100, 1).getChannels() == 1
                        && AudioEngine.lineFormat(44100, 1).getFrameSize() == 2);
        failures += check("stereo line stays stereo",
                AudioEngine.lineFormat(44100, 2).getChannels() == 2
                        && AudioEngine.lineFormat(44100, 2).getFrameSize() == 4);

        // 6) bare output filename (no parent folder) must not crash
        boolean bareOk = true;
        try { Main.ensureParent(new java.io.File("out.png")); }
        catch (Exception e) { bareOk = false; }
        failures += check("ensureParent bare filename", bareOk);

        // 7) progress time formatting
        failures += check("formatTime 0:00", AudioEngine.formatTime(0).equals("00:00"));
        failures += check("formatTime 72s", AudioEngine.formatTime(72).equals("01:12"));
        failures += check("formatTime 225s", AudioEngine.formatTime(225).equals("03:45"));
        failures += check("formatTime hour", AudioEngine.formatTime(3725).equals("1:02:05"));
        failures += check("formatTime unknown", AudioEngine.formatTime(-1).equals("--:--"));

        // 8) loop toggle + fresh engine state (endless duration, position 0)
        AudioEngine engine = new AudioEngine();
        failures += check("loop off by default", !engine.isLoop());
        engine.setLoop(true);
        failures += check("loop toggles on", engine.isLoop());
        failures += check("fresh engine endless", engine.durationSeconds() < 0
                && engine.positionSeconds() == 0 && !engine.isPlaying());

        // 9) mic capture format: 44.1kHz 16-bit mono
        failures += check("mic format mono 44.1k",
                AudioEngine.micFormat().getChannels() == 1
                        && AudioEngine.micFormat().getSampleRate() == 44100
                        && AudioEngine.micFormat().getSampleSizeInBits() == 16);

        // 10) cached FFT tables: identical results on repeat, table cached
        double[] mag2 = Fft.magnitudes(sine);
        boolean identical = mag.length == mag2.length;
        for (int i = 0; identical && i < mag.length; i++) identical = mag[i] == mag2[i];
        failures += check("FFT repeat identical (cached tables)", identical);
        failures += check("FFT tables cached", Fft.tablesCached(n));

        // 11) pause decay: silence fed to the panel brings bands to ~zero
        VisualizerPanel panel = new VisualizerPanel();
        double[] loudBands = Fft.logBands(mag, rate, 64);
        for (int i = 0; i < 10; i++) panel.update(loudBands, sine, 1.0 / 60);
        double[] zeroBands = new double[64];
        for (int i = 0; i < 120; i++) panel.update(zeroBands, new double[n], 1.0 / 60);
        double maxAfter = 0; for (double v : panel.bandsSnapshot()) maxAfter = Math.max(maxAfter, v);
        failures += check("bands decay to zero on silence", maxAfter < 0.01);

        // 12) drag-and-drop file filter
        failures += check("drop filter accepts wav/aiff/au",
                Main.isAudioFile(new java.io.File("song.WAV"))
                        && Main.isAudioFile(new java.io.File("a.aiff"))
                        && Main.isAudioFile(new java.io.File("a.au")));
        failures += check("drop filter rejects mp3/txt",
                !Main.isAudioFile(new java.io.File("song.mp3"))
                        && !Main.isAudioFile(new java.io.File("notes.txt")));

        System.out.println(failures == 0 ? "ALL TESTS PASSED" : failures + " TEST(S) FAILED");
        return failures == 0 ? 0 : 1;
    }

    private static int check(String name, boolean ok) {
        System.out.println((ok ? "PASS " : "FAIL ") + name);
        return ok ? 0 : 1;
    }
}
