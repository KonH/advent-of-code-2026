"""Day 5: a breadth-first search over displayed values; every button is a function value -> value."""
import re
from dataclasses import dataclass

SCREEN_LIMIT = 9999


@dataclass(frozen=True)
class Button:
    op: str  # "append" | "mul" | "div" | "replace" | "oct" | "bksp"
    a: int = 0
    scale: int = 1  # 10 ** digits(a) for append
    frm: str = ""
    to: str = ""

    def press(self, v: int) -> int:
        match self.op:
            case "append":
                return self.a if v == 0 else v * self.scale + self.a
            case "mul":
                return v * self.a
            case "div":
                return v // self.a
            case "replace":
                s = str(v).replace(self.frm, self.to)
                return int(s) if s else 0
            case "oct":
                return int(oct(v)[2:])
            case _:  # bksp
                return v // 10


def _button(s: str) -> Button:
    if s == "oct" or s == "bksp":
        return Button(s)
    if s[0] == "*":
        return Button("mul", int(s[1:]))
    if s[0] == "/":
        return Button("div", int(s[1:]))
    if "->" in s:
        frm, to = s.split("->")
        return Button("replace", frm=frm, to=to)
    return Button("append", int(s), 10 ** len(s))


def parse(text: str) -> list[Button]:
    return [_button(m) for m in re.findall(r"\[([^\]]+)\]", text)]


def reachable(buttons: list[Button], presses: int) -> set[int]:
    """Values reachable with at most `presses` presses (layered BFS; a value is expanded once, at its first layer)."""
    seen, frontier = {0}, [0]
    for _ in range(presses):
        nxt = []
        for v in frontier:
            for b in buttons:
                w = b.press(v)
                if w not in seen:
                    seen.add(w)
                    nxt.append(w)
        frontier = nxt
    return seen


def reachable_on_screen(buttons: list[Button]) -> list[bool]:
    """Values the four-digit screen can show after any number of presses (graph search over 0..9999)."""
    seen = [False] * (SCREEN_LIMIT + 1)
    seen[0] = True
    stack = [0]
    while stack:
        v = stack.pop()
        for b in buttons:
            w = b.press(v)
            if w <= SCREEN_LIMIT and not seen[w]:
                seen[w] = True
                stack.append(w)
    return seen


def part1(buttons: list[Button]) -> int:
    return sum(reachable(buttons, 3))


def part2(buttons: list[Button]) -> int:
    return sum(v for v, ok in enumerate(reachable_on_screen(buttons)) if ok)
