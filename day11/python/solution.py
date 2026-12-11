"""Day 11: Sprawling Warehouse. The input is a straight-line program for a one-register machine.

Part 1: run the program once with acc = 2026 and report the final accumulator.
"""
from math import inf
from typing import NamedTuple

ITEM = 2026


class Instruction(NamedTuple):
    """One line: acc = acc + X or acc = X - acc, run only if the condition holds."""
    reflect: bool
    x: int
    cond: str  # '', '<' or '>'
    y: int


def parse(text: str) -> list[Instruction]:
    program = []
    for line in text.splitlines():
        t = line.split()
        if not t:
            continue
        # t: acc = acc + X [if acc < Y]   or   acc = X - acc [if acc < Y]
        reflect = t[2] != "acc"
        x = int(t[2] if reflect else t[4])
        cond, y = (t[-2], int(t[-1])) if len(t) > 5 else ("", 0)
        program.append(Instruction(reflect, x, cond, y))
    return program


def run(program: list[Instruction], acc: int) -> int:
    for reflect, x, cond, y in program:
        if cond == "<" and not acc < y:
            continue
        if cond == ">" and not acc > y:
            continue
        acc = x - acc if reflect else acc + x
    return acc


def part1(data: list[Instruction]) -> int:
    return run(data, ITEM)


Interval = tuple[float, float]  # closed; -inf / inf stand for unbounded ends


def _intersect(a: Interval, b: Interval) -> Interval | None:
    lo, hi = max(a[0], b[0]), min(a[1], b[1])
    return (lo, hi) if lo <= hi else None


def _map_through(ins: Instruction, iv: Interval, inverse: bool) -> Interval:
    lo, hi = iv
    if ins.reflect:
        return (ins.x - hi, ins.x - lo)
    d = -ins.x if inverse else ins.x
    return (lo + d, hi + d)


def _normalize(intervals: list[Interval]) -> list[Interval]:
    """Sorts intervals and merges overlapping or adjacent ones."""
    merged: list[Interval] = []
    for lo, hi in sorted(intervals):
        if merged and lo <= merged[-1][1] + 1:
            merged[-1] = (merged[-1][0], max(merged[-1][1], hi))
        else:
            merged.append((lo, hi))
    return merged


def preimages(program: list[Instruction], target: int) -> list[Interval]:
    """All inputs whose program output is `target`, as sorted disjoint intervals."""
    result: list[Interval] = [(target, target)]
    for ins in reversed(program):
        if ins.cond == "<":
            taken, skipped = (-inf, ins.y - 1), (ins.y, inf)
        else:
            taken, skipped = (ins.y + 1, inf), (-inf, ins.y)
        nxt: list[Interval] = []
        for iv in result:
            if ins.cond == "":
                nxt.append(_map_through(ins, iv, inverse=True))
                continue
            if (t := _intersect(_map_through(ins, iv, inverse=True), taken)) is not None:
                nxt.append(t)
            if (s := _intersect(iv, skipped)) is not None:
                nxt.append(s)
        result = _normalize(nxt)
    return result


def part2(data: list[Instruction]) -> int:
    return sum(int(hi - lo + 1) for lo, hi in preimages(data, ITEM))
