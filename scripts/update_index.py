#!/usr/bin/env python3
"""Regenerate the day index table in the root README.md (between <!-- INDEX:START --> and <!-- INDEX:END -->)
from every dayNN/README.md (title + status line) and dayNN/bench/results.json, the optimized-set day table in
optimized/README.md (between <!-- OPT-DAYS:START --> and <!-- OPT-DAYS:END -->) from optimized/dayNN, and both
leaderboards (scripts/leaderboard.py)."""
import glob, json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import variants
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rows = ["| Day | Puzzle | Stars | Fastest in-process (parse+P1+P2) | Fastest process (mean) | Details |",
        "|---:|---|:---:|---|---|---|"]
for d in sorted(glob.glob(os.path.join(root, "day[0-9][0-9]"))):
    nn = os.path.basename(d)[3:]
    text = open(os.path.join(d, "README.md")).read()
    title = re.search(r"^# Day \d+: (.*)$", text, re.M).group(1)
    stars = re.search(r"Status: (\S+)", text).group(1)
    fast_in = fast_proc = "–"
    rp = os.path.join(d, "bench", "results.json")
    if os.path.exists(rp):
        L = json.load(open(rp))["languages"]
        tot = {l: sum(v["inproc_ns"].values()) / 1000 for l, v in L.items()}
        b = min(tot, key=tot.get); fast_in = f"{variants.label(b)} – " + (f"{tot[b] / 1000:.2f} ms" if tot[b] >= 1000 else f"{tot[b]:.1f} µs")
        pm = {l: v["process_ms"]["mean"] for l, v in L.items()}
        b = min(pm, key=pm.get); fast_proc = f"{variants.label(b)} – {pm[b]:.2f} ms"
    rows.append(f"| {int(nn)} | [{title}](https://adventofcode.com/2026/day/{int(nn)}) | {stars} | {fast_in} | "
                f"{fast_proc} | [day{nn}](day{nn}/README.md) |")
p = os.path.join(root, "README.md")
s = open(p).read()
s = re.sub(r"<!-- INDEX:START -->.*<!-- INDEX:END -->",
           lambda _: "<!-- INDEX:START -->\n" + "\n".join(rows) + "\n<!-- INDEX:END -->", s, flags=re.S)
open(p, "w").write(s)
print("updated", p)


def fmt_us(t):
    return f"{t / 1000:.2f} ms" if t >= 1000 else f"{t:.1f} µs" if t >= 10 else f"{t:.2f} µs"


opt_rows = ["| Day | Puzzle | Fastest optimized (parse+P1+P2) | Speed-up per language (baseline / optimized total) | Details |",
            "|---:|---|---|---|---|"]
for d in sorted(glob.glob(os.path.join(root, "optimized", "day[0-9][0-9]"))):
    nn = os.path.basename(d)[3:]
    base_readme = os.path.join(root, f"day{nn}", "README.md")
    if not os.path.exists(base_readme):
        continue
    title = re.search(r"^# Day \d+: (.*)$", open(base_readme).read(), re.M).group(1)
    rp, bp = os.path.join(d, "bench", "results.json"), os.path.join(root, f"day{nn}", "bench", "results.json")
    fast = ups = "–"
    if os.path.exists(rp):
        L = json.load(open(rp))["languages"]
        tot = {l: sum(v["inproc_ns"].values()) / 1000 for l, v in L.items()}
        b = min(tot, key=tot.get)
        fast = f"{variants.label(b)} – {fmt_us(tot[b])}"
        if os.path.exists(bp):
            B = json.load(open(bp))["languages"]
            ups = ", ".join(f"{variants.label(l)} {sum(B[l]['inproc_ns'].values()) / 1000 / tot[l]:.1f}×"
                            for l in variants.ordered(tot) if l in B and tot[l] > 0)
    opt_rows.append(f"| {int(nn)} | [{title}](https://adventofcode.com/2026/day/{int(nn)}) | {fast} | {ups} | "
                    f"[optimized/day{nn}](day{nn}/README.md) |")
op = os.path.join(root, "optimized", "README.md")
if os.path.exists(op):
    s = open(op).read()
    if "OPT-DAYS:START" in s:
        s = re.sub(r"<!-- OPT-DAYS:START -->.*<!-- OPT-DAYS:END -->",
                   lambda _: "<!-- OPT-DAYS:START -->\n" + "\n".join(opt_rows) + "\n<!-- OPT-DAYS:END -->", s, flags=re.S)
        open(op, "w").write(s)
        print("updated", op)

import leaderboard
leaderboard.update_readme()
