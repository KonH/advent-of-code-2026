#!/usr/bin/env python3
"""Render benchmark markdown (tables, points, mermaid xychart-beta charts) from <set>/dayNN/bench/results.json.
Replaces the block between <!-- BENCH:START --> and <!-- BENCH:END --> in <set>/dayNN/README.md and writes
<set>/dayNN/bench/chart-<i>-<key>.mmd (total, parse, part1, part2, process, memory). For PNG rendering
(scripts/render.sh) memory is the last chart: chart-*-memory -> dayNN-mem.png, all others -> dayNN-time.png.

Highlighting: on every chart the best bar among the seven implementations is green and the worst red
(see scoring.py); the others are blue. xychart-beta has no per-bar colours, so each colour is its own bar series
(same x positions, drawn on top of each other in series order); a series has the value of its bars and minus the
axis maximum (far below the axis, so nothing is drawn) elsewhere. The value is printed in the x-axis label because
data labels would also print the filler values.

Ghosts (optimized set only): every chart first draws the *baseline* result of each language as a translucent bar
in the same colour (8-digit hex colours #RRGGBBAA in plotColorPalette - SVG fill with alpha), then the optimized
result as a solid bar on top; the x-axis label shows the optimized value and its change vs the baseline.
Usage: report.py [--optimized] <NN>"""
import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scoring, variants, sets
SET = sets.init()
OPT = SET == "optimized"
root = sets.ROOT
d = f"{int(sys.argv[1]):02d}"
ddir = sets.day_dir(d)
r = json.load(open(os.path.join(ddir, "bench", "results.json")))
L = r["languages"]
order = variants.ordered(L)
name = {k: variants.label(k) for k in order}
B = None  # baseline results (ghosts), optimized set only
if OPT and os.path.exists(sets.results_path(d, "baseline")):
    B = json.load(open(sets.results_path(d, "baseline")))["languages"]
GREEN, RED, BLUE = "#2ea44f", "#d73a49", "#7ea7dc"
GHOST_ALPHA = "59"  # ~35 % opacity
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


def delta(new, old):
    """Change vs baseline for axis labels and tables: '−75%', '+3%', '−99.6%'."""
    if not old:
        return ""
    pct = (new - old) / old * 100
    txt = f"{abs(pct):.1f}" if abs(pct) >= 99.5 and abs(pct) < 100 else f"{abs(pct):.0f}"
    return ("−" if pct < 0 else "+") + txt + "%"


def chart(title, values, cat, unit_hint, ghosts=None):
    """values: {variant: number in the chart's base unit}; cat 'speed' or 'memory' decides tie rounding.
    unit_hint: 'time_ms' (values in ms; shown in µs when all are below 1 ms) or 'mem' (MB).
    ghosts: optional {variant: baseline value in the same unit}, drawn as translucent bars behind the solid ones."""
    ghosts = {v: g for v, g in (ghosts or {}).items() if v in values and g is not None}
    if unit_hint == "time_ms":
        unit, k, axis = ("ms", 1.0, "time, ms") if max(values.values()) >= 1 else ("µs", 1000.0, "time, µs")
    else:
        unit, k, axis = "MB", 1.0, "peak RSS, MB"
    conv = (lambda x: round(x, 1)) if cat == "memory" else (lambda x: rnd(x * k))
    vals = {v: conv(x) for v, x in values.items()}
    gv = {v: conv(x) for v, x in ghosts.items()}
    cls = scoring.classify_cat(cat, values)
    labels = [f"{name[v]} {vals[v]:g}" + (f" ({delta(values[v], ghosts[v])})" if v in ghosts else "") for v in order]
    series, palette = [], []
    top = ymax(list(vals.values()) + list(gv.values()))
    filler = -top  # far enough below the axis that the clipped bar has a clearly negative height, i.e. is not drawn
    kinds = (("neutral", BLUE), ("best", GREEN), ("worst", RED))
    if gv:  # translucent baseline bars first, so that the solid optimized bars are drawn on top of them
        for kind, colour in kinds:
            row = [gv[v] if cls[v] == kind and v in gv else filler for v in order]
            if any(x != filler for x in row):
                series.append(row); palette.append(colour + GHOST_ALPHA)
    for kind, colour in kinds:
        row = [vals[v] if cls[v] == kind else filler for v in order]
        if any(x != filler for x in row):
            series.append(row); palette.append(colour)
    width = max(640, (190 if gv else 150) * len(order))
    bars = "".join(f'    bar [{", ".join(str(x) for x in row)}]\n' for row in series)
    prefix = "Optimized day" if OPT else "Day"
    return (front(width, palette) + f'xychart-beta\n    title "{prefix} {int(d)}: {title} ({unit})"\n'
            f'    x-axis [{", ".join(chr(34) + l + chr(34) for l in labels)}]\n'
            f'    y-axis "{axis}" 0 --> {top}\n{bars}')


has_p2 = any(L[l]["inproc_ns"]["part2"] > 0 for l in order)
has_mem = all("peak_rss_kb" in L[l] for l in order)
def gh(fn):
    """baseline values for the ghosts (optimized set only)"""
    return {l: fn(B[l]) for l in order if B and l in B} if B else None


charts = {}
charts["total"] = chart("speed (scored), parse+P1+P2 median",
                        {l: scoring.speed_value(L[l]) / 1000 for l in order}, "speed", "time_ms",
                        gh(lambda e: scoring.speed_value(e) / 1000))
for phase, label in (("parse", "parse"), ("part1", "part 1"), ("part2", "part 2")):
    if phase == "part2" and not has_p2: continue
    charts[phase] = chart(f"{label}, in-process median", {l: L[l]["inproc_ns"][phase] / 1e6 for l in order}, "speed",
                          "time_ms", gh(lambda e, ph=phase: e["inproc_ns"][ph] / 1e6))
charts["process"] = chart("whole process, mean", {l: L[l]["process_ms"]["mean"] for l in order}, "speed", "time_ms",
                          gh(lambda e: e["process_ms"]["mean"]))
if has_mem:
    charts["memory"] = chart("memory (scored), peak RSS of process", {l: scoring.memory_value(L[l]) for l in order},
                             "memory", "mem", gh(scoring.memory_value))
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
    rows.append(f'| {name[l]} | {fmt(us(n["parse"]))} | {fmt(us(n["part1"]))} | '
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
    prow.append(f'| {name[l]} | {fmt(scoring.speed_value(L[l]))} | '
                f'{comp("part1")} | {comp("part2")} | {comp("total")} | '
                f'**{scoring.fmt_pts(sp) if sp is not None else "–"}** | {"%.1f" % mem if mem is not None else "–"} | '
                f'**{scoring.fmt_pts(mp) if mp is not None else "–"}** | '
                f'**{scoring.fmt_pts(tot) if sp is not None or mp is not None else "–"}** |')

# optimized set: comparison with the baseline (speed-up of the scored total and of each phase, points delta)
cmp_md = ""
if B:
    bpts = scoring.day_points({"day": r.get("day", int(d)), "languages": B})
    crow = ["| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | "
            "Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |",
            "|---|---:|---:|---:|---:|---:|---:|---:|---:|"]
    for l in order:
        if l not in B: continue
        bt, ot = scoring.speed_value(B[l]), scoring.speed_value(L[l])
        ph = lambda k: (f"{B[l]['inproc_ns'][k] / max(L[l]['inproc_ns'][k], 1):.1f}×" if L[l]["inproc_ns"][k] > 0 else "–")
        bm, om = scoring.memory_value(B[l]), scoring.memory_value(L[l])
        bp = sum(bpts.get(c, {}).get(l, 0) for c in scoring.CATEGORIES)
        op = sum(pts.get(c, {}).get(l, 0) for c in scoring.CATEGORIES)
        crow.append(f"| {name[l]} | {fmt(bt)} | {fmt(ot)} | **{bt / ot:.1f}×** ({delta(ot, bt)}) | {ph('parse')} | "
                    f"{ph('part1')} | {ph('part2')} | {bm:.1f} → {om:.1f} | {scoring.fmt_pts(bp)} → {scoring.fmt_pts(op)} |")
    cmp_md = ("### Optimized vs baseline\n\nSpeed-up = baseline time / optimized time of the same language (same machine, same "
              "protocol; the baseline numbers are those in [`day" + d + "/bench/results.json`](../../day" + d +
              "/bench/results.json)). Points are scored separately within each set.\n\n" + "\n".join(crow) + "\n\n")

toolchains_extra = "".join(f", {t}" for t in (m.get("rustc"), m.get("python") and m["python"] + " (CPython)",
                                                m.get("ghc") and "GHC " + m["ghc"]) if t)
short = [f"{name[l]} {L[l]['inproc_iterations']}" for l in order
         if L[l].get("inproc_iterations", r["inproc_iterations"]) < r["inproc_iterations"]]
short_note = (f"\n  The Rust, Python and Haskell harnesses stop after 10 s of in-process work (at least 5 iterations); here: "
              f"{', '.join(short)} iterations." if short else "")
ghost_note = ("\n**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result "
              "(idiomatic set, [`day" + d + "`](../../day" + d + "/README.md)); the label shows the optimized value and "
              "its change vs the baseline." if B else "")
no_p2_note = ("" if scoring.has_part2(r) else
              " This day has no real part 2 (stub), so the part 2 speed component awards no points.")
standings = ("[optimized leaderboard in the root README](../../README.md#optimized-leaderboard)" if OPT
             else "[leaderboard in the root README](../README.md#leaderboard)")
opt_flags = ("\nThis is the **optimized set**: build flags and per-language techniques are listed in "
             "[`optimized/README.md`](../README.md) and in the notes above.\n" if OPT else "")
md = f"""<!-- BENCH:START -->
## Benchmarks

Measured {r["date"]} on {m["cpu"]} ({m["cores"]} logical cores), {m["os"]}, kernel {m["kernel"]}.
Toolchains: .NET {m["dotnet"]}, {m["gxx"]}, {m["go"]}{toolchains_extra}.
C# is measured in two modes built from the same sources: **C# (AOT)** is a self-contained Native AOT executable
(`PublishAot`), **C# (JIT)** is the ordinary framework-dependent Release build executed by the .NET runtime
(tiered JIT, dynamic PGO and other defaults, no ReadyToRun).
{opt_flags}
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

{cmp_md}**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.{ghost_note}

{chr(10).join("```mermaid" + chr(10) + c + "```" + chr(10) for c in charts.values())}
### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally.{no_p2_note} The chart colours of the speed chart follow the total. Cumulative standings: {standings}.

{chr(10).join(prow)}

<!-- BENCH:END -->"""
readme = os.path.join(ddir, "README.md")
s = open(readme).read()
s = re.sub(r"<!-- BENCH:START -->.*<!-- BENCH:END -->", lambda _: md, s, flags=re.S) if "BENCH:START" in s else s.rstrip() + "\n\n" + md + "\n"
open(readme, "w").write(s)
print("updated", readme)
