"""Scoring and chart highlighting shared by report.py and leaderboard.py.

Two separate categories per day, each decided only among the four main implementations
(MAIN = C# AOT, C# JIT, C++, Go); extra optimised variants such as day 1's "Go (fast)" are shown on the
charts but never scored and never coloured:

  speed   value = in-process median parse + part 1 + part 2, in µs (smaller is better)
  memory  value = peak resident set size of the whole process, in MB (smaller is better)

Best variant +1, worst variant -1, everybody else 0. Ties are decided on the value as displayed
(speed: 3 significant digits of the µs total; memory: 0.1 MB); tied winners (or tied losers) share the
point equally (two tied best get +0.5 each). If every competitor ties, nobody scores.
"""
import json, math, os

MAIN = ["csharp", "csharp-jit", "cpp", "go"]
CATEGORIES = ("speed", "memory")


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


def day_points(results):
    """results: parsed results.json. Returns {category: {variant: points}} for the scored variants present."""
    L = results["languages"]
    pts = {}
    for cat in CATEGORIES:
        fn = speed_value if cat == "speed" else memory_value
        vals = {k: fn(L[k]) for k in MAIN if k in L}
        vals = {k: v for k, v in vals.items() if v is not None}
        if len(vals) < 2:
            continue
        cls = classify_cat(cat, vals)
        best = [k for k, c in cls.items() if c == "best"]
        worst = [k for k, c in cls.items() if c == "worst"]
        p = {k: 0.0 for k in vals}
        for k in best:
            p[k] += 1.0 / len(best)
        for k in worst:
            p[k] -= 1.0 / len(worst)
        pts[cat] = p
    return pts


def fmt_pts(x):
    if abs(x) < 1e-9:
        return "0"
    s = f"{abs(x):.2f}".rstrip("0").rstrip(".")
    return ("+" if x > 0 else "−") + s


def all_days(root):
    """[(day number, results dict)] for every dayNN/bench/results.json, ascending."""
    out = []
    for name in sorted(os.listdir(root)):
        if name.startswith("day") and name[3:].isdigit():
            p = os.path.join(root, name, "bench", "results.json")
            if os.path.exists(p):
                out.append((int(name[3:]), json.load(open(p))))
    return out
