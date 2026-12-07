"""Day 4: the shortest printer program is the smallest period p whose residue classes have no colour conflict."""


def parse(text: str) -> list[str]:
    return text.split()


def fits(code: str, period: int) -> bool:
    """Every class code[r::period] may contain at most one distinct readable colour ('?' is a wildcard)."""
    for r in range(period):
        seen = "?"
        for c in code[r::period]:
            if c == "?":
                continue
            if seen == "?":
                seen = c
            elif seen != c:
                return False
    return True


def min_period(code: str) -> int:
    return next((p for p in range(1, len(code)) if fits(code, p)), max(len(code), 1))


def part1(codes: list[str]) -> int:
    return sum(map(min_period, codes))


def part2(codes: list[str]) -> int:
    return min_period("".join(codes))
