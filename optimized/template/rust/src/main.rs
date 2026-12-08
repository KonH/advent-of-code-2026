//! Advent of Code 2026, day __D__ (optimized set).
//!   day__DD__ <input>             print both answers
//!   day__DD__ <input> --bench N   also print median in-process timings over N iterations
//!                                (stops early after 10 s, but runs at least 5 iterations)
//! Same harness and timing protocol as the baseline; the input is passed to `parse` as bytes.
mod solution;

use std::hint::black_box;
use std::time::{Duration, Instant};
use std::{env, fs, process};

const BUDGET: Duration = Duration::from_secs(10);

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!("usage: day__DD__ <input> [--bench N]");
        process::exit(2);
    }
    let data = fs::read(&args[1]).unwrap_or_else(|e| {
        eprintln!("{e}");
        process::exit(1)
    });
    let input = solution::parse(&data);
    println!("part1: {}", solution::part1(&input));
    println!("part2: {}", solution::part2(&input));
    if args.len() == 4 && args[2] == "--bench" {
        bench(&data, args[3].parse().expect("iteration count"));
    }
}

fn bench(data: &[u8], n: usize) {
    let (mut parse, mut p1, mut p2) = (Vec::with_capacity(n), Vec::with_capacity(n), Vec::with_capacity(n));
    let start = Instant::now();
    while parse.len() < n && (parse.len() < 5 || start.elapsed() < BUDGET) {
        let t0 = Instant::now();
        let input = black_box(solution::parse(black_box(data)));
        let t1 = Instant::now();
        black_box(solution::part1(&input));
        let t2 = Instant::now();
        black_box(solution::part2(&input));
        let t3 = Instant::now();
        parse.push(t1 - t0);
        p1.push(t2 - t1);
        p2.push(t3 - t2);
    }
    println!(
        "bench iters={} parse_ns={} part1_ns={} part2_ns={} sink=0",
        parse.len(),
        median(&mut parse),
        median(&mut p1),
        median(&mut p2)
    );
}

fn median(d: &mut [Duration]) -> u128 {
    d.sort_unstable();
    d[d.len() / 2].as_nanos()
}
