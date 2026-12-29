package com.ak.musicvisualizer;

import javax.swing.JPanel;
import java.awt.*;
import java.awt.geom.*;
import java.util.Random;

/** Ultraviolet stage: spectrum bars / waveform / orbit ring + particles. */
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

    private double[] bands = new double[64];
    private double[] peaks = new double[64];
    private double[] wave = new double[AudioEngine.FFT_SIZE];
    private Mode mode = Mode.BARS;
    private int themeIndex;
    private double energy;
    private final float[][] particles = new float[140][4]; // x,y,speed,size
    private final Random rnd = new Random(7);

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

    public void update(double[] newBands, double[] newWave) {
        wave = newWave;
        double sum = 0;
        for (int i = 0; i < bands.length; i++) {
            double v = i < newBands.length ? newBands[i] : 0;
            bands[i] = Math.max(v, bands[i] * 0.82);            // fast attack, smooth fall
            peaks[i] = Math.max(bands[i], peaks[i] - 0.02);    // peak caps drift down
            sum += bands[i];
        }
        energy = energy * 0.9 + (sum / bands.length) * 0.1;
        repaint();
    }

    private Color rampColor(Theme th, double t) {
        Color[] r = th.ramp();
        double x = Math.max(0, Math.min(0.999, t)) * (r.length - 1);
        int i = (int) x; double f = x - i;
        return new Color(
            (int) (r[i].getRed() + (r[i + 1].getRed() - r[i].getRed()) * f),
            (int) (r[i].getGreen() + (r[i + 1].getGreen() - r[i].getGreen()) * f),
            (int) (r[i].getBlue() + (r[i + 1].getBlue() - r[i].getBlue()) * f));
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
        g.setPaint(new RadialGradientPaint(new Point2D.Float(w / 2f, h * 0.62f), glowR,
            new float[]{0f, 1f},
            new Color[]{new Color(th.glow().getRed(), th.glow().getGreen(), th.glow().getBlue(), 70), th.bg()}));
        g.fillRect(0, 0, w, h);

        // drifting particles, speed follows energy
        for (float[] p : particles) {
            p[1] -= 0.0006f * p[2] * (1 + energy * 6);
            if (p[1] < 0) { p[1] = 1; p[0] = rnd.nextFloat(); }
            Color c = rampColor(th, p[0]);
            g.setColor(new Color(c.getRed(), c.getGreen(), c.getBlue(), 90));
            float s = p[3] * (1 + (float) bass);
            g.fill(new Ellipse2D.Float(p[0] * w, p[1] * h, s, s));
        }

        switch (mode) {
            case BARS -> paintBars(g, th, w, h);
            case WAVE -> paintWave(g, th, w, h);
            case ORBIT -> paintOrbit(g, th, w, h);
        }
        g.dispose();
    }

    private void paintBars(Graphics2D g, Theme th, int w, int h) {
        int n = bands.length, pad = 48;
        double bw = (w - pad * 2.0) / n, base = h - 84, maxH = h - 190;
        for (int i = 0; i < n; i++) {
            double v = bands[i];
            double bh = Math.max(3, Math.pow(v, 0.78) * maxH);
            double x = pad + i * bw;
            Color c = rampColor(th, (double) i / n);
            // reflection
            g.setColor(new Color(c.getRed(), c.getGreen(), c.getBlue(), 42));
            g.fill(new RoundRectangle2D.Double(x + 1, base + 6, bw - 3, bh * 0.32, 6, 6));
            // bar with vertical gradient
            g.setPaint(new GradientPaint(0, (float) (base - bh), rampColor(th, 0.25 + v * 0.75),
                                         0, (float) base, c));
            g.fill(new RoundRectangle2D.Double(x + 1, base - bh, bw - 3, bh, 6, 6));
            // peak cap
            double py = base - Math.max(3, Math.pow(peaks[i], 0.78) * maxH) - 7;
            g.setColor(new Color(255, 255, 255, 210));
            g.fill(new RoundRectangle2D.Double(x + 1, py, bw - 3, 3, 2, 2));
        }
        g.setColor(new Color(255, 255, 255, 60));
        g.drawLine(pad, (int) base + 2, w - pad, (int) base + 2);
    }

    private void paintWave(Graphics2D g, Theme th, int w, int h) {
        int mid = h / 2;
        for (int layer = 2; layer >= 0; layer--) {
            Path2D path = new Path2D.Double();
            int step = Math.max(1, wave.length / w);
            for (int x = 0; x < w; x++) {
                double s = wave[Math.min(wave.length - 1, x * step)];
                double y = mid + s * (h * 0.34) * (1 - layer * 0.22);
                if (x == 0) path.moveTo(x, y); else path.lineTo(x, y);
            }
            Color c = rampColor(th, 0.3 + layer * 0.3);
            g.setColor(new Color(c.getRed(), c.getGreen(), c.getBlue(), layer == 0 ? 255 : 70));
            g.setStroke(new BasicStroke(layer == 0 ? 3.2f : 7f, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND));
            g.draw(path);
        }
        // spectrum ribbon under the wave
        int n = bands.length; double bw = (double) w / n;
        for (int i = 0; i < n; i++) {
            Color c = rampColor(th, (double) i / n);
            g.setColor(new Color(c.getRed(), c.getGreen(), c.getBlue(), 130));
            double bh = bands[i] * 90;
            g.fill(new RoundRectangle2D.Double(i * bw + 1, h - 70 - bh, bw - 3, bh, 5, 5));
        }
    }

    private void paintOrbit(Graphics2D g, Theme th, int w, int h) {
        double cx = w / 2.0, cy = h / 2.0 - 10;
        double radius = Math.min(w, h) * 0.27;
        double bass = (bands[1] + bands[2] + bands[3]) / 3;
        // glowing core
        float cr = (float) (radius * (0.62 + bass * 0.35));
        g.setPaint(new RadialGradientPaint(new Point2D.Float((float) cx, (float) cy), cr,
            new float[]{0f, 1f},
            new Color[]{new Color(255, 255, 255, 235), new Color(th.glow().getRed(), th.glow().getGreen(), th.glow().getBlue(), 0)}));
        g.fill(new Ellipse2D.Double(cx - cr, cy - cr, cr * 2, cr * 2));
        int n = bands.length;
        g.setStroke(new BasicStroke(4.5f, BasicStroke.CAP_ROUND, BasicStroke.JOIN_ROUND));
        for (int i = 0; i < n; i++) {
            double ang = 2 * Math.PI * i / n - Math.PI / 2;
            double len = 14 + bands[i] * radius * 0.95;
            Color c = rampColor(th, (double) i / n);
            g.setColor(c);
            g.draw(new Line2D.Double(cx + Math.cos(ang) * radius, cy + Math.sin(ang) * radius,
                                     cx + Math.cos(ang) * (radius + len), cy + Math.sin(ang) * (radius + len)));
        }
        g.setColor(new Color(255, 255, 255, 70));
        g.setStroke(new BasicStroke(1.4f));
        g.draw(new Ellipse2D.Double(cx - radius, cy - radius, radius * 2, radius * 2));
    }
}
