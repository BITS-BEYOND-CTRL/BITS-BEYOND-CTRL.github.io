package com.ak.musicvisualizer;

import javax.swing.JPanel;
import java.awt.*;
import java.awt.geom.*;
import java.util.Random;

/**
 * Ultraviolet stage: spectrum bars / waveform / orbit ring + particles.
 *
 * Performance: ramp colours are precomputed into 256-entry lookup tables
 * per theme (opaque + the alpha variants painting needs), shapes and
 * strokes are reused, and particles advance in update(dt) — never in
 * paintComponent, so extra OS repaints can't speed them up.
 */
public final class VisualizerPanel extends JPanel {
    public enum Mode { BARS, WAVE, ORBIT }
    public record Theme(String name, Color bg, Color[] ramp, Color glow) {}

    public static final Theme[] THEMES = {
        new Theme("Ultraviolet", new Color(0x0B0620),
            new Color[]{new Color(0x7C3AED), new Color(0xD946EF), new Color(0x22D3EE), new Color(0xA3E635)},
            new Color(0x8B5CF6)),
        new Theme("Solar Flare", new Color(0x160A06),
            new Color[]{new Color(0xDC2626), new Color(0xF97316), new Color(0xFACC15), new Color(0xFFF7ED)},
            new Color(0xF97316)),
        new Theme("Deep Ocean", new Color(0x02141F),
            new Color[]{new Color(0x0369A1), new Color(0x06B6D4), new Color(0x2DD4BF), new Color(0xECFEFF)},
            new Color(0x06B6D4)),
    };

    // ---- precomputed colour lookup tables: [theme][256] ----
    private static final Color[][] LUT = buildLut(255);
    private static final Color[][] LUT_REFLECT = buildLut(42);   // bar reflections
    private static final Color[][] LUT_PARTICLE = buildLut(90);  // particles
    private static final Color[][] LUT_RIBBON = buildLut(130);   // wave ribbon
    private static final Color[][] LUT_WAVE_ECHO = buildLut(70); // wave echoes
    private static final Color[] GLOW_ALPHA = new Color[THEMES.length];
    private static final Color[] GLOW_CLEAR = new Color[THEMES.length];
    private static final Color PEAK_CAP = new Color(255, 255, 255, 210);
    private static final Color BASE_LINE = new Color(255, 255, 255, 60);
    private static final Color CORE_WHITE = new Color(255, 255, 255, 235);
    private static final Color ORBIT_RING = new Color(255, 255, 255, 70);
    static {
        for (int i = 0; i < THEMES.length; i++) {
            Color g = THEMES[i].glow();
            GLOW_ALPHA[i] = new Color(g.getRed(), g.getGreen(), g.getBlue(), 70);
            GLOW_CLEAR[i] = new Color(g.getRed(), g.getGreen(), g.getBlue(), 0);
        }
    }

    private static Color[][] buildLut(int alpha) {
        Color[][] lut = new Color[THEMES.length][256];
        for (int t = 0; t < THEMES.length; t++)
            for (int i = 0; i < 256; i++) {
                Color c = rampLerp(THEMES[t], i / 255.0);
                lut[t][i] = alpha == 255 ? c
                        : new Color(c.getRed(), c.getGreen(), c.getBlue(), alpha);
            }
        return lut;
    }

    private static Color rampLerp(Theme th, double t) {
        Color[] r = th.ramp();
        double x = Math.max(0, Math.min(0.999, t)) * (r.length - 1);
        int i = (int) x; double f = x - i;
        return new Color(
            (int) (r[i].getRed() + (r[i + 1].getRed() - r[i].getRed()) * f),
            (int) (r[i].getGreen() + (r[i + 1].getGreen() - r[i].getGreen()) * f),
            (int) (r[i].getBlue() + (r[i + 1].getBlue() - r[i].getBlue()) * f));
    }

    // ---- reused painting objects (no per-frame allocation) ----
    private static final Stroke STROKE_WAVE = new BasicStroke(3.2f, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND);
    private static final Stroke STROKE_WAVE_ECHO = new BasicStroke(7f, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND);
    private static final Stroke STROKE_ORBIT = new BasicStroke(4.5f, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND);
    private static final Stroke STROKE_RING = new BasicStroke(1.4f);
    private final RoundRectangle2D.Double roundRect = new RoundRectangle2D.Double();
    private final Ellipse2D.Double ellipse = new Ellipse2D.Double();
    private final Line2D.Double line = new Line2D.Double();
    private final Path2D.Double path = new Path2D.Double();
    private final Point2D.Float glowCenter = new Point2D.Float();

    private double[] bands = new double[64];
    private double[] peaks = new double[64];
    private double[] wave = new double[AudioEngine.FFT_SIZE];
    private Mode mode = Mode.BARS;
    private int themeIndex;
    private double energy;
    private final float[][] particles = new float[140][4]; // x,y,speed,size
    private final Random rnd = new Random(7);
    private long lastUpdateNanos;

    public VisualizerPanel() {
        setBackground(THEMES[0].bg());
        for (float[] p : particles) { p[0] = rnd.nextFloat(); p[1] = rnd.nextFloat(); p[2] = 0.2f + rnd.nextFloat(); p[3] = 1 + rnd.nextFloat() * 2.4f; }
    }

    public Mode mode() { return mode; }
    public void nextMode() { mode = Mode.values()[(mode.ordinal() + 1) % Mode.values().length]; }
    public void setMode(Mode m) { mode = m; }
    public String themeName() { return THEMES[themeIndex].name(); }
    public Color themeBg() { return THEMES[themeIndex].bg(); }
    public void nextTheme() { themeIndex = (themeIndex + 1) % THEMES.length; setBackground(THEMES[themeIndex].bg()); }

    /** Live update: dt measured from the wall clock (clamped after stalls). */
    public void update(double[] newBands, double[] newWave) {
        long now = System.nanoTime();
        double dt = lastUpdateNanos == 0 ? 1.0 / 60
                : Math.min(0.1, (now - lastUpdateNanos) / 1e9);
        lastUpdateNanos = now;
        update(newBands, newWave, dt);
    }

    /** Deterministic update with explicit dt (headless rendering, tests). */
    public void update(double[] newBands, double[] newWave, double dtSeconds) {
        wave = newWave;
        double sum = 0;
        for (int i = 0; i < bands.length; i++) {
            double v = i < newBands.length ? newBands[i] : 0;
            bands[i] = Math.max(v, bands[i] * 0.82);            // fast attack, smooth fall
            peaks[i] = Math.max(bands[i], peaks[i] - 0.02);    // peak caps drift down
            sum += bands[i];
        }
        energy = energy * 0.9 + (sum / bands.length) * 0.1;
        advanceParticles(dtSeconds);
        repaint();
    }

    /** Particles drift upward; speed follows energy. Frame-rate independent. */
    private void advanceParticles(double dt) {
        // 0.0006/frame at 60 fps == 0.036/s before speed/energy factors
        double step = 0.036 * dt * (1 + energy * 6);
        for (float[] p : particles) {
            p[1] -= (float) (step * p[2]);
            if (p[1] < 0) { p[1] = 1; p[0] = rnd.nextFloat(); }
        }
    }

    /** Current smoothed band values (copy) — for tests/diagnostics. */
    public double[] bandsSnapshot() { return bands.clone(); }

    private Color rampColor(double t) {
        return LUT[themeIndex][(int) (Math.max(0, Math.min(1, t)) * 255)];
    }

    @Override protected void paintComponent(Graphics g0) {
        super.paintComponent(g0);
        Graphics2D g = (Graphics2D) g0.create();
        g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
        int w = getWidth(), h = getHeight();
        Theme th = THEMES[themeIndex];

        // backdrop: radial glow that breathes with bass energy
        double bass = (bands[1] + bands[2] + bands[3]) / 3;
        float glowR = (float) (Math.max(w, h) * (0.55 + bass * 0.25));
        glowCenter.setLocation(w / 2f, h * 0.62f);
        g.setPaint(new RadialGradientPaint(glowCenter, glowR,
            new float[]{0f, 1f},
            new Color[]{GLOW_ALPHA[themeIndex], th.bg()}));
        g.fillRect(0, 0, w, h);

        // drifting particles (positions advanced in update(), not here)
        for (float[] p : particles) {
            g.setColor(LUT_PARTICLE[themeIndex][(int) (p[0] * 255)]);
            float s = p[3] * (1 + (float) bass);
            ellipse.setFrame(p[0] * w, p[1] * h, s, s);
            g.fill(ellipse);
        }

        switch (mode) {
            case BARS -> paintBars(g, w, h);
            case WAVE -> paintWave(g, w, h);
            case ORBIT -> paintOrbit(g, w, h);
        }
        g.dispose();
    }

    private void paintBars(Graphics2D g, int w, int h) {
        int n = bands.length, pad = 48;
        double bw = (w - pad * 2.0) / n, base = h - 84, maxH = h - 190;
        for (int i = 0; i < n; i++) {
            double v = bands[i];
            double bh = Math.max(3, Math.pow(v, 0.78) * maxH);
            double x = pad + i * bw;
            int lutIdx = i * 255 / n;
            // reflection
            g.setColor(LUT_REFLECT[themeIndex][lutIdx]);
            roundRect.setRoundRect(x + 1, base + 6, bw - 3, bh * 0.32, 6, 6);
            g.fill(roundRect);
            // bar body + brighter tip (LUT colours, no gradient allocation)
            g.setColor(LUT[themeIndex][lutIdx]);
            roundRect.setRoundRect(x + 1, base - bh, bw - 3, bh, 6, 6);
            g.fill(roundRect);
            double tipH = Math.min(bh, 26 + v * 60);
            g.setColor(rampColor(0.25 + v * 0.75));
            roundRect.setRoundRect(x + 1, base - bh, bw - 3, tipH, 6, 6);
            g.fill(roundRect);
            // peak cap
            double py = base - Math.max(3, Math.pow(peaks[i], 0.78) * maxH) - 7;
            g.setColor(PEAK_CAP);
            roundRect.setRoundRect(x + 1, py, bw - 3, 3, 2, 2);
            g.fill(roundRect);
        }
        g.setColor(BASE_LINE);
        g.drawLine(pad, (int) base + 2, w - pad, (int) base + 2);
    }

    private void paintWave(Graphics2D g, int w, int h) {
        int mid = h / 2;
        for (int layer = 2; layer >= 0; layer--) {
            path.reset();
            int step = Math.max(1, wave.length / Math.max(1, w));
            for (int x = 0; x < w; x++) {
                double s = wave[Math.min(wave.length - 1, x * step)];
                double y = mid + s * (h * 0.34) * (1 - layer * 0.22);
                if (x == 0) path.moveTo(x, y); else path.lineTo(x, y);
            }
            int lutIdx = (int) ((0.3 + layer * 0.3) * 255);
            g.setColor(layer == 0 ? LUT[themeIndex][lutIdx] : LUT_WAVE_ECHO[themeIndex][lutIdx]);
            g.setStroke(layer == 0 ? STROKE_WAVE : STROKE_WAVE_ECHO);
            g.draw(path);
        }
        // spectrum ribbon under the wave
        int n = bands.length; double bw = (double) w / n;
        for (int i = 0; i < n; i++) {
            g.setColor(LUT_RIBBON[themeIndex][i * 255 / n]);
            double bh = bands[i] * 90;
            roundRect.setRoundRect(i * bw + 1, h - 70 - bh, bw - 3, bh, 5, 5);
            g.fill(roundRect);
        }
    }

    private void paintOrbit(Graphics2D g, int w, int h) {
        double cx = w / 2.0, cy = h / 2.0 - 10;
        double radius = Math.min(w, h) * 0.27;
        double bass = (bands[1] + bands[2] + bands[3]) / 3;
        // glowing core
        float cr = (float) (radius * (0.62 + bass * 0.35));
        glowCenter.setLocation((float) cx, (float) cy);
        g.setPaint(new RadialGradientPaint(glowCenter, cr,
            new float[]{0f, 1f},
            new Color[]{CORE_WHITE, GLOW_CLEAR[themeIndex]}));
        ellipse.setFrame(cx - cr, cy - cr, cr * 2, cr * 2);
        g.fill(ellipse);
        int n = bands.length;
        g.setStroke(STROKE_ORBIT);
        for (int i = 0; i < n; i++) {
            double ang = 2 * Math.PI * i / n - Math.PI / 2;
            double len = 14 + bands[i] * radius * 0.95;
            g.setColor(LUT[themeIndex][i * 255 / n]);
            line.setLine(cx + Math.cos(ang) * radius, cy + Math.sin(ang) * radius,
                         cx + Math.cos(ang) * (radius + len), cy + Math.sin(ang) * (radius + len));
            g.draw(line);
        }
        g.setColor(ORBIT_RING);
        g.setStroke(STROKE_RING);
        ellipse.setFrame(cx - radius, cy - radius, radius * 2, radius * 2);
        g.draw(ellipse);
    }
}
