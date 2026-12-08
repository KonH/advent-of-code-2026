"""Day 7 (optimized set).

* parse: one ``split()`` per line; the word count tells the rule kind. Names stay ``bytes`` (dict keys, never
  mapped to ids); rules are grouped by kind into three lists of tuples.
* part 1: the baseline's forward worklist ("any one rule is enough"), on dicts keyed by name.
* part 2: instead of Gauss-Jordan over all 812 equations with Fractions:
    1. "at"/offset rules only fix differences: a weighted union-find with potentials merges them (value(n) =
       V(root) + pot(n); the origin is an extra node with value 0). Coordinates are packed into one int
       (x * 2^40 + y) so a potential is one integer.
    2. Every "between" rule is one equation over component values (<= 3 terms).
    3. Sparse elimination modulo the Mersenne prime 2^61-1: always eliminate a variable with the fewest rows
       (lazy ``heapq``), fraction-free row updates (E <- a*E - b*R), drop the pivot row (it only defines its
       variable). X's variable is never a pivot, so X is determined iff a row {X: c} is left; value = rhs / c,
       read as a symmetric residue.
"""
from heapq import heapify, heappop, heappush

P = (1 << 61) - 1
SHIFT = 40
BASE = 1 << SHIFT
HALF = BASE >> 1
ORIGIN = b""  # never a real name (names are non-empty)


class Manual:
    __slots__ = ("ats", "offsets", "betweens")

    def __init__(self, ats, offsets, betweens):
        self.ats = ats  # (target, x, y)
        self.offsets = offsets  # (target, a, dx, dy)
        self.betweens = betweens  # (target, a, b)


def parse(data: bytes) -> Manual:
    ats, offsets, betweens = [], [], []
    for line in data.split(b"\n"):
        w = line.split()
        n = len(w)
        if n == 6:
            betweens.append((w[0], w[3], w[5]))
        elif n == 5:
            dx, dy = w[2].split(b",")
            offsets.append((w[0], w[4], int(dx), int(dy)))
        elif n == 4:
            x, y = w[3].split(b",")
            ats.append((w[0], int(x), int(y)))
        elif n:
            raise ValueError(f"unexpected line: {line!r}")
    return Manual(ats, offsets, betweens)


def resolve(m: Manual) -> dict:
    """Forward worklist: a rule fires once all its references are known; the first rule to fire fixes its target."""
    pos = {}
    waiting = {}
    pending = {}
    ready = []
    for t, x, y in m.ats:
        ready.append((t, x, y))
    for r in m.offsets:
        waiting.setdefault(r[1], []).append(r)
        pending[r] = 1
    for r in m.betweens:
        t, a, b = r
        waiting.setdefault(a, []).append(r)
        if b != a:
            waiting.setdefault(b, []).append(r)
        pending[r] = 1 if a == b else 2
    i = 0
    while i < len(ready):
        t, x, y = ready[i]
        i += 1
        if t in pos:
            continue
        pos[t] = (x, y)
        for r in waiting.get(t, ()):
            c = pending[r] - 1
            pending[r] = c
            if c == 0:
                if len(r) == 4:
                    ax, ay = pos[r[1]]
                    ready.append((r[0], ax + r[2], ay + r[3]))
                else:
                    ax, ay = pos[r[1]]
                    bx, by = pos[r[2]]
                    ready.append((r[0], (ax + bx) // 2, (ay + by) // 2))
    return pos


def part1(m: Manual) -> str:
    x, y = resolve(m)[b"SHOVEL"]
    return f"{x},{y}"


def _unpack(v: int):
    y = ((v + HALF) & (BASE - 1)) - HALF
    return (v - y) >> SHIFT, y


def solve(m: Manual, name: bytes):
    """Position of `name` if the whole system determines it, else None."""
    parent = {}
    pot = {}

    def find(v):
        path = []
        while True:
            p = parent.get(v)
            if p is None:
                parent[v] = v
                pot[v] = 0
                break
            if p == v:
                break
            path.append(v)
            v = p
        acc = 0
        for u in reversed(path):  # top of the path first: each parent is already relative to the root
            acc += pot[u]
            pot[u] = acc
            parent[u] = v
        return v

    for t, x, y in m.ats:
        rt, ro = find(t), find(ORIGIN)
        if rt != ro:
            parent[rt] = ro
            pot[rt] = pot[ORIGIN] + (x << SHIFT) + y - pot[t]
    for t, a, dx, dy in m.offsets:
        rt, ra = find(t), find(a)
        if rt != ra:
            parent[rt] = ra
            pot[rt] = pot[a] + (dx << SHIFT) + dy - pot[t]
    ro = find(ORIGIN)
    vo = -pot[ORIGIN]
    if name not in parent and not any(name in r for r in m.betweens):
        return None
    rx = find(name)
    if rx == ro:
        return _unpack(vo + pot[name])

    rows = []
    occ = {}
    for t, a, b in m.betweens:
        row = {}
        rhs = 0
        for v, c in ((t, 2), (a, -1), (b, -1)):
            root = find(v)
            rhs -= c * pot[v]
            if root == ro:
                rhs -= c * vo
            else:
                row[root] = row.get(root, 0) + c
        row = {k: c % P for k, c in row.items() if c}
        rx_, ry_ = _unpack(rhs)
        i = len(rows)
        rows.append([row, rx_ % P, ry_ % P])
        for k in row:
            occ.setdefault(k, set()).add(i)
    if rx not in occ:
        return None
    heap = [(len(s), k) for k, s in occ.items() if k != rx]
    heapify(heap)
    while heap:
        c, v = heappop(heap)
        s = occ.get(v)
        if s is None or c != len(s):
            continue
        del occ[v]
        if not s:
            continue
        r = min(s, key=lambda i: len(rows[i][0]))
        R, Rx, Ry = rows[r]
        a = R[v]
        for i in s:
            if i == r:
                continue
            row = rows[i]
            E = row[0]
            bc = E.pop(v)
            for k in E:
                E[k] = E[k] * a % P
            for k, cr in R.items():
                if k == v:
                    continue
                nv = (E.get(k, 0) - bc * cr) % P
                if nv:
                    if k not in E:
                        occ[k].add(i)
                        if k != rx:
                            heappush(heap, (len(occ[k]), k))
                    E[k] = nv
                elif k in E:
                    del E[k]
                    occ[k].discard(i)
                    if k != rx:
                        heappush(heap, (len(occ[k]), k))
            row[1] = (row[1] * a - bc * Rx) % P
            row[2] = (row[2] * a - bc * Ry) % P
        for k in R:
            if k != v:
                occ[k].discard(r)
                if k != rx:
                    heappush(heap, (len(occ[k]), k))
        rows[r] = None
    for row in rows:
        if row is not None and len(row[0]) == 1 and rx in row[0]:
            inv = pow(row[0][rx], P - 2, P)
            vx, vy = row[1] * inv % P, row[2] * inv % P
            vx, vy = (vx - P if vx > P // 2 else vx), (vy - P if vy > P // 2 else vy)
            if abs(vx) > 1 << 36 or abs(vy) > 1 << 36:
                raise ValueError("position is not an integer")
            px, py = _unpack(pot[name])
            return vx + px, vy + py
    return None


def part2(m: Manual) -> str:
    p = solve(m, b"X")
    if p is None:
        raise ValueError("X is not determined")
    return f"{p[0]},{p[1]}"
