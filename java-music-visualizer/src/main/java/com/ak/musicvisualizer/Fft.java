package com.ak.musicvisualizer;

import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Iterative Cooley-Tukey FFT (radix-2), no external dependencies.
 *
 * Hann window + twiddle factors are precomputed once per size and cached,
 * so the 60 fps analysis loop does zero trig — just multiply-adds.
 * Scratch buffers are thread-local and reused across frames.
 */
public final class Fft {
    private Fft() {}

    /** Precomputed tables for one FFT size. */
    private record Tables(double[] hann, double[] twRe, double[] twIm) {}

    private static final Map<Integer, Tables> CACHE = new ConcurrentHashMap<>();
    private static final ThreadLocal<double[][]> SCRATCH = ThreadLocal.withInitial(() -> new double[2][]);

    private static Tables tables(int n) {
        return CACHE.computeIfAbsent(n, size -> {
            double[] hann = new double[size];
            for (int i = 0; i < size; i++)
                hann[i] = 0.5 - 0.5 * Math.cos(2 * Math.PI * i / (size - 1));
            // Twiddles W_N^k = exp(-2πi·k/N) for k = 0..N/2-1; a stage of
            // length `len` steps through this table with stride N/len.
            double[] twRe = new double[size / 2], twIm = new double[size / 2];
            for (int k = 0; k < size / 2; k++) {
                double ang = -2 * Math.PI * k / size;
                twRe[k] = Math.cos(ang);
                twIm[k] = Math.sin(ang);
            }
            return new Tables(hann, twRe, twIm);
        });
    }

    /** Test hook: is the table for this size already cached? */
    static boolean tablesCached(int n) { return CACHE.containsKey(n); }

    /** Returns magnitude spectrum (length n/2) of real input, Hann-windowed. */
    public static double[] magnitudes(double[] input) {
        int n = input.length;
        if (n < 2 || (n & (n - 1)) != 0) throw new IllegalArgumentException("length must be power of 2");
        Tables t = tables(n);
        double[][] scratch = SCRATCH.get();
        if (scratch[0] == null || scratch[0].length < n) {
            scratch[0] = new double[n];
            scratch[1] = new double[n];
        }
        double[] re = scratch[0], im = scratch[1];
        for (int i = 0; i < n; i++) {
            re[i] = input[i] * t.hann()[i];
            im[i] = 0;
        }
        // bit reversal
        for (int i = 1, j = 0; i < n; i++) {
            int bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { double tmp = re[i]; re[i] = re[j]; re[j] = tmp; }
        }
        for (int len = 2; len <= n; len <<= 1) {
            int half = len / 2, stride = n / len;
            for (int i = 0; i < n; i += len) {
                for (int k = 0; k < half; k++) {
                    double cwr = t.twRe()[k * stride], cwi = t.twIm()[k * stride];
                    int a = i + k, b = i + k + half;
                    double vr = re[b] * cwr - im[b] * cwi;
                    double vi = re[b] * cwi + im[b] * cwr;
                    re[b] = re[a] - vr; im[b] = im[a] - vi;
                    re[a] += vr;        im[a] += vi;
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
