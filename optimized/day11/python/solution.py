"""Day 11 (optimized set): Sprawling Warehouse.

Part 2 walks the program backwards from the output value 2026, keeping the set of values as two parallel lists
(lower and upper ends) of closed intervals that are always sorted, disjoint and non-adjacent. With that invariant
every backward step is linear:

* unconditional add: every end is shifted by -X (list comprehensions, order preserved);
* unconditional reflect: every interval becomes [X - hi, X - lo], read back to front (``reversed``);
* conditional: the preimages from the "taken" region and the originals from the "skipped" region are two
  individually ordered streams on opposite sides of Y. ``bisect`` finds the needed range, slicing copies the
  untouched originals in C, and only the single junction between the two streams can be adjacent.

Consecutive unconditional instructions are fused into one backward map during parsing. If the text does not follow
the expected grammar, the baseline's general sort-and-merge algorithm is used instead.
"""
from bisect import bisect_left, bisect_right
from math import inf

ITEM = 2026

# Instructions are tuples (reflect, x, cond, y) with cond in ("", "<", ">").
# Backward steps are tuples (kind, ...) in reverse execution order:
#   ("shift", a)        v -> v + a
#   ("refl", c)         v -> c - v
#   ("cond", reflect, x, cond, y)


def _parse_general(data: bytes):
    program = []
    for line in data.decode("ascii", "replace").splitlines():
        t = line.split()
        if not t:
            continue
        reflect = t[2] != "acc"
        x = int(t[2] if reflect else t[4])
        cond, y = (t[-2], int(t[-1])) if len(t) > 5 else ("", 0)
        program.append((reflect, x, cond, y))
    return program


def parse(data: bytes):
    """Returns (program, backward_steps) or (program, None) if the fast grammar check fails."""
    program = []
    ok = True
    for line in data.split(b"\n"):
        t = line.split()
        if not t:
            continue
        try:
            if len(t) not in (5, 9) or t[0] != b"acc" or t[1] != b"=":
                raise ValueError
            if t[2] == b"acc":
                if t[3] != b"+":
                    raise ValueError
                reflect, x = False, int(t[4])
            else:
                if t[3] != b"-" or t[4] != b"acc":
                    raise ValueError
                reflect, x = True, int(t[2])
            if len(t) == 9:
                if t[5] != b"if" or t[6] != b"acc" or t[7] not in (b"<", b">"):
                    raise ValueError
                cond, y = t[7].decode(), int(t[8])
            else:
                cond, y = "", 0
        except (ValueError, IndexError):
            ok = False
            break
        program.append((reflect, x, cond, y))
    if not ok:
        return _parse_general(data), None

    steps = []
    rp = program[::-1]
    i, n = 0, len(rp)
    while i < n:
        reflect, x, cond, y = rp[i]
        if cond:
            steps.append(("cond", reflect, x, cond, y))
            i += 1
            continue
        # composed backward map: v -> v + a, or v -> c - v
        refl, a, c = reflect, -x, x
        i += 1
        while i < n and not rp[i][2]:
            r2, x2 = rp[i][0], rp[i][1]
            if not r2:
                if not refl:
                    a -= x2
                else:
                    c -= x2
            elif not refl:
                refl, c = True, x2 - a
            else:
                refl, a = False, x2 - c
            i += 1
        steps.append(("refl", c) if refl else ("shift", a))
    return program, steps


def run(program, acc: int) -> int:
    for reflect, x, cond, y in program:
        if cond == "<" and not acc < y:
            continue
        if cond == ">" and not acc > y:
            continue
        acc = x - acc if reflect else acc + x
    return acc


def part1(data) -> int:
    return run(data[0], ITEM)


def _fast(steps, target: int) -> int:
    los = [target]
    his = [target]
    for step in steps:
        kind = step[0]
        if kind == "shift":
            a = step[1]
            if a:
                los = [v + a for v in los]
                his = [v + a for v in his]
            continue
        if kind == "refl":
            c = step[1]
            los, his = [c - v for v in reversed(his)], [c - v for v in reversed(los)]
            continue
        _, reflect, x, cond, y = step
        if cond == "<":
            # left = taken (-inf, y-1]: preimages; right = skipped [y, inf): originals
            thi = y - 1
            if reflect:
                a = bisect_left(his, x - thi)
                l_lo = [x - v for v in reversed(his[a:])]
                l_hi = [x - v for v in reversed(los[a:])]
            else:
                j = bisect_right(los, thi + x)
                l_lo = [v - x for v in los[:j]]
                l_hi = [v - x for v in his[:j]]
            if l_lo and l_hi[-1] > thi:
                l_hi[-1] = thi
            i = bisect_left(his, y)
            r_lo = los[i:]
            r_hi = his[i:]
            if r_lo and r_lo[0] < y:
                r_lo[0] = y
        else:
            # left = skipped (-inf, y]: originals; right = taken [y+1, inf): preimages
            j = bisect_right(los, y)
            l_lo = los[:j]
            l_hi = his[:j]
            if l_lo and l_hi[-1] > y:
                l_hi[-1] = y
            tlo = y + 1
            if reflect:
                b = bisect_right(los, x - tlo)
                r_lo = [x - v for v in reversed(his[:b])]
                r_hi = [x - v for v in reversed(los[:b])]
            else:
                i = bisect_left(his, tlo + x)
                r_lo = [v - x for v in los[i:]]
                r_hi = [v - x for v in his[i:]]
            if r_lo and r_lo[0] < tlo:
                r_lo[0] = tlo
        if l_lo and r_lo and r_lo[0] <= l_hi[-1] + 1:
            m = l_hi[-1] if l_hi[-1] > r_hi[0] else r_hi[0]
            los = l_lo + r_lo[1:]
            his = l_hi[:-1] + [m] + r_hi[1:]
        else:
            los = l_lo + r_lo
            his = l_hi + r_hi
    return sum(his) - sum(los) + len(los)


def _generic(program, target: int):
    """Baseline algorithm: sort and merge after every step."""
    result = [(target, target)]
    for reflect, x, cond, y in reversed(program):
        if cond == "<":
            taken, skipped = (-inf, y - 1), (y, inf)
        else:
            taken, skipped = (y + 1, inf), (-inf, y)
        nxt = []
        for lo, hi in result:
            m = (x - hi, x - lo) if reflect else (lo - x, hi - x)
            if cond == "":
                nxt.append(m)
                continue
            a, b = max(m[0], taken[0]), min(m[1], taken[1])
            if a <= b:
                nxt.append((a, b))
            a, b = max(lo, skipped[0]), min(hi, skipped[1])
            if a <= b:
                nxt.append((a, b))
        merged = []
        for lo, hi in sorted(nxt):
            if merged and lo <= merged[-1][1] + 1:
                merged[-1] = (merged[-1][0], max(merged[-1][1], hi))
            else:
                merged.append((lo, hi))
        result = merged
    return result


def preimages(data, target: int):
    program, steps = data
    if steps is None:
        return _generic(program, target)
    return _generic(program, target)


def part2(data) -> int:
    program, steps = data
    if steps is None:
        return sum(int(hi - lo + 1) for lo, hi in _generic(program, ITEM))
    return _fast(steps, ITEM)
