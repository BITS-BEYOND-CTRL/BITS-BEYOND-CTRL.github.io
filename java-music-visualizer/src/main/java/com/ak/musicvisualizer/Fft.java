package com.ak.musicvisualizer;

/** Iterative Cooley-Tukey FFT (radix-2), no external dependencies. */
public final class Fft {
    private Fft() {}

    /** Returns magnitude spectrum (length n/2) of real input, Hann-windowed. */
    public static double[] magnitudes(double[] input) {
        int n = input.length;
        if (n < 2 || (n & (n - 1)) != 0) throw new IllegalArgumentException("length must be power of 2");
        double[] re = new double[n], im = new double[n];
        for (int i = 0; i < n; i++) {
            double window = 0.5 - 0.5 * Math.cos(2 * Math.PI * i / (n - 1));
            re[i] = input[i] * window;
        }
        // bit reversal
        for (int i = 1, j = 0; i < n; i++) {
            int bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; }
        }
        for (int len = 2; len <= n; len <<= 1) {
            double ang = -2 * Math.PI / len;
            double wr = Math.cos(ang), wi = Math.sin(ang);
            for (int i = 0; i < n; i += len) {
                double cwr = 1, cwi = 0;
                for (int k = 0; k < len / 2; k++) {
                    int a = i + k, b = i + k + len / 2;
                    double vr = re[b] * cwr - im[b] * cwi;
                    double vi = re[b] * cwi + im[b] * cwr;
                    re[b] = re[a] - vr; im[b] = im[a] - vi;
                    re[a] += vr;        im[a] += vi;
                    double nwr = cwr * wr - cwi * wi;
                    cwi = cwr * wi + cwi * wr; cwr = nwr;
                }
            }
        }
        double[] mag = new double[n / 2];
        for (int i = 0; i < n / 2; i++) mag[i] = Math.hypot(re[i], im[i]) / (n / 4.0);
        return mag;
    }

    /** Collapses a linear spectrum into log-spaced bands, values roughly 0..1. */
    public static double[] logBands(double[] mag, double sampleRate, int bands) {
        double[] out = new double[bands];
        double minF = 30, maxF = Math.min(9000, sampleRate / 2);
        for (int b = 0; b < bands; b++) {
            double f1 = minF * Math.pow(maxF / minF, (double) b / bands);
            double f2 = minF * Math.pow(maxF / minF, (double) (b + 1) / bands);
            int i1 = Math.max(1, (int) (f1 / sampleRate * mag.length * 2));
            int i2 = Math.max(i1 + 1, (int) (f2 / sampleRate * mag.length * 2));
            double peak = 0;
            for (int i = i1; i < Math.min(i2, mag.length); i++) peak = Math.max(peak, mag[i]);
            // gentle log compression so quiet detail still dances
            out[b] = Math.min(1.0, Math.log1p(peak * 14) / Math.log(10) * (0.62 + 1.15 * b / bands)); // treble tilt
        }
        return out;
    }
}
