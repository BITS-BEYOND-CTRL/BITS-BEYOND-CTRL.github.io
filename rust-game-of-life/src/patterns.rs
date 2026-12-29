//! Classic patterns plus RLE and plaintext (.cells) loaders.

/// A named pattern: live-cell offsets relative to its top-left corner.
pub struct Pattern {
    #[allow(dead_code)] // public API, shown in docs/tests
    pub name: &'static str,
    pub cells: Vec<(i64, i64)>,
}

fn from_rows(rows: &[&str]) -> Vec<(i64, i64)> {
    let mut cells = Vec::new();
    for (y, row) in rows.iter().enumerate() {
        for (x, ch) in row.chars().enumerate() {
            if ch == 'O' || ch == '#' || ch == '*' {
                cells.push((x as i64, y as i64));
            }
        }
    }
    cells
}

/// All built-in patterns, in menu order (keys 1–9 in the terminal UI).
pub fn builtin(name: &str) -> Option<Pattern> {
    let rows: &[&str] = match name.to_ascii_lowercase().as_str() {
        "glider" => &[".O.", "..O", "OOO"],
        "blinker" => &["OOO"],
        "toad" => &[".OOO", "OOO."],
        "beacon" => &["OO..", "OO..", "..OO", "..OO"],
        "lwss" | "spaceship" => &[".O..O", "O....", "O...O", "OOOO."],
        "pulsar" => &[
            "..OOO...OOO..",
            ".............",
            "O....O.O....O",
            "O....O.O....O",
            "O....O.O....O",
            "..OOO...OOO..",
            ".............",
            "..OOO...OOO..",
            "O....O.O....O",
            "O....O.O....O",
            "O....O.O....O",
            ".............",
            "..OOO...OOO..",
        ],
        "r-pentomino" | "rpentomino" => &[".OO", "OO.", ".O."],
        "acorn" => &[".O.....", "...O...", "OO..OOO"],
        "diehard" => &["......O.", "OO......", ".O...OOO"],
        "gun" | "glider-gun" | "gosper" => &[
            "........................O...........",
            "......................O.O...........",
            "............OO......OO............OO",
            "...........O...O....OO............OO",
            "OO........O.....O...OO..............",
            "OO........O...O.OO....O.O..........",
            "..........O.....O.......O..........",
            "...........O...O....................",
            "............OO......................",
        ],
        _ => return None,
    };
    Some(Pattern {
        name: match name.to_ascii_lowercase().as_str() {
            "lwss" | "spaceship" => "lwss",
            "r-pentomino" | "rpentomino" => "r-pentomino",
            "gun" | "glider-gun" | "gosper" => "glider-gun",
            other => match other {
                "glider" => "glider",
                "blinker" => "blinker",
                "toad" => "toad",
                "beacon" => "beacon",
                "pulsar" => "pulsar",
                "acorn" => "acorn",
                _ => "diehard",
            },
        },
        cells: from_rows(rows),
    })
}

pub const NAMES: &[&str] = &[
    "glider",
    "blinker",
    "toad",
    "beacon",
    "lwss",
    "pulsar",
    "r-pentomino",
    "acorn",
    "glider-gun",
];

/// Parse Run-Length Encoded Life pattern text (the format used by LifeWiki).
/// Header lines (`x = .., y = ..`) and `#` comments are skipped; the body
/// uses run counts with `b` (dead), `o` (alive), `$` (next row) and `!` (end).
pub fn parse_rle(text: &str) -> Result<Vec<(i64, i64)>, String> {
    let mut cells = Vec::new();
    let (mut x, mut y) = (0i64, 0i64);
    let mut run: Option<i64> = None;
    for line in text.lines() {
        let line = line.trim();
        if line.starts_with('#') || line.starts_with("x =") || line.starts_with("x=") {
            continue;
        }
        for ch in line.chars() {
            match ch {
                '0'..='9' => {
                    run = Some(run.unwrap_or(0) * 10 + (ch as i64 - '0' as i64));
                }
                'b' | 'B' => {
                    x += run.take().unwrap_or(1);
                }
                'o' | 'O' => {
                    let n = run.take().unwrap_or(1);
                    for i in 0..n {
                        cells.push((x + i, y));
                    }
                    x += n;
                }
                '$' => {
                    y += run.take().unwrap_or(1);
                    x = 0;
                }
                '!' => {
                    return if cells.is_empty() {
                        Err("no live cells found in RLE".to_string())
                    } else {
                        Ok(cells)
                    }
                }
                c if c.is_whitespace() => {}
                c => return Err(format!("unexpected character {c:?} in RLE body")),
            }
        }
    }
    if cells.is_empty() {
        Err("no live cells found in RLE".to_string())
    } else {
        Ok(cells)
    }
}

/// Parse plaintext `.cells` format: `!` comments, `O` alive, `.` dead.
pub fn parse_cells(text: &str) -> Result<Vec<(i64, i64)>, String> {
    let mut cells = Vec::new();
    let mut y = 0i64;
    for line in text.lines() {
        if line.starts_with('!') {
            continue;
        }
        for (x, ch) in line.chars().enumerate() {
            match ch {
                'O' | 'o' | '#' | '*' => cells.push((x as i64, y)),
                '.' | ' ' => {}
                c => return Err(format!("unexpected character {c:?} in .cells file")),
            }
        }
        y += 1;
    }
    if cells.is_empty() {
        Err("no live cells found in .cells file".to_string())
    } else {
        Ok(cells)
    }
}

/// Load a pattern file, choosing the parser by extension (`.rle` vs `.cells`),
/// falling back to sniffing the content.
pub fn load_file(path: &str) -> Result<Vec<(i64, i64)>, String> {
    let text = std::fs::read_to_string(path)
        .map_err(|e| format!("cannot read {path}: {e}"))?;
    let lower = path.to_ascii_lowercase();
    if lower.ends_with(".rle") {
        parse_rle(&text)
    } else if lower.ends_with(".cells") {
        parse_cells(&text)
    } else if text.contains('!') && text.lines().any(|l| l.trim_start().starts_with('x')) {
        parse_rle(&text)
    } else {
        parse_cells(&text)
    }
}

/// Bounding box (width, height) of a cell set; (0, 0) when empty.
pub fn bounds(cells: &[(i64, i64)]) -> (i64, i64) {
    if cells.is_empty() {
        return (0, 0);
    }
    let max_x = cells.iter().map(|c| c.0).max().unwrap();
    let max_y = cells.iter().map(|c| c.1).max().unwrap();
    let min_x = cells.iter().map(|c| c.0).min().unwrap();
    let min_y = cells.iter().map(|c| c.1).min().unwrap();
    (max_x - min_x + 1, max_y - min_y + 1)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_builtin_loads_with_cells() {
        for name in NAMES {
            let p = builtin(name).unwrap_or_else(|| panic!("missing {name}"));
            assert!(!p.cells.is_empty(), "{name} is empty");
        }
        assert!(builtin("nonsense").is_none());
    }

    #[test]
    fn known_populations() {
        assert_eq!(builtin("glider").unwrap().cells.len(), 5);
        assert_eq!(builtin("pulsar").unwrap().cells.len(), 48);
        assert_eq!(builtin("glider-gun").unwrap().cells.len(), 36);
        assert_eq!(builtin("lwss").unwrap().cells.len(), 9);
    }

    #[test]
    fn rle_glider() {
        let cells = parse_rle("#N Glider\nx = 3, y = 3, rule = B3/S23\nbob$2bo$3o!").unwrap();
        assert_eq!(cells.len(), 5);
        assert!(cells.contains(&(1, 0)) && cells.contains(&(0, 2)));
    }

    #[test]
    fn rle_run_counts_and_row_skips() {
        let cells = parse_rle("x = 10, y = 5\n3o2$5bo!").unwrap();
        assert_eq!(cells.len(), 4);
        assert!(cells.contains(&(5, 2)));
    }

    #[test]
    fn rle_rejects_garbage_and_empty() {
        assert!(parse_rle("x = 1, y = 1\nz!").is_err());
        assert!(parse_rle("x = 1, y = 1\nb!").is_err());
    }

    #[test]
    fn cells_format() {
        let cells = parse_cells("!Name: Glider\n.O.\n..O\nOOO\n").unwrap();
        assert_eq!(cells.len(), 5);
        assert!(parse_cells("...\n").is_err());
        assert!(parse_cells(".X.\n").is_err());
    }

    #[test]
    fn bounds_of_glider() {
        assert_eq!(bounds(&builtin("glider").unwrap().cells), (3, 3));
        assert_eq!(bounds(&[]), (0, 0));
    }
}
