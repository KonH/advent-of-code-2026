//! Day 10: Icy Expanse. Every region is a grid maze with robots (`@`) and shelters (`S`).
//!
//! Part 1: the cheapest way to bring one robot to one shelter is its shortest path (BFS); a region then needs the
//! cheapest one-to-one assignment of robots to shelters, a dynamic programme over subsets of used shelters.
//!
//! Part 2 (broadcast): every robot is alone in its walled-off maze, so a region is a product of small deterministic
//! automata. A* searches the joint state with the admissible heuristic "max over all robot pairs of the exact
//! remaining distance of that pair alone", precomputed by reverse BFS over each pair's product state space.

use std::cmp::Reverse;
use std::collections::{BinaryHeap, HashMap, HashSet, VecDeque};

const INF: u32 = u32::MAX;

/// One maze: rows of bytes plus the robot and shelter positions as (row, column).
#[derive(Debug, Clone)]
pub struct Region {
    pub rows: Vec<Vec<u8>>,
    pub robots: Vec<(usize, usize)>,
    pub shelters: Vec<(usize, usize)>,
}

/// The parsed puzzle input.
pub type Input = Vec<Region>;

pub fn parse(text: &str) -> Input {
    text.trim().split("\n\n").map(parse_region).collect()
}

fn parse_region(block: &str) -> Region {
    let rows: Vec<Vec<u8>> = block.lines().map(|l| l.trim_end().as_bytes().to_vec()).collect();
    let tiles = |want: u8| -> Vec<(usize, usize)> {
        rows.iter()
            .enumerate()
            .flat_map(|(r, row)| row.iter().enumerate().filter(move |&(_, &ch)| ch == want).map(move |(c, _)| (r, c)))
            .collect()
    };
    let (robots, shelters) = (tiles(b'@'), tiles(b'S'));
    Region { rows, robots, shelters }
}

/// Moves from `start` to every tile (`INF` if unreachable).
fn bfs(rows: &[Vec<u8>], start: (usize, usize)) -> Vec<Vec<u32>> {
    let mut dist: Vec<Vec<u32>> = rows.iter().map(|row| vec![INF; row.len()]).collect();
    dist[start.0][start.1] = 0;
    let mut queue = VecDeque::from([start]);
    while let Some((r, c)) = queue.pop_front() {
        let d = dist[r][c] + 1;
        let neighbours = [(r.wrapping_sub(1), c), (r + 1, c), (r, c.wrapping_sub(1)), (r, c + 1)];
        for (nr, nc) in neighbours {
            let open = rows.get(nr).and_then(|row| row.get(nc)).is_some_and(|&ch| ch != b'#');
            if open && dist[nr][nc] == INF {
                dist[nr][nc] = d;
                queue.push_back((nr, nc));
            }
        }
    }
    dist
}

/// Minimum total cost of giving every robot (row) its own shelter (column).
fn min_assignment(cost: &[Vec<u32>], shelters: usize) -> u64 {
    let robots = cost.len();
    let mut best = vec![u64::MAX; 1 << shelters];
    best[0] = 0;
    let mut result = u64::MAX;
    for mask in 0..best.len() {
        let here = best[mask];
        if here == u64::MAX {
            continue;
        }
        let i = mask.count_ones() as usize;
        if i == robots {
            result = result.min(here);
            continue;
        }
        for (j, &c) in cost[i].iter().enumerate() {
            if mask >> j & 1 == 0 && c != INF {
                let next = mask | 1 << j;
                best[next] = best[next].min(here + c as u64);
            }
        }
    }
    result
}

/// Fewest instructions that bring every robot of a region into its own shelter.
pub fn region_cost(region: &Region) -> u64 {
    let cost: Vec<Vec<u32>> = region
        .robots
        .iter()
        .map(|&robot| {
            let dist = bfs(&region.rows, robot);
            region.shelters.iter().map(|&(r, c)| dist[r][c]).collect()
        })
        .collect();
    min_assignment(&cost, region.shelters.len())
}

pub fn part1(input: &Input) -> i64 {
    input.iter().map(|region| region_cost(region) as i64).product()
}

const DIRS: [(isize, isize); 4] = [(-1, 0), (1, 0), (0, -1), (0, 1)];

/// One robot's connected component: `moves[tile][dir]` -> tile, the robot starts on tile 0, `goal[tile]` for shelters.
#[derive(Debug, Clone)]
pub struct Maze {
    pub moves: Vec<[usize; 4]>,
    pub goal: Vec<bool>,
}

/// Splits a region into the components of its robots (each robot must be alone in its component).
pub fn mazes(region: &Region) -> Result<Vec<Maze>, String> {
    let shelters: HashSet<(usize, usize)> = region.shelters.iter().copied().collect();
    let mut owned = HashSet::new();
    let step = |(r, c): (usize, usize), (dr, dc): (isize, isize)| -> Option<(usize, usize)> {
        let (nr, nc) = (r.checked_add_signed(dr)?, c.checked_add_signed(dc)?);
        (*region.rows.get(nr)?.get(nc)? != b'#').then_some((nr, nc))
    };
    region
        .robots
        .iter()
        .map(|&robot| {
            if !owned.insert(robot) {
                return Err("two robots share one maze".to_string());
            }
            let mut tiles = vec![robot];
            let mut index = HashMap::from([(robot, 0)]);
            let mut q = 0;
            while q < tiles.len() {
                for d in DIRS {
                    if let Some(n) = step(tiles[q], d) {
                        if !index.contains_key(&n) {
                            index.insert(n, tiles.len());
                            owned.insert(n);
                            tiles.push(n);
                        }
                    }
                }
                q += 1;
            }
            let moves = tiles
                .iter()
                .enumerate()
                .map(|(i, &t)| DIRS.map(|d| step(t, d).map_or(i, |n| index[&n])))
                .collect();
            let goal = tiles.iter().map(|t| shelters.contains(t)).collect();
            Ok(Maze { moves, goal })
        })
        .collect()
}

/// Exact broadcast distance to a joint goal for robots `a` and `b` alone, per state `x * b.len + y`.
pub fn pair_distances(a: &Maze, b: &Maze) -> Vec<u32> {
    let preds = |m: &Maze| {
        let mut p = vec![vec![Vec::new(); m.moves.len()]; 4];
        for (t, row) in m.moves.iter().enumerate() {
            for (d, &n) in row.iter().enumerate() {
                p[d][n].push(t);
            }
        }
        p
    };
    let (pa, pb, nb) = (preds(a), preds(b), b.moves.len());
    let mut dist = vec![INF; a.moves.len() * nb];
    let mut queue = VecDeque::new();
    for x in (0..a.moves.len()).filter(|&x| a.goal[x]) {
        for y in (0..nb).filter(|&y| b.goal[y]) {
            dist[x * nb + y] = 0;
            queue.push_back((x, y));
        }
    }
    while let Some((x, y)) = queue.pop_front() {
        let nd = dist[x * nb + y] + 1;
        for d in 0..4 {
            for &px in &pa[d][x] {
                for &py in &pb[d][y] {
                    if dist[px * nb + py] == INF {
                        dist[px * nb + py] = nd;
                        queue.push_back((px, py));
                    }
                }
            }
        }
    }
    dist
}

struct PairTable {
    i: usize,
    j: usize,
    nb: usize,
    dist: Vec<u32>,
}

/// Fewest broadcast instructions after which every robot of a region sits in a shelter.
pub fn broadcast_cost(region: &Region) -> Result<u64, String> {
    let ms = mazes(region)?;
    if ms.is_empty() {
        return Ok(0);
    }
    let mut pairs: Vec<PairTable> = (0..ms.len())
        .flat_map(|i| (i + 1..ms.len()).map(move |j| (i, j)))
        .map(|(i, j)| PairTable { i, j, nb: ms[j].moves.len(), dist: pair_distances(&ms[i], &ms[j]) })
        .collect();
    if pairs.is_empty() {
        // a single robot: pair it with itself
        pairs.push(PairTable { i: 0, j: 0, nb: ms[0].moves.len(), dist: pair_distances(&ms[0], &ms[0]) });
    }
    let h = |s: &[u16]| pairs.iter().map(|p| p.dist[s[p.i] as usize * p.nb + s[p.j] as usize]).max().unwrap_or(0);
    let start = vec![0u16; ms.len()];
    let mut best: HashMap<Vec<u16>, u32> = HashMap::from([(start.clone(), 0)]);
    let mut open = BinaryHeap::from([Reverse((h(&start), 0u32, start))]);
    while let Some(Reverse((_, g, state))) = open.pop() {
        if g > best[&state] {
            continue;
        }
        if state.iter().zip(&ms).all(|(&p, m)| m.goal[p as usize]) {
            return Ok(g as u64);
        }
        for d in 0..4 {
            let next: Vec<u16> = state.iter().zip(&ms).map(|(&p, m)| m.moves[p as usize][d] as u16).collect();
            if best.get(&next).is_some_and(|&old| old <= g + 1) {
                continue;
            }
            let hv = h(&next);
            if hv != INF {
                best.insert(next.clone(), g + 1);
                open.push(Reverse((g + 1 + hv, g + 1, next)));
            }
        }
    }
    Err("the robots can never all be in shelters at once".to_string())
}

pub fn part2(input: &Input) -> i64 {
    input.iter().map(|region| broadcast_cost(region).expect("solvable region") as i64).product()
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &str = "\
###################\n\
#@#...#@....#@....#\n\
#.#.#.#.###.#.#####\n\
#...#.#.#.#.#.#...#\n\
#.#####.#.#.#.#.#.#\n\
#....S#...#S#...#S#\n\
###################\n\
\n\
#########################\n\
#@..#.#@....#@..#.#@....#\n\
#.###.#.#####.#.#.#####.#\n\
#.....#.#...#.#.#.#.#...#\n\
#####.#.#.###.###.#.#.###\n\
#....S#....S#....S#....S#\n\
#########################\n\
\n\
#########################\n\
#@..#...#@....#.#@......#\n\
#.#.#.#.#.#####.#.#.#####\n\
#.#...#.#.#.....#.#.....#\n\
#.#######.#.###.#.#####.#\n\
#...#...#.#...#.#.#...#.#\n\
#.#.#.###.###.#.#.###.#.#\n\
#.#....S#.....#S#...#..S#\n\
#########################\n\
";

    #[test]
    fn region_costs() {
        let costs: Vec<u64> = parse(EXAMPLE).iter().map(region_cost).collect();
        assert_eq!(costs, [28, 36, 48]);
    }

    #[test]
    fn part1_example() {
        assert_eq!(part1(&parse(EXAMPLE)), 48384);
    }

    #[test]
    fn broadcast_costs() {
        let costs: Vec<u64> = parse(EXAMPLE).iter().map(|r| broadcast_cost(r).unwrap()).collect();
        assert_eq!(costs, [21, 16, 34]);
    }

    #[test]
    fn part2_example() {
        assert_eq!(part2(&parse(EXAMPLE)), 21 * 16 * 34);
    }
}
