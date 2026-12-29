//! Core Game of Life engine: grid, rules, ageing, seeded soup, cycle hash.

/// Deterministic xorshift64* RNG — same seed, same soup, every run.
pub struct Rng(u64);

impl Rng {
    pub fn new(seed: u64) -> Self {
        // Avoid the all-zero fixed point.
        Rng(if seed == 0 { 0x9E37_79B9_7F4A_7C15 } else { seed })
    }
    pub fn next_u64(&mut self) -> u64 {
        let mut x = self.0;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        self.0 = x;
        x.wrapping_mul(0x2545_F491_4F6C_DD1D)
    }
    /// Uniform in [0, 1).
    pub fn next_f64(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 / (1u64 << 53) as f64
    }
}

pub struct Life {
    pub width: usize,
    pub height: usize,
    cells: Vec<bool>,
    ages: Vec<u32>,
    pub generation: u64,
    pub wrap: bool,
}

impl Life {
    pub fn new(width: usize, height: usize, wrap: bool) -> Self {
        let width = width.max(1);
        let height = height.max(1);
        Life {
            width,
            height,
            cells: vec![false; width * height],
            ages: vec![0; width * height],
            generation: 0,
            wrap,
        }
    }

    fn idx(&self, x: usize, y: usize) -> usize {
        y * self.width + x
    }

    pub fn alive(&self, x: usize, y: usize) -> bool {
        x < self.width && y < self.height && self.cells[self.idx(x, y)]
    }

    pub fn age(&self, x: usize, y: usize) -> u32 {
        if x < self.width && y < self.height {
            self.ages[self.idx(x, y)]
        } else {
            0
        }
    }

    pub fn set(&mut self, x: i64, y: i64, alive: bool) {
        let (x, y) = if self.wrap {
            (
                x.rem_euclid(self.width as i64) as usize,
                y.rem_euclid(self.height as i64) as usize,
            )
        } else if x >= 0 && y >= 0 && (x as usize) < self.width && (y as usize) < self.height {
            (x as usize, y as usize)
        } else {
            return;
        };
        let i = self.idx(x, y);
        self.cells[i] = alive;
        self.ages[i] = if alive { self.ages[i].max(1) } else { 0 };
    }

    pub fn clear(&mut self) {
        self.cells.iter_mut().for_each(|c| *c = false);
        self.ages.iter_mut().for_each(|a| *a = 0);
        self.generation = 0;
    }

    pub fn population(&self) -> usize {
        self.cells.iter().filter(|&&c| c).count()
    }

    /// Place pattern cells (offsets) centred at (cx, cy).
    pub fn place(&mut self, cells: &[(i64, i64)], cx: i64, cy: i64) {
        for &(dx, dy) in cells {
            self.set(cx + dx, cy + dy, true);
        }
    }

    /// Fill with a deterministic random soup. `density` is clamped to 0..=1.
    pub fn soup(&mut self, seed: u64, density: f64) {
        let density = density.clamp(0.0, 1.0);
        let mut rng = Rng::new(seed);
        for i in 0..self.cells.len() {
            self.cells[i] = rng.next_f64() < density;
            self.ages[i] = if self.cells[i] { 1 } else { 0 };
        }
        self.generation = 0;
    }

    fn neighbours(&self, x: usize, y: usize) -> u32 {
        let mut n = 0;
        for dy in -1i64..=1 {
            for dx in -1i64..=1 {
                if dx == 0 && dy == 0 {
                    continue;
                }
                let (nx, ny) = (x as i64 + dx, y as i64 + dy);
                let inside = if self.wrap {
                    Some((
                        nx.rem_euclid(self.width as i64) as usize,
                        ny.rem_euclid(self.height as i64) as usize,
                    ))
                } else if nx >= 0
                    && ny >= 0
                    && (nx as usize) < self.width
                    && (ny as usize) < self.height
                {
                    Some((nx as usize, ny as usize))
                } else {
                    None
                };
                if let Some((nx, ny)) = inside {
                    // On tiny wrapped grids the same cell can be reached via
                    // several offsets; count each offset, as toroidal Life does.
                    if self.cells[self.idx(nx, ny)] {
                        n += 1;
                    }
                }
            }
        }
        n
    }

    /// Advance one generation (B3/S23). Survivors age by one; newborns are 1.
    pub fn step(&mut self) {
        let mut next = vec![false; self.cells.len()];
        let mut next_ages = vec![0u32; self.ages.len()];
        for y in 0..self.height {
            for x in 0..self.width {
                let i = self.idx(x, y);
                let n = self.neighbours(x, y);
                let alive_next = if self.cells[i] {
                    n == 2 || n == 3
                } else {
                    n == 3
                };
                next[i] = alive_next;
                if alive_next {
                    next_ages[i] = if self.cells[i] {
                        self.ages[i].saturating_add(1)
                    } else {
                        1
                    };
                }
            }
        }
        self.cells = next;
        self.ages = next_ages;
        self.generation += 1;
    }

    pub fn step_n(&mut self, n: u64) {
        for _ in 0..n {
            self.step();
        }
    }

    /// Exact state snapshot, for cycle detection.
    pub fn state(&self) -> Vec<bool> {
        self.cells.clone()
    }

    /// FNV-1a hash of the live/dead state (ages ignored).
    #[allow(dead_code)] // public API, exercised by tests
    pub fn state_hash(&self) -> u64 {
        let mut h: u64 = 0xcbf2_9ce4_8422_2325;
        for &c in &self.cells {
            h ^= c as u64;
            h = h.wrapping_mul(0x0000_0100_0000_01b3);
        }
        h
    }

    /// Live cell coordinates, row-major.
    pub fn live_cells(&self) -> Vec<(usize, usize)> {
        let mut out = Vec::new();
        for y in 0..self.height {
            for x in 0..self.width {
                if self.cells[self.idx(x, y)] {
                    out.push((x, y));
                }
            }
        }
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn grid_with(cells: &[(i64, i64)], wrap: bool) -> Life {
        let mut g = Life::new(20, 20, wrap);
        g.place(cells, 10, 10);
        g
    }

    #[test]
    fn block_is_stable() {
        let mut g = grid_with(&[(0, 0), (1, 0), (0, 1), (1, 1)], false);
        let before = g.state();
        g.step_n(5);
        assert_eq!(g.state(), before);
        assert_eq!(g.population(), 4);
    }

    #[test]
    fn blinker_has_period_two() {
        let mut g = grid_with(&[(-1, 0), (0, 0), (1, 0)], false);
        let before = g.state();
        g.step();
        assert_ne!(g.state(), before);
        assert_eq!(g.population(), 3);
        g.step();
        assert_eq!(g.state(), before);
    }

    #[test]
    fn glider_translates_diagonally() {
        let glider = [(1, 0), (2, 1), (0, 2), (1, 2), (2, 2)];
        let mut g = Life::new(30, 30, false);
        g.place(&glider, 5, 5);
        g.step_n(4);
        let mut expect = Life::new(30, 30, false);
        expect.place(&glider, 6, 6);
        assert_eq!(g.state(), expect.state());
    }

    #[test]
    fn lone_cell_dies_and_empty_stays_empty() {
        let mut g = grid_with(&[(0, 0)], false);
        g.step();
        assert_eq!(g.population(), 0);
        g.step_n(3);
        assert_eq!(g.population(), 0);
    }

    #[test]
    fn wrap_lets_blinker_cross_the_edge() {
        let mut g = Life::new(10, 10, true);
        g.place(&[(-1, 0), (0, 0), (1, 0)], 0, 5); // wraps to x=9,0,1
        assert!(g.alive(9, 5) && g.alive(0, 5) && g.alive(1, 5));
        g.step();
        assert_eq!(g.population(), 3);
        assert!(g.alive(0, 4) && g.alive(0, 5) && g.alive(0, 6));
    }

    #[test]
    fn walls_clip_instead_of_wrapping() {
        let mut g = Life::new(10, 10, false);
        g.place(&[(-1, 0), (0, 0), (1, 0)], 0, 5);
        assert_eq!(g.population(), 2);
        assert!(!g.alive(9, 5));
    }

    #[test]
    fn soup_is_deterministic_per_seed() {
        let mut a = Life::new(40, 30, true);
        let mut b = Life::new(40, 30, true);
        a.soup(42, 0.3);
        b.soup(42, 0.3);
        assert_eq!(a.state(), b.state());
        assert!(a.population() > 200 && a.population() < 600);
        b.soup(43, 0.3);
        assert_ne!(a.state(), b.state());
    }

    #[test]
    fn soup_density_extremes() {
        let mut g = Life::new(10, 10, true);
        g.soup(1, 0.0);
        assert_eq!(g.population(), 0);
        g.soup(1, 1.0);
        assert_eq!(g.population(), 100);
        g.soup(1, 5.0); // clamped
        assert_eq!(g.population(), 100);
    }

    #[test]
    fn survivors_age_newborns_start_at_one() {
        let mut g = grid_with(&[(-1, 0), (0, 0), (1, 0)], false);
        g.step(); // vertical blinker centred 10,10
        assert_eq!(g.age(10, 10), 2);
        assert_eq!(g.age(10, 9), 1);
        assert_eq!(g.age(10, 11), 1);
    }

    #[test]
    fn hash_repeats_with_oscillator() {
        let mut g = grid_with(&[(-1, 0), (0, 0), (1, 0)], false);
        let h0 = g.state_hash();
        g.step();
        assert_ne!(g.state_hash(), h0);
        g.step();
        assert_eq!(g.state_hash(), h0);
    }
}
