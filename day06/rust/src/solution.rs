//! Day 6: untangle the wiring graph into its square grid with two breadth-first searches from adjacent corners.
use std::collections::VecDeque;

pub const ANCHORS: [(usize, i64, i64); 3] = [(1, 47, 30), (2, 29, 59), (3, 56, 35)];
pub const TARGET_ID: usize = 2026;

pub struct Wiring {
    adjacent: Vec<Vec<usize>>, // indexed by light id (empty for unused ids)
    ids: Vec<usize>,           // every light id, in first-seen order
}

pub type Input = Wiring;

pub fn parse(text: &str) -> Input {
    let mut w = Wiring { adjacent: Vec::new(), ids: Vec::new() };
    let mut link = |a: usize, b: usize| {
        if w.adjacent.len() <= a.max(b) {
            w.adjacent.resize(a.max(b) + 1, Vec::new());
        }
        if w.adjacent[a].is_empty() {
            w.ids.push(a);
        }
        if !w.adjacent[a].contains(&b) {
            w.adjacent[a].push(b);
        }
    };
    for line in text.lines() {
        let Some((head, tail)) = line.trim().split_once('-') else { continue };
        let a: usize = head.parse().expect("light id");
        for b in tail.split(',').map(|p| p.parse().expect("light id")) {
            link(a, b);
            link(b, a);
        }
    }
    w
}

fn distances(w: &Wiring, start: usize) -> Vec<Option<usize>> {
    let mut dist = vec![None; w.adjacent.len()];
    dist[start] = Some(0);
    let mut queue = VecDeque::from([start]);
    while let Some(v) = queue.pop_front() {
        let d = dist[v].unwrap();
        for &n in &w.adjacent[v] {
            if dist[n].is_none() {
                dist[n] = Some(d + 1);
                queue.push_back(n);
            }
        }
    }
    dist
}

/// Light id -> (row, col): graph distance from a corner is the Manhattan distance, so two adjacent corners fix both
/// coordinates. Returns (size, positions indexed by id).
fn untangle(w: &Wiring) -> (usize, Vec<(i64, i64)>) {
    let n = (w.ids.len() as f64).sqrt().round() as usize;
    let is_corner = |id: usize| w.adjacent[id].len() == 2;
    let a = *w.ids.iter().find(|&&id| is_corner(id)).expect("a corner");
    let from_a = distances(w, a);
    let b = *w.ids.iter().find(|&&id| is_corner(id) && from_a[id] == Some(n - 1)).expect("adjacent corner");
    let from_b = distances(w, b);
    let mut pos = vec![(0, 0); w.adjacent.len()];
    let m = (n - 1) as i64;
    for &id in &w.ids {
        let (da, db) = (from_a[id].unwrap() as i64, from_b[id].unwrap() as i64);
        pos[id] = ((da + db - m) / 2, (da - db + m) / 2);
    }
    (n, pos)
}

pub fn part1(w: &Input) -> usize {
    let (n, pos) = untangle(w);
    let mid = (n / 2) as i64;
    *w.ids.iter().find(|&&id| pos[id] == (mid, mid)).expect("middle light")
}

/// Tries the 8 rotations/reflections; the spacing is fixed by the first two anchors and must reproduce every anchor.
pub fn place(w: &Wiring, anchors: &[(usize, i64, i64)], light: usize) -> (i64, i64) {
    let (_, pos) = untangle(w);
    let (oid, ox, oy) = anchors[0];
    let offset = |(swap, sx, sy): (bool, i64, i64), id: usize| {
        let (dr, dc) = (pos[id].0 - pos[oid].0, pos[id].1 - pos[oid].1);
        if swap { (sx * dc, sy * dr) } else { (sx * dr, sy * dc) }
    };
    for swap in [false, true] {
        for sx in [1, -1] {
            for sy in [1, -1] {
                let o = (swap, sx, sy);
                let (ux, uy) = offset(o, anchors[1].0);
                let (dx, dy) = (anchors[1].1 - ox, anchors[1].2 - oy);
                let spacing = if ux != 0 { dx / ux } else { dy / uy };
                if spacing <= 0 {
                    continue;
                }
                let fits = anchors.iter().all(|&(id, x, y)| {
                    let (px, py) = offset(o, id);
                    (ox + spacing * px, oy + spacing * py) == (x, y)
                });
                if fits {
                    let (tx, ty) = offset(o, light);
                    return (ox + spacing * tx, oy + spacing * ty);
                }
            }
        }
    }
    panic!("no orientation matches the anchors")
}

pub fn part2(w: &Input) -> String {
    let (x, y) = place(w, &ANCHORS, TARGET_ID);
    format!("{x},{y}")
}

#[cfg(test)]
mod tests {
    use super::*;
    const EXAMPLE: &str = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n";

    #[test]
    fn part1_example() {
        assert_eq!(part1(&parse(EXAMPLE)), 6);
    }

    #[test]
    fn part2_example() {
        assert_eq!(place(&parse(EXAMPLE), &[(1, 11, 20), (2, 10, 22), (3, 12, 20)], 7), (12, 22));
    }
}
