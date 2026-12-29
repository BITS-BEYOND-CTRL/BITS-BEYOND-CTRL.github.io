package com.ak.musicvisualizer;

import javax.imageio.ImageIO;
import javax.imageio.stream.FileImageOutputStream;
import javax.imageio.metadata.IIOMetadata;
import javax.imageio.metadata.IIOMetadataNode;
import javax.sound.sampled.UnsupportedAudioFileException;
import javax.swing.*;
import javax.swing.filechooser.FileNameExtensionFilter;
import java.awt.*;
import java.awt.event.ActionEvent;
import java.awt.event.KeyEvent;
import java.awt.image.BufferedImage;
import java.io.File;
import java.io.IOException;

/**
 * Java Music Visualizer — pure Java 17+, zero dependencies.
 *   java -jar java-music-visualizer.jar            launch UI (demo track)
 *   java -jar java-music-visualizer.jar song.wav   launch UI playing a file
 *   --screenshot out.png   render one frame headlessly
 *   --demo-gif out.gif     render an animated demo GIF headlessly
 *   --self-test            FFT + synth checks, exit 0/1
 */
public final class Main {
    public static void main(String[] args) throws Exception {
        for (int i = 0; i < args.length; i++) {
            switch (args[i]) {
                case "--self-test" -> System.exit(SelfTest.run());
                case "--screenshot" -> { renderScreenshot(new File(args[++i])); return; }
                case "--demo-gif" -> { renderGif(new File(args[++i])); return; }
                case "--screenshot-svg" -> { renderSvg(new File(args[++i])); return; }
                default -> { /* file path handled below */ }
            }
        }
        String fileArg = args.length > 0 ? args[0] : null;
        SwingUtilities.invokeLater(() -> new Main().buildUi(fileArg));
    }

    // ---------- headless rendering (screenshot / demo GIF) ----------
    private static VisualizerPanel demoPanel(int w, int h, VisualizerPanel.Mode mode) {
        VisualizerPanel p = new VisualizerPanel();
        p.setSize(w, h);
        p.setMode(mode);
        return p;
    }

    private static void feedDemo(VisualizerPanel p, DemoSynth synth, double t) {
        double[] samples = new double[AudioEngine.FFT_SIZE];
        for (int i = 0; i < samples.length; i++)
            samples[i] = synth.sample(t - (samples.length - i) / (double) DemoSynth.SAMPLE_RATE);
        p.update(Fft.logBands(Fft.magnitudes(samples), DemoSynth.SAMPLE_RATE, 64), samples);
    }

    private static BufferedImage frame(VisualizerPanel p, int w, int h) {
        BufferedImage img = new BufferedImage(w, h, BufferedImage.TYPE_INT_RGB);
        Graphics2D g = img.createGraphics();
        p.paint(g);
        g.dispose();
        return img;
    }

    /** Creates the parent folder if the path has one (bare "out.png" has none). */
    static void ensureParent(File out) {
        File parent = out.getParentFile();
        if (parent != null) parent.mkdirs();
    }

    static void renderScreenshot(File out) throws IOException {
        int w = 1280, h = 800;
        VisualizerPanel p = demoPanel(w, h, VisualizerPanel.Mode.BARS);
        DemoSynth synth = new DemoSynth();
        for (int i = 0; i < 50; i++) feedDemo(p, synth, Double.parseDouble(System.getProperty("jmv.t", "7.9")) + i / 30.0); // settle smoothing/peaks
        BufferedImage img = frame(p, w, h);
        Graphics2D g = img.createGraphics();
        g.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
        g.setColor(Color.WHITE);
        g.setFont(new Font("SansSerif", Font.BOLD, 34));
        g.drawString("\u266A  MUSIC VISUALIZER", 48, 64);
        g.setColor(new Color(0xC4B5FD));
        g.setFont(new Font("SansSerif", Font.PLAIN, 17));
        g.drawString("Pure Java \u00B7 FFT spectrum \u00B7 Ultraviolet theme", 50, 94);
        g.dispose();
        ensureParent(out);
        ImageIO.write(img, "png", out);
        System.out.println("screenshot -> " + out.getPath());
    }

    static void renderGif(File out) throws IOException {
        int w = 720, h = 450, frames = 60;
        VisualizerPanel p = demoPanel(w, h, VisualizerPanel.Mode.BARS);
        DemoSynth synth = new DemoSynth();
        ensureParent(out);
        var writer = ImageIO.getImageWritersBySuffix("gif").next();
        try (var stream = new FileImageOutputStream(out)) {
            writer.setOutput(stream);
            writer.prepareWriteSequence(null);
            for (int f = 0; f < frames; f++) {
                if (f == 30) p.setMode(VisualizerPanel.Mode.ORBIT);
                feedDemo(p, synth, 4.0 + f / 15.0);
                BufferedImage img = frame(p, w, h);
                IIOMetadata meta = writer.getDefaultImageMetadata(
                        javax.imageio.ImageTypeSpecifier.createFromRenderedImage(img), null);
                String fmt = meta.getNativeMetadataFormatName();
                IIOMetadataNode root = (IIOMetadataNode) meta.getAsTree(fmt);
                IIOMetadataNode gce = new IIOMetadataNode("GraphicControlExtension");
                gce.setAttribute("disposalMethod", "none");
                gce.setAttribute("userInputFlag", "FALSE");
                gce.setAttribute("transparentColorFlag", "FALSE");
                gce.setAttribute("delayTime", "7"); // 70ms
                gce.setAttribute("transparentColorIndex", "0");
                root.appendChild(gce);
                IIOMetadataNode app = new IIOMetadataNode("ApplicationExtensions");
                IIOMetadataNode ext = new IIOMetadataNode("ApplicationExtension");
                ext.setAttribute("applicationID", "NETSCAPE");
                ext.setAttribute("authenticationCode", "2.0");
                ext.setUserObject(new byte[]{0x1, 0x0, 0x0}); // loop forever
                app.appendChild(ext);
                root.appendChild(app);
                meta.setFromTree(fmt, root);
                writer.writeToSequence(new javax.imageio.IIOImage(img, null, meta), null);
            }
            writer.endWriteSequence();
        }
        writer.dispose();
        System.out.println("demo gif -> " + out.getPath());
    }


    /** Vector screenshot (text) so it renders in the GitHub README. */
    static void renderSvg(File out) throws IOException {
        DemoSynth synth = new DemoSynth();
        double[] samples = new double[AudioEngine.FFT_SIZE];
        double t = 9.55;
        for (int i = 0; i < samples.length; i++)
            samples[i] = synth.sample(t - (samples.length - i) / (double) DemoSynth.SAMPLE_RATE);
        double[] bands = Fft.logBands(Fft.magnitudes(samples), DemoSynth.SAMPLE_RATE, 64);
        String[] ramp = {"#7C3AED", "#A855F7", "#D946EF", "#818CF8", "#22D3EE", "#A3E635"};
        StringBuilder sb = new StringBuilder();
        sb.append("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1280\" height=\"800\" viewBox=\"0 0 1280 800\">\n");
        sb.append("<defs><radialGradient id=\"g\" cx=\"50%\" cy=\"62%\" r=\"75%\">")
          .append("<stop offset=\"0%\" stop-color=\"#3B1470\"/><stop offset=\"100%\" stop-color=\"#0B0620\"/></radialGradient></defs>\n");
        sb.append("<rect width=\"1280\" height=\"800\" fill=\"url(#g)\"/>\n");
        sb.append("<text x=\"48\" y=\"66\" font-family=\"sans-serif\" font-size=\"34\" font-weight=\"bold\" fill=\"#fff\">&#9834;  MUSIC VISUALIZER</text>\n");
        sb.append("<text x=\"50\" y=\"96\" font-family=\"sans-serif\" font-size=\"17\" fill=\"#C4B5FD\">Pure Java \u00B7 FFT spectrum \u00B7 Ultraviolet theme</text>\n");
        double bw = (1280 - 96) / 64.0, base = 716, maxH = 610;
        for (int i = 0; i < 64; i++) {
            double bh = Math.max(4, Math.pow(bands[i], 0.78) * maxH);
            String c = ramp[Math.min(ramp.length - 1, i * ramp.length / 64)];
            sb.append(String.format("<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" rx=\"5\" fill=\"%s\"/>\n",
                    48 + i * bw + 1, base - bh, bw - 3, bh, c));
            sb.append(String.format("<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" rx=\"5\" fill=\"%s\" opacity=\"0.22\"/>\n",
                    48 + i * bw + 1, base + 6, bw - 3, bh * 0.3, c));
        }
        sb.append("</svg>\n");
        ensureParent(out);
        java.nio.file.Files.writeString(out.toPath(), sb.toString());
        System.out.println("screenshot svg -> " + out.getPath());
    }

    // ---------- Swing UI ----------
    private final AudioEngine engine = new AudioEngine();
    private final VisualizerPanel panel = new VisualizerPanel();
    private JLabel trackLabel, statusLabel;
    private JButton playBtn, modeBtn, themeBtn;
    private JPanel root;

    private void buildUi(String fileArg) {
        JFrame frame = new JFrame("Java Music Visualizer");
        frame.setDefaultCloseOperation(WindowConstants.EXIT_ON_CLOSE);
        frame.setSize(1100, 720);
        frame.setMinimumSize(new Dimension(720, 480));
        frame.setLocationRelativeTo(null);

        root = new JPanel(new BorderLayout());
        root.setBackground(panel.themeBg());

        JPanel header = new JPanel(new BorderLayout());
        header.setOpaque(false);
        header.setBorder(BorderFactory.createEmptyBorder(18, 24, 4, 24));
        JLabel title = new JLabel("♪  MUSIC VISUALIZER");
        title.setFont(new Font("SansSerif", Font.BOLD, 22));
        title.setForeground(Color.WHITE);
        trackLabel = new JLabel(engine.trackName());
        trackLabel.setForeground(new Color(0xC4B5FD));
        trackLabel.setFont(new Font("SansSerif", Font.PLAIN, 13));
        header.add(title, BorderLayout.WEST);
        header.add(trackLabel, BorderLayout.EAST);
        root.add(header, BorderLayout.NORTH);
        root.add(panel, BorderLayout.CENTER);
        root.add(buildControls(frame), BorderLayout.SOUTH);
        frame.setContentPane(root);

        // Window-wide key bindings: keep working even after the volume
        // slider or a button takes focus (a frame KeyListener would not).
        InputMap keys = root.getInputMap(JComponent.WHEN_IN_FOCUSED_WINDOW);
        ActionMap actions = root.getActionMap();
        keys.put(KeyStroke.getKeyStroke(KeyEvent.VK_SPACE, 0), "togglePlay");
        keys.put(KeyStroke.getKeyStroke(KeyEvent.VK_M, 0), "cycleMode");
        keys.put(KeyStroke.getKeyStroke(KeyEvent.VK_T, 0), "cycleTheme");
        actions.put("togglePlay", new AbstractAction() {
            @Override public void actionPerformed(ActionEvent e) { togglePlay(); }
        });
        actions.put("cycleMode", new AbstractAction() {
            @Override public void actionPerformed(ActionEvent e) { cycleMode(); }
        });
        actions.put("cycleTheme", new AbstractAction() {
            @Override public void actionPerformed(ActionEvent e) { cycleTheme(); }
        });

        // 60fps analysis loop
        new Timer(16, e -> {
            double[] samples = engine.snapshot();
            panel.update(Fft.logBands(Fft.magnitudes(samples), engine.sampleRate(), 64), samples);
        }).start();

        frame.setVisible(true);
        if (fileArg != null) openFile(new File(fileArg)); else engine.playDemo();
        refreshStatus();
    }

    private JPanel buildControls(JFrame frame) {
        JPanel bar = new JPanel(new FlowLayout(FlowLayout.CENTER, 10, 12));
        bar.setOpaque(false);

        JButton open = button("Open audio…");
        open.addActionListener(e -> {
            JFileChooser chooser = new JFileChooser();
            chooser.setFileFilter(new FileNameExtensionFilter("Audio (WAV, AIFF, AU)", "wav", "aiff", "aif", "au"));
            if (chooser.showOpenDialog(frame) == JFileChooser.APPROVE_OPTION) openFile(chooser.getSelectedFile());
        });
        JButton demo = button("Demo track");
        demo.addActionListener(e -> { engine.playDemo(); trackLabel.setText(engine.trackName()); refreshStatus(); });
        playBtn = button("Pause");
        playBtn.addActionListener(e -> togglePlay());
        modeBtn = button("Mode: Bars");
        modeBtn.addActionListener(e -> cycleMode());
        themeBtn = button("Theme: Ultraviolet");
        themeBtn.addActionListener(e -> cycleTheme());

        JSlider volume = new JSlider(0, 100, 80);
        volume.setOpaque(false);
        volume.setPreferredSize(new Dimension(120, 24));
        volume.addChangeListener(e -> engine.setVolume(volume.getValue() / 100.0));
        JLabel volLabel = new JLabel("Vol");
        volLabel.setForeground(new Color(0xC4B5FD));

        statusLabel = new JLabel("Space = pause · M = mode · T = theme");
        statusLabel.setForeground(new Color(0x8B7FB8));
        statusLabel.setFont(new Font("SansSerif", Font.PLAIN, 12));

        bar.add(open); bar.add(demo); bar.add(playBtn); bar.add(modeBtn); bar.add(themeBtn);
        bar.add(volLabel); bar.add(volume); bar.add(statusLabel);
        return bar;
    }

    private static String label(VisualizerPanel.Mode m) {
        return switch (m) { case BARS -> "Bars"; case WAVE -> "Wave"; case ORBIT -> "Orbit"; };
    }

    private JButton button(String text) {
        JButton b = new JButton(text);
        b.setFocusPainted(false);
        b.setFocusable(false); // Space stays play/pause, never re-clicks
        b.setForeground(Color.WHITE);
        b.setBackground(new Color(0x2A1650));
        b.setBorder(BorderFactory.createCompoundBorder(
                BorderFactory.createLineBorder(new Color(0x7C3AED)),
                BorderFactory.createEmptyBorder(7, 14, 7, 14)));
        b.setFont(new Font("SansSerif", Font.BOLD, 13));
        return b;
    }

    private void openFile(File f) {
        try {
            engine.playFile(f);
            trackLabel.setText(engine.trackName());
        } catch (IOException | UnsupportedAudioFileException ex) {
            JOptionPane.showMessageDialog(null,
                    "Could not play that file. Supported: WAV, AIFF, AU.\n(" + ex.getMessage() + ")",
                    "Unsupported audio", JOptionPane.WARNING_MESSAGE);
        }
        refreshStatus();
    }

    private void togglePlay() { engine.togglePause(); refreshStatus(); }
    private void cycleMode() {
        panel.nextMode();
        if (modeBtn != null) modeBtn.setText("Mode: " + label(panel.mode()));
    }
    private void cycleTheme() {
        panel.nextTheme();
        if (themeBtn != null) themeBtn.setText("Theme: " + panel.themeName());
        if (root != null) root.setBackground(panel.themeBg());
    }
    private void refreshStatus() { if (playBtn != null) playBtn.setText(engine.isPaused() ? "Play" : "Pause"); }
}
