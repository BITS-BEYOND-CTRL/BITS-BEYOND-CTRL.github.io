//! Ferris Life — Conway's Game of Life in pure Rust, zero dependencies.
//!
//! Run with no arguments for the animated terminal UI; use flags for
//! headless runs (ASCII / PPM / SVG output, statistics, cycle detection).

mod life;
mod patterns;
mod render;

use life::Life;
use std::collections::HashMap;
use std::io::{IsTerminal, Read, Write};
use std::sync::mpsc;
use std::time::{Duration, Instant};

const VERSION: &str = env!("CARGO_PKG_VERSION");

#[derive(Debug, Clone)]
struct Options {
    width: Option<usize>,
    height: Option<usize>,
    pattern: String,
    file: Option<String>,
    seed: u64,
    density: f64,
    generations: Option<u64>,
    fps: f64,
    wrap: bool,
    ascii: bool,
    out: Option<String>,
    svg: Option<String>,
    scale: usize,
}

impl Default for Options {
    fn default() -> Self {
        Options {
            width: None,
            height: None,
            pattern: "glider-gun".to_string(),
            file: None,
            seed: 42,
            density: 0.22,
            generations: None,
            fps: 12.0,
            wrap: true,
            ascii: false,
            out: None,
            svg: None,
            scale: 8,
        }
    }
}

const USAGE: &str = "\
Ferris Life — Conway's Game of Life in pure Rust (zero dependencies)

USAGE:
    game-of-life [OPTIONS]

With no options it opens the animated terminal UI (keys below).
Headless options (--generations / --ascii / --out / --svg) run without a TTY.

OPTIONS:
    --pattern NAME     glider, blinker, toad, beacon, lwss, pulsar,
                       r-pentomino, acorn, glider-gun, soup  [glider-gun]
    --file PATH        Load a pattern file (.rle or .cells)
    --width N          Grid width  (default: terminal, or 80 headless)
    --height N         Grid height (default: terminal, or 40 headless)
    --seed N           Soup seed [42]
    --density F        Soup density 0..1 [0.22]
    --generations N    Run N generations headless, print statistics
    --fps F            Animation speed, generations per second [12]
    --walls            Dead borders instead of wrap-around (torus)
    --ascii            Print the final grid as ASCII
    --out PATH         Write final grid as binary PPM (P6)
    --svg PATH         Write final grid as SVG
    --scale N          Pixels per cell for --out/--svg [8]
    --self-test        Run the built-in test suite and exit
    --help             Show this help
    --version          Show version

TERMINAL KEYS:
    Space pause/resume   N step once      R random soup
    1-9   load pattern   +/- speed        W toggle wrap/walls
    C     clear          Q / Esc quit
";

fn parse_args(args: &[String]) -> Result<Option<Options>, String> {
    let mut opts = Options::default();
    let mut i = 0;
    while i < args.len() {
        let arg = &args[i];
        let (flag, inline) = match arg.split_once('=') {
            Some((f, v)) => (f, Some(v.to_string())),
            None => (arg.as_str(), None),
        };
        let mut value = |opts_name: &str| -> Result<String, String> {
            if let Some(v) = &inline {
                return Ok(v.clone());
            }
            i += 1;
            args.get(i)
                .cloned()
                .ok_or_else(|| format!("missing value for {opts_name}"))
        };
        let no_value = |flag: &str| -> Result<(), String> {
            if inline.is_some() {
                Err(format!("{flag} does not take a value"))
            } else {
                Ok(())
            }
        };
        match flag {
            "--help" | "-h" => {
                no_value(flag)?;
                print!("{USAGE}");
                return Ok(None);
            }
            "--version" => {
                no_value(flag)?;
                println!("game-of-life {VERSION}");
                return Ok(None);
            }
            "--self-test" => {
                no_value(flag)?;
                return Err("__self_test__".to_string());
            }
            "--pattern" => opts.pattern = value("--pattern")?,
            "--file" => opts.file = Some(value("--file")?),
            "--width" => {
                opts.width = Some(parse_num(&value("--width")?, "--width")?);
            }
            "--height" => {
                opts.height = Some(parse_num(&value("--height")?, "--height")?);
            }
            "--seed" => opts.seed = parse_num(&value("--seed")?, "--seed")?,
            "--density" => {
                opts.density = parse_num(&value("--density")?, "--density")?;
                if !(0.0..=1.0).contains(&opts.density) {
                    return Err("--density must be between 0 and 1".to_string());
                }
            }
            "--generations" => {
                opts.generations = Some(parse_num(&value("--generations")?, "--generations")?);
            }
            "--fps" => {
                opts.fps = parse_num(&value("--fps")?, "--fps")?;
                if !opts.fps.is_finite() || opts.fps <= 0.0 || opts.fps > 240.0 {
                    return Err("--fps must be in (0, 240]".to_string());
                }
            }
            "--scale" => {
                opts.scale = parse_num(&value("--scale")?, "--scale")?;
                if opts.scale == 0 {
                    return Err("--scale must be at least 1".to_string());
                }
            }
            "--out" => opts.out = Some(value("--out")?),
            "--svg" => opts.svg = Some(value("--svg")?),
            "--walls" => {
                no_value(flag)?;
                opts.wrap = false;
            }
            "--ascii" => {
                no_value(flag)?;
                opts.ascii = true;
            }
            other => return Err(format!("unknown option: {other} (try --help)")),
        }
        i += 1;
    }
    if opts.width == Some(0) || opts.height == Some(0) {
        return Err("--width/--height must be at least 1".to_string());
    }
    Ok(Some(opts))
}

fn parse_num<T: std::str::FromStr>(s: &str, flag: &str) -> Result<T, String> {
    s.parse::<T>()
        .map_err(|_| format!("invalid value for {flag}: {s:?}"))
}

fn build_grid(opts: &Options, width: usize, height: usize) -> Result<Life, String> {
    let mut grid = Life::new(width, height, opts.wrap);
    if let Some(path) = &opts.file {
        let cells = patterns::load_file(path)?;
        let (ox, oy) = patterns::centered_offset(&cells, width, height);
        grid.place(&cells, ox, oy);
    } else if opts.pattern.eq_ignore_ascii_case("soup") {
        grid.soup(opts.seed, opts.density);
    } else {
        let pattern = patterns::builtin(&opts.pattern).ok_or_else(|| {
            format!(
                "unknown pattern {:?} (try: {}, soup)",
                opts.pattern,
                patterns::NAMES.join(", ")
            )
        })?;
        let (ox, oy) = patterns::centered_offset(&pattern.cells, width, height);
        grid.place(&pattern.cells, ox, oy);
    }
    Ok(grid)
}

/// Write an output file, creating its parent directory when needed so
/// paths like `--out out/life.ppm` work out of the box.
fn write_output(path: &str, bytes: &[u8]) -> Result<(), String> {
    if let Some(parent) = std::path::Path::new(path).parent() {
        if !parent.as_os_str().is_empty() {
            std::fs::create_dir_all(parent)
                .map_err(|e| format!("cannot create {}: {e}", parent.display()))?;
        }
    }
    std::fs::write(path, bytes).map_err(|e| format!("cannot write {path}: {e}"))
}

fn headless(opts: &Options) -> Result<(), String> {
    let width = opts.width.unwrap_or(80);
    let height = opts.height.unwrap_or(40);
    let mut grid = build_grid(opts, width, height)?;
    let generations = opts.generations.unwrap_or(0);

    // Cycle detection over exact states (still life = period 1, etc.).
    let mut seen: HashMap<Vec<bool>, u64> = HashMap::new();
    let mut cycle: Option<(u64, u64)> = None; // (start generation, period)
    let mut peak = grid.population();
    seen.insert(grid.state(), 0);
    for _ in 0..generations {
        grid.step();
        peak = peak.max(grid.population());
        if cycle.is_none() {
            if let Some(&first) = seen.get(&grid.state()) {
                cycle = Some((first, grid.generation - first));
            } else {
                seen.insert(grid.state(), grid.generation);
            }
        }
        if grid.population() == 0 {
            break;
        }
    }

    if opts.ascii {
        print!("{}", render::ascii(&grid));
    }
    if let Some(path) = &opts.out {
        write_output(path, &render::ppm(&grid, opts.scale))?;
    }
    if let Some(path) = &opts.svg {
        write_output(path, render::svg(&grid, opts.scale).as_bytes())?;
    }

    // Stats go to stderr when --ascii owns stdout, so piping the frame
    // to a file stays clean.
    let stats = |line: String| {
        if opts.ascii {
            eprintln!("{line}");
        } else {
            println!("{line}");
        }
    };
    let label = opts.file.as_deref().unwrap_or(&opts.pattern);
    stats(format!(
        "{label}: {}x{} grid ({}), generation {}, population {} (peak {})",
        width,
        height,
        if opts.wrap { "wrap" } else { "walls" },
        grid.generation,
        grid.population(),
        peak
    ));
    match cycle {
        Some((start, 1)) => stats(format!("stable: still life reached at generation {start}")),
        Some((start, period)) => {
            stats(format!("cycle: period {period} oscillator from generation {start}"))
        }
        None if grid.population() == 0 => {
            stats(format!("extinct at generation {}", grid.generation))
        }
        None => stats(format!("no cycle detected within {} generations", grid.generation)),
    }
    Ok(())
}

/// Terminal size via `stty size` (unix), falling back to 80×24.
fn terminal_size() -> (usize, usize) {
    if let Ok(out) = std::process::Command::new("stty")
        .arg("size")
        .stdin(std::process::Stdio::inherit())
        .output()
    {
        let text = String::from_utf8_lossy(&out.stdout);
        let mut parts = text.split_whitespace();
        if let (Some(rows), Some(cols)) = (parts.next(), parts.next()) {
            if let (Ok(r), Ok(c)) = (rows.parse::<usize>(), cols.parse::<usize>()) {
                if r > 4 && c > 10 {
                    return (c, r);
                }
            }
        }
    }
    (80, 24)
}

/// Puts the terminal into raw mode with `stty` (unix) and restores on drop.
/// On failure / non-unix it is a no-op and the animation simply auto-runs.
struct RawMode {
    saved: Option<String>,
}

impl RawMode {
    fn enable() -> Self {
        let saved = std::process::Command::new("stty")
            .arg("-g")
            .stdin(std::process::Stdio::inherit())
            .output()
            .ok()
            .filter(|o| o.status.success())
            .map(|o| String::from_utf8_lossy(&o.stdout).trim().to_string());
        if saved.is_some() {
            let _ = std::process::Command::new("stty")
                .args(["raw", "-echo"])
                .stdin(std::process::Stdio::inherit())
                .status();
        }
        RawMode { saved }
    }
}

impl Drop for RawMode {
    fn drop(&mut self) {
        if let Some(saved) = &self.saved {
            let _ = std::process::Command::new("stty")
                .arg(saved)
                .stdin(std::process::Stdio::inherit())
                .status();
        }
    }
}

fn interactive(opts: &Options) -> Result<(), String> {
    let (cols, rows) = terminal_size();
    let width = opts.width.unwrap_or((cols / 2).max(10));
    let height = opts.height.unwrap_or(rows.saturating_sub(3).max(5));
    let mut grid = build_grid(opts, width, height)?;
    let mut fps = opts.fps;
    let mut paused = false;
    let mut seed = opts.seed;

    let _raw = RawMode::enable();
    let (tx, rx) = mpsc::channel::<u8>();
    std::thread::spawn(move || {
        let mut stdin = std::io::stdin().lock();
        let mut buf = [0u8; 1];
        while stdin.read(&mut buf).map(|n| n == 1).unwrap_or(false) {
            if tx.send(buf[0]).is_err() {
                break;
            }
        }
    });

    let mut stdout = std::io::stdout().lock();
    write!(stdout, "\x1b[?25l\x1b[2J").ok(); // hide cursor, clear
    let mut last_step = Instant::now();
    'outer: loop {
        // Drain pending keys.
        while let Ok(key) = rx.try_recv() {
            match key {
                b'q' | b'Q' | 3 => break 'outer, // q or Ctrl-C
                27 => {
                    // Bare Esc quits; escape sequences (arrows etc.) are ignored.
                    std::thread::sleep(Duration::from_millis(10));
                    if rx.try_recv().is_err() {
                        break 'outer;
                    }
                    while rx.try_recv().is_ok() {}
                }
                b' ' | b'p' | b'P' => paused = !paused,
                b'n' | b'N' => {
                    grid.step();
                }
                b'r' | b'R' => {
                    seed = seed.wrapping_add(1);
                    grid.soup(seed, opts.density);
                }
                b'c' | b'C' => grid.clear(),
                b'w' | b'W' => grid.wrap = !grid.wrap,
                b'+' | b'=' => fps = (fps * 1.5).min(240.0),
                b'-' | b'_' => fps = (fps / 1.5).max(0.5),
                b'1'..=b'9' => {
                    if let Some(name) = patterns::NAMES.get((key - b'1') as usize) {
                        if let Some(p) = patterns::builtin(name) {
                            grid.clear();
                            let (ox, oy) =
                                patterns::centered_offset(&p.cells, width, height);
                            grid.place(&p.cells, ox, oy);
                        }
                    }
                }
                _ => {}
            }
        }

        if !paused && last_step.elapsed() >= Duration::from_secs_f64(1.0 / fps) {
            grid.step();
            last_step = Instant::now();
        }

        let header = format!(
            "Ferris Life  gen {}  pop {}  {:.0} fps  {}{}   [space]pause [n]step [r]soup [1-9]pattern [+/-]speed [w]{} [q]quit",
            grid.generation,
            grid.population(),
            fps,
            if paused { "PAUSED  " } else { "" },
            if grid.wrap { "wrap" } else { "walls" },
            if grid.wrap { "walls" } else { "wrap" },
        );
        let mut frame = String::from("\x1b[H");
        frame.push_str(&format!(
            "\x1b[38;2;255;170;60m{}\x1b[0m\x1b[K\r\n",
            truncate(&header, cols)
        ));
        frame.push_str(&render::ansi_frame(&grid));
        write!(stdout, "{frame}").ok();
        stdout.flush().ok();
        std::thread::sleep(Duration::from_millis(16));
    }
    write!(stdout, "\x1b[?25h\x1b[0m\r\n").ok(); // show cursor again
    stdout.flush().ok();
    Ok(())
}

fn truncate(s: &str, max: usize) -> String {
    s.chars().take(max).collect()
}

fn self_test() -> i32 {
    // The full suite lives in `cargo test`; this mirrors the key checks so
    // CI and users can verify a built binary without the test harness.
    let mut checks = 0;
    let mut check = |cond: bool, name: &str| {
        checks += 1;
        if !cond {
            println!("FAIL: {name}");
            std::process::exit(1);
        }
    };

    let mut blinker = Life::new(20, 20, false);
    blinker.place(&patterns::builtin("blinker").unwrap().cells, 9, 10);
    let start = blinker.state();
    blinker.step_n(2);
    check(blinker.state() == start, "blinker period 2");

    let mut glider = Life::new(30, 30, false);
    glider.place(&patterns::builtin("glider").unwrap().cells, 5, 5);
    glider.step_n(4);
    let mut expect = Life::new(30, 30, false);
    expect.place(&patterns::builtin("glider").unwrap().cells, 6, 6);
    check(glider.state() == expect.state(), "glider translates");

    let mut gun = Life::new(80, 40, true);
    let gun_cells = patterns::builtin("glider-gun").unwrap().cells;
    let (ox, oy) = patterns::centered_offset(&gun_cells, 80, 40);
    gun.place(&gun_cells, ox, oy);
    let before = gun.population();
    gun.step_n(60);
    check(gun.population() > before, "glider gun grows population");

    check(
        patterns::parse_rle("x = 3, y = 3\nbob$2bo$3o!").unwrap().len() == 5,
        "RLE glider parses",
    );
    check(
        patterns::parse_cells(".O.\n..O\nOOO\n").unwrap().len() == 5,
        ".cells glider parses",
    );

    let mut soup = Life::new(40, 30, true);
    soup.soup(42, 0.3);
    let pop = soup.population();
    check(pop > 200 && pop < 600, "soup density sane");
    soup.step_n(10);
    check(soup.generation == 10, "generation counter");

    let ppm = render::ppm(&glider, 2);
    check(ppm.starts_with(b"P6\n60 60\n255\n"), "PPM header");
    check(render::svg(&glider, 8).contains("<rect"), "SVG renders");
    check(render::ascii(&glider).matches('#').count() == 5, "ASCII renders");

    println!("self-test: {checks}/{checks} checks passed");
    0
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let opts = match parse_args(&args) {
        Ok(Some(opts)) => opts,
        Ok(None) => return,
        Err(e) if e == "__self_test__" => std::process::exit(self_test()),
        Err(e) => {
            eprintln!("error: {e}");
            std::process::exit(2);
        }
    };

    let headless_mode = opts.generations.is_some()
        || opts.ascii
        || opts.out.is_some()
        || opts.svg.is_some()
        || !std::io::stdout().is_terminal();
    let result = if headless_mode {
        headless(&opts)
    } else {
        interactive(&opts)
    };
    if let Err(e) = result {
        eprintln!("error: {e}");
        std::process::exit(1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn args(v: &[&str]) -> Vec<String> {
        v.iter().map(|s| s.to_string()).collect()
    }

    #[test]
    fn defaults_are_sane() {
        let opts = parse_args(&[]).unwrap().unwrap();
        assert_eq!(opts.pattern, "glider-gun");
        assert!(opts.wrap);
    }

    #[test]
    fn flag_forms_and_values() {
        let opts = parse_args(&args(&[
            "--pattern=soup",
            "--seed",
            "7",
            "--generations=10",
            "--walls",
            "--ascii",
        ]))
        .unwrap()
        .unwrap();
        assert_eq!(opts.pattern, "soup");
        assert_eq!(opts.seed, 7);
        assert_eq!(opts.generations, Some(10));
        assert!(!opts.wrap && opts.ascii);
    }

    #[test]
    fn bad_flags_are_rejected() {
        assert!(parse_args(&args(&["--nope"])).is_err());
        assert!(parse_args(&args(&["--seed"])).is_err()); // missing value
        assert!(parse_args(&args(&["--ascii=true"])).is_err()); // value-less flag
        assert!(parse_args(&args(&["--density", "2"])).is_err());
        assert!(parse_args(&args(&["--width", "0"])).is_err());
        assert!(parse_args(&args(&["--fps", "-3"])).is_err());
        assert!(parse_args(&args(&["--fps", "NaN"])).is_err());
        assert!(parse_args(&args(&["--fps", "inf"])).is_err());
        assert!(parse_args(&args(&["--fps=-inf"])).is_err());
    }

    #[test]
    fn write_output_creates_parent_dirs() {
        let dir = std::env::temp_dir().join(format!(
            "ferris-life-test-{}",
            std::process::id()
        ));
        let path = dir.join("nested").join("life.ppm");
        write_output(path.to_str().unwrap(), b"P6").unwrap();
        assert_eq!(std::fs::read(&path).unwrap(), b"P6");
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn unknown_pattern_errors() {
        let opts = parse_args(&args(&["--pattern", "nope"])).unwrap().unwrap();
        assert!(build_grid(&opts, 20, 20).is_err());
    }

    #[test]
    fn gun_grows_over_time() {
        let opts = Options::default();
        let mut grid = build_grid(&opts, 80, 40).unwrap();
        let before = grid.population();
        grid.step_n(90);
        assert!(grid.population() > before);
    }
}
