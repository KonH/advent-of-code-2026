"""Day 3 (optimized set): the whole map is one big integer, so each edge vector costs a handful of C-level
big-integer operations instead of a Python loop over rows.

Cell (c, r) is bit r * S + c with row stride S = width + height: every row is followed by at least `height`
zero bits, so shifting a row left or right by up to `height - 1` columns lands in padding instead of wrapping
into a neighbouring row. For an edge vector (dx, dy) (dx >= 1, dy >= 0: every square has exactly one) the other
corners of the square at base p are p + dx + dy*S, p + (dx - dy) + (dx + dy)*S and p - dy + dx*S, so
  squares(dx, dy) = popcount(G & G >> o1 & G >> o2 & G >> o3).
Every operand is first cut to the rows it can contribute (prefixes ``low[k]`` = first k rows, built once per
part), because a shift costs time proportional to its result: all four operands then have about
(height - dx - dy) rows instead of the whole map.
"""


def parse(data: bytes):
    lines = [line for line in data.replace(b"\r", b"").split(b"\n") if line]
    h = len(lines)
    w = max(map(len, lines), default=0)
    s = w + h
    pad = b"0" * (s - w)
    # reversed text: bit 0 must be cell (0, 0); one int() call converts the whole map
    text = b"".join(line.ljust(w, b".").translate(BITS)[::-1] for line in reversed(lines))
    padded = pad.join(text[i * w:(i + 1) * w] for i in range(h))
    return int(padded, 2) if h else 0, w, h, s


BITS = bytes.maketrans(b"#.", b"10")


def _prefixes(g: int, h: int, s: int) -> list:
    """low[k] = the first k rows of the map (k = 0..h+1)."""
    return [g & ((1 << (k * s)) - 1) for k in range(h + 2)]


def part1(grid) -> int:
    g, w, h, s = grid
    low = _prefixes(g, h, s)
    total = 0
    for d in range(1, min(w, h)):
        rows = h - d  # base rows 0..h-d-1
        total += (low[rows] & (low[rows + 1] >> d) & (g >> (d + d * s)) & (low[h] >> (d * s))).bit_count()
    return total


def part2(grid) -> int:
    g, w, h, s = grid
    low = _prefixes(g, h, s)
    limit = min(w, h) - 1
    total = 0
    for dx in range(1, limit + 1):
        t1 = low[h - dx + 1]  # corner p + (dx, dy) only needs rows up to h - dx
        for dy in range(0, limit - dx + 1):
            # every operand is cut to the rows it can contribute, so all four have ~(h - dx - dy) rows
            total += (low[h - dx - dy] & (t1 >> (dx + dy * s)) & (g >> (dx - dy + (dx + dy) * s))
                      & (low[h - dy + 1] >> (dx * s - dy))).bit_count()
    return total
