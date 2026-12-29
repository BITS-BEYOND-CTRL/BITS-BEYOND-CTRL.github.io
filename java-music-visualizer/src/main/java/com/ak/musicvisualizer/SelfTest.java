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

        System.out.println(failures == 0 ? "ALL TESTS PASSED" : failures + " TEST(S) FAILED");
        return failures == 0 ? 0 : 1;
    }

    private static int check(String name, boolean ok) {
        System.out.println((ok ? "PASS " : "FAIL ") + name);
        return ok ? 0 : 1;
    }
}
