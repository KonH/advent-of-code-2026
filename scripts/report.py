#!/usr/bin/env python3
"""Render benchmark markdown (tables, points, mermaid xychart-beta charts) from dayNN/bench/results.json.
Replaces the block between <!-- BENCH:START --> and <!-- BENCH:END --> in dayNN/README.md and writes
dayNN/bench/chart-<i>-<key>.mmd (total, parse, part1, part2, process, memory). For PNG rendering
(scripts/render.sh) memory is the last chart: chart-*-memory -> dayNN-mem.png, all others -> dayNN-time.png.

Highlighting: on every chart the best bar among the scored implementations is green and the worst red
(see scoring.py); the others, and unscored extra variants, are blue. xychart-beta has no per-bar colours, so each
colour is its own bar series (same x positions, drawn on top of each other); a series has the value of its
bars and minus the axis maximum (far below the axis, so nothing is drawn) elsewhere. The value is printed in the x-axis label because
data labels would also print the filler values.
Usage: report.py <NN>"""
import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scoring, variants
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = sys.argv[1]
ddir = os.path.join(root, f"day{d}")
r = json.load(open(os.path.join(ddir, "bench", "results.json")))
L = r["languages"]
order = variants.ordered(L)
name = {k: variants.label(k) for k in order}
extra = [k for k in order if k not in scoring.MAIN]
GREEN, RED, BLUE = "#2ea44f", "#d73a49", "#7ea7dc"
us = lambda ns: ns / 1000.0


def fmt(x):
    return f"{x:.1f}" if x >= 100 else f"{x:.2f}" if x >= 1 else f"{x:.3f}"


def ymax(vals):
    m = max(vals) * 1.15 or 1
    mag = 10 ** (len(str(int(m))) - 1)
    return ((int(m) // mag) + 1) * mag


def rnd(x):  # value precision in labels/data
    return round(x, 1) if x >= 10 else round(x, 2) if x >= 0.1 else round(x, 3)


def front(width, palette):
    return ('---\nconfig:\n  xyChart:\n    showDataLabel: false\n'
            f'    width: {width}\n    height: 420\n'
            f'  themeVariables:\n    xyChart:\n      plotColorPalette: "{", ".join(palette)}"\n---\n')


def chart(title, values, cat, unit_hint):
    """values: {variant: number in the chart's base unit}; cat 'speed' or 'memory' decides tie rounding.
    unit_hint: ('ms', 1.0, 'time') or ('MB', 1.0, 'memory')"""
    if unit_hint == "time_ms":
        unit, k, axis = ("ms", 1.0, "time, ms") if max(values.values()) >= 1 else ("µs", 1000.0, "time, µs")
    else:
        unit, k, axis = "MB", 1.0, "peak RSS, MB"
    vals = {v: (round(x, 1) if cat == 'memory' else rnd(x * k)) for v, x in values.items()}
    cls = scoring.classify_cat(cat, values)
    names = [name[v] + ("*" if v in extra else "") for v in order]
    labels = [f"{n} {vals[v]:g}" for n, v in zip(names, order)]
    series, palette = [], []
    top = ymax(list(vals.values()))
    filler = -top  # far enough below the axis that the clipped bar has a clearly negative height, i.e. is not drawn
    for kind, colour in (("neutral", BLUE), ("best", GREEN), ("worst", RED)):
        row = [vals[v] if cls[v] == kind else filler for v in order]
        if any(x != filler for x in row):
            series.append(row); palette.append(colour)
    width = max(640, 150 * len(order))
    bars = "".join(f'    bar [{", ".join(str(x) for x in row)}]\n' for row in series)
    return (front(width, palette) + f'xychart-beta\n    title "Day {int(d)}: {title} ({unit})"\n'
            f'    x-axis [{", ".join(chr(34) + l + chr(34) for l in labels)}]\n'
            f'    y-axis "{axis}" 0 --> {top}\n{bars}')


has_p2 = any(L[l]["inproc_ns"]["part2"] > 0 for l in order)
has_mem = all("peak_rss_kb" in L[l] for l in order)
charts = {}
charts["total"] = chart("speed (scored), parse+P1+P2 median",
                        {l: scoring.speed_value(L[l]) / 1000 for l in order}, "speed", "time_ms")
for phase, label in (("parse", "parse"), ("part1", "part 1"), ("part2", "part 2")):
    if phase == "part2" and not has_p2: continue
    charts[phase] = chart(f"{label}, in-process median", {l: L[l]["inproc_ns"][phase] / 1e6 for l in order}, "speed", "time_ms")
charts["process"] = chart("whole process, mean", {l: L[l]["process_ms"]["mean"] for l in order}, "speed", "time_ms")
if has_mem:
    charts["memory"] = chart("memory (scored), peak RSS of process", {l: scoring.memory_value(L[l]) for l in order}, "memory", "mem")
for old in os.listdir(os.path.join(ddir, "bench")):
    if old.startswith("chart-") and old.endswith(".mmd"): os.remove(os.path.join(ddir, "bench", old))
for i, (key, src) in enumerate(charts.items(), 1):
    open(os.path.join(ddir, "bench", f"chart-{i}-{key}.mmd"), "w").write(src)

m = r["machine"]
rows = ["| Implementation | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms |" + (" Peak RSS, MB |" if has_mem else ""),
        "|---|---:|---:|---:|---:|---:|---:|" + ("---:|" if has_mem else "")]
for l in order:
    n = L[l]["inproc_ns"]; p = L[l]["process_ms"]
    tot = n["parse"] + n["part1"] + n["part2"]
    rows.append(f'| {name[l]}{"*" if l in extra else ""} | {fmt(us(n["parse"]))} | {fmt(us(n["part1"]))} | '
                f'{fmt(us(n["part2"])) if has_p2 else "–"} | {fmt(us(tot))} | '
                f'{p["mean"]:.2f} ± {p["stddev"]:.2f} | {p["min"]:.2f} |'
                + (f' {L[l]["peak_rss_kb"]["median_kb"] / 1024:.1f} |' if has_mem else ""))

# points
pts = scoring.day_points(r)
sb = scoring.speed_breakdown(r)
prow = ["| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | "
        "**Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |",
        "|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|"]
for l in order:
    sp = pts.get("speed", {}).get(l); mp = pts.get("memory", {}).get(l)
    tot = (sp or 0) + (mp or 0)
    mem = scoring.memory_value(L[l])
    comp = lambda c: scoring.fmt_pts(sb[c][l]) if l in sb.get(c, {}) else "–"
    prow.append(f'| {name[l]}{"*" if l in extra else ""} | {fmt(scoring.speed_value(L[l]))} | '
                f'{comp("part1")} | {comp("part2")} | {comp("total")} | '
                f'**{scoring.fmt_pts(sp) if sp is not None else "–"}** | {"%.1f" % mem if mem is not None else "–"} | '
                f'**{scoring.fmt_pts(mp) if mp is not None else "–"}** | '
                f'**{scoring.fmt_pts(tot) if sp is not None or mp is not None else "–"}** |')
extra_note = (f"\\* {', '.join(name[k] for k in extra)} {'is an' if len(extra) == 1 else 'are'} extra optimised "
              f"variant{'' if len(extra) == 1 else 's'}: shown on the charts and in the tables, but not scored "
              "and never coloured.\n\n") if extra else ""

toolchains_extra = "".join(f", {t}" for t in (m.get("rustc"), m.get("python") and m["python"] + " (CPython)",
                                                m.get("ghc") and "GHC " + m["ghc"]) if t)
short = [f"{name[l]} {L[l]['inproc_iterations']}" for l in order
         if L[l].get("inproc_iterations", r["inproc_iterations"]) < r["inproc_iterations"]]
short_note = (f"\n  The Rust, Python and Haskell harnesses stop after 10 s of in-process work (at least 5 iterations); here: "
              f"{', '.join(short)} iterations." if short else "")
md = f"""<!-- BENCH:START -->
## Benchmarks

Measured {r["date"]} on {m["cpu"]} ({m["cores"]} logical cores), {m["os"]}, kernel {m["kernel"]}.
Toolchains: .NET {m["dotnet"]}, {m["gxx"]}, {m["go"]}{toolchains_extra}.
C# is measured in two modes built from the same sources: **C# (AOT)** is a self-contained Native AOT executable
(`PublishAot`), **C# (JIT)** is the ordinary framework-dependent Release build executed by the .NET runtime
(tiered JIT, dynamic PGO and other defaults, no ReadyToRun).

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over {r["inproc_iterations"]} iterations with the language's monotonic clock; the **median** is reported.
  The C# harness first runs the workload for 600 ms so that the tiered JIT has promoted the hot methods to
  optimised code; C# (JIT) is therefore measured at its warmed-up steady state, and the cost of JIT warm-up
  shows up only in the whole-process numbers.
* **Process**: `{m["hyperfine"]}` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).
* **Peak memory**: maximum resident set size (RSS) of the whole process, the median of the runs recorded in
  `results.json` (`scripts/peakmem.py`; each run is a fresh process on the real input, measured with
  `wait4`/`ru_maxrss`). It includes runtime, code pages, stacks and heap, so the managed runtime dominates for tiny inputs.

{chr(10).join(rows)}

{extra_note}**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.

{chr(10).join("```mermaid" + chr(10) + c + "```" + chr(10) for c in charts.values())}
### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

{chr(10).join(prow)}

{extra_note}<!-- BENCH:END -->"""
readme = os.path.join(ddir, "README.md")
s = open(readme).read()
s = re.sub(r"<!-- BENCH:START -->.*<!-- BENCH:END -->", lambda _: md, s, flags=re.S) if "BENCH:START" in s else s.rstrip() + "\n\n" + md + "\n"
open(readme, "w").write(s)
print("updated", readme)
