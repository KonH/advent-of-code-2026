"""Day 9: Peaceful Parlor.

The mainboard is a grid of traces (| - F 7 L J), obstructions (#) and damaged traces (.). Every trace connects in
exactly two of the four directions, and a connection between two neighbouring tiles is mutual. For every side of
every trace tile we keep an "edge state": connected (yes), not connected (no) or still unknown. Two local rules are
propagated with a work queue until nothing changes any more:

* mirroring – the two tiles sharing an edge agree on its state;
* degree   – if a tile already has two "yes" sides, its other sides are "no";
             if a tile has exactly two sides that are not "no", both of them are "yes".

Part 1: a tile whose four sides are all decided has a known shape; add base cost × (1 + row + 1000 × col) over
all such tiles.

Part 2: all traces must form one single closed loop. The locally undecided edges are resolved by backtracking
(depth-first search over the still-unknown edges, in a fixed order, trying "connected" first). Besides the local
rules, a union-find over the tiles tracks which tiles are already joined by connected edges: adding a connected
edge between two tiles that are already joined closes a cycle, which is only allowed if that cycle contains every
trace tile. The union-find supports undo through a trail. The search collects every solution; the puzzle's
examples and input have exactly one.
"""

from collections import deque

# Port mask of each shape: bit 0 = north, bit 1 = east, bit 2 = south, bit 3 = west.
PORTS = {"|": 0b0101, "-": 0b1010, "F": 0b0110, "7": 0b1100, "L": 0b0011, "J": 0b1001}
COST = {"|": 2, "-": 3, "F": 5, "7": 7, "L": 11, "J": 13}
COST_BY_MASK = {PORTS[s]: COST[s] for s in PORTS}
ALL = 0b1111


class Contradiction(Exception):
    pass


class Board:
    """Grid with a one-tile border of obstructions, stored flat (row-major, stride w + 2)."""

    def __init__(self, rows: list[str]):
        self.h, self.w = len(rows), len(rows[0])
        stride = self.w + 2
        self.stride = stride
        n = stride * (self.h + 2)
        self.obst = bytearray(b"\x01") * n
        self.known = bytearray(n)  # port mask of the tiles given in the input, 0 for damaged traces
        for r, row in enumerate(rows):
            for c, ch in enumerate(row):
                if ch != "#":
                    i = (r + 1) * stride + c + 1
                    self.obst[i] = 0
                    self.known[i] = PORTS.get(ch, 0)


def parse(text: str) -> Board:
    return Board([line.strip() for line in text.splitlines() if line.strip()])


class Solver:
    def __init__(self, board: Board):
        self.b = board
        stride, obst = board.stride, board.obst
        n = len(obst)
        self.dirs = (-stride, 1, stride, -1)
        self.opp = (2, 3, 0, 1)
        self.yes, self.no = bytearray(n), bytearray(n)
        self.trail: list[tuple[int, int, int]] = []  # (cell, old yes, old no) for undo
        self.queue: deque[int] = deque()
        self.queued = bytearray(n)
        cells = []
        for r in range(board.h):
            base = (r + 1) * stride + 1
            for c in range(board.w):
                if not obst[base + c]:
                    cells.append((r, c, base + c))
        self.cells = cells
        self.trace_count = len(cells)
        # union-find over padded cell ids
        self.parent = list(range(n))
        self.size = [1] * n
        self.uf_trail: list[tuple[int, int]] = []

    # ---------- edge helpers ----------
    def set_side(self, i: int, d: int, value: int) -> None:
        """Set side d of cell i (and the opposite side of its neighbour) to 1 = yes / 2 = no."""
        j = i + self.dirs[d]
        od = self.opp[d]
        newly = not (self.yes[i] | self.no[i]) & (1 << d)
        for cell, bit_index in ((i, d), (j, od)):
            y, m = self.yes[cell], self.no[cell]
            bit = 1 << bit_index
            if (y | m) & bit:
                if (y if value == 1 else m) & bit:
                    continue
                raise Contradiction
            self.trail.append((cell, y, m))
            if value == 1:
                self.yes[cell] = y | bit
            else:
                self.no[cell] = m | bit
        if value == 1 and newly:
            self.union(i, j)
        self.push(i)
        self.push(j)

    def push(self, i: int) -> None:
        if not self.b.obst[i] and not self.queued[i]:
            self.queued[i] = 1
            self.queue.append(i)

    # ---------- union-find with undo ----------
    def find(self, a: int) -> int:
        parent = self.parent
        while parent[a] != a:
            a = parent[a]
        return a

    def union(self, a: int, b: int) -> None:
        a, b = self.find(a), self.find(b)
        if a == b:
            if self.size[a] != self.trace_count:
                raise Contradiction  # a closed loop that does not contain every trace
            self.uf_trail.append((-1, -1))
            return
        if self.size[a] < self.size[b]:
            a, b = b, a
        self.uf_trail.append((b, self.size[a]))
        self.parent[b] = a
        self.size[a] += self.size[b]

    # ---------- propagation ----------
    def propagate(self) -> None:
        yes, no, obst, dirs = self.yes, self.no, self.b.obst, self.dirs
        q = self.queue
        while q:
            i = q.popleft()
            self.queued[i] = 0
            # mirror
            for d in range(4):
                j = i + dirs[d]
                if obst[j]:
                    continue
                bit, obit = 1 << d, 1 << self.opp[d]
                if yes[i] & bit and not yes[j] & obit:
                    self.set_side(j, self.opp[d], 1)
                if no[i] & bit and not no[j] & obit:
                    self.set_side(j, self.opp[d], 2)
            y, m = yes[i], no[i]
            if y.bit_count() > 2 or (ALL & ~(y | m)).bit_count() + y.bit_count() < 2:
                raise Contradiction  # the tile cannot end up with exactly two connections
            poss = ALL & ~m
            if y != poss and poss.bit_count() == 2:
                for d in range(4):
                    if poss & (1 << d) and not y & (1 << d):
                        self.set_side(i, d, 1)
                y = yes[i]
            if m != (ALL ^ y) and y.bit_count() == 2:
                for d in range(4):
                    if not (y & (1 << d)) and not m & (1 << d):
                        self.set_side(i, d, 2)

    def snapshot(self) -> tuple[int, int]:
        return len(self.trail), len(self.uf_trail)

    def rollback(self, snap: tuple[int, int]) -> None:
        t, u = snap
        trail = self.trail
        while len(trail) > t:
            cell, y, m = trail.pop()
            self.yes[cell], self.no[cell] = y, m
        while len(self.uf_trail) > u:
            b, sa = self.uf_trail.pop()
            if b >= 0:
                a = self.parent[b]
                self.parent[b] = b
                self.size[a] = sa
        self.queue.clear()
        for i in range(len(self.queued)):
            self.queued[i] = 0

    def initial(self) -> None:
        obst, dirs = self.b.obst, self.dirs
        for _, _, i in self.cells:
            k = self.b.known[i]
            for d in range(4):
                if obst[i + dirs[d]]:
                    self.set_side(i, d, 2)
                elif k:
                    self.set_side(i, d, 1 if k & (1 << d) else 2)
        self.propagate()

    # ---------- part 2 search ----------
    def undecided_edges(self) -> list[tuple[int, int]]:
        res = []
        for _, _, i in self.cells:
            for d in (1, 2):  # east and south: each undirected edge once
                if not (self.yes[i] | self.no[i]) & (1 << d):
                    res.append((i, d))
        return res

    def search(self, edges: list[tuple[int, int]], pos: int, solutions: list[tuple[int, bytes]]) -> None:
        while pos < len(edges) and (self.yes[edges[pos][0]] | self.no[edges[pos][0]]) & (1 << edges[pos][1]):
            pos += 1
        if pos == len(edges):
            solutions.append((1, bytes(self.yes)))
            return
        i, d = edges[pos]
        for value in (1, 2):
            snap = self.snapshot()
            try:
                self.set_side(i, d, value)
                self.propagate()
                self.search(edges, pos + 1, solutions)
            except Contradiction:
                pass
            self.rollback(snap)


def print_time(board: Board, yes: bytes | bytearray) -> int:
    stride = board.stride
    total = 0
    for r in range(board.h):
        base = (r + 1) * stride + 1
        for c in range(board.w):
            i = base + c
            if not board.obst[i]:
                total += COST_BY_MASK.get(yes[i], 0) * (1 + r + 1000 * c)
    return total


def part1(board: Board) -> int:
    s = Solver(board)
    s.initial()
    yes, no = s.yes, s.no
    stride = board.stride
    total = 0
    for r in range(board.h):
        base = (r + 1) * stride + 1
        for c in range(board.w):
            i = base + c
            if not board.obst[i] and (yes[i] | no[i]) == ALL and yes[i] in COST_BY_MASK:
                total += COST_BY_MASK[yes[i]] * (1 + r + 1000 * c)
    return total


def part2(board: Board) -> int:
    s = Solver(board)
    s.initial()
    edges = s.undecided_edges()
    solutions: list[tuple[int, bytes]] = []
    s.search(edges, 0, solutions)
    return sum(print_time(board, yes) for _, yes in solutions)
