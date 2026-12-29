package com.ak.fileorganizer;

import javax.swing.*;
import javax.swing.table.DefaultTableModel;
import java.awt.*;
import java.io.File;
import java.nio.file.Path;
import java.util.List;
import java.util.Map;
import java.util.concurrent.Callable;
import java.util.function.Consumer;

/**
 * Swing GUI: pick a folder, preview the plan, organize, undo. Teal theme.
 * All file work runs on a SwingWorker so big folders never freeze the window.
 */
public class Gui {
    private static final Color TEAL = new Color(0, 150, 136);
    private static final Color DARK = new Color(18, 32, 38);

    public static void launch() {
        SwingUtilities.invokeLater(() -> {
            JFrame frame = new JFrame("Java File Organizer");
            frame.setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE);
            frame.setSize(860, 600);
            frame.setLocationRelativeTo(null);

            JLabel pathLabel = new JLabel("No folder chosen");
            JButton choose = styledButton("Choose folder");
            JButton previewBtn = styledButton("Preview");
            JButton organizeBtn = styledButton("Organize");
            JButton undoBtn = styledButton("Undo");
            JCheckBox recursive = new JCheckBox("Include subfolders");
            JTextField rulesField = new JTextField(22);
            rulesField.setToolTipText("Custom rules, e.g. pdf=Study, epub=Books");
            JLabel status = new JLabel("Pick a messy folder to begin.");

            DefaultTableModel model = new DefaultTableModel(
                    new Object[]{"File", "Goes to", "Size"}, 0);
            JTable table = new JTable(model);
            table.setRowHeight(24);

            final Path[] chosen = {null};
            List<JButton> actionButtons = List.of(previewBtn, organizeBtn, undoBtn, choose);

            choose.addActionListener(e -> {
                JFileChooser chooser = new JFileChooser();
                chooser.setFileSelectionMode(JFileChooser.DIRECTORIES_ONLY);
                if (chooser.showOpenDialog(frame) == JFileChooser.APPROVE_OPTION) {
                    File f = chooser.getSelectedFile();
                    chosen[0] = f.toPath();
                    pathLabel.setText(f.getAbsolutePath());
                    status.setText("Folder chosen — hit Preview.");
                }
            });

            previewBtn.addActionListener(e -> {
                if (chosen[0] == null) { status.setText("Choose a folder first."); return; }
                Organizer organizer;
                try {
                    organizer = organizerFrom(rulesField);
                } catch (IllegalArgumentException ex) {
                    status.setText("Error: " + ex.getMessage());
                    return;
                }
                Path dir = chosen[0];
                boolean rec = recursive.isSelected();
                status.setText("Scanning…");
                runAsync(actionButtons, status,
                        () -> organizer.preview(dir, rec),
                        plan -> {
                            model.setRowCount(0);
                            for (Organizer.PlannedMove m : plan) {
                                model.addRow(new Object[]{m.source().getFileName().toString(),
                                        m.category() + "/", Organizer.humanSize(m.size())});
                            }
                            status.setText(plan.size() + " files ready. Nothing moved yet.");
                        });
            });

            organizeBtn.addActionListener(e -> {
                if (chosen[0] == null) { status.setText("Choose a folder first."); return; }
                Organizer organizer;
                try {
                    organizer = organizerFrom(rulesField);
                } catch (IllegalArgumentException ex) {
                    status.setText("Error: " + ex.getMessage());
                    return;
                }
                Path dir = chosen[0];
                boolean rec = recursive.isSelected();
                status.setText("Organizing…");
                runAsync(actionButtons, status,
                        () -> organizer.organize(dir, rec),
                        r -> {
                            model.setRowCount(0);
                            status.setText("Organized " + r.moved() + " files"
                                    + (r.skipped() > 0 ? ", skipped " + r.skipped() : "")
                                    + (r.manifest() != null
                                            ? ". Undo is available."
                                            : ". Nothing to move."));
                        });
            });

            undoBtn.addActionListener(e -> {
                if (chosen[0] == null) { status.setText("Choose a folder first."); return; }
                Path dir = chosen[0];
                status.setText("Undoing…");
                runAsync(actionButtons, status,
                        () -> new Organizer().undo(dir),
                        restored -> status.setText(restored > 0
                                ? "Restored " + restored + " files."
                                : "Nothing to undo."));
            });

            JPanel top = new JPanel(new FlowLayout(FlowLayout.LEFT));
            top.setBackground(DARK);
            pathLabel.setForeground(Color.WHITE);
            recursive.setForeground(Color.WHITE);
            recursive.setBackground(DARK);
            JLabel rulesLabel = new JLabel("Rules:");
            rulesLabel.setForeground(Color.WHITE);
            top.add(choose); top.add(pathLabel); top.add(recursive);
            top.add(rulesLabel); top.add(rulesField);

            JPanel bottom = new JPanel(new FlowLayout(FlowLayout.LEFT));
            bottom.add(previewBtn); bottom.add(organizeBtn); bottom.add(undoBtn);
            bottom.add(status);

            frame.add(top, BorderLayout.NORTH);
            frame.add(new JScrollPane(table), BorderLayout.CENTER);
            frame.add(bottom, BorderLayout.SOUTH);
            frame.setVisible(true);
        });
    }

    private static Organizer organizerFrom(JTextField rulesField) {
        Map<String, String> rules = Main.parseRuleSpec(rulesField.getText());
        return new Organizer(rules);
    }

    /** Run file work off the EDT; buttons disabled meanwhile, result on EDT. */
    private static <T> void runAsync(List<JButton> buttons, JLabel status,
                                     Callable<T> work, Consumer<T> onDone) {
        buttons.forEach(b -> b.setEnabled(false));
        new SwingWorker<T, Void>() {
            @Override protected T doInBackground() throws Exception {
                return work.call();
            }
            @Override protected void done() {
                buttons.forEach(b -> b.setEnabled(true));
                try {
                    onDone.accept(get());
                } catch (Exception ex) {
                    Throwable cause = ex.getCause() != null ? ex.getCause() : ex;
                    status.setText("Error: " + cause.getMessage());
                }
            }
        }.execute();
    }

    private static JButton styledButton(String text) {
        JButton b = new JButton(text);
        b.setBackground(TEAL);
        b.setForeground(Color.WHITE);
        b.setFocusPainted(false);
        return b;
    }
}
