"""Day 7: part 1 resolves locations forwards in dependency order (a worklist); part 2 treats every instruction as a
linear equation and solves the whole system exactly (sparse Gauss-Jordan elimination over Fractions)."""
from collections import deque
from dataclasses import dataclass
from fractions import Fraction

TARGET, PART2_TARGET = "SHOVEL", "X"


@dataclass(frozen=True)
class Rule:
    target: int
    kind: str  # "at" | "offset" | "between"
    x: int = 0
    y: int = 0
    a: int = -1
    b: int = -1


@dataclass
class Manual:
    ids: dict[str, int]  # name -> dense id, first-seen order
    rules: list[Rule]


def parse(text: str) -> Manual:
    ids: dict[str, int] = {}
    rules: list[Rule] = []
    loc = lambda name: ids.setdefault(name, len(ids))
    point = lambda s: tuple(map(int, s.split(",")))
    for line in text.splitlines():
        w = line.split()
        if not w:
            continue
        t = loc(w[0])
        match w:
            case [_, "is", "at", p]:
                rules.append(Rule(t, "at", *point(p)))
            case [_, "is", d, "from", a]:
                rules.append(Rule(t, "offset", *point(d), a=loc(a)))
            case [_, "is", "between", a, "and", b]:
                ia = loc(a)
                rules.append(Rule(t, "between", a=ia, b=loc(b)))
            case _:
                raise ValueError(f"unexpected line: {line}")
    return Manual(ids, rules)


def resolve(m: Manual) -> dict[int, tuple[int, int]]:
    """A rule fires once all its references are known; the first rule to fire fixes its target."""
    pending = [0] * len(m.rules)
    waiting: dict[int, list[int]] = {}
    for r, rule in enumerate(m.rules):
        deps = set() if rule.kind == "at" else {rule.a} | ({rule.b} if rule.kind == "between" else set())
        pending[r] = len(deps)
        for d in deps:
            waiting.setdefault(d, []).append(r)
    ready = deque(r for r, n in enumerate(pending) if n == 0)
    pos: dict[int, tuple[int, int]] = {}
    while ready:
        rule = m.rules[ready.popleft()]
        if rule.target in pos:
            continue
        if rule.kind == "at":
            p = (rule.x, rule.y)
        elif rule.kind == "offset":
            ax, ay = pos[rule.a]
            p = (ax + rule.x, ay + rule.y)
        else:
            (ax, ay), (bx, by) = pos[rule.a], pos[rule.b]
            p = ((ax + bx) // 2, (ay + by) // 2)
        pos[rule.target] = p
        for nxt in waiting.get(rule.target, ()):
            pending[nxt] -= 1
            if pending[nxt] == 0:
                ready.append(nxt)
    return pos


def part1(m: Manual) -> str:
    x, y = resolve(m)[m.ids[TARGET]]
    return f"{x},{y}"


class Equation:
    """sum(coef[loc] * pos[loc]) = (x, y), sparse, exact."""

    def __init__(self, coef: dict[int, Fraction], x: Fraction, y: Fraction):
        self.coef, self.x, self.y = coef, x, y

    def add(self, loc: int, v: Fraction) -> None:
        s = self.coef.get(loc, 0) + v
        if s:
            self.coef[loc] = s
        else:
            self.coef.pop(loc, None)

    def subtract(self, o: "Equation", f: Fraction) -> None:
        for loc, v in o.coef.items():
            self.add(loc, -f * v)
        self.x -= f * o.x
        self.y -= f * o.y


def equation(r: Rule) -> Equation:
    e = Equation({}, Fraction(r.x), Fraction(r.y))
    e.add(r.target, Fraction(2 if r.kind == "between" else 1))
    if r.kind != "at":
        e.add(r.a, Fraction(-1))
    if r.kind == "between":
        e.add(r.b, Fraction(-1))
    return e


def solve_all(m: Manual) -> dict[int, tuple[Fraction, Fraction]]:
    """Fully reduced Gauss-Jordan elimination; rows with a single coefficient are uniquely determined locations."""
    pivots: dict[int, Equation] = {}
    for rule in m.rules:
        e = equation(rule)
        for loc in [loc for loc in e.coef if loc in pivots]:
            if loc in e.coef:
                e.subtract(pivots[loc], e.coef[loc])
        if not e.coef:
            if e.x or e.y:
                raise ValueError("contradictory instructions")
            continue
        pivot = min(e.coef)
        lead = e.coef[pivot]
        e.coef = {loc: v / lead for loc, v in e.coef.items()}
        e.x, e.y = e.x / lead, e.y / lead
        for row in pivots.values():
            if pivot in row.coef:
                row.subtract(e, row.coef[pivot])
        pivots[pivot] = e
    return {loc: (row.x, row.y) for loc, row in pivots.items() if len(row.coef) == 1}


def part2(m: Manual) -> str:
    x, y = solve_all(m)[m.ids[PART2_TARGET]]
    if x.denominator != 1 or y.denominator != 1:
        raise ValueError("X is not on a whole-number coordinate")
    return f"{x.numerator},{y.numerator}"
