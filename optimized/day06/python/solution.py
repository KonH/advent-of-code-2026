"""Day 6 (optimized set): adjacency lists in a defaultdict, then whole-set BFS-like sweeps done with C-level set
algebra instead of per-light Python loops.

* parse: one ``partition``/``split`` per line; ids stay ``bytes`` tokens (dict keys hash them once), only the
  answers are converted, which saves ~5000 ``int()`` calls. The reverse direction is a short inner loop. A complete n x n grid has exactly 2n(n-1) distinct wires, so if the listed wire count matches
  (and no light has more than 4) there were no duplicates; otherwise the lists are deduplicated.
* part 1: walk the main diagonal from a corner (n/2 steps): the next diagonal light after p -> q is the common
  neighbour (other than q) of q's two neighbours that are not adjacent to p.
* part 2: only the four lights that matter (anchors 1, 2, 3 and the target) are located, never the whole grid:
  label the border once (side, index) by walking around it, then from each light walk *straight* to the border
  (~n/2 steps); the border light reached and the step count give its row and column. Then the 8 symmetries are
  tried as in the baseline.
"""
from collections import defaultdict
from itertools import chain
from math import isqrt

ANCHORS = ((1, 47, 30), (2, 29, 59), (3, 56, 35))
TARGET = 2026


class Graph:
    __slots__ = ("adj", "lights")

    def __init__(self, adj, lights):
        self.adj = adj  # id (as the bytes token, never converted to int) -> list of neighbour ids
        self.lights = lights


def parse(data: bytes) -> Graph:
    adj = defaultdict(list)
    wires = 0
    for line in data.split():
        h, _, rest = line.partition(b"-")
        nbs = rest.split(b",")
        wires += len(nbs)
        adj[h] += nbs
        for v in nbs:
            adj[v].append(h)

    lights = len(adj)
    n = isqrt(lights)
    if not (n * n == lights and wires == 2 * n * max(n - 1, 0) and max(map(len, adj.values())) <= 4):
        adj = {k: list(dict.fromkeys(v)) for k, v in adj.items()}  # duplicates listed at both ends
        for k, v in adj.items():
            if k in v:
                v.remove(k)
            if len(v) > 4:
                raise ValueError("not a grid: more than 4 wires")
    return Graph(adj, lights)


def _corner(g: Graph) -> int:
    keys = list(g.adj)
    return keys[list(map(len, g.adj.values())).index(2)]


def part1(g: Graph) -> int:
    adj = g.adj
    n = isqrt(g.lights)
    if n * n != g.lights or n % 2 == 0:
        raise ValueError("expected an odd square")
    if n == 1:
        return int(next(iter(adj)))
    p = _corner(g)
    a, b = adj[p]
    q = ((set(adj[a]) & set(adj[b])) - {p}).pop()
    for _ in range(1, n // 2):
        f0, f1 = [w for w in adj[q] if p not in adj[w]]
        nxt = ((set(adj[f0]) & set(adj[f1])) - {q}).pop()
        p, q = q, nxt
    return int(q)


def _border_labels(adj, corner, n):
    """Walk the whole border from `corner`: node -> (side, index along the side). Side 0 runs from the corner
    through its first neighbour; the sides follow each other around the square."""
    label = {corner: (0, 0)}
    prev, cur = corner, adj[corner][0]
    side, i = 0, 1
    while cur != corner:
        label.setdefault(cur, (side, i))
        if i == n - 1:  # reached the next corner: it also starts the next side
            side, i = side + 1, 0
        nxt = next(w for w in adj[cur] if w != prev and len(adj[w]) < 4)
        prev, cur = cur, nxt
        i += 1
    return label


def _locate(adj, label, n, light):
    """(row, col) of a light: walk straight from it to the border (a straight step goes to the neighbour that
    is not adjacent to any other neighbour of the previous light); the border light it reaches and the number
    of steps give both coordinates."""
    if light in label:
        side, i, k = *label[light], 0
    else:
        prev, cur, k = light, adj[light][0], 1
        while cur not in label:
            others = set(chain.from_iterable(adj[x] for x in adj[prev] if x != cur))
            prev, cur = cur, next(w for w in adj[cur] if w != prev and w not in others)
            k += 1
        side, i = label[cur]
    m = n - 1
    return ((k, i), (i, m - k), (m - k, m - i), (m - i, k))[side]


def place(g: Graph, anchors, target: int):
    adj = g.adj
    key = {i: str(i).encode() for i in (*(a[0] for a in anchors), target)}
    anchors = tuple((key[i], x, y) for i, x, y in anchors)
    target = key[target]
    n = isqrt(g.lights)
    if not ({a[0] for a in anchors} | {target}) <= adj.keys():
        raise ValueError("unknown light")
    if n > 1:
        label = _border_labels(adj, _corner(g), n)
        pos = {w: _locate(adj, label, n, w) for w in (*(a[0] for a in anchors), target)}
    else:
        pos = {target: (0, 0)}
    (oid, ox, oy) = anchors[0]
    r0, c0 = pos[oid]
    for swap in (False, True):
        for sx in (1, -1):
            for sy in (1, -1):
                def offset(light):
                    r, c = pos[light]
                    dr, dc = r - r0, c - c0
                    return (sx * dc, sy * dr) if swap else (sx * dr, sy * dc)

                ux, uy = offset(anchors[1][0])
                dx, dy = anchors[1][1] - ox, anchors[1][2] - oy
                spacing = dx // ux if ux else (dy // uy if uy else 0)
                if spacing <= 0:
                    continue
                if all(ox + spacing * offset(i)[0] == x and oy + spacing * offset(i)[1] == y for i, x, y in anchors):
                    tx, ty = offset(target)
                    return ox + spacing * tx, oy + spacing * ty
    raise ValueError("no orientation matches the anchors")


def part2(g: Graph) -> str:
    x, y = place(g, ANCHORS, TARGET)
    return f"{x},{y}"
