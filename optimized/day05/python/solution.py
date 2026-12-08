"""Day 5 (optimized set): whole BFS layers are pushed through each button with C-level ``map`` calls and merged
with set algebra, so no Python bytecode runs per (value, button) pair.

Each button maps an iterable of values to an iterator of results:
  append A        map(add, map(mul, layer, repeat(10^k)), repeat(A))   (0 * 10^k + A = A: no special case)
  *A, /A, bksp    map(mul / floordiv, layer, repeat(A))
  oct             map(OCT.__getitem__, layer) for screen values (constant table, input independent)
  A->B            map(int, map(methodcaller('replace', A, B), map(STR.__getitem__, layer)))
Part 2 keeps each layer as a *sorted list*, so the values a button can keep on the screen form a prefix found with
``bisect``: append needs v <= (9999 - A) // 10^k, multiply v <= 9999 // A, oct v <= 4095 (= 0o7777); division,
backspace and single-digit replacement never leave the screen. Refused presses are therefore never computed, and
no range filter is needed: new = set(results) - seen; seen |= new; next layer = sorted(new).
"""
from bisect import bisect_right
from itertools import repeat
from operator import add, floordiv, methodcaller, mul

LIMIT = 9999
OCT = [int("%o" % v) for v in range(LIMIT + 1)]
STR = [str(v) for v in range(LIMIT + 1)]


class Button:
    __slots__ = ("apply", "bound", "screen")

    def __init__(self, apply, bound, screen):
        self.apply = apply  # general: (iterable) -> iterator, any non-negative values
        self.bound = bound  # largest screen value whose result stays <= 9999 (LIMIT if always)
        self.screen = screen  # same as apply, but only for screen values (may use the constant tables)


def _button(tok: str) -> Button:
    if tok == "oct":
        return Button(lambda xs: map(int, map("{:o}".format, xs)), 0o7777, lambda xs: map(OCT.__getitem__, xs))
    if tok == "bksp":
        f = lambda xs: map(floordiv, xs, repeat(10))
        return Button(f, LIMIT, f)
    if tok[0] == "*":
        a = int(tok[1:])
        f = lambda xs: map(mul, xs, repeat(a))
        return Button(f, LIMIT // a if a else LIMIT, f)
    if tok[0] == "/":
        a = int(tok[1:])
        if a <= 0:
            raise ZeroDivisionError(tok)
        f = lambda xs: map(floordiv, xs, repeat(a))
        return Button(f, LIMIT, f)
    if "->" in tok:
        old, new = tok.split("->")
        rep = methodcaller("replace", old, new)
        general = lambda xs: map(int, map(rep, map(str, xs)))
        if len(old) == 1 and len(new) == 1:  # a 4-digit value stays 4-digit: never refused
            return Button(general, LIMIT, lambda xs: map(int, map(rep, map(STR.__getitem__, xs))))
        return Button(general, -1, general)  # general replacement: filter afterwards
    a, scale = int(tok), 10 ** len(tok)
    f = lambda xs: map(add, map(mul, xs, repeat(scale)), repeat(a))
    return Button(f, (LIMIT - a) // scale, f)


def parse(data: bytes) -> list:
    return [_button(t.split("]", 1)[0]) for t in data.decode().split("[")[1:]]


def reachable(buttons, presses: int) -> set:
    seen = {0}
    layer = {0}
    for _ in range(presses):
        new = set()
        for b in buttons:
            new.update(b.apply(layer))
        new -= seen
        seen |= new
        layer = new
    return seen


def part1(buttons) -> int:
    return sum(reachable(buttons, 3))


def part2(buttons) -> int:
    seen = {0}
    layer = [0]
    screen = range(LIMIT + 1)
    while layer:
        new = set()
        for b in buttons:
            if b.bound >= 0:
                new.update(b.screen(layer[:bisect_right(layer, b.bound)]))
            else:  # results may exceed the screen
                new.update(filter(screen.__contains__, b.screen(layer)))
        new -= seen
        seen |= new
        layer = sorted(new)
    return sum(seen)
