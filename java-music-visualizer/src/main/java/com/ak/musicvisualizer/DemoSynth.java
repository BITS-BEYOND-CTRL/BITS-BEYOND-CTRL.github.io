package com.ak.musicvisualizer;

import java.util.Random;

/**
 * Procedural demo track so the visualizer works with no audio file:
 * Am - F - C - G pads, sub bass, kick, hats and a soft lead arp.
 * Deterministic: sample(t) is a pure function of time.
 */
public final class DemoSynth {
    public static final int SAMPLE_RATE = 44100;
    private static final double BPM = 112;
    // chord roots (Hz): A2 F2 C3 G2 ; chord tones as semitone offsets
    private static final double[] ROOTS = {110.00, 87.31, 130.81, 98.00};
    private static final int[][] CHORDS = {{0, 3, 7, 12}, {0, 4, 7, 12}, {0, 4, 7, 12}, {0, 4, 7, 12}};
    private final Random noise = new Random(42);
    private double noiseState;

    public double sample(double t) {
        double beat = t * BPM / 60.0;
        int bar = (int) (beat / 4) % 4;
        double beatInBar = beat % 4;
        double root = ROOTS[bar];
        double s = 0;

        // pad chord (two detuned saws softened by sine blend)
        for (int semi : CHORDS[bar]) {
            double f = root * 2 * Math.pow(2, semi / 12.0);
            s += 0.055 * Math.sin(2 * Math.PI * f * t);
            s += 0.028 * Math.sin(2 * Math.PI * f * 1.003 * t + 1.3);
        }
        // bass on beats
        double bassEnv = Math.exp(-3.0 * (beat % 1));
        s += 0.30 * bassEnv * Math.sin(2 * Math.PI * root * t);
        // kick: pitch drop on every beat
        double bt = (beat % 1) * 60.0 / BPM;
        double kickF = 120 * Math.exp(-bt * 18) + 42;
        s += 0.55 * Math.exp(-bt * 9) * Math.sin(2 * Math.PI * kickF * bt);
        // hats on off-beats (filtered noise burst)
        double ht = ((beat + 0.5) % 1) * 60.0 / BPM;
        double nz = noise.nextDouble() * 2 - 1;
        s += 0.16 * Math.exp(-ht * 55) * (nz - noiseState); // high-passed hat
        noiseState = nz;
        // lead arp, eighth notes walking the chord up two octaves
        int step = (int) (beat * 2) % 8;
        int semi = CHORDS[bar][step % 4] + 12 * (step / 4);
        double leadF = root * 4 * Math.pow(2, semi / 12.0);
        double lt = (beat * 2 % 1) * 30.0 / BPM;
        s += 0.11 * Math.exp(-lt * 6) * Math.sin(2 * Math.PI * leadF * t);
        // bar fade to avoid clicks at loop point of chord change
        double edge = Math.min(beatInBar, 4 - beatInBar);
        return Math.max(-1, Math.min(1, s)) * Math.min(1, 0.35 + edge);
    }
}
