"""Day 12: Unfathomable Workshop (optimized set).

Same model as the baseline (a symmetric 4x4 door-to-door distance matrix per room type and level), computed with
the ideas of the compiled versions plus a few Python-specific ones:

* Level 0 for all rooms at once: the mundane diagrams of every room are packed side by side (with a zero border)
  into one big integer, and a bit-parallel BFS floods from all Top doors (then Bottom, Left) simultaneously:
  one step = four shifts, ORs and ANDs over the whole workshop; a door bit appearing gives that room's distance.
* Structure once, weights per level: per room a graph over "door points" (one node per doorway between
  neighbouring sub-blocks plus the block's four doors), an edge per connected door pair of a sub-block, weight
  "matrix entry + 1"; outer side doorways dropped, dead ends peeled off, degree-2 chains contracted into edges
  that carry the list of matrix entries they sum ("terms").
* Shortest-path trees are reused and checked in C: a tree is stored as its Euler tour written as a list of term
  indices (+ entry on the way down, the negated entry on the way back), followed by the terms of every non-tree
  edge. One level then costs per tree one `map` gather + `itertools.accumulate` (prefix sums = tree distances at
  the tour positions) and one `all(map(...))` over the non-tree edges (|d[u] - d[v]| <= w). Only when that check
  fails (or at the first level) does a Python Dijkstra run.
"""
from heapq import heappop, heappush
from itertools import accumulate, compress
from operator import le, sub

INF = 1 << 62
EXPANSIONS = 8
PAIR = ((-1, 0, 1, 2), (0, -1, 3, 4), (1, 3, -1, 5), (2, 4, 5, -1))
PAIRS = ((0, 1, 0), (0, 2, 1), (0, 3, 2), (1, 2, 3), (1, 3, 4), (2, 3, 5))
# for every 6-bit pattern: the connected door pairs (a, b, pair index)
PAIRS_OF = tuple(tuple(t for t in PAIRS if bits >> t[2] & 1) for bits in range(64))
BIT_TABLES = [bytes(c >> p & 1 for c in range(256)) for p in range(6)]  # pattern byte -> bit p
WALL01 = bytes(1 if c == ord(".") else 0 for c in range(256))
CHAR01 = bytes(ord("1") if c == ord(".") else ord("0") for c in range(256))


class Input:
    """All room types: names[r] = bytes of room indices (row-major n x n), walls[r] = the n mundane rows."""

    __slots__ = ("rooms", "n", "root", "names", "walls", "open")

    def __init__(self, rooms, n, root, names, walls, open_):
        self.rooms, self.n, self.root, self.names, self.walls, self.open = rooms, n, root, names, walls, open_


def parse(data: bytes) -> Input:
    # split at the headers, whitespace-split each block (handles CR LF, indentation and blank lines; all in C)
    heads, bodies = [], []
    for chunk in data.split(b'Room "')[1:]:
        heads.append(chunk[0])
        bodies.append(chunk.split()[1:])
    if not heads:
        return Input(0, 0, -1, [], [], [])
    n = len(bodies[0]) // 2
    nn = n * n
    if any(len(lines) != 2 * n for lines in bodies):
        raise ValueError("rooms of different sizes")
    table = bytearray(256)
    for r, h in enumerate(heads):
        table[h] = r
    known = bytes(heads)
    # all rooms at once: one join + translate for the names, one for the walls
    grid = b"".join([b"".join(lines[:n]) for lines in bodies])
    wall_rows = [lines[n:] for lines in bodies]
    wall = b"".join([b"".join(rows) for rows in wall_rows])
    if len(grid) != len(heads) * nn or len(wall) != len(heads) * nn:
        raise ValueError("rooms must be n x n")
    if grid.translate(None, known):
        raise ValueError("unknown room name")
    grid = grid.translate(table)
    wall = wall.translate(WALL01)
    rooms = len(heads)
    names = [grid[r * nn:(r + 1) * nn] for r in range(rooms)]
    opens = [wall[r * nn:(r + 1) * nn] for r in range(rooms)]
    return Input(rooms, n, table[ord("T")] if ord("T") in known else -1, names, wall_rows, opens)


def _mundane_all(inp: Input, need0):
    """Level-0 matrices (6 entries per room, INF = not connected) and patterns by a packed bit-parallel BFS."""
    n, rooms = inp.n, inp.rooms
    s = n + 2
    block = s * s
    m = n // 2
    pad = b"0" * s
    parts = []
    for r in range(rooms):
        rows = [pad]
        if need0[r]:
            rows += [b"0" + w.translate(CHAR01) + b"0" for w in inp.walls[r]]
        else:
            rows += [pad] * n
        rows.append(pad)
        parts.append(b"".join(rows))
    total = b"".join(parts)
    open_bits = int(total[::-1], 2)  # bit i = character i
    door = (s + m + 1, n * s + m + 1, (m + 1) * s + 1, (m + 1) * s + n)
    door_mask = [0, 0, 0, 0]
    for r in range(rooms):
        if need0[r]:
            for b in range(4):
                door_mask[b] |= 1 << (r * block + door[b])
    door_at = {door[b]: b for b in range(4)}
    w = [INF] * (6 * rooms)
    pattern = [0] * rooms
    for a in range(3):
        targets = 0
        for b in range(a + 1, 4):
            targets |= door_mask[b]
        remaining = bin(targets).count("1")
        front = visited = door_mask[a]
        step = 0
        while front and remaining:
            step += 1
            nxt = ((front << 1) | (front >> 1) | (front << s) | (front >> s)) & open_bits & ~visited
            visited |= nxt
            front = nxt
            hits = nxt & targets
            while hits:
                low = hits & -hits
                pos = low.bit_length() - 1
                hits ^= low
                r, local = divmod(pos, block)
                p = PAIR[a][door_at[local]]
                w[6 * r + p] = step
                pattern[r] |= 1 << p
                remaining -= 1
    return w, pattern


class _Graph:
    __slots__ = ("pat", "jn", "term", "comp", "out_pattern", "edges", "adj", "trees")


def _build(inp: Input, r: int, sel, ctx):
    """Door-point graph of room r; sel[p] = translate table: room index -> 1 if its door pair p is connected."""
    n, d_count, pair_xy, term_dp, is_term = ctx
    names = inp.names[r]
    nb = [[] for _ in range(d_count)]  # entries: neighbour << 16 | term
    # pair-major: for door pair p, the cells whose sub-block connects it (bytes.translate + compress, in C)
    for p in range(6):
        for xy, q in compress(zip(pair_xy[p], names), names.translate(sel[p])):
            if xy:
                x, y = xy
                t = q * 6 + p
                nb[x].append(y << 16 | t)
                nb[y].append(x << 16 | t)
    deg = list(map(len, nb))
    alive = [1] * d_count
    stack = [v for v in range(d_count) if deg[v] <= 1 and not is_term[v]]
    pop, push = stack.pop, stack.append
    while stack:
        v = pop()
        if alive[v]:
            alive[v] = 0
            for ent in nb[v]:
                u = ent >> 16
                if alive[u]:
                    deg[u] -= 1
                    if deg[u] <= 1 and not is_term[u]:
                        push(u)
    # walk the chains outward from the doors: junctions (doors, live door points of degree != 2) are numbered in
    # order of discovery; chain interiors are marked -2 so each chain is walked once, a direct junction-junction
    # edge is kept from its lower-numbered end
    jid = [-1] * d_count
    for v in range(d_count):
        if alive[v] and deg[v] == 2 and not is_term[v]:
            jid[v] = -3  # chain interior, not walked yet
    jnode, comp_of, edges = [], [], []  # edges: (ju, jw, [terms])
    for t in range(4):
        td = term_dp[t]
        if jid[td] >= 0:
            continue
        jid[td] = len(jnode)
        jnode.append(td)
        comp_of.append(t)
        qi = len(jnode) - 1
        while qi < len(jnode):
            un = jnode[qi]
            ju = qi
            qi += 1
            for ent in nb[un]:
                cur = ent >> 16
                if not alive[cur] or jid[cur] == -2:
                    continue
                terms = [ent & 0xFFFF]
                prev = un
                inner = False
                while jid[cur] == -3:
                    jid[cur] = -2
                    inner = True
                    for e2 in nb[cur]:
                        x = e2 >> 16
                        if x != prev and alive[x]:
                            break
                    terms.append(e2 & 0xFFFF)
                    prev = cur
                    cur = x
                jw = jid[cur]
                if jw < 0:
                    jw = jid[cur] = len(jnode)
                    jnode.append(cur)
                    comp_of.append(t)
                if jw != ju and (inner or ju < jw):
                    edges.append((ju, jw, terms))
    g = _Graph()
    g.jn = len(jnode)
    g.term = [jid[td] for td in term_dp]
    g.comp = [comp_of[j] for j in g.term]
    g.out_pattern = sum(1 << p for a, b, p in PAIRS if g.comp[a] == g.comp[b])
    g.edges = edges
    adj = [[] for _ in range(g.jn)]
    for e, (u, v, _) in enumerate(edges):
        adj[u].append((v, e))
        adj[v].append((u, e))
    g.adj = adj
    g.trees = [None, None, None]
    return g


def _dijkstra_tree(g, s, w, neg):
    """Dijkstra from door s; returns the tree as (sequence, U, V, E0, E1, positions of the doors, distances)."""
    jn = g.jn
    dist = [INF] * jn
    par = [-1] * jn
    src = g.term[s]
    dist[src] = 0
    adj = g.adj
    bits = jn.bit_length()
    mask = (1 << bits) - 1
    heap = [src]  # packed keys: distance << bits | node
    while heap:
        key = heappop(heap)
        v = key & mask
        d = key >> bits
        if d != dist[v]:
            continue
        for u, e in adj[v]:
            nd = d + w[e]
            if nd < dist[u]:
                dist[u] = nd
                par[u] = e
                heappush(heap, nd << bits | u)
    # Euler tour of the tree (down: the edge's terms, up: the negated terms), then the non-tree edges
    edges = g.edges
    children = [[] for _ in range(jn)]
    is_tree = bytearray(len(edges))
    for v in range(jn):
        e = par[v]
        if e >= 0:
            a, b, _ = edges[e]
            children[a if b == v else b].append((v, e))
            is_tree[e] = 1
    seq = []
    pos = [-1] * jn
    pos[src] = 0
    stack = [(src, -1)]
    while stack:
        v, e = stack.pop()
        if v < 0:
            seq += [t + neg for t in edges[e][2]]
            continue
        if e >= 0:
            seq += edges[e][2]
            stack.append((-1, e))
        pos[v] = len(seq)
        stack += children[v]
    U, V, E0, E1 = [], [], [], []
    for e, (a, b, terms) in enumerate(edges):
        if not is_tree[e] and pos[a] >= 0:
            U.append(pos[a])
            V.append(pos[b])
            E0.append(len(seq))
            seq += terms
            E1.append(len(seq))
    return seq, U, V, E0, E1, [pos[t] for t in g.term], dist


def _context(n):
    """Door-point numbering for size n: pair_xy[p][cell] = the two door points joined by door pair p (None if one
    is an outer side doorway, which is never useful)."""
    h, m = n * (n - 1), n // 2
    d_count = 2 * h + 4
    term_dp = (2 * h, 2 * h + 1, 2 * h + 2, 2 * h + 3)
    pair_xy = [[] for _ in range(6)]
    for i in range(n):
        for j in range(n):
            dp = (
                h + (i - 1) * n + j if i > 0 else (term_dp[0] if j == m else -1),
                h + i * n + j if i < n - 1 else (term_dp[1] if j == m else -1),
                i * (n - 1) + j - 1 if j > 0 else (term_dp[2] if i == m else -1),
                i * (n - 1) + j if j < n - 1 else (term_dp[3] if i == m else -1),
            )
            for a, b, p in PAIRS:
                pair_xy[p].append((dp[a], dp[b]) if dp[a] >= 0 and dp[b] >= 0 else None)
    is_term = bytearray(d_count)
    for t in term_dp:
        is_term[t] = 1
    return n, d_count, pair_xy, term_dp, is_term


def solve(inp: Input, expansions: int) -> int:
    """Fewest steps across the map after the given number of recursive expansions (-1 if there is no path)."""
    if inp.root < 0 or inp.n == 0:
        return -1
    n, rooms = inp.n, inp.rooms
    m = n // 2
    doors = (m, (n - 1) * n + m, m * n, m * n + n - 1)
    if any(not o[d] for o in inp.open for d in doors):
        return solve_reference(inp, expansions)
    distinct = [sorted(set(x)) for x in inp.names]
    levels = expansions + 1
    need = [bytearray(rooms) for _ in range(levels + 1)]
    need[levels][inp.root] = 1
    for k in range(levels, 0, -1):
        cur, below = need[k], need[k - 1]
        for r in range(rooms):
            if cur[r]:
                for q in distinct[r]:
                    below[q] = 1
    wa, pa = _mundane_all(inp, need[0])
    ctx = _context(n)
    graphs = [None] * rooms
    neg = 6 * rooms
    for k in range(1, levels + 1):
        sel = None
        w1 = [x + 1 for x in wa]
        w1ext = w1 + [-x for x in w1]
        wget = w1ext.__getitem__
        wb, pb = [INF] * (6 * rooms), [0] * rooms
        sources = (2,) if k == levels else (0, 1, 2)  # top level: only Left -> Right
        for r in range(rooms):
            if not need[k][r]:
                continue
            g = graphs[r]
            if g is None or any(g.pat[i] != pa[q] for i, q in enumerate(distinct[r])):
                if sel is None:
                    padded = bytes(pa) + bytes(256 - rooms)
                    sel = [padded.translate(BIT_TABLES[p]) for p in range(6)]
                g = graphs[r] = _build(inp, r, sel, ctx)
                g.pat = [pa[q] for q in distinct[r]]
            pb[r] = g.out_pattern
            comp = g.comp
            w = None
            base = 6 * r
            for s in sources:
                targets = [t for t in range(s + 1, 4) if comp[t] == comp[s]]
                if not targets:
                    continue
                tree = g.trees[s]
                if tree is not None:
                    seq, U, V, E0, E1, tpos, _ = tree
                    P = list(accumulate(map(wget, seq), initial=0))
                    pg = P.__getitem__
                    if all(map(le, map(abs, map(sub, map(pg, U), map(pg, V))), map(sub, map(pg, E1), map(pg, E0)))):
                        for t in targets:
                            wb[base + PAIR[s][t]] = P[tpos[t]] - 1
                        continue
                if w is None:
                    w = [sum(map(w1.__getitem__, terms)) for _, _, terms in g.edges]
                tree = g.trees[s] = _dijkstra_tree(g, s, w, neg)
                dist = tree[6]
                for t in targets:
                    wb[base + PAIR[s][t]] = dist[g.term[t]] - 1
        wa, pa = wb, pb
    d = wa[6 * inp.root + 5]
    return d if d < INF else -1


def solve_reference(inp: Input, expansions: int) -> int:
    """The baseline algorithm (Dijkstra over all 4n^2 (sub-block, side) nodes): reference for the tests and the
    fallback for inputs with a walled-up doorway."""
    if inp.root < 0:
        return -1
    n, m = inp.n, inp.n // 2
    door_cells = [(0, m), (n - 1, m), (m, 0), (m, n - 1)]
    step = ((-1, 0, 1), (1, 0, 0), (0, -1, 3), (0, 1, 2))
    dist = []
    for o in inp.open:
        matrix = []
        for sy, sx in door_cells:
            seen = {(sy, sx): 0}
            queue = [(sy, sx)]
            for y, x in queue:
                for ny, nx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
                    if 0 <= ny < n and 0 <= nx < n and o[ny * n + nx] and (ny, nx) not in seen:
                        seen[ny, nx] = seen[y, x] + 1
                        queue.append((ny, nx))
            matrix.append([seen.get(dc, INF) for dc in door_cells])
        dist.append(matrix)
    entry = [(0 * n + m) * 4, ((n - 1) * n + m) * 4 + 1, (m * n) * 4 + 2, (m * n + n - 1) * 4 + 3]
    for _ in range(expansions + 1):
        nxt = []
        for names in inp.names:
            matrix = []
            for source in entry:
                best = {source: 0}
                heap = [(0, source)]
                while heap:
                    d, v = heappop(heap)
                    if d > best[v]:
                        continue
                    c, side = divmod(v, 4)
                    inner = dist[names[c]][side]
                    moves = [(c * 4 + o, d + inner[o]) for o in range(4) if o != side and inner[o] < INF]
                    di, dj, facing = step[side]
                    i, j = c // n + di, c % n + dj
                    if 0 <= i < n and 0 <= j < n:
                        moves.append(((i * n + j) * 4 + facing, d + 1))
                    for u, nd in moves:
                        if nd < best.get(u, INF):
                            best[u] = nd
                            heappush(heap, (nd, u))
                matrix.append([best.get(t, INF) for t in entry])
            nxt.append(matrix)
        dist = nxt
    d = dist[inp.root][2][3]
    return d if d < INF else -1


def part1(inp: Input) -> int:
    return solve(inp, EXPANSIONS)


def part2(inp: Input) -> int:
    return 0  # day 12 has no second puzzle: the last star is awarded for collecting all others
