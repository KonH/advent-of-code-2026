"""Day 2: colours are indexes into the cycle "roygbv"; part 2 only needs how many of each colour there are."""
PALETTE = "roygbv"
N = len(PALETTE)


def parse(text: str) -> list[int]:
    return [PALETTE.index(c) for c in text.strip()]


def step(frm: int, to: int) -> int:
    """Distance to the next waypoint of colour `to` (a full lap when it is the current colour)."""
    return (to - frm) % N or N


def part1(program: list[int]) -> int:
    total, pos = 0, 0
    for c in program:
        total += step(pos, c)
        pos = c
    return total


def part2(program: list[int]) -> int:
    counts = [program.count(c) for c in range(N)]
    total, pos = 0, 0
    while True:
        total += N * counts[pos]  # every remaining instruction of the current colour is a full lap
        counts[pos] = 0
        nxt = next(((pos - k) % N for k in range(1, N) if counts[(pos - k) % N]), None)
        if nxt is None:
            return total
        total += step(pos, nxt)
        counts[nxt] -= 1
        pos = nxt
