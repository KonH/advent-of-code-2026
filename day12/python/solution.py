"""Day 12: Unfathomable Workshop.

The workshop is room "T" expanded recursively eight times and then built from mundane rooms. Every mundane room
has one door in the middle of each wall, so the whole map is a grid of rooms connected only through those doors.
Because the grid of names is square with an odd side, a recursively expanded block also has its "door" exactly in
the middle of each side (the middle door of its middle border sub-block), and a shortest path between two of a
block's doors can be computed from the 4x4 door-to-door distances of its sub-blocks.

So we compute, level by level, a 4x4 distance matrix for every room type:
  level 0: BFS inside the mundane diagram between the four door cells;
  level k: Dijkstra on the n x n grid of sub-blocks (node = sub-block + side), where crossing a sub-block from
           side a to side b costs its level k-1 distance and stepping through a doorway into the neighbour costs 1.
After 1 + 8 levels the answer is the root's left-door -> right-door distance.
"""
from __future__ import annotations

import heapq
from collections import deque
from dataclasses import dataclass

INF = float("inf")
ROOT = "T"
EXPANSIONS = 8
TOP, BOTTOM, LEFT, RIGHT = range(4)
# side -> (row step, column step, side of the neighbour that faces us)
STEP = {TOP: (-1, 0, BOTTOM), BOTTOM: (1, 0, TOP), LEFT: (0, -1, RIGHT), RIGHT: (0, 1, LEFT)}


@dataclass(frozen=True)
class Room:
    names: tuple[str, ...]  # recursive mode: n x n grid of room names
    walls: tuple[str, ...]  # mundane mode: n x n grid of '#' / '.'


def parse(text: str) -> dict[str, Room]:
    rooms: dict[str, Room] = {}
    name, grid = None, []
    for line in [*text.splitlines(), 'Room "?":']:
        line = line.strip()
        if line.startswith('Room "'):
            if name is not None:
                n = len(grid) // 2
                rooms[name] = Room(tuple(grid[:n]), tuple(grid[n:]))
            name, grid = line[6], []
        elif line:
            grid.append(line)
    return rooms


def door_cells(n: int) -> list[tuple[int, int]]:
    m = n // 2
    return [(0, m), (n - 1, m), (m, 0), (m, n - 1)]


def mundane_distances(walls: tuple[str, ...]) -> list[list[float]]:
    """BFS from each door cell; 4x4 matrix of step counts (inf if not connected)."""
    n = len(walls)
    doors = door_cells(n)
    matrix = []
    for start in doors:
        dist = {start: 0}
        queue = deque([start])
        while queue:
            y, x = queue.popleft()
            for ny, nx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
                if 0 <= ny < n and 0 <= nx < n and walls[ny][nx] == "." and (ny, nx) not in dist:
                    dist[ny, nx] = dist[y, x] + 1
                    queue.append((ny, nx))
        matrix.append([dist.get(d, INF) for d in doors])
    return matrix


def expand(names: tuple[str, ...], dist: dict[str, list[list[float]]]) -> list[list[float]]:
    """Door-to-door distances of one block whose sub-blocks have the door matrices `dist`."""
    n, m = len(names), len(names) // 2
    entry = [(0, m, TOP), (n - 1, m, BOTTOM), (m, 0, LEFT), (m, n - 1, RIGHT)]
    matrix = []
    for source in entry:
        best = {source: 0}
        heap = [(0, source)]
        while heap:
            d, node = heapq.heappop(heap)
            if d > best[node]:
                continue
            i, j, side = node
            inner = dist[names[i][j]][side]
            moves = [((i, j, other), d + inner[other]) for other in range(4) if other != side and inner[other] < INF]
            di, dj, facing = STEP[side]
            if 0 <= i + di < n and 0 <= j + dj < n:
                moves.append(((i + di, j + dj, facing), d + 1))
            for nxt, nd in moves:
                if nd < best.get(nxt, INF):
                    best[nxt] = nd
                    heapq.heappush(heap, (nd, nxt))
        matrix.append([best.get(target, INF) for target in entry])
    return matrix


def solve(rooms: dict[str, Room], expansions: int) -> int:
    dist = {name: mundane_distances(room.walls) for name, room in rooms.items()}
    for _ in range(expansions + 1):  # +1: the root itself is deployed in recursive mode
        dist = {name: expand(room.names, dist) for name, room in rooms.items()}
    answer = dist[ROOT][LEFT][RIGHT]
    return -1 if answer == INF else int(answer)


def part1(rooms: dict[str, Room]) -> int:
    return solve(rooms, EXPANSIONS)


def part2(rooms: dict[str, Room]) -> int:
    return 0  # day 12 has no second puzzle: the last star is awarded for collecting all others
