//! Day 7: part 1 resolves locations forwards in dependency order (a worklist); part 2 treats every instruction as a
//! linear equation and solves the whole system exactly (sparse Gauss-Jordan elimination over 64-bit fractions).
use std::collections::{HashMap, VecDeque};
use std::ops::{Add, Div, Mul, Neg, Sub};

pub const TARGET: &str = "SHOVEL";
pub const PART2_TARGET: &str = "X";

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    At(i64, i64),
    Offset(usize, i64, i64),
    Between(usize, usize),
}

#[derive(Clone, Copy, Debug)]
pub struct Rule {
    pub target: usize,
    pub kind: Kind,
}

pub struct Manual {
    pub ids: HashMap<String, usize>, // name -> dense id, first-seen order
    pub rules: Vec<Rule>,
}

pub type Input = Manual;

fn point(s: &str) -> (i64, i64) {
    let (x, y) = s.split_once(',').expect("x,y");
    (x.parse().expect("x"), y.parse().expect("y")) // i64's FromStr accepts a leading '+'
}

pub fn parse(text: &str) -> Input {
    let mut ids: HashMap<String, usize> = HashMap::new();
    let mut id = |name: &str| {
        let next = ids.len();
        *ids.entry(name.to_string()).or_insert(next)
    };
    let mut rules = Vec::new();
    for line in text.lines() {
        let w: Vec<&str> = line.split_whitespace().collect();
        if w.is_empty() {
            continue;
        }
        let target = id(w[0]);
        let kind = match w.as_slice() {
            [_, "is", "at", p] => {
                let (x, y) = point(p);
                Kind::At(x, y)
            }
            [_, "is", d, "from", a] => {
                let (dx, dy) = point(d);
                Kind::Offset(id(a), dx, dy)
            }
            [_, "is", "between", a, "and", b] => {
                let a = id(a);
                Kind::Between(a, id(b))
            }
            _ => panic!("unexpected line: {line}"),
        };
        rules.push(Rule { target, kind });
    }
    Manual { ids, rules }
}

/// A rule fires once all its references are known; the first rule to fire fixes its target.
pub fn resolve(m: &Manual) -> Vec<Option<(i64, i64)>> {
    let n = m.ids.len();
    let mut pending = vec![0usize; m.rules.len()];
    let mut waiting: Vec<Vec<usize>> = vec![Vec::new(); n];
    for (r, rule) in m.rules.iter().enumerate() {
        let deps: &[usize] = match rule.kind {
            Kind::At(..) => &[],
            Kind::Offset(a, ..) => &[a],
            Kind::Between(a, b) if a == b => &[a],
            Kind::Between(a, b) => &[a, b],
        };
        pending[r] = deps.len();
        for &d in deps {
            waiting[d].push(r);
        }
    }
    let mut ready: VecDeque<usize> = (0..m.rules.len()).filter(|&r| pending[r] == 0).collect();
    let mut pos: Vec<Option<(i64, i64)>> = vec![None; n];
    while let Some(r) = ready.pop_front() {
        let rule = m.rules[r];
        if pos[rule.target].is_some() {
            continue;
        }
        pos[rule.target] = Some(match rule.kind {
            Kind::At(x, y) => (x, y),
            Kind::Offset(a, dx, dy) => {
                let (ax, ay) = pos[a].unwrap();
                (ax + dx, ay + dy)
            }
            Kind::Between(a, b) => {
                let ((ax, ay), (bx, by)) = (pos[a].unwrap(), pos[b].unwrap());
                ((ax + bx) / 2, (ay + by) / 2)
            }
        });
        for &next in &waiting[rule.target] {
            pending[next] -= 1;
            if pending[next] == 0 {
                ready.push_back(next);
            }
        }
    }
    pos
}

pub fn part1(m: &Input) -> String {
    let (x, y) = resolve(m)[m.ids[TARGET]].expect("SHOVEL cannot be located");
    format!("{x},{y}")
}

/// Exact rational number num/den (den > 0, lowest terms). The values stay far below 2^31.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Frac {
    num: i64,
    den: i64,
}

fn gcd(a: i64, b: i64) -> i64 {
    if b == 0 { a.abs() } else { gcd(b, a % b) }
}

impl Frac {
    const ZERO: Frac = Frac { num: 0, den: 1 };
    fn new(num: i64, den: i64) -> Frac {
        let g = gcd(num, den).max(1) * den.signum();
        Frac { num: num / g, den: den / g }
    }
    fn int(v: i64) -> Frac {
        Frac { num: v, den: 1 }
    }
}

impl Add for Frac {
    type Output = Frac;
    fn add(self, o: Frac) -> Frac {
        Frac::new(self.num * o.den + o.num * self.den, self.den * o.den)
    }
}
impl Sub for Frac {
    type Output = Frac;
    fn sub(self, o: Frac) -> Frac {
        self + -o
    }
}
impl Neg for Frac {
    type Output = Frac;
    fn neg(self) -> Frac {
        Frac { num: -self.num, den: self.den }
    }
}
impl Mul for Frac {
    type Output = Frac;
    fn mul(self, o: Frac) -> Frac {
        Frac::new(self.num * o.num, self.den * o.den)
    }
}
impl Div for Frac {
    type Output = Frac;
    fn div(self, o: Frac) -> Frac {
        Frac::new(self.num * o.den, self.den * o.num)
    }
}

/// sum(coef[loc] * pos[loc]) = (x, y), stored sparsely.
#[derive(Clone, Debug)]
struct Equation {
    coef: HashMap<usize, Frac>,
    x: Frac,
    y: Frac,
}

impl Equation {
    fn add(&mut self, loc: usize, v: Frac) {
        let s = self.coef.get(&loc).copied().unwrap_or(Frac::ZERO) + v;
        if s.num == 0 {
            self.coef.remove(&loc);
        } else {
            self.coef.insert(loc, s);
        }
    }

    /// self -= f * other
    fn subtract(&mut self, other: &Equation, f: Frac) {
        for (&loc, &v) in &other.coef {
            self.add(loc, -(f * v));
        }
        self.x = self.x - f * other.x;
        self.y = self.y - f * other.y;
    }

    fn from_rule(r: &Rule) -> Equation {
        let (x, y) = match r.kind {
            Kind::At(x, y) => (x, y),
            Kind::Offset(_, dx, dy) => (dx, dy),
            Kind::Between(..) => (0, 0),
        };
        let mut e = Equation { coef: HashMap::new(), x: Frac::int(x), y: Frac::int(y) };
        match r.kind {
            Kind::At(..) => e.add(r.target, Frac::int(1)),
            Kind::Offset(a, ..) => {
                e.add(r.target, Frac::int(1));
                e.add(a, Frac::int(-1));
            }
            Kind::Between(a, b) => {
                e.add(r.target, Frac::int(2));
                e.add(a, Frac::int(-1));
                e.add(b, Frac::int(-1));
            }
        }
        e
    }
}

/// Fully reduced Gauss-Jordan elimination; rows with a single coefficient are uniquely determined locations.
pub fn solve_all(m: &Manual) -> HashMap<usize, (Frac, Frac)> {
    let mut pivots: HashMap<usize, Equation> = HashMap::new();
    for rule in &m.rules {
        let mut e = Equation::from_rule(rule);
        let cols: Vec<usize> = e.coef.keys().copied().filter(|loc| pivots.contains_key(loc)).collect();
        for loc in cols {
            if let Some(&f) = e.coef.get(&loc) {
                e.subtract(&pivots[&loc], f);
            }
        }
        if e.coef.is_empty() {
            assert!(e.x.num == 0 && e.y.num == 0, "contradictory instructions");
            continue; // redundant
        }
        let pivot = *e.coef.keys().min().unwrap();
        let lead = e.coef[&pivot];
        for v in e.coef.values_mut() {
            *v = *v / lead;
        }
        e.x = e.x / lead;
        e.y = e.y / lead;
        for row in pivots.values_mut() {
            if let Some(&g) = row.coef.get(&pivot) {
                row.subtract(&e, g);
            }
        }
        pivots.insert(pivot, e);
    }
    pivots.into_iter().filter(|(_, row)| row.coef.len() == 1).map(|(loc, row)| (loc, (row.x, row.y))).collect()
}

pub fn part2(m: &Input) -> String {
    let (x, y) = solve_all(m)[&m.ids[PART2_TARGET]];
    assert!(x.den == 1 && y.den == 1, "X is not on a whole-number coordinate");
    format!("{},{}", x.num, y.num)
}

#[cfg(test)]
mod tests {
    use super::*;
    const EXAMPLE: &str = "A is at 10606,13707\nB is +17,-161 from A\nC is -91,+60 from D\nE is at 10379,13888\n\
                           G is +0,-0 from H\nSHOVEL is between F and C\nF is at 9960,13817\nD is between E and B\n";
    const BACKWARDS: &str = "M is between P and Q\nP is +2,+0 from Q\nM is at 5,5\nX is -1,+3 from Q\n\
                             Z is between X and UNKNOWN\n";

    #[test]
    fn part1_example() {
        assert_eq!(part1(&parse(EXAMPLE)), "10185,13797");
    }

    #[test]
    fn part2_backwards() {
        let m = parse(BACKWARDS);
        assert!(resolve(&m)[m.ids["X"]].is_none());
        assert_eq!(part2(&m), "3,8");
    }
}
