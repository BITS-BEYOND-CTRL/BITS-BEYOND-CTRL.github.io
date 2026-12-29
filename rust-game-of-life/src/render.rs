//! Renderers: ASCII, ANSI terminal frame, binary PPM (P6) and SVG.
//! Theme: "Ferris Amber" — newborn cells glow pale gold, elders cool to rust.

use crate::life::Life;

/// (r, g, b) for a cell of the given age; age 0 means dead (background).
pub fn age_colour(age: u32) -> (u8, u8, u8) {
    match age {
        0 => (16, 12, 10),       // warm near-black background
        1 => (255, 214, 130),    // newborn: pale gold
        2 => (255, 170, 60),     // amber
        3..=5 => (240, 110, 40), // orange
        6..=12 => (200, 70, 35), // rust
        _ => (150, 45, 40),      // elder: deep red
    }
}

/// Plain-text frame: `#` alive, `.` dead, one line per row.
pub fn ascii(grid: &Life) -> String {
    let mut out = String::with_capacity((grid.width + 1) * grid.height);
    for y in 0..grid.height {
        for x in 0..grid.width {
            out.push(if grid.alive(x, y) { '#' } else { '.' });
        }
        out.push('\n');
    }
    out
}

/// ANSI true-colour frame using two-character cells, for the terminal UI.
pub fn ansi_frame(grid: &Life) -> String {
    let mut out = String::new();
    let mut last: Option<(u8, u8, u8)> = None;
    for y in 0..grid.height {
        for x in 0..grid.width {
            let age = grid.age(x, y);
            if age == 0 {
                if last.is_some() {
                    out.push_str("\x1b[0m");
                    last = None;
                }
                out.push_str("  ");
            } else {
                let c = age_colour(age);
                if last != Some(c) {
                    out.push_str(&format!("\x1b[38;2;{};{};{}m", c.0, c.1, c.2));
                    last = Some(c);
                }
                out.push_str("██");
            }
        }
        out.push_str("\x1b[0m\r\n");
        last = None;
    }
    out
}

/// Binary PPM (P6), each cell scaled to `scale`×`scale` pixels.
pub fn ppm(grid: &Life, scale: usize) -> Vec<u8> {
    let scale = scale.max(1);
    let (w, h) = (grid.width * scale, grid.height * scale);
    let mut out = format!("P6\n{w} {h}\n255\n").into_bytes();
    out.reserve(w * h * 3);
    for y in 0..grid.height {
        for _ in 0..scale {
            for x in 0..grid.width {
                let (r, g, b) = age_colour(grid.age(x, y));
                for _ in 0..scale {
                    out.extend_from_slice(&[r, g, b]);
                }
            }
        }
    }
    out
}

/// Standalone SVG with rounded cells on the theme background.
pub fn svg(grid: &Life, cell: usize) -> String {
    let cell = cell.max(2);
    let (w, h) = (grid.width * cell, grid.height * cell);
    let bg = age_colour(0);
    let mut out = format!(
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{w}\" height=\"{h}\" \
         viewBox=\"0 0 {w} {h}\">\n<rect width=\"{w}\" height=\"{h}\" \
         fill=\"rgb({},{},{})\"/>\n",
        bg.0, bg.1, bg.2
    );
    let inset = if cell >= 4 { (cell / 8).max(1) } else { 0 };
    let size = cell - inset * 2;
    for (x, y) in grid.live_cells() {
        let (r, g, b) = age_colour(grid.age(x, y));
        out.push_str(&format!(
            "<rect x=\"{}\" y=\"{}\" width=\"{size}\" height=\"{size}\" rx=\"{}\" \
             fill=\"rgb({r},{g},{b})\"/>\n",
            x * cell + inset,
            y * cell + inset,
            (size / 4).max(1)
        ));
    }
    out.push_str("</svg>\n");
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::patterns;

    fn glider_grid() -> Life {
        let mut g = Life::new(10, 6, false);
        g.place(&patterns::builtin("glider").unwrap().cells, 1, 1);
        g
    }

    #[test]
    fn ascii_shape_and_content() {
        let s = ascii(&glider_grid());
        assert_eq!(s.lines().count(), 6);
        assert!(s.lines().all(|l| l.chars().count() == 10));
        assert_eq!(s.matches('#').count(), 5);
    }

    #[test]
    fn ppm_header_and_payload() {
        let bytes = ppm(&glider_grid(), 4);
        let header = b"P6\n40 24\n255\n";
        assert!(bytes.starts_with(header));
        assert_eq!(bytes.len(), header.len() + 40 * 24 * 3);
    }

    #[test]
    fn svg_has_one_rect_per_cell_plus_background() {
        let s = svg(&glider_grid(), 12);
        assert!(s.starts_with("<svg"));
        assert_eq!(s.matches("<rect").count(), 6); // background + 5 cells
        assert!(s.trim_end().ends_with("</svg>"));
    }

    #[test]
    fn svg_small_scales_still_draw_visible_cells() {
        for scale in [1, 2, 3] {
            let s = svg(&glider_grid(), scale);
            assert!(!s.contains("width=\"0\""), "scale {scale}: {s}");
            assert!(!s.contains("height=\"0\""), "scale {scale}: {s}");
            assert_eq!(s.matches("<rect").count(), 6);
        }
    }

    #[test]
    fn ansi_frame_resets_and_sizes() {
        let s = ansi_frame(&glider_grid());
        assert!(s.contains("\x1b[0m"));
        assert_eq!(s.matches("\r\n").count(), 6);
    }

    #[test]
    fn age_colours_are_distinct() {
        let colours: Vec<_> = [0, 1, 2, 4, 8, 20].iter().map(|&a| age_colour(a)).collect();
        let mut dedup = colours.clone();
        dedup.dedup();
        assert_eq!(colours.len(), dedup.len());
    }
}
