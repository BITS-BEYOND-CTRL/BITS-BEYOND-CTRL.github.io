package com.ak.fileorganizer;

import javax.swing.*;
import javax.swing.table.DefaultTableModel;
import java.awt.*;
import java.io.File;
import java.nio.file.Path;
import java.util.List;

/** Swing GUI: pick a folder, preview the plan, organize, undo. Teal theme. */
public class Gui {
    private static final Color TEAL = new Color(0, 150, 136);
    private static final Color DARK = new Color(18, 32, 38);

    public static void launch() {
        SwingUtilities.invokeLater(() -> {
            JFrame frame = new JFrame("Java File Organizer");
            frame.setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE);
            frame.setSize(820, 560);
            frame.setLocationRelativeTo(null);

            JLabel pathLabel = new JLabel("No folder chosen");
            JButton choose = styledButton("Choose folder");
            JButton previewBtn = styledButton("Preview");
            JButton organizeBtn = styledButton("Organize");
            JButton undoBtn = styledButton("Undo");
            JCheckBox recursive = new JCheckBox("Include subfolders");
            JLabel status = new JLabel("Pick a messy folder to begin.");

            DefaultTableModel model = new DefaultTableModel(
                    new Object[]{"File", "Goes to", "Size"}, 0);
            JTable table = new JTable(model);
            table.setRowHeight(24);

            final Path[] chosen = {null};
            Organizer organizer = new Organizer();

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
                try {
                    List<Organizer.PlannedMove> plan =
                            organizer.preview(chosen[0], recursive.isSelected());
                    model.setRowCount(0);
                    for (Organizer.PlannedMove m : plan) {
                        model.addRow(new Object[]{m.source().getFileName().toString(),
                                m.category() + "/", Organizer.humanSize(m.size())});
                    }
                    status.setText(plan.size() + " files ready. Nothing moved yet.");
                } catch (Exception ex) {
                    status.setText("Error: " + ex.getMessage());
                }
            });

            organizeBtn.addActionListener(e -> {
                if (chosen[0] == null) { status.setText("Choose a folder first."); return; }
                try {
                    Organizer.Result r = organizer.organize(chosen[0], recursive.isSelected());
                    model.setRowCount(0);
                    status.setText("Organized " + r.moved() + " files. Undo is available.");
                } catch (Exception ex) {
                    status.setText("Error: " + ex.getMessage());
                }
            });

            undoBtn.addActionListener(e -> {
                if (chosen[0] == null) { status.setText("Choose a folder first."); return; }
                try {
                    int restored = organizer.undo(chosen[0]);
                    status.setText(restored > 0
                            ? "Restored " + restored + " files."
                            : "Nothing to undo.");
                } catch (Exception ex) {
                    status.setText("Error: " + ex.getMessage());
                }
            });

            JPanel top = new JPanel(new FlowLayout(FlowLayout.LEFT));
            top.setBackground(DARK);
            pathLabel.setForeground(Color.WHITE);
            recursive.setForeground(Color.WHITE);
            recursive.setBackground(DARK);
            top.add(choose); top.add(pathLabel); top.add(recursive);

            JPanel bottom = new JPanel(new FlowLayout(FlowLayout.LEFT));
            bottom.add(previewBtn); bottom.add(organizeBtn); bottom.add(undoBtn);
            bottom.add(status);

            frame.add(top, BorderLayout.NORTH);
            frame.add(new JScrollPane(table), BorderLayout.CENTER);
            frame.add(bottom, BorderLayout.SOUTH);
            frame.setVisible(true);
        });
    }

    private static JButton styledButton(String text) {
        JButton b = new JButton(text);
        b.setBackground(TEAL);
        b.setForeground(Color.WHITE);
        b.setFocusPainted(false);
        return b;
    }
}
