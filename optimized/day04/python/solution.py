"""Day 4 (optimized set): both parts run as a few dozen C-level operations on big integers, not as Python loops
over symbols.

A program of length p fits iff no two readable symbols at a distance that is a multiple of p differ.

part 1: every distinct barcode (<= 8 symbols; ``Counter`` merges the repeats) gets an 8-byte slot ('?' and padding = 0, colours = 1..6) and all 4 010 slots
form ONE integer X. For d = 1..7 the slots are compared with themselves shifted by d bytes - "both readable and
different" per byte with the SWAR trick nz(v) = (v + 0x7F..) & 0x80.. - and the hits are folded into a 7-bit
conflict code per slot. A constant 128-byte table (``bytes.translate``) turns a code into the smallest period
whose multiples are conflict-free; min(that, length) and the multiplicities are applied with C-level ``map``.
part 2: bad distances are collected for many periods at once: for each readable symbol among the first few hundred
positions, the integer of "readable and different colour" positions is shifted down to it and ORed into D (bit d
set = distance d is bad). Only periods with no multiple in D survive (a handful); each survivor gets the exact
check by overlaying the barcode's rows of length p (SWAR again).
"""
from collections import Counter
from operator import mul

PALETTE = b"roygbv"
CODES = bytes.maketrans(b"?roygbv ", bytes(range(7)) + b"\0")


def _t1(conf: int) -> int:
    """Smallest p in 1..8 none of whose multiples d <= 7 has conflict bit d - 1 set (8 if none)."""
    return next(p for p in range(1, 9) if all(not conf >> (d - 1) & 1 for d in range(p, 8, p)))


T1 = bytes(_t1(c) for c in range(128)) + bytes(128)


def parse(data: bytes) -> list:
    if data.translate(None, b"?roygbv \t\r\n"):
        raise ValueError("bad symbol")
    return data.split()


def _min_period(code: bytes) -> int:
    """General shortest program (any length): exact class check, used for long lines."""
    n = len(code)
    for p in range(1, n):
        if all(len(set(code[r::p].replace(b"?", b""))) <= 1 for r in range(p)):
            return p
    return max(n, 1)


def part1(lines: list) -> int:
    short = lines
    extra = 0
    if max(map(len, lines), default=0) > 8:
        short = [l for l in lines if len(l) <= 8]
        extra = sum(_min_period(l) for l in lines if len(l) > 8)
    counts = Counter(short)  # ~half of the barcodes are repeats: evaluate each distinct one once
    k = len(counts)
    if not k:
        return extra
    text = (b"%-8s" * k) % tuple(counts)  # space padded 8-byte slots, formatted in C
    nb = 8 * k
    ones = int.from_bytes(b"\x01" * nb, "little")
    k7f, k80 = 0x7F * ones, 0x80 * ones
    x = int.from_bytes(text.translate(CODES), "little")
    nx = (x + k7f) & k80
    slot1 = int.from_bytes(b"\x01\0\0\0\0\0\0\0" * k, "little")  # 1 in the lowest byte of every slot
    conf = 0
    for d in range(1, 8):
        keep = ((1 << (64 - 8 * d)) - 1) * slot1  # the low 8 - d bytes of every slot
        y = (x >> (8 * d)) & keep  # the slot shifted by d symbols, nothing pulled in from the next slot
        t = nx & (nx >> (8 * d)) & keep & (((x ^ y) + k7f) & k80)
        conf |= t >> (8 - d)  # bit 7 of a byte -> bit d - 1
    # OR the 8 bytes of every slot into its lowest byte (contamination only reaches the upper bytes)
    conf |= conf >> 32
    conf |= conf >> 16
    conf |= conf >> 8
    codes = conf.to_bytes(nb + 8, "little")[0:nb:8]
    best = codes.translate(T1)
    # lengths: 1 per non-space byte, summed per slot the same way
    nonspace = int.from_bytes(text.translate(bytes.maketrans(b" ", b"\0")).translate(NONZERO1), "little")
    s = nonspace + (nonspace >> 32)
    s += s >> 16
    s += s >> 8
    lens = s.to_bytes(nb + 8, "little")[0:nb:8]
    # per slot min(best, max(len, 1)): lengths are >= 1 (split() drops empty lines)
    return extra + sum(map(mul, map(min, best, lens), counts.values()))


NONZERO1 = bytes([0]) + bytes([1]) * 255


# OTHER_COLOUR[a - 1] maps codes to ASCII '1' for "readable and not colour a", else '0' (constant tables)
OTHER_COLOUR = [bytes(0x31 if 0 < v != a else 0x30 for v in range(256)) for a in range(1, 7)]
PREFIX = 150  # readable symbols among the first PREFIX positions seed the bad-distance set


def part2(lines: list) -> int:
    code = b"".join(lines).translate(CODES)
    n = len(code)
    if n <= 1:
        return 1
    # "readable and not colour a" position sets, bit i = position i
    rev = code[::-1]
    as_bits = [0] + [int(rev.translate(t), 2) for t in OTHER_COLOUR]
    d = 0
    for i in range(min(n, PREFIX)):
        a = code[i]
        if a:
            d |= as_bits[a] >> i
    d >>= 1  # bit p-1 <-> distance p
    # periods whose own distance is not bad: '0' digits in the low part of D
    bits = format(d, "b")[::-1].ljust(n, "0")
    p = bits.find("0")
    while 0 <= p < n - 1:
        period = p + 1
        if not any(d >> (m - 1) & 1 for m in range(2 * period, n, period)) and _fits_rows(code, period):
            return period
        p = bits.find("0", p + 1)
    return n


def _fits_rows(code: bytes, p: int) -> bool:
    """Exact check: overlay the rows code[j*p:(j+1)*p]; a conflict is a position readable in both and different."""
    rows = [code[j:j + p].ljust(p, b"\0") for j in range(0, len(code), p)]
    ones = int.from_bytes(b"\x01" * p, "little")
    k7f, k80 = 0x7F * ones, 0x80 * ones
    known = int.from_bytes(rows[0], "little")
    for row in rows[1:]:
        r = int.from_bytes(row, "little")
        nk, nr = (known + k7f) & k80, (r + k7f) & k80
        if nk & nr & (((known ^ r) + k7f) & k80):
            return False
        known |= r & ~((nk >> 7) * 0xFF)
    return True
