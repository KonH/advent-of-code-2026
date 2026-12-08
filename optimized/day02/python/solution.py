"""Day 2 (optimized set): no per-letter Python bytecode at all.

parse: strip / validate the program with C-level ``bytes`` methods (``translate`` deletes all colour letters; the
rest must be empty); interior whitespace (other layouts) is removed with ``split``/``join``.
part 1: cost(prev, cur) = cur - prev + 6 * [cur <= prev], and the cur - prev terms telescope, so
total = last colour + 6 * #(non-increasing steps). The steps are compared all at once with big-integer SWAR:
the colour indexes (``bytes.translate``) are read as one integer X, the previous colours as Y; every byte of
X + 8*ONES - Y is cur + 8 - prev in 3..13 (no borrows), and it is >= 9 exactly for increasing steps, which
``(Z + 7*ONES) & (16*ONES)`` isolates for ``int.bit_count``.
part 2: six ``bytes.count`` calls, then at most six greedy moves.
"""
PALETTE = b"roygbv"
COLOURS = 6

TO_CODE = bytes.maketrans(PALETTE, bytes(range(COLOURS)))


def parse(data: bytes) -> bytes:
    prog = b"".join(data.split())
    if prog.translate(None, PALETTE):
        raise ValueError("unknown colour in program")
    return prog


def part1(prog: bytes) -> int:
    n = len(prog)
    if not n:
        return 0
    codes = prog.translate(TO_CODE)
    ones = int.from_bytes(b"\x01" * n)
    x = int.from_bytes(codes)
    y = int.from_bytes(codes[:-1])  # previous colours: big-endian, so dropping the last byte shifts by one lane;
    # the robot starts on red (0), which is the implicit zero byte at the top
    z = x + 8 * ones - y
    increasing = ((z + 7 * ones) & (16 * ones)).bit_count()
    return codes[-1] + COLOURS * (n - increasing)


def part2(prog: bytes) -> int:
    counts = [prog.count(c) for c in (b"r", b"o", b"y", b"g", b"b", b"v")]
    total = 0
    pos = 0
    while True:
        total += COLOURS * counts[pos]
        counts[pos] = 0
        for k in range(1, COLOURS):
            c = (pos - k) % COLOURS
            if counts[c]:
                break
        else:
            return total
        total += COLOURS - k  # (c - pos) mod 6 with c = pos - k
        counts[c] -= 1
        pos = c
