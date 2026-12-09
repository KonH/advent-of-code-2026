//! Day 9: Peaceful Parlor. Every trace connects in exactly two of the four directions and connections are mutual, so
//! each side of each trace tile has an edge state: connected, not connected or unknown. Local rules (mirroring across
//! shared edges, and the degree rule "exactly two connections") are propagated with a work queue until stable; tiles
//! whose four sides are decided then have a known shape.

use std::collections::VecDeque;

const ALL: u8 = 0b1111;

/// Grid with a one-tile border of obstructions, stored flat (row-major, stride = width + 2).
/// `known` holds the port mask of tiles given in the input (bit 0 = N, 1 = E, 2 = S, 3 = W), 0 for '.'.
pub struct Board {
    pub height: usize,
    pub width: usize,
    pub stride: usize,
    pub obst: Vec<u8>,
    pub known: Vec<u8>,
}

/// The parsed puzzle input.
pub type Input = Board;

fn port_mask(ch: u8) -> u8 {
    match ch {
        b'|' => 0b0101,
        b'-' => 0b1010,
        b'F' => 0b0110,
        b'7' => 0b1100,
        b'L' => 0b0011,
        b'J' => 0b1001,
        _ => 0,
    }
}

/// Base print time of the shape with this port mask (0 if the mask is not a shape).
fn cost(mask: u8) -> i64 {
    match mask {
        0b0101 => 2,  // |
        0b1010 => 3,  // -
        0b0110 => 5,  // F
        0b1100 => 7,  // 7
        0b0011 => 11, // L
        0b1001 => 13, // J
        _ => 0,
    }
}

pub fn parse(text: &str) -> Input {
    let rows: Vec<&str> = text.lines().map(str::trim).filter(|l| !l.is_empty()).collect();
    let (height, width) = (rows.len(), rows[0].len());
    let stride = width + 2;
    let n = stride * (height + 2);
    let mut board = Board { height, width, stride, obst: vec![1; n], known: vec![0; n] };
    for (r, row) in rows.iter().enumerate() {
        for (c, &ch) in row.as_bytes().iter().enumerate() {
            if ch != b'#' {
                let i = (r + 1) * stride + c + 1;
                board.obst[i] = 0;
                board.known[i] = port_mask(ch);
            }
        }
    }
    board
}

/// Propagate the edge states; returns (yes, no) masks per padded cell.
pub fn deduce(b: &Board) -> (Vec<u8>, Vec<u8>) {
    let stride = b.stride as isize;
    let obst = &b.obst;
    let n = obst.len();
    let mut yes = vec![0u8; n];
    let mut no = vec![0u8; n];
    let dirs = [-stride, 1, stride, -1];
    let opp = [4u8, 8, 1, 2];
    let mut queue = VecDeque::new();
    let mut queued = vec![false; n];
    for i in 0..n {
        if obst[i] != 0 {
            continue;
        }
        let k = b.known[i];
        let mut blocked = 0u8;
        for d in 0..4 {
            if obst[(i as isize + dirs[d]) as usize] != 0 {
                blocked |= 1 << d;
            }
        }
        yes[i] = k;
        no[i] = blocked | if k != 0 { ALL ^ k } else { 0 };
        queue.push_back(i);
        queued[i] = true;
    }
    while let Some(i) = queue.pop_front() {
        queued[i] = false;
        let (mut y, mut m) = (yes[i], no[i]);
        for d in 0..4 {
            let j = (i as isize + dirs[d]) as usize;
            if obst[j] != 0 {
                continue;
            }
            let (bit, obit) = (1u8 << d, opp[d]);
            let mut changed = false;
            if y & bit != 0 && yes[j] & obit == 0 {
                yes[j] |= obit;
                changed = true;
            }
            if m & bit != 0 && no[j] & obit == 0 {
                no[j] |= obit;
                changed = true;
            }
            if changed && !queued[j] {
                queued[j] = true;
                queue.push_back(j);
            }
        }
        let poss = ALL & !m;
        if y != poss && poss.count_ones() == 2 {
            y = poss; // only two sides still possible: both connected
        }
        if m != ALL ^ y && y.count_ones() == 2 {
            m = ALL ^ y; // two connections known: the other sides are not
        }
        if y != yes[i] || m != no[i] {
            yes[i] = y;
            no[i] = m;
            if !queued[i] {
                queued[i] = true;
                queue.push_back(i);
            }
        }
    }
    (yes, no)
}

pub fn part1(b: &Input) -> i64 {
    let (yes, no) = deduce(b);
    let mut total = 0i64;
    for r in 0..b.height {
        let base = (r + 1) * b.stride + 1;
        for c in 0..b.width {
            let i = base + c;
            if b.obst[i] != 0 {
                continue;
            }
            if (yes[i] | no[i]) == ALL {
                total += cost(yes[i]) * (1 + r as i64 + 1000 * c as i64);
            }
        }
    }
    total
}



// ---------- Part 2: one single closed loop ----------
// Depth-first search over the edges left undecided by the local rules (fixed order, "connected" tried first).
// A union-find with undo rejects every connected edge that closes a cycle unless the cycle contains every trace tile.

const OPP: [usize; 4] = [2, 3, 0, 1];

#[derive(Clone, Copy)]
struct Cell {
    row: i64,
    col: i64,
    index: usize,
}

struct LoopSearch<'a> {
    b: &'a Board,
    dirs: [isize; 4],
    yes: Vec<u8>,
    no: Vec<u8>,
    queued: Vec<u8>,
    queue: Vec<usize>,
    head: usize,
    trail: Vec<(usize, u8, u8)>,
    uf_trail: Vec<(i64, i64)>, // (child, parent size); child < 0: redundant union
    parent: Vec<usize>,
    size: Vec<i64>,
    cells: Vec<Cell>,
}

#[inline]
fn pop4(x: u8) -> u32 {
    (x & 0b1111).count_ones()
}

impl<'a> LoopSearch<'a> {
    fn new(b: &'a Board) -> Self {
        let n = b.obst.len();
        let st = b.stride as isize;
        let mut cells = Vec::new();
        for r in 0..b.height {
            let base = (r + 1) * b.stride + 1;
            for c in 0..b.width {
                if b.obst[base + c] == 0 {
                    cells.push(Cell { row: r as i64, col: c as i64, index: base + c });
                }
            }
        }
        LoopSearch {
            b,
            dirs: [-st, 1, st, -1],
            yes: vec![0; n],
            no: vec![0; n],
            queued: vec![0; n],
            queue: Vec::new(),
            head: 0,
            trail: Vec::new(),
            uf_trail: Vec::new(),
            parent: (0..n).collect(),
            size: vec![1; n],
            cells,
        }
    }

    #[inline]
    fn nb(&self, i: usize, d: usize) -> usize {
        (i as isize + self.dirs[d]) as usize
    }

    fn push(&mut self, i: usize) {
        if self.b.obst[i] == 0 && self.queued[i] == 0 {
            self.queued[i] = 1;
            self.queue.push(i);
        }
    }

    fn find(&self, mut a: usize) -> usize {
        while self.parent[a] != a {
            a = self.parent[a];
        }
        a
    }

    fn union(&mut self, a: usize, b: usize) -> bool {
        let (mut a, mut b) = (self.find(a), self.find(b));
        if a == b {
            if self.size[a] != self.cells.len() as i64 {
                return false; // a closed loop that does not contain every trace
            }
            self.uf_trail.push((-1, -1));
            return true;
        }
        if self.size[a] < self.size[b] {
            std::mem::swap(&mut a, &mut b);
        }
        self.uf_trail.push((b as i64, self.size[a]));
        self.parent[b] = a;
        self.size[a] += self.size[b];
        true
    }

    /// Sets side d of cell i and the opposite side of its neighbour to 1 = connected / 2 = not connected.
    fn set_side(&mut self, i: usize, d: usize, value: u8) -> bool {
        let j = self.nb(i, d);
        let od = OPP[d];
        let newly = (self.yes[i] | self.no[i]) & (1 << d) == 0;
        for (cell, bd) in [(i, d), (j, od)] {
            let bit = 1u8 << bd;
            let (y, m) = (self.yes[cell], self.no[cell]);
            if (y | m) & bit != 0 {
                let have = if value == 1 { y } else { m };
                if have & bit != 0 {
                    continue;
                }
                return false;
            }
            self.trail.push((cell, y, m));
            if value == 1 {
                self.yes[cell] = y | bit;
            } else {
                self.no[cell] = m | bit;
            }
        }
        if value == 1 && newly && !self.union(i, j) {
            return false;
        }
        self.push(i);
        self.push(j);
        true
    }

    fn propagate(&mut self) -> bool {
        while self.head < self.queue.len() {
            let i = self.queue[self.head];
            self.head += 1;
            self.queued[i] = 0;
            for d in 0..4 {
                let j = self.nb(i, d);
                if self.b.obst[j] != 0 {
                    continue;
                }
                let (bit, obit) = (1u8 << d, 1u8 << OPP[d]);
                if self.yes[i] & bit != 0 && self.yes[j] & obit == 0 && !self.set_side(j, OPP[d], 1) {
                    return false;
                }
                if self.no[i] & bit != 0 && self.no[j] & obit == 0 && !self.set_side(j, OPP[d], 2) {
                    return false;
                }
            }
            let (mut y, m) = (self.yes[i], self.no[i]);
            if pop4(y) > 2 || pop4(ALL & !(y | m)) + pop4(y) < 2 {
                return false;
            }
            let poss = ALL & !m;
            if y != poss && pop4(poss) == 2 {
                for d in 0..4 {
                    if poss & (1 << d) != 0 && y & (1 << d) == 0 && !self.set_side(i, d, 1) {
                        return false;
                    }
                }
                y = self.yes[i];
            }
            if m != ALL ^ y && pop4(y) == 2 {
                for d in 0..4 {
                    if y & (1 << d) == 0 && m & (1 << d) == 0 && !self.set_side(i, d, 2) {
                        return false;
                    }
                }
            }
        }
        true
    }

    fn snapshot(&self) -> (usize, usize) {
        (self.trail.len(), self.uf_trail.len())
    }

    fn rollback(&mut self, snap: (usize, usize)) {
        while self.trail.len() > snap.0 {
            let (cell, y, m) = self.trail.pop().unwrap();
            self.yes[cell] = y;
            self.no[cell] = m;
        }
        while self.uf_trail.len() > snap.1 {
            let (child, ps) = self.uf_trail.pop().unwrap();
            if child >= 0 {
                let child = child as usize;
                self.size[self.parent[child]] = ps;
                self.parent[child] = child;
            }
        }
        self.queue.clear();
        self.head = 0;
        self.queued.fill(0);
    }

    fn initial(&mut self) -> bool {
        for k_cell in 0..self.cells.len() {
            let i = self.cells[k_cell].index;
            let k = self.b.known[i];
            for d in 0..4 {
                let j = self.nb(i, d);
                if self.b.obst[j] != 0 {
                    if !self.set_side(i, d, 2) {
                        return false;
                    }
                } else if k != 0 && !self.set_side(i, d, if k & (1 << d) != 0 { 1 } else { 2 }) {
                    return false;
                }
            }
        }
        self.propagate()
    }

    fn search(&mut self, edges: &[(usize, usize)], mut pos: usize, total: &mut i64) {
        while pos < edges.len() && (self.yes[edges[pos].0] | self.no[edges[pos].0]) & (1 << edges[pos].1) != 0 {
            pos += 1;
        }
        if pos == edges.len() {
            *total += self.print_time();
            return;
        }
        let (i, d) = edges[pos];
        for value in 1..=2u8 {
            let snap = self.snapshot();
            if self.set_side(i, d, value) && self.propagate() {
                self.search(edges, pos + 1, total);
            }
            self.rollback(snap);
        }
    }

    fn print_time(&self) -> i64 {
        self.cells.iter().map(|c| cost(self.yes[c.index]) * (1 + c.row + 1000 * c.col)).sum()
    }
}

pub fn part2(b: &Input) -> i64 {
    let mut s = LoopSearch::new(b);
    if !s.initial() {
        return 0;
    }
    let mut edges = Vec::new();
    for c in &s.cells {
        for d in 1..=2 {
            if (s.yes[c.index] | s.no[c.index]) & (1 << d) == 0 {
                edges.push((c.index, d));
            }
        }
    }
    let mut total = 0;
    s.search(&edges, 0, &mut total);
    total
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLES: [(&str, &str, i64, i64); 3] = [
        ("Example1", "...#..\n......\nF...F.\nL..7..\n......\n...#..\n", 290521, 662985),
        ("Example2", "F-7\n|#|\nL-J\n", 50104, 50104),
        ("Example3", "..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n", 1853455, 2663193),
    ];

    #[test]
    fn examples() {
        for (name, text, p1, p2) in EXAMPLES {
            assert_eq!(part1(&parse(text)), p1, "{name} part 1");
            assert_eq!(part2(&parse(text)), p2, "{name} part 2");
        }
    }
}
