#!/usr/bin/env python3
"""Render benchmark markdown (table + mermaid xychart-beta charts) from dayNN/bench/results.json.
Replaces the block between <!-- BENCH:START --> and <!-- BENCH:END --> in dayNN/README.md and writes
dayNN/bench/chart-<i>-<phase>.mmd (parse, part1, part2, process, memory; used for PNG rendering:
chart-1..4 are the time charts -> dayNN-time.png, chart-5-memory -> dayNN-mem.png).
Usage: report.py <NN>"""
import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import variants
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = sys.argv[1]
ddir = os.path.join(root, f"day{d}")
r = json.load(open(os.path.join(ddir, "bench", "results.json")))
L = r["languages"]
order = variants.ordered(L)
name = {k: variants.label(k) for k in order}
us = lambda ns: ns / 1000.0

def fmt(x):
    return f"{x:.1f}" if x >= 100 else f"{x:.2f}" if x >= 1 else f"{x:.3f}"

def ymax(vals):
    m = max(vals) * 1.15 or 1
    mag = 10 ** (len(str(int(m))) - 1)
    return ((int(m) // mag) + 1) * mag

def rnd(x):  # chart value precision: 3 significant-ish digits keeps data labels readable
    return round(x, 1) if x >= 10 else round(x, 2) if x >= 0.1 else round(x, 3)

def front(width):  # per-chart mermaid config: data labels on bars, one readable colour
    return ('---\nconfig:\n  xyChart:\n    showDataLabel: true\n'
            f'    width: {width}\n    height: 420\n'
            '  themeVariables:\n    xyChart:\n      plotColorPalette: "#7ea7dc"\n---\n')

has_p2 = any(L[l]["inproc_ns"]["part2"] > 0 for l in order)


def chart(title, values_ms):
    """One bar per implementation; picks ms or µs so the numbers stay readable."""
    unit, k = ("ms", 1.0) if max(values_ms) >= 1 else ("µs", 1000.0)
    vals = [rnd(v * k) for v in values_ms]
    width = max(600, 160 * len(order))
    return (front(width) + f'xychart-beta\n    title "Day {int(d)}: {title} ({unit}, lower is better)"\n'
            f'    x-axis [{", ".join(chr(34) + name[l] + chr(34) for l in order)}]\n'
            f'    y-axis "time, {unit}" 0 --> {ymax(vals)}\n    bar [{", ".join(str(v) for v in vals)}]\n')


charts = {}
for phase, label in (("parse", "parse"), ("part1", "part 1"), ("part2", "part 2")):
    if phase == "part2" and not has_p2: continue
    charts[phase] = chart(f"{label}, in-process median", [L[l]["inproc_ns"][phase] / 1e6 for l in order])
charts["process"] = chart("whole process, hyperfine mean", [L[l]["process_ms"]["mean"] for l in order])
has_mem = all("peak_rss_kb" in L[l] for l in order)
if has_mem:
    mb = [L[l]["peak_rss_kb"]["median_kb"] / 1024 for l in order]
    vals = [rnd(v) for v in mb]
    charts["memory"] = (front(max(600, 160 * len(order))) +
        f'xychart-beta\n    title "Day {int(d)}: peak memory of the whole process (MB, lower is better)"\n'
        f'    x-axis [{", ".join(chr(34) + name[l] + chr(34) for l in order)}]\n'
        f'    y-axis "peak RSS, MB" 0 --> {ymax(vals)}\n    bar [{", ".join(str(v) for v in vals)}]\n')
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
md = f"""<!-- BENCH:START -->
## Benchmarks

Measured {r["date"]} on {m["cpu"]} ({m["cores"]} logical cores), {m["os"]}, kernel {m["kernel"]}.
Toolchains: .NET {m["dotnet"]}, {m["gxx"]}, {m["go"]}.
C# is measured in two modes built from the same sources: **C# (AOT)** is a self-contained Native AOT executable
(`PublishAot`), **C# (JIT)** is the ordinary framework-dependent Release build executed by the .NET runtime
(tiered JIT, dynamic PGO and other defaults, no ReadyToRun).

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over {r["inproc_iterations"]} iterations with the language's monotonic clock; the **median** is reported.
  For C# (JIT) this is the warmed-up steady state (the tiered JIT has long since optimised the hot loops);
  the cost of JIT warm-up shows up only in the whole-process numbers.
* **Process**: `{m["hyperfine"]}` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).
* **Peak memory**: maximum resident set size (RSS) of the whole process, the median of the runs recorded in
  `results.json` (`scripts/peakmem.py`; each run is a fresh process on the real input, measured with
  `wait4`/`ru_maxrss`). It includes runtime, code pages, stacks and heap, so the managed runtime dominates for tiny inputs.

{chr(10).join(rows)}

{chr(10).join("```mermaid" + chr(10) + c + "```" + chr(10) for c in charts.values())}
<!-- BENCH:END -->"""
readme = os.path.join(ddir, "README.md")
s = open(readme).read()
s = re.sub(r"<!-- BENCH:START -->.*<!-- BENCH:END -->", lambda _: md, s, flags=re.S) if "BENCH:START" in s else s.rstrip() + "\n\n" + md + "\n"
open(readme, "w").write(s)
print("updated", readme)
