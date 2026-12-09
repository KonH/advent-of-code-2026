"""Day 9 (optimized set): the C++ design with every per-tile loop pushed into C.

* One byte per tile: connected sides in bits 0-3, blocked sides in bits 4-7 (obstructions and the border are 0xFF).
* Parse and the initial state are `bytes.translate` calls plus big-integer shifts and masks over the whole board.
* The local rules run as synchronous sweeps: one `translate` gives every tile's action (degree rule table), and the
  mirrored bits for the four neighbours are big-integer shifts by 1 and by one row – about a dozen C-level
  operations over 20 000 bytes per sweep instead of 20 000 Python steps.
* Costs: `translate` to per-tile cost bytes, then row sums and column sums with slicing (`sum(b[c::stride])`).
* Part 2: the path-end rule (two ends of one partial path must not be joined unless the path holds every tile) lets
  the propagation decide the whole loop; only the path walk and that final propagation are Python loops, and a
  backtracking search with an undo trail remains as the fallback.
"""

OBST = 0x80

CODE = bytearray(256)  # '.' and unknown bytes → 0 (damaged)
CODE[ord("#")] = OBST
for _ch, _m in {"|": 0b0101, "-": 0b1010, "F": 0b0110, "7": 0b1100, "L": 0b0011, "J": 0b1001}.items():
    CODE[ord(_ch)] = _m
CODE = bytes(CODE)
COST = {0b0101: 2, 0b1010: 3, 0b0110: 5, 0b1100: 7, 0b0011: 11, 0b1001: 13}
CONTRA = 0x100


def _act(s: int) -> int:
    if s == 0xFF:
        return 0
    y, m = s & 15, s >> 4
    f = 15 & ~(y | m)
    py, pf = y.bit_count(), f.bit_count()
    if y & m or py > 2 or py + pf < 2:
        return CONTRA
    if py == 2 and f:
        return f << 4
    if py + pf == 2 and f:
        return f
    return 0


ACT = [_act(s) for s in range(256)]
ACT8 = bytes(a & 0xFF if a != CONTRA else 0 for a in ACT)
DECIDED_COST = bytes(COST.get(s & 15, 0) if (s | s >> 4) & 15 == 15 else 0 for s in range(256))
OWN = bytes(0xFF if k == OBST else (k | (15 ^ k) << 4) if 0 < k < 16 else 0 for k in range(256))
IS_DAMAGED = bytes(0xFF if k == 0 else 0 for k in range(256))
# What a neighbour with code q gives the facing side of a damaged tile, per direction d (N, E, S, W).
FACING = [
    bytes((16 << d) if q == OBST else ((1 << d) if q & (1 << (d ^ 2)) else (16 << d)) if 0 < q < 16 else 0 for q in range(256))
    for d in range(4)
]
POP = [(s & 15).bit_count() for s in range(256)]


class Board:
    __slots__ = ("h", "w", "s", "code")

    def __init__(self, h: int, w: int, code: bytes):
        self.h, self.w, self.s, self.code = h, w, w + 2, code


def parse(data: bytes) -> Board:
    w = data.find(b"\n")
    if w < 0:
        w = len(data)
    n = len(data)
    if w > 0 and b"\r" not in data and (n % (w + 1) in (0, w)):
        h = (n + 1) // (w + 1)
        body = data if n % (w + 1) == 0 else data + b"\n"
        if body.count(b"\n") == h and body[w :: w + 1] == b"\n" * h:
            # translate the whole text once, then copy each row (without its newline) between the border bytes
            code = bytearray(b"\x80" * ((w + 2) * (h + 2)))
            t = body.translate(CODE)  # '\n' → 0, overwritten below by the border
            for r in range(h):
                code[(r + 1) * (w + 2) + 1 : (r + 1) * (w + 2) + 1 + w] = t[r * (w + 1) : r * (w + 1) + w]
            return Board(h, w, bytes(code))
    rows = [line.strip(b" \r") for line in data.split(b"\n")]
    rows = [r for r in rows if r]
    w = max((len(r) for r in rows), default=0)
    code = bytearray(b"\x80" * ((w + 2) * (len(rows) + 2)))
    for r, row in enumerate(rows):
        t = row.translate(CODE)
        code[(r + 1) * (w + 2) + 1 : (r + 1) * (w + 2) + 1 + len(t)] = t
    return Board(len(rows), w, bytes(code))


def _masks(n: int) -> tuple[int, int, int, int, int]:
    rep = lambda b: int.from_bytes(bytes([b]) * n, "little")
    return rep(0x22), rep(0x88), rep(0x44), rep(0x11), (1 << (8 * n)) - 1


def initial_state(b: Board) -> bytes:
    """Given pieces, obstructions and given neighbours – four translates and row/column shifts as big integers."""
    code, s, n = b.code, b.s, len(b.code)
    big = lambda x: int.from_bytes(x, "little")
    full = (1 << (8 * n)) - 1
    # neighbour in direction d of tile i is i - s, i + 1, i + s, i - 1 → shift the translated board accordingly
    nb = (big(code.translate(FACING[0])) << (8 * s)) | (big(code.translate(FACING[1])) >> 8)
    nb |= (big(code.translate(FACING[2])) >> (8 * s)) | (big(code.translate(FACING[3])) << 8)
    nb &= full & big(code.translate(IS_DAMAGED))
    st = (nb | big(code.translate(OWN))).to_bytes(n, "little")
    return st


def local_fixpoint(b: Board, st: bytes) -> bytes:
    """Synchronous sweeps until no tile has an action left (contradictions have action 0 and simply stay)."""
    n, s = len(st), b.s
    m22, m88, m44, m11, full = _masks(n)
    zero = bytes(n)
    sh = 8 * s
    while True:
        act = st.translate(ACT8)
        if act == zero:
            return st
        a = int.from_bytes(act, "little")
        v = int.from_bytes(st, "little") | a
        v |= ((a << 8) & m22) << 2 | ((a >> 8) & m88) >> 2 | ((a << sh) & m44) >> 2 | ((a >> sh) & m11) << 2
        st = (v & full).to_bytes(n, "little")


def board_cost(b: Board, st) -> int:
    """Σ cost × (1 + row + 1000 × column) = Σ_r (1 + r) · row sum + 1000 Σ_c c · column sum."""
    costs = bytes(st).translate(DECIDED_COST)
    s, h, w = b.s, b.h, b.w
    total = 0
    for r in range(h):
        total += (1 + r) * sum(costs[(r + 1) * s + 1 : (r + 1) * s + 1 + w])
    for c in range(w):
        total += 1000 * c * sum(costs[c + 1 :: s])
    return total


def part1(b: Board) -> int:
    return board_cost(b, local_fixpoint(b, initial_state(b)))


class Contradiction(Exception):
    pass


def part2(b: Board) -> int:
    st = bytearray(local_fixpoint(b, initial_state(b)))
    if any(ACT[v] == CONTRA for v in set(st)):
        return 0  # not a valid board
    s, n = b.s, len(st)
    off = (-s, 1, s, -1)
    tiles = n - st.count(0xFF)
    connected = tiles - st.count(0)  # damaged tiles with no side decided at all
    connected -= sum(st.count(v) for v in range(1, 0xFF) if v & 15 == 0)
    end = {}
    length = {}
    # walk every path of known connections from one end to the other
    ends = [i for i in range(s, n - s) if POP[st[i]] == 1 and st[i] != 0xFF]
    for e in ends:
        if e in end:
            continue
        rest = st[e] & 15
        d = (rest & -rest).bit_length() - 1
        cur, ln = e + off[d], 2
        came = 1 << (d ^ 2)
        while True:
            rest = st[cur] & 15 & ~came
            if not rest:
                break
            d = (rest & -rest).bit_length() - 1
            cur += off[d]
            came = 1 << (d ^ 2)
            ln += 1
        end[e], end[cur] = cur, e
        length[e] = length[cur] = ln
    covered = sum(length[e] for e in ends if end[e] > e)
    if covered != connected:
        return _closed_loop(b, st, tiles, connected)

    trail: list = []  # (kind, index, old value) once recording starts
    record = [False]
    stack: list[int] = []
    queued = set()

    def push(i):
        if i not in queued and ACT[st[i]]:
            queued.add(i)
            stack.append(i)

    def set_side(i, d, connect):
        j, o = i + off[d], d ^ 2
        vi, vj = st[i], st[j]
        if connect:
            if vi & (16 << d) or vj & (16 << o) or POP[vi] >= 2 or POP[vj] >= 2:
                raise Contradiction
            if record[0]:
                trail.append((0, i, vi))
                trail.append((0, j, vj))
            st[i], st[j] = vi | (1 << d), vj | (1 << o)
            push(i)
            push(j)
            join(i, j)
            return
        if vi & (1 << d) or vj & (1 << o):
            raise Contradiction
        if record[0]:
            trail.append((0, i, vi))
            trail.append((0, j, vj))
        st[i], st[j] = vi | (16 << d), vj | (16 << o)
        push(i)
        push(j)

    def join(a, c):
        solo_a, solo_c = POP[st[a]] == 1, POP[st[c]] == 1
        ea = a if solo_a else end[a]
        ec = c if solo_c else end[c]
        if ea == c:
            if length[a] != tiles:
                raise Contradiction  # a short closed loop
            return
        ln = (1 if solo_a else length[a]) + (1 if solo_c else length[c])
        if record[0]:
            trail.append((1, ea, end.get(ea)))
            trail.append((1, ec, end.get(ec)))
            trail.append((2, ea, length.get(ea)))
            trail.append((2, ec, length.get(ec)))
        end[ea], end[ec] = ec, ea
        length[ea] = length[ec] = ln
        if ln < tiles:
            diff = ec - ea
            d = 1 if diff == 1 else 3 if diff == -1 else 2 if diff == s else 0 if diff == -s else -1
            if d >= 0 and not (st[ea] | st[ea] >> 4) & (1 << d):
                set_side(ea, d, False)

    def propagate():
        while stack:
            i = stack.pop()
            queued.discard(i)
            a = ACT[st[i]]
            if not a:
                continue
            if a == CONTRA:
                raise Contradiction
            for d in range(4):
                if (a | a >> 4) & (1 << d) and not (st[i] | st[i] >> 4) & (1 << d):
                    set_side(i, d, bool(a & (1 << d)))

    def undo(mark):
        while len(trail) > mark:
            kind, idx, old = trail.pop()
            target = st if kind == 0 else end if kind == 1 else length
            if kind and old is None:
                target.pop(idx, None)
            else:
                target[idx] = old

    def search(frm):
        i = frm
        lim = n - s
        while i < lim and not ~(st[i] | st[i] >> 4) & 6:
            i += 1
        if i == lim:
            return board_cost(b, st)
        d = 1 if ~(st[i] | st[i] >> 4) & 2 else 2
        mark = len(trail)
        for connect in (True, False):
            try:
                set_side(i, d, connect)
                propagate()
                r = search(i)
                if r is not None:
                    return r
            except Contradiction:
                pass
            stack.clear()
            queued.clear()
            undo(mark)
        return None

    try:
        # path-end rule for the paths found: two ends of one path that are neighbours must not be connected
        for i in ends:
            f = end[i]
            if f <= i or length[i] >= tiles:
                continue
            d = 1 if f - i == 1 else 2 if f - i == s else -1
            if d >= 0 and not (st[i] | st[i] >> 4) & (1 << d):
                set_side(i, d, False)
        propagate()
    except Contradiction:
        return 0
    record[0] = True
    r = search(s)
    return r if r is not None else 0


def _closed_loop(b: Board, st, tiles: int, connected: int) -> int:
    """A closed loop among the known connections is only valid if it is the complete answer."""
    if connected != tiles or any(POP[v] != 2 for v in st if v != 0xFF):
        return 0
    s = b.s
    off = (-s, 1, s, -1)
    start = next(i for i, v in enumerate(st) if v != 0xFF)
    cur, came, count = start, 0, 0
    while True:
        rest = st[cur] & 15 & ~came
        d = (rest & -rest).bit_length() - 1
        cur += off[d]
        came = 1 << (d ^ 2)
        count += 1
        if cur == start:
            break
    return board_cost(b, st) if count == tiles else 0
