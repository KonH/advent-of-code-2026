"""Day 8 solution (optimized set).

The baseline follows the copies back letter by letter (16 letters x 3-6 hops, each with an integer square root).
A run of consecutive positions inside one step's block is a copy of a run of consecutive source positions read
backwards, so the whole password range is mapped at once: split it at block boundaries, map each piece to its
source range, fetch that recursively and reverse it with a slice. The recursion ends inside a short prefix of the
extended string (the seed grown by whole steps to <= GROW letters with a few slice operations), so the many short
blocks near the start never cost a hop of their own. The step of the a-th appended letter is computed exactly
as (isqrt(8a-7)+1)//2, without the baseline's correction loops. All the work is a few integer operations and str
slices per hop instead of a Python loop per letter.
"""
from math import isqrt

GROW = 64

PART2_OFFSET = 100_000_000_000_000  # part 2 moves the password start forward by 10^14 letters


def parse(data: bytes):
    """Lines ``Seed: abcde``, ``Password start: 60``, ``Password length: 8`` (any order) -> (seed, start, length)."""
    seed = start = length = None
    for line in data.split(b"\n"):
        key, colon, value = line.partition(b":")
        if not colon:
            continue
        if key == b"Seed":
            seed = value.strip().decode("ascii")
        elif key == b"Password start":
            start = int(value)
        elif key == b"Password length":
            length = int(value)
        else:
            raise ValueError(f"unknown field {key!r}")
    if seed is None or len(seed) < 2 or start is None or start < 1 or length is None or length < 0:
        raise ValueError("bad input")
    return seed, start, length


def _get(grown: str, size: int, seed_len: int, p: int, n: int) -> str:
    """Letters p .. p+n-1 (1-based) of the extended string; ``grown`` is its first ``size`` letters."""
    if p + n - 1 <= size:
        return grown[p - 1:p - 1 + n]
    parts = []
    while n > 0:
        if p <= size:
            m = size - p + 1
            if m > n:
                m = n
            parts.append(grown[p - 1:p - 1 + m])
        else:
            a = p - seed_len  # a-th appended letter, written by step k = smallest k with k(k+1)/2 >= a
            k = (isqrt(8 * a - 7) + 1) >> 1
            m = k * (k + 1) // 2 - a + 1  # letters left in step k's block
            if m > n:
                m = n
            src = 2 * k - 1 - (a - (k - 1) * k // 2 - 1)  # source of the first one; the rest descend
            parts.append(_get(grown, size, seed_len, src - m + 1, m)[::-1])
        p += m
        n -= m
    return parts[0] if len(parts) == 1 else "".join(parts)


def password(seed: str, start: int, length: int) -> str:
    """The ``length`` letters starting at 1-based ``start`` of the extended string."""
    grown = seed
    k = 1
    while len(grown) + k <= GROW:  # step k appends positions k..2k-1 reversed
        grown += grown[2 * k - 2:k - 2:-1] if k > 1 else grown[0]
        k += 1
    return _get(grown, len(grown), len(seed), start, length)


def extend(seed: str, steps: int) -> str:
    """The extended string after ``steps`` steps (brute force, for the tests)."""
    s = list(seed)
    for n in range(1, steps + 1):
        s.extend(reversed(s[n - 1:2 * n - 1]))
    return "".join(s)


def part1(data) -> str:
    seed, start, length = data
    return password(seed, start, length)


def part2(data) -> str:
    seed, start, length = data
    return password(seed, start + PART2_OFFSET, length)
