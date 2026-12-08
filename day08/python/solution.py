"""Day 8 solution.

Every appended letter is a copy of an earlier one (step k writes positions k..2k-1 in reverse), so the letter at any
position is found by following the copies back into the seed instead of building the string.
"""
from dataclasses import dataclass
from math import isqrt


@dataclass(frozen=True)
class Input:
    seed: str
    start: int   # 1-based position of the first password letter
    length: int


def parse(text: str) -> Input:
    """Lines ``Seed: abcde``, ``Password start: 60``, ``Password length: 8`` (any order)."""
    fields = dict(
        (key.strip(), value.strip())
        for key, _, value in (line.partition(":") for line in text.splitlines() if ":" in line)
    )
    return Input(fields["Seed"], int(fields["Password start"]), int(fields["Password length"]))


def triangle(k: int) -> int:
    """1 + 2 + ... + k: how many letters steps 1..k have appended."""
    return k * (k + 1) // 2


def step(n: int) -> int:
    """Smallest k with triangle(k) >= n (exact integer square root, then corrected)."""
    k = isqrt(2 * n)
    while triangle(k) < n:
        k += 1
    while k > 1 and triangle(k - 1) >= n:
        k -= 1
    return k


def letter_at(seed: str, position: int) -> str:
    """Letter at 1-based ``position`` of the extended string."""
    p = position
    while p > len(seed):
        n = p - len(seed)            # index among all appended letters (1-based)
        k = step(n)                  # the step that appended it
        j = n - triangle(k - 1) - 1  # offset inside step k's block (0-based)
        p = 2 * k - 1 - j
    return seed[p - 1]


def password(seed: str, start: int, length: int) -> str:
    return "".join(letter_at(seed, p) for p in range(start, start + length))


def extend(seed: str, steps: int) -> str:
    """The extended string after ``steps`` steps (brute force, for the tests)."""
    s = list(seed)
    for n in range(1, steps + 1):
        s.extend(reversed(s[n - 1:2 * n - 1]))
    return "".join(s)


def part1(data: Input) -> str:
    return password(data.seed, data.start, data.length)


PART2_OFFSET = 100_000_000_000_000  # part 2 moves the password start forward by 10^14 letters


def part2(data: Input) -> str:
    return password(data.seed, data.start + PART2_OFFSET, data.length)
