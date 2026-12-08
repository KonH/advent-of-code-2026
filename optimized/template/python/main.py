#!/usr/bin/env python3
"""Advent of Code 2026, day __D__ (optimized set).

  day__DD__ <input>             print both answers
  day__DD__ <input> --bench N   also print median in-process timings over N iterations
                               (stops early after 10 s, but runs at least 5 iterations)
Same harness and timing protocol as the baseline; the input is passed to solution.parse as bytes.
"""
import sys
import time

import solution

BUDGET_NS = 10_000_000_000


def bench(text: bytes, n: int) -> None:
    clock = time.perf_counter_ns
    parse, p1, p2 = [], [], []
    start = clock()
    while len(parse) < n and (len(parse) < 5 or clock() - start < BUDGET_NS):
        t0 = clock()
        data = solution.parse(text)
        t1 = clock()
        solution.part1(data)
        t2 = clock()
        solution.part2(data)
        t3 = clock()
        parse.append(t1 - t0)
        p1.append(t2 - t1)
        p2.append(t3 - t2)
    med = lambda xs: sorted(xs)[len(xs) // 2]
    print(f"bench iters={len(parse)} parse_ns={med(parse)} part1_ns={med(p1)} part2_ns={med(p2)} sink=0")


def main(argv: list[str]) -> int:
    if len(argv) < 2:
        print("usage: day__DD__ <input> [--bench N]", file=sys.stderr)
        return 2
    with open(argv[1], "rb") as f:
        text = f.read()
    data = solution.parse(text)
    print(f"part1: {solution.part1(data)}")
    print(f"part2: {solution.part2(data)}")
    if len(argv) == 4 and argv[2] == "--bench":
        bench(text, int(argv[3]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
