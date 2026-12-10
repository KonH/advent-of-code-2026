"""Day 10: Icy Expanse.

Every region is a grid maze with robots (@) and shelters (S).

Part 1 (one robot per instruction): the cheapest way to bring one robot to one shelter is its shortest path, found
by breadth-first search (BFS); the region then needs the minimum total over all one-to-one robot -> shelter
assignments, a dynamic programme over subsets of shelters (robot i takes one of the shelters not yet used by robots
0..i-1).

Part 2 (broadcast: every robot follows every instruction, blocked robots stay put): every robot lives in its own
walled-off maze, so a region is the product of small deterministic automata. A* searches the joint state (one
position per robot) with the admissible heuristic "max over all robot pairs of the exact remaining distance of that
pair alone", precomputed by reverse BFS over each pair's product state space.
"""
import heapq
from collections import deque
from itertools import combinations
from dataclasses import dataclass
from math import prod

WALL = "#"
INF = float("inf")


@dataclass(frozen=True)
class Region:
    rows: tuple[str, ...]
    robots: tuple[tuple[int, int], ...]
    shelters: tuple[tuple[int, int], ...]


def parse(text: str) -> list[Region]:
    regions = []
    for block in text.strip().split("\n\n"):
        rows = tuple(line.rstrip() for line in block.splitlines())
        cells = [(r, c, ch) for r, row in enumerate(rows) for c, ch in enumerate(row)]
        regions.append(Region(rows,
                              tuple((r, c) for r, c, ch in cells if ch == "@"),
                              tuple((r, c) for r, c, ch in cells if ch == "S")))
    return regions


def bfs(rows: tuple[str, ...], start: tuple[int, int]) -> dict[tuple[int, int], int]:
    """Shortest number of moves from start to every reachable tile."""
    dist = {start: 0}
    queue = deque([start])
    while queue:
        r, c = queue.popleft()
        d = dist[(r, c)] + 1
        for nr, nc in ((r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)):
            if 0 <= nr < len(rows) and 0 <= nc < len(rows[nr]) and rows[nr][nc] != WALL and (nr, nc) not in dist:
                dist[(nr, nc)] = d
                queue.append((nr, nc))
    return dist


def min_assignment(cost: list[list[float]]) -> float:
    """Minimum total cost of giving every robot (row) its own shelter (column): DP over used-shelter subsets."""
    robots, shelters = len(cost), len(cost[0]) if cost else 0
    best = [INF] * (1 << shelters)
    best[0] = 0
    for mask in range(1 << shelters):
        i = mask.bit_count()
        if i >= robots or best[mask] == INF:
            continue
        for j in range(shelters):
            if not mask >> j & 1:
                best[mask | 1 << j] = min(best[mask | 1 << j], best[mask] + cost[i][j])
    return min(best[m] for m in range(1 << shelters) if m.bit_count() == robots)


def region_cost(region: Region) -> int:
    cost = []
    for robot in region.robots:
        dist = bfs(region.rows, robot)
        cost.append([dist.get(s, INF) for s in region.shelters])
    return int(min_assignment(cost))


def part1(regions: list[Region]) -> int:
    return prod(region_cost(region) for region in regions)


DIRS = ((-1, 0), (1, 0), (0, -1), (0, 1))


@dataclass(frozen=True)
class Maze:
    """One robot's connected component: move table moves[tile][direction] -> tile, start tile, shelter tiles."""
    moves: tuple[tuple[int, ...], ...]
    start: int
    goals: frozenset[int]


def mazes(region: Region) -> list[Maze]:
    """Split a region into the components of its robots (each robot must be alone in its component)."""
    rows = region.rows
    open_tile = lambda r, c: 0 <= r < len(rows) and 0 <= c < len(rows[r]) and rows[r][c] != WALL
    result, seen = [], set()
    for robot in region.robots:
        if robot in seen:
            raise ValueError("two robots share one maze")
        tiles, queue = [robot], deque([robot])
        seen.add(robot)
        while queue:
            r, c = queue.popleft()
            for dr, dc in DIRS:
                n = (r + dr, c + dc)
                if open_tile(*n) and n not in seen:
                    seen.add(n)
                    tiles.append(n)
                    queue.append(n)
        index = {t: i for i, t in enumerate(tiles)}
        moves = tuple(tuple(index.get((r + dr, c + dc), i) for dr, dc in DIRS) for i, (r, c) in enumerate(tiles))
        result.append(Maze(moves, 0, frozenset(index[s] for s in region.shelters if s in index)))
    return result


def pair_distances(a: Maze, b: Maze) -> list[int]:
    """Exact broadcast distance to a joint goal for robots a and b alone, for every state x * len(b) + y."""
    nb = len(b.moves)
    preds_a = [[[] for _ in a.moves] for _ in DIRS]
    preds_b = [[[] for _ in b.moves] for _ in DIRS]
    for maze, preds in ((a, preds_a), (b, preds_b)):
        for tile, row in enumerate(maze.moves):
            for d, nxt in enumerate(row):
                preds[d][nxt].append(tile)
    dist = [INF] * (len(a.moves) * nb)
    queue = deque()
    for x in a.goals:
        for y in b.goals:
            dist[x * nb + y] = 0
            queue.append((x, y))
    while queue:
        x, y = queue.popleft()
        nd = dist[x * nb + y] + 1
        for d in range(len(DIRS)):
            for px in preds_a[d][x]:
                for py in preds_b[d][y]:
                    if dist[px * nb + py] == INF:
                        dist[px * nb + py] = nd
                        queue.append((px, py))
    return dist


def broadcast_cost(region: Region) -> int:
    ms = mazes(region)
    pairs = [(i, j, len(ms[j].moves), pair_distances(ms[i], ms[j])) for i, j in combinations(range(len(ms)), 2)]
    if not pairs:  # a single robot: pair it with itself
        pairs = [(0, 0, len(ms[0].moves), pair_distances(ms[0], ms[0]))] if ms else []

    def h(state: tuple[int, ...]) -> float:
        return max((dist[state[i] * nb + state[j]] for i, j, nb, dist in pairs), default=0)

    start = tuple(m.start for m in ms)
    best = {start: 0}
    frontier = [(h(start), 0, start)]
    while frontier:
        _, g, state = heapq.heappop(frontier)
        if g > best[state]:
            continue
        if all(pos in m.goals for pos, m in zip(state, ms)):
            return g
        for d in range(len(DIRS)):
            nxt = tuple(m.moves[pos][d] for pos, m in zip(state, ms))
            if g + 1 < best.get(nxt, INF):
                f = g + 1 + h(nxt)
                if f < INF:
                    best[nxt] = g + 1
                    heapq.heappush(frontier, (f, g + 1, nxt))
    raise ValueError("the robots can never all be in shelters at once")


def part2(regions: list[Region]) -> int:
    return prod(broadcast_cost(region) for region in regions)
