"""Day 1: count every ID with a Counter, rank the distinct IDs by count, multiply the first three."""
from collections import Counter
from math import prod


def parse(text: str) -> list[int]:
    return [int(token) for token in text.split()]


def _product_of_three(ids: list[int], most_common: bool) -> int:
    counts = Counter(ids)
    sign = -1 if most_common else 1
    ranked = sorted(counts, key=lambda i: (sign * counts[i], i))  # ties: smaller ID first
    return prod(ranked[:3])


def part1(ids: list[int]) -> int:
    return _product_of_three(ids, most_common=True)


def part2(ids: list[int]) -> int:
    return _product_of_three(ids, most_common=False)
