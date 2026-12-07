"""Day 6: untangle the wiring graph into its square grid with two breadth-first searches from adjacent corners."""
from collections import deque
from dataclasses import dataclass
from math import isqrt

ANCHORS = [(1, 47, 30), (2, 29, 59), (3, 56, 35)]  # (light id, x, y) from the statement
TARGET_ID = 2026


@dataclass
class Wiring:
    adjacent: dict[int, list[int]]  # light id -> neighbours, in first-seen order of the ids


def parse(text: str) -> Wiring:
    adjacent: dict[int, list[int]] = {}

    def link(a: int, b: int) -> None:
        nbrs = adjacent.setdefault(a, [])
        if b not in nbrs:
            nbrs.append(b)

    for line in text.split():
        head, _, tail = line.partition("-")
        a = int(head)
        for part in tail.split(","):
            b = int(part)
            link(a, b)
            link(b, a)
    return Wiring(adjacent)


def distances(w: Wiring, start: int) -> dict[int, int]:
    dist = {start: 0}
    queue = deque([start])
    while queue:
        v = queue.popleft()
        for n in w.adjacent[v]:
            if n not in dist:
                dist[n] = dist[v] + 1
                queue.append(n)
    return dist


def untangle(w: Wiring) -> tuple[int, dict[int, tuple[int, int]]]:
    """Returns (size, light id -> (row, col)). Graph distance from a corner is the Manhattan distance."""
    n = isqrt(len(w.adjacent))
    corners = [i for i, nbrs in w.adjacent.items() if len(nbrs) == 2]
    a = corners[0]
    from_a = distances(w, a)
    b = next(c for c in corners if from_a[c] == n - 1)
    from_b = distances(w, b)
    return n, {i: ((from_a[i] + from_b[i] - (n - 1)) // 2, (from_a[i] - from_b[i] + (n - 1)) // 2) for i in w.adjacent}


def part1(w: Wiring) -> int:
    n, where = untangle(w)
    return next(i for i, cell in where.items() if cell == (n // 2, n // 2))


ORIENTATIONS = [(swap, sx, sy) for swap in (False, True) for sx in (1, -1) for sy in (1, -1)]


def place(w: Wiring, anchors: list[tuple[int, int, int]], light: int) -> tuple[int, int]:
    """Try the 8 rotations/reflections; the spacing is fixed by the first two anchors and must fit all of them."""
    _, where = untangle(w)
    oid, ox, oy = anchors[0]
    r0, c0 = where[oid]

    def offset(o, i):
        swap, sx, sy = o
        dr, dc = where[i][0] - r0, where[i][1] - c0
        return (sx * dc, sy * dr) if swap else (sx * dr, sy * dc)

    for o in ORIENTATIONS:
        ux, uy = offset(o, anchors[1][0])
        dx, dy = anchors[1][1] - ox, anchors[1][2] - oy
        spacing = int(dx / ux) if ux else int(dy / uy)  # truncating division, like the other languages
        if spacing <= 0:
            continue
        if all((ox + spacing * px, oy + spacing * py) == (x, y)
               for (i, x, y) in anchors for (px, py) in [offset(o, i)]):
            tx, ty = offset(o, light)
            return ox + spacing * tx, oy + spacing * ty
    raise ValueError("no orientation matches the anchors")


def part2(w: Wiring) -> str:
    x, y = place(w, ANCHORS, TARGET_ID)
    return f"{x},{y}"
