"""Day 3: every map row is one Python int used as a bit set (bit c = tree in column c).

A square is counted once by its edge vector (dx, dy) with dx >= 1, dy >= 0; for a base row the four corner rows are
shifted so that the corners line up in the same bit, ANDed, and the set bits counted.
"""
from dataclasses import dataclass


@dataclass(frozen=True)
class Forest:
    rows: tuple[int, ...]
    width: int


def parse(text: str) -> Forest:
    lines = text.split()
    rows = tuple(sum(1 << c for c, ch in enumerate(line) if ch == "#") for line in lines)
    return Forest(rows, max(map(len, lines)))


def _shift(row: int, k: int) -> int:
    """Bit c of the result is column c + k of the row."""
    return row >> k if k >= 0 else row << -k


def squares(forest: Forest, dx: int, dy: int) -> int:
    rows = forest.rows
    return sum(
        (rows[r] & (rows[r + dy] >> dx) & _shift(rows[r + dx + dy], dx - dy) & (rows[r + dx] << dy)).bit_count()
        for r in range(len(rows) - dx - dy)
    )


def part1(forest: Forest) -> int:
    return sum(squares(forest, s, 0) for s in range(1, min(len(forest.rows), forest.width)))


def part2(forest: Forest) -> int:
    limit = min(len(forest.rows), forest.width) - 1
    return sum(squares(forest, dx, dy) for dx in range(1, limit + 1) for dy in range(0, limit - dx + 1))
