//! Day 12: Unfathomable Workshop.
//!
//! The map is room "T" expanded recursively eight times and then built from mundane rooms, each with one door in the
//! middle of every wall. A recursively expanded block also has its doors exactly in the middle of its sides, so every
//! room type gets a 4x4 door-to-door distance matrix per level: level 0 by BFS inside the mundane diagram, level k by
//! Dijkstra over the n x n grid of sub-blocks (node = sub-block + side) using the level k-1 matrices plus one step per
//! doorway. The answer is the root's left -> right distance after 1 + 8 levels.

use std::cmp::Reverse;
use std::collections::{BinaryHeap, HashMap, VecDeque};

pub const INF: i64 = i64::MAX / 4;
const ROOT: u8 = b'T';
const EXPANSIONS: usize = 8;

/// Door sides, in the order used by every 4x4 distance matrix.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Side {
    Top = 0,
    Bottom = 1,
    Left = 2,
    Right = 3,
}

impl Side {
    const ALL: [Side; 4] = [Side::Top, Side::Bottom, Side::Left, Side::Right];

    /// Row step, column step and the neighbour's side that faces this door.
    fn step(self) -> (isize, isize, Side) {
        match self {
            Side::Top => (-1, 0, Side::Bottom),
            Side::Bottom => (1, 0, Side::Top),
            Side::Left => (0, -1, Side::Right),
            Side::Right => (0, 1, Side::Left),
        }
    }
}

/// Door-to-door distances (`INF` = not connected).
pub type Matrix = [[i64; 4]; 4];

/// One room type: its recursive grid of names and its mundane wall diagram.
#[derive(Debug, Clone)]
pub struct Room {
    pub names: Vec<Vec<u8>>,
    pub walls: Vec<Vec<u8>>,
}

/// The parsed puzzle input: room name -> room.
pub type Input = HashMap<u8, Room>;

pub fn parse(text: &str) -> Input {
    let mut rooms = Input::new();
    let mut current: Option<(u8, Vec<Vec<u8>>)> = None;
    let mut flush = |cur: Option<(u8, Vec<Vec<u8>>)>| {
        if let Some((name, mut grid)) = cur {
            let walls = grid.split_off(grid.len() / 2);
            rooms.insert(name, Room { names: grid, walls });
        }
    };
    for line in text.lines().map(str::trim) {
        if let Some(rest) = line.strip_prefix("Room \"") {
            flush(current.take());
            current = Some((rest.as_bytes()[0], Vec::new()));
        } else if !line.is_empty() {
            if let Some((_, grid)) = current.as_mut() {
                grid.push(line.as_bytes().to_vec());
            }
        }
    }
    flush(current);
    rooms
}

fn door_cells(n: usize) -> [(usize, usize); 4] {
    let m = n / 2;
    [(0, m), (n - 1, m), (m, 0), (m, n - 1)]
}

/// BFS from every door cell of a mundane diagram.
pub fn mundane_distances(walls: &[Vec<u8>]) -> Matrix {
    let n = walls.len();
    let doors = door_cells(n);
    let mut result = [[INF; 4]; 4];
    for (a, &start) in doors.iter().enumerate() {
        let mut dist = vec![vec![INF; n]; n];
        dist[start.0][start.1] = 0;
        let mut queue = VecDeque::from([start]);
        while let Some((y, x)) = queue.pop_front() {
            let next = [(y + 1, x), (y.wrapping_sub(1), x), (y, x + 1), (y, x.wrapping_sub(1))];
            for (ny, nx) in next {
                if ny < n && nx < n && walls[ny][nx] == b'.' && dist[ny][nx] == INF {
                    dist[ny][nx] = dist[y][x] + 1;
                    queue.push_back((ny, nx));
                }
            }
        }
        for (b, &(y, x)) in doors.iter().enumerate() {
            result[a][b] = dist[y][x];
        }
    }
    result
}

/// Door matrix of a block whose sub-blocks have the matrices in `dist`.
pub fn expand(names: &[Vec<u8>], dist: &HashMap<u8, Matrix>) -> Matrix {
    let n = names.len();
    let m = n / 2;
    let id = |i: usize, j: usize, s: Side| (i * n + j) * 4 + s as usize;
    let entry = [id(0, m, Side::Top), id(n - 1, m, Side::Bottom), id(m, 0, Side::Left), id(m, n - 1, Side::Right)];
    let mut result = [[INF; 4]; 4];
    let mut best = vec![INF; n * n * 4];
    for (a, &source) in entry.iter().enumerate() {
        best.fill(INF);
        best[source] = 0;
        let mut heap = BinaryHeap::from([Reverse((0i64, source))]);
        while let Some(Reverse((d, node))) = heap.pop() {
            if d > best[node] {
                continue;
            }
            let (cell, side) = (node / 4, Side::ALL[node % 4]);
            let (i, j) = (cell / n, cell % n);
            let inner = &dist[&names[i][j]][side as usize];
            let (di, dj, facing) = side.step();
            let (ni, nj) = (i.wrapping_add_signed(di), j.wrapping_add_signed(dj));
            let through = Side::ALL
                .into_iter()
                .filter(|&o| o != side && inner[o as usize] < INF)
                .map(|o| (cell * 4 + o as usize, d + inner[o as usize]));
            let doorway = (ni < n && nj < n).then(|| (id(ni, nj, facing), d + 1));
            for (next, nd) in through.chain(doorway) {
                if nd < best[next] {
                    best[next] = nd;
                    heap.push(Reverse((nd, next)));
                }
            }
        }
        for (b, &target) in entry.iter().enumerate() {
            result[a][b] = best[target];
        }
    }
    result
}

/// Fewest steps across the map after `expansions` recursive expansions (-1 if impossible).
pub fn solve(input: &Input, expansions: usize) -> i64 {
    let mut dist: HashMap<u8, Matrix> = input.iter().map(|(&k, r)| (k, mundane_distances(&r.walls))).collect();
    // +1: the root itself is deployed in recursive mode
    for _ in 0..=expansions {
        dist = input.iter().map(|(&k, r)| (k, expand(&r.names, &dist))).collect();
    }
    match dist[&ROOT][Side::Left as usize][Side::Right as usize] {
        d if d < INF => d,
        _ => -1,
    }
}

pub fn part1(input: &Input) -> i64 {
    solve(input, EXPANSIONS)
}

/// Day 12 has no second puzzle: the last star is awarded for collecting all the others.
pub fn part2(_input: &Input) -> i64 {
    0
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &str = r#"Room "T":

92tt9
2929t
TTt2T
ttt29
99t9t

##.##
##..#
..#..
#...#
##.##


Room "t":

t9tt9
9t2tt
t9t9t
tt22t
9tt29

##.##
##..#
..#..
#..##
##.##


Room "9":

92229
ttt9t
t2ttt
t9t29
9tt9t

##.##
###.#
..#..
#.###
##.##


Room "2":

92299
222t2
222t2
9t222
29229

##.##
#..##
..#..
##..#
##.##
"#;

    #[test]
    fn mundane_doors() {
        let rooms = parse(EXAMPLE);
        assert_eq!(mundane_distances(&rooms[&b'T'].walls)[Side::Left as usize][Side::Right as usize], 6);
    }

    #[test]
    fn small_expansions() {
        // 25x25 from the statement; 125x125, 625x625, 3125x3125 checked by a plain BFS in the Go tests
        let rooms = parse(EXAMPLE);
        let got: Vec<i64> = (0..4).map(|e| solve(&rooms, e)).collect();
        assert_eq!(got, [40, 222, 1168, 6006]);
    }

    #[test]
    fn example_part1() {
        assert_eq!(part1(&parse(EXAMPLE)), 19472200);
    }
}
