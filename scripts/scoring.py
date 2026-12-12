"""Scoring and chart highlighting shared by report.py and leaderboard.py.

Two separate categories per day, decided among the seven implementations
(MAIN = C# AOT, C# JIT, C++, Go, Rust, Python, Haskell). The baseline set (dayNN/) and the optimized set
(optimized/dayNN/) are scored separately with the same rules.

  speed   weighted, up to +1 / -1 per day in total:
            part 1 in-process median            best +0.25, worst -0.25
            part 2 in-process median            best +0.25, worst -0.25
            total (parse + part 1 + part 2)     best +0.5,  worst -0.5
  memory  peak resident set size of the whole process: best +1, worst -1

Ties are decided on the value as displayed (times: 3 significant digits of the µs value; memory: 0.1 MB); tied
winners (or tied losers) share the weight equally (two tied best totals get +0.25 each). If every competitor ties in a
component, nobody scores in it (e.g. a day without part 2).

Days without a real part 2 (NO_PART2_DAYS, e.g. day 12, where part 2 is a stub returning 0): the part 2 speed
component awards no points, because its timings only measure the call overhead of the stub - even though the stub
timings differ between languages on the displayed value. Part 1 and total are scored as usual.
"""
import json, math, os

# days whose part 2 is a stub / absent: no part 2 speed points (baseline and optimized sets alike)
NO_PART2_DAYS = frozenset({12})

MAIN = ["csharp", "csharp-jit", "cpp", "go", "rust", "python", "haskell"]
CATEGORIES = ("speed", "memory")
# speed components: (key, weight, value function on a results.json language entry, in µs)
SPEED_PARTS = (
    ("part1", 0.25, lambda e: e["inproc_ns"]["part1"] / 1000.0),
    ("part2", 0.25, lambda e: e["inproc_ns"]["part2"] / 1000.0),
    ("total", 0.5, lambda e: sum(e["inproc_ns"].values()) / 1000.0),
)


def _sig3(x):
    return 0.0 if x == 0 else round(x, 2 - int(math.floor(math.log10(abs(x)))))


def speed_value(entry):
    """Total in-process time in µs (parse + part 1 + part 2)."""
    return sum(entry["inproc_ns"].values()) / 1000.0


def memory_value(entry):
    """Peak RSS of the whole process in MB, or None if it was not measured."""
    m = entry.get("peak_rss_kb")
    return None if m is None else m["median_kb"] / 1024.0


def _key(cat, v):
    return _sig3(v) if cat == "speed" else round(v, 1)


def classify_cat(cat, values, scored=MAIN):
    return _classify(values, scored, lambda v: _key(cat, v))


def _classify(values, scored, key):
    pool = {k: key(v) for k, v in values.items() if k in scored}
    out = {k: "neutral" for k in values}
    if not pool:
        return out
    lo, hi = min(pool.values()), max(pool.values())
    if lo == hi:
        return out
    for k, v in pool.items():
        out[k] = "best" if v == lo else "worst" if v == hi else "neutral"
    return out


def _award(cat, vals, weight):
    """vals: {variant: value}. Returns {variant: points} with best +weight, worst -weight (ties share)."""
    p = {k: 0.0 for k in vals}
    if len(vals) < 2:
        return p
    cls = classify_cat(cat, vals)
    best = [k for k, c in cls.items() if c == "best"]
    worst = [k for k, c in cls.items() if c == "worst"]
    for k in best:
        p[k] += weight / len(best)
    for k in worst:
        p[k] -= weight / len(worst)
    return p


def speed_breakdown(results):
    """{component: {variant: points}} for the speed components (part1, part2, total)."""
    L = results["languages"]
    present = [k for k in MAIN if k in L]
    out = {key: _award("speed", {k: fn(L[k]) for k in present}, w) for key, w, fn in SPEED_PARTS}
    if not has_part2(results):
        out["part2"] = {k: 0.0 for k in out["part2"]}
    return out


def has_part2(results):
    """False for a day in NO_PART2_DAYS (part 2 stub / absent)."""
    return int(results.get("day", 0)) not in NO_PART2_DAYS


def day_points(results):
    """results: parsed results.json. Returns {category: {variant: points}} for the scored variants present."""
    L = results["languages"]
    pts = {}
    present = [k for k in MAIN if k in L]
    if len(present) >= 2:
        sb = speed_breakdown(results)
        pts["speed"] = {k: sum(sb[c][k] for c in sb) for k in present}
    mem = {k: memory_value(L[k]) for k in present}
    mem = {k: v for k, v in mem.items() if v is not None}
    if len(mem) >= 2:
        pts["memory"] = _award("memory", mem, 1.0)
    return pts


def fmt_pts(x):
    if abs(x) < 1e-9:
        return "0"
    s = f"{abs(x):.3f}".rstrip("0").rstrip(".")
    return ("+" if x > 0 else "−") + s


def all_days(root):
    """[(day number, results dict)] for every <root>/dayNN/bench/results.json, ascending
    (root = repository root for the baseline set, <repo>/optimized for the optimized set)."""
    out = []
    if not os.path.isdir(root):
        return out
    for name in sorted(os.listdir(root)):
        if name.startswith("day") and name[3:].isdigit():
            p = os.path.join(root, name, "bench", "results.json")
            if os.path.exists(p):
                out.append((int(name[3:]), json.load(open(p))))
    return out
