"""Day 10 (optimized set): Icy Expanse – the C++/Rust design, with the per-tile loops pushed into C where possible.

* Parse: one padded byte string per region (a wall border, stride = width + 2) and two big-integer masks with
  one bit per tile (open tiles, shelters), built with `bytes.translate` + `int(..., 2)`.
* Part 1: every robot sits alone in its own walled-off maze, so the robot -> shelter assignment falls apart into one
  choice per maze. A big-integer flood fill (four shifts and one mask per BFS layer over the whole region) gives the
  distance to the nearest shelter and consumes the robot's component; a robot whose tile was already consumed shares
  a maze with an earlier robot and sends the region to the general subset DP of the baseline.
* Part 2: A* over the joint state with a bucket queue (LIFO inside a bucket, pathmax) and stronger pair bounds:
  - a pair where one maze fits a 64-tile bounding box: exact pair distances by a layered reverse BFS in which the
    positions of the small maze are one 64-bit integer per tile of the other maze (a predecessor step is a shift and
    two masks);
  - a pair of tree mazes with one shelter each: the shortest common supersequence of the two robots' remaining paths
    (every broadcast sequence contains each robot's tree path as a subsequence), from a bit-parallel LCS where one
    big integer is a whole LCS row;
  - only the 16 pairs with the largest bound at the start are kept.
"""

NONE = -1
MAX_PAIRS = 16

OPEN = bytes(0 if c == ord("#") else 1 for c in range(256))
SHEL = bytes(1 if c == ord("S") else 0 for c in range(256))
OPEN01 = bytes(ord("0") if c == ord("#") else ord("1") for c in range(256))
SHEL01 = bytes(ord("1") if c == ord("S") else ord("0") for c in range(256))


class Region:
    __slots__ = ("stride", "grid", "open", "shelter", "robots", "open_mask", "shelter_mask")


def _region(block: bytes) -> Region:
    rows = block.split()
    width = max(map(len, rows))
    stride = width + 2
    wall = b"#" * stride
    grid = b"".join([wall, *[b"#" + row.ljust(width, b"#") + b"#" for row in rows], wall])
    r = Region()
    r.stride, r.grid = stride, grid
    r.open = grid.translate(OPEN)
    r.shelter = grid.translate(SHEL)
    r.open_mask = int(grid[::-1].translate(OPEN01), 2)  # bit i = tile i
    r.shelter_mask = int(grid[::-1].translate(SHEL01), 2)
    robots, i = [], grid.find(b"@")
    while i >= 0:
        robots.append(i)
        i = grid.find(b"@", i + 1)
    r.robots = robots
    return r


def parse(data):
    if isinstance(data, str):
        data = data.encode()
    return [_region(b) for b in data.replace(b"\r", b"").split(b"\n\n") if b.strip()]


# ---------------------------------------------------------------------------------------------- part 1

def region_cost_generic(r: Region) -> int:
    """Baseline path: BFS distances of every robot and the minimum assignment over subsets of shelters."""
    s = r.stride
    shelters = [i for i, v in enumerate(r.shelter) if v]
    cost = []
    for robot in r.robots:
        dist = {robot: 0}
        q = [robot]
        for c in q:
            for nb in (c - s, c + s, c - 1, c + 1):
                if r.open[nb] and nb not in dist:
                    dist[nb] = dist[c] + 1
                    q.append(nb)
        cost.append([dist.get(t, -1) for t in shelters])
    k, m = len(r.robots), len(shelters)
    best = {0: 0}
    for mask in sorted(range(1 << m), key=int.bit_count):
        if mask not in best or mask.bit_count() >= k:
            continue
        i = mask.bit_count()
        for j in range(m):
            if not mask >> j & 1 and cost[i][j] >= 0:
                n = mask | 1 << j
                best[n] = min(best.get(n, 1 << 62), best[mask] + cost[i][j])
    return min(v for mask, v in best.items() if mask.bit_count() == k)


def region_cost(r: Region) -> int:
    up = r.stride
    free, shel = r.open_mask, r.shelter_mask
    total = 0
    for robot in r.robots:
        bit = 1 << robot
        if not free & bit:
            return region_cost_generic(r)
        free ^= bit
        front, depth, nearest = bit, 0, -1
        while front:
            if nearest < 0 and front & shel:
                nearest = depth
            front = ((front << 1) | (front >> 1) | (front << up) | (front >> up)) & free
            free ^= front
            depth += 1
        if nearest < 0:
            return region_cost_generic(r)
        total += nearest
    return total


def part1(data) -> int:
    out = 1
    for r in data:
        out *= region_cost(r)
    return out


# ---------------------------------------------------------------------------------------------- mazes

class Maze:
    __slots__ = ("n", "start", "mvd", "d1", "box_ok", "bit", "cells", "goals", "can", "delta", "rev", "jlen",
                 "scs_ok")


def build_mazes(r: Region):
    """Mazes of all robots, tiles numbered in BFS order from the shelters; None if two robots share a component."""
    s, op, sh = r.stride, r.open, r.shelter
    deltas = (-s, s, -1, 1)
    owner = set()
    out = []
    for robot in r.robots:
        if robot in owner:
            return None
        comp = [robot]
        seen = {robot}
        edges2 = 0
        for c in comp:
            for d in deltas:
                nb = c + d
                if op[nb]:
                    edges2 += 1
                    if nb not in seen:
                        seen.add(nb)
                        comp.append(nb)
        owner |= seen
        order = [c for c in comp if sh[c]]
        if not order:
            raise ValueError("a robot cannot reach any shelter")
        n = len(comp)
        m = Maze()
        m.n = n
        m.scs_ok = len(order) == 1 and edges2 // 2 + 1 == n
        loc = {c: i for i, c in enumerate(order)}
        d1 = [0] * len(order)
        par = [-1] * len(order)
        pdir = [0] * len(order)
        for c in order:
            h = loc[c]
            for d in range(4):
                nb = c + deltas[d]
                if op[nb] and nb not in loc:
                    loc[nb] = len(order)
                    order.append(nb)
                    d1.append(d1[h] + 1)
                    par.append(h)
                    pdir.append(d ^ 1)
        m.d1 = d1
        m.start = loc[robot]
        m.mvd = [[loc[c + dl] if op[c + dl] else x for x, c in enumerate(order)] for dl in deltas]
        m.box_ok = False
        if n <= 64:
            rows = [c // s for c in order]
            cols = [c % s for c in order]
            min_r, min_c = min(rows), min(cols)
            bw, bh = max(cols) - min_c + 1, max(rows) - min_r + 1
            if bw * bh <= 64:
                m.box_ok = True
                m.delta = (-bw, bw, -1, 1)
                m.bit = [(rr - min_r) * bw + cc - min_c for rr, cc in zip(rows, cols)]
                m.cells = sum(1 << b for b in m.bit)
                m.goals = sum(1 << b for b, dd in zip(m.bit, d1) if dd == 0)
                m.can = [sum(1 << m.bit[x] for x in range(n) if mv[x] != x) for mv in m.mvd]
        if m.scs_ok:
            length = d1[m.start]
            rev = [0] * length
            on_path = [False] * n
            c = m.start
            while c >= 0:
                on_path[c] = True
                if d1[c]:
                    rev[d1[c] - 1] = pdir[c]
                c = par[c]
            m.rev = rev
            jlen = [0] * n
            for x in range(n):  # parents come first in BFS order
                jlen[x] = d1[x] if on_path[x] else jlen[par[x]]
            m.jlen = jlen
        out.append(m)
    return out


# ---------------------------------------------------------------------------------------------- pair bounds

def exact_pair(a: Maze, b: Maze):
    """Exact broadcast distances for a and b alone, table[x * 64 + b.bit[y]], by a layered reverse BFS."""
    na = a.n
    dist = [NONE] * (na * 64)
    seen = [0] * na
    for x in range(na):
        if a.d1[x] == 0:
            seen[x] = b.goals
    front = seen[:]
    stay = [b.cells & ~c for c in b.can]
    dirs = [(a.mvd[d], b.delta[d], b.can[d], stay[d]) for d in range(4)]
    level = 0
    rng = range(na)
    while True:
        for x in rng:
            f = front[x]
            base = x * 64
            while f:
                low = f & -f
                dist[base + low.bit_length() - 1] = level
                f ^= low
        nxt = [0] * na
        for mv, sh, can, st in dirs:
            if sh > 0:
                for px in rng:
                    f = front[mv[px]]
                    if f:
                        nxt[px] |= (f >> sh & can) | (f & st)
            else:
                sh = -sh
                for px in rng:
                    f = front[mv[px]]
                    if f:
                        nxt[px] |= (f << sh & can) | (f & st)
        any_new = False
        for x in rng:
            v = nxt[x] & ~seen[x]
            if v:
                nxt[x] = v
                seen[x] |= v
                any_new = True
            else:
                nxt[x] = 0
        if not any_new:
            return dist
        front = nxt
        level += 1


def scs_rows(a: Maze, b: Maze):
    """Bit-parallel LCS rows: row t is one big integer whose zero bits below len count lcs(a.rev[:t], b.rev[:len])."""
    nb = len(b.rev)
    full = (1 << nb) - 1
    match = [0, 0, 0, 0]
    for j, c in enumerate(b.rev):
        match[c] |= 1 << j
    v = full
    rows = [v]
    for c in a.rev:
        u = v & match[c]
        v = ((v + u) | (v & ~u)) & full
        rows.append(v)
    return rows


# ---------------------------------------------------------------------------------------------- A*

def broadcast_cost(r: Region) -> int:
    ms = build_mazes(r)
    if ms is None:
        raise ValueError("two robots share one maze")
    k = len(ms)
    if k == 0:
        return 0
    exact, scs = [], []
    for i in range(k):
        for j in range(i + 1, k):
            mi, mj = ms[i], ms[j]
            if mi.box_ok or mj.box_ok:
                a, b = (j, i) if not mj.box_ok or (mi.box_ok and mi.n > mj.n) else (i, j)
                exact.append((len(exact) + len(scs), a, b, exact_pair(ms[a], ms[b]), ms[b].bit))
            elif mi.scs_ok and mj.scs_ok:
                masks = [(1 << t) - 1 for t in range(len(mj.rev) + 1)]
                scs.append((len(exact) + len(scs), i, j, scs_rows(mi, mj), mi.jlen, mj.jlen, mi.d1, mj.d1, masks))

    def bound_exact(p, s):
        return p[3][s[p[1]] * 64 + p[4][s[p[2]]]]

    def bound_scs(p, s):
        _, i, j, rows, ja, jb, da, db, masks = p
        x, y = s[i], s[j]
        la, lb = ja[x], jb[y]
        v = la + (rows[la] & masks[lb]).bit_count()  # la + lb - lcs, lcs = lb - ones below lb
        return max(v, da[x], db[y])

    start = tuple(m.start for m in ms)
    if len(exact) + len(scs) > MAX_PAIRS:
        scored = sorted([(-bound_exact(p, start), p[0], 0, p) for p in exact] +
                        [(-bound_scs(p, start), p[0], 1, p) for p in scs], key=lambda t: (t[0], t[1]))[:MAX_PAIRS]
        exact = [t[3] for t in scored if t[2] == 0]
        scs = [t[3] for t in scored if t[2] == 1]
    covered = set()
    for p in exact + scs:
        covered.update((p[1], p[2]))
    singles = [(i, ms[i].d1) for i in range(k) if i not in covered]
    ex = [(p[3], p[1], p[2], p[4]) for p in exact]

    def h(s):
        best = 0
        for t, i, j, bb in ex:
            v = t[s[i] * 64 + bb[s[j]]]
            if v < 0:
                return -1
            if v > best:
                best = v
        for p in scs:
            v = bound_scs(p, s)
            if v > best:
                best = v
        for i, d1 in singles:
            if d1[s[i]] > best:
                best = d1[s[i]]
        return best

    h0 = h(start)
    if h0 < 0:
        raise ValueError("the robots can never all be in shelters at once")
    d1s = [m.d1 for m in ms]
    moves = [[m.mvd[d] for m in ms] for d in range(4)]
    best = {start: 0}
    buckets = [[(start, 0)]]
    f = 0
    while f < len(buckets):
        bucket = buckets[f]
        while bucket:
            state, g = bucket.pop()
            if best[state] < g:
                continue
            if not any([d[p] for d, p in zip(d1s, state)]):
                return g
            g1 = g + 1
            for mv in moves:
                nxt = tuple([m[p] for m, p in zip(mv, state)])
                old = best.get(nxt)
                if old is not None and old <= g1:
                    continue
                hv = h(nxt)
                if hv < 0:
                    continue
                best[nxt] = g1
                fb = g1 + hv - h0
                if fb < f:
                    fb = f
                while fb >= len(buckets):
                    buckets.append([])
                buckets[fb].append((nxt, g1))
        f += 1
    raise ValueError("the robots can never all be in shelters at once")


def part2(data) -> int:
    out = 1
    for r in data:
        out *= broadcast_cost(r)
    return out
