"""Day 1 (optimized set): everything heavy runs inside C-implemented builtins.

parse: the real input is fixed-width ("ddd\\n" records), so the bytes are reinterpreted as 32-bit words with
``array('I', data)`` (one record = one word, no tokenising) and counted by ``Counter`` in C. Keys are raw words;
an ID is decoded only for the handful of candidates. Other layouts fall back to ``Counter(data.split())``.
parts: the three best counts come from ``sorted(counts.values())`` (C sort of ~900 ints); the few IDs that can reach
the top three are located with ``list.count`` / ``list.index`` (C scans, no Python bytecode per ID); only those are
decoded and ranked (ties: smaller ID first). IDs are assumed to be written without leading
zeros, so equal IDs are equal tokens.
"""
from array import array
from collections import Counter


def parse(data: bytes) -> Counter:
    n = len(data) >> 2
    if len(data) & 3 == 0 and data[3::4] == b"\n" * n and data[:-1].count(b"\n") == n - 1:
        return Counter(array("I", data))  # keys: little-endian words b"ddd\n"
    return Counter(data.split())  # keys: byte tokens


def _id(key) -> int:
    return int(key.to_bytes(4, "little")[:3]) if type(key) is int else int(key)


def part1(counts: Counter) -> int:
    return _top3(counts, most_common=True)


def part2(counts: Counter) -> int:
    return _top3(counts, most_common=False)


def _top3(counts: Counter, most_common: bool) -> int:
    keys, vals = list(counts), list(counts.values())
    ordered = sorted(vals)  # C sort of ~900 small ints
    best = ordered[-3:] if most_common else ordered[:3]
    third = best[0] if most_common else best[2]
    # every ID whose count can reach the top three: all counts strictly better than the third, plus all ties with it
    cands = []
    for x in set(best):
        need = vals.count(x) if x == third else best.count(x)  # C scans
        i = -1
        for _ in range(need):
            i = vals.index(x, i + 1)  # C scan; small ints are shared objects, so == is an identity check
            cands.append((-x if most_common else x, _id(keys[i])))
    cands.sort()
    return cands[0][1] * cands[1][1] * cands[2][1]
