#!/usr/bin/env python3
"""Cumulative points leaderboards, generated from every results.json (rules in scoring.py).

Two sets are scored separately with the same rules:
  baseline   dayNN/bench/results.json            -> README block <!-- LEADERBOARD:START --> … <!-- LEADERBOARD:END -->
  optimized  optimized/dayNN/bench/results.json  -> README block <!-- OPT-LEADERBOARD:START --> … <!-- OPT-LEADERBOARD:END -->
The optimized leaderboard also shows each language's change vs the baseline set: points delta (baseline points over
the same days) and speed-up of the scored in-process time (geometric mean over the days, and per day).

  leaderboard.py                              rewrite both README blocks
  leaderboard.py [--optimized] --png OUT.png  render one set's standings as an image (white background)
Called by update_index.py, so `python3 scripts/update_index.py` refreshes the index and both leaderboards."""
import math, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scoring, variants, sets

root = sets.ROOT


def compute(set_name="baseline", only_days=None):
    """Returns (days, totals): days = [(n, {cat: {variant: pts}})], totals = {variant: {'speed','memory','total'}}."""
    days = [(n, scoring.day_points(r)) for n, r in scoring.all_days(sets.base(set_name))
            if only_days is None or n in only_days]
    totals = {v: {"speed": 0.0, "memory": 0.0, "total": 0.0} for v in scoring.MAIN}
    for _, pts in days:
        for cat, p in pts.items():
            for v, x in p.items():
                totals[v][cat] += x
                totals[v]["total"] += x
    return days, totals


def ranked(totals):
    return sorted(totals, key=lambda v: (-totals[v]["total"], -totals[v]["speed"], scoring.MAIN.index(v)))


def titles():
    import glob
    t = {}
    for p in glob.glob(os.path.join(root, "day[0-9][0-9]", "README.md")):
        m = re.search(r"^# Day (\d+): (.*)$", open(p).read(), re.M)
        if m: t[int(m.group(1))] = m.group(2)
    return t


def speedups():
    """{day: {variant: baseline total / optimized total}} for the days present in both sets."""
    base = dict(scoring.all_days(sets.base("baseline")))
    out = {}
    for n, r in scoring.all_days(sets.base("optimized")):
        if n not in base: continue
        out[n] = {v: scoring.speed_value(base[n]["languages"][v]) / scoring.speed_value(r["languages"][v])
                  for v in scoring.MAIN if v in r["languages"] and v in base[n]["languages"]}
    return out


def geomean(xs):
    xs = list(xs)
    return math.exp(sum(math.log(x) for x in xs) / len(xs)) if xs else float("nan")


def fmt_x(x):
    return f"{x:.0f}×" if x >= 100 else f"{x:.1f}×"


def markdown(set_name="baseline"):
    days, totals = compute(set_name)
    if not days:
        return "_No results yet._"
    rk = ranked(totals)
    hi, lo = max(t["total"] for t in totals.values()), min(t["total"] for t in totals.values())
    mark = lambda v: " 🟩" if totals[v]["total"] == hi and hi != lo else " 🟥" if totals[v]["total"] == lo and hi != lo else ""
    lab = variants.label
    tt = titles()
    opt = set_name == "optimized"
    link = (lambda n: f"optimized/day{n:02d}/README.md") if opt else (lambda n: f"day{n:02d}/README.md")
    if opt:
        _, btot = compute("baseline", {n for n, _ in days})
        sp = speedups()
        out = ["| # | Implementation | Speed | Memory | **Total** | Δ points vs baseline | Speed-up vs baseline (geo-mean) |",
               "|--:|---|--:|--:|--:|--:|--:|"]
        for i, v in enumerate(rk, 1):
            t = totals[v]
            dp = t["total"] - btot[v]["total"]
            out.append(f"| {i} | {lab(v)}{mark(v)} | {scoring.fmt_pts(t['speed'])} | {scoring.fmt_pts(t['memory'])} | "
                       f"**{scoring.fmt_pts(t['total'])}** | {scoring.fmt_pts(dp)} (baseline {scoring.fmt_pts(btot[v]['total'])}) | "
                       f"{fmt_x(geomean(sp[n][v] for n in sp if v in sp[n]))} |")
    else:
        out = ["| # | Implementation | Speed | Memory | **Total** |", "|--:|---|--:|--:|--:|"]
        for i, v in enumerate(rk, 1):
            t = totals[v]
            out.append(f"| {i} | {lab(v)}{mark(v)} | {scoring.fmt_pts(t['speed'])} | {scoring.fmt_pts(t['memory'])} | **{scoring.fmt_pts(t['total'])}** |")
    out += ["", "Per day (each cell: speed points / memory points):", "",
            "| Day | " + " | ".join(lab(v) for v in scoring.MAIN) + " |", "|---|" + "---:|" * len(scoring.MAIN)]
    for n, pts in days:
        cells = []
        for v in scoring.MAIN:
            s = pts.get("speed", {}).get(v); m = pts.get("memory", {}).get(v)
            cells.append(f"{scoring.fmt_pts(s)} / {scoring.fmt_pts(m)}" if s is not None and m is not None else "–")
        out.append(f"| [{n}. {tt.get(n, '')}]({link(n)}) | " + " | ".join(cells) + " |")
    if opt:
        out += ["", "Speed-up of the scored in-process time (parse + part 1 + part 2) vs the same language's baseline:", "",
                "| Day | " + " | ".join(lab(v) for v in scoring.MAIN) + " |", "|---|" + "---:|" * len(scoring.MAIN)]
        for n in sorted(sp):
            out.append(f"| [{n}. {tt.get(n, '')}]({link(n)}) | " + " | ".join(fmt_x(sp[n][v]) if v in sp[n] else "–" for v in scoring.MAIN) + " |")
        out.append("| **geo-mean** | " + " | ".join(f"**{fmt_x(geomean(sp[n][v] for n in sp if v in sp[n]))}**" for v in scoring.MAIN) + " |")
    return "\n".join(out)


def _replace(s, tag, body):
    block = f"<!-- {tag}:START -->\n" + body + f"\n<!-- {tag}:END -->"
    if f"{tag}:START" not in s:
        raise SystemExit(f"README.md has no {tag} markers")
    return re.sub(rf"<!-- {tag}:START -->.*<!-- {tag}:END -->", lambda _: block, s, flags=re.S)


def update_readme():
    p = os.path.join(root, "README.md")
    s = open(p).read()
    s = _replace(s, "LEADERBOARD", markdown("baseline"))
    if "OPT-LEADERBOARD:START" in s:
        s = _replace(s, "OPT-LEADERBOARD", markdown("optimized"))
    open(p, "w").write(s)
    print("updated leaderboards in", p)


RULES = ["Speed (weighted, in-process medians): part 1 best +0.25 / worst -0.25, part 2 best +0.25 / worst -0.25,",
         "total parse+P1+P2 best +0.5 / worst -0.5. Memory (peak RSS of the whole process): best +1 / worst -1.",
         "Ties on the displayed value share the points. Scored: C# (AOT), C# (JIT), C++, Go, Rust, Python, Haskell."]


def render_png(out, set_name="baseline"):
    from PIL import Image, ImageDraw, ImageFont
    opt = set_name == "optimized"
    days, totals = compute(set_name)
    rk = ranked(totals)
    F = lambda n, b=False: ImageFont.truetype("DejaVuSans-Bold.ttf" if b else "DejaVuSans.ttf", n)
    GREEN, RED, GRID, HEAD = (198, 239, 206), (255, 199, 206), (200, 200, 200), (235, 239, 245)
    lab = variants.label
    tt = titles()
    pad, rowh = 16, 40
    title = "Advent of Code 2026: " + ("OPTIMIZED set - points leaderboard" if opt else "points leaderboard")
    caption = RULES + (["Optimized set scored separately; Δ = optimized points - baseline points over the same days;",
                        "speed-up = baseline time / optimized time of the same language (geometric mean over the days)."] if opt else [])
    cols1 = [("#", 50), ("Implementation", 230), ("Speed", 110), ("Memory", 110), ("Total", 110)]
    if opt:
        _, btot = compute("baseline", {n for n, _ in days})
        sp = speedups()
        cols1 += [("Δ vs baseline", 160), ("Speed-up", 130)]
    rows1 = []
    for i, v in enumerate(rk, 1):
        t = totals[v]
        row = [str(i), lab(v), t["speed"], t["memory"], t["total"]]
        if opt:
            row += [t["total"] - btot[v]["total"], geomean(sp[n][v] for n in sp if v in sp[n])]
        rows1.append(row)
    cols2 = [("Day", 300)] + [(lab(v), 125) for v in scoring.MAIN]
    rows2 = []
    for n, pts in days:
        r = [f"{n}. {tt.get(n, '')}"]
        for v in scoring.MAIN:
            s = pts.get("speed", {}).get(v); m = pts.get("memory", {}).get(v)
            r.append((f"{scoring.fmt_pts(s)} / {scoring.fmt_pts(m)}", (s or 0) + (m or 0)) if s is not None and m is not None else ("–", 0))
        rows2.append(r)
    rows3 = []
    if opt:
        for n in sorted(sp):
            rows3.append([f"{n}. {tt.get(n, '')}"] + [(fmt_x(sp[n][v]), None) if v in sp[n] else ("–", None) for v in scoring.MAIN])
        rows3.append(["geo-mean"] + [(fmt_x(geomean(sp[n][v] for n in sp if v in sp[n])), None) for v in scoring.MAIN])
    w = int(max(sum(c[1] for c in cols1), sum(c[1] for c in cols2), *(F(13).getlength(t) for t in caption),
                F(19, True).getlength(title)) + 2 * pad + 4)
    h = (pad + 50 + (len(rows1) + 1) * rowh + 50 + (len(rows2) + 1) * rowh + 60 + 20 * len(caption) + pad
         + ((len(rows3) + 1) * rowh + 60 if rows3 else 0))
    img = Image.new("RGB", (w, h), "white"); d = ImageDraw.Draw(img)

    def tint(x):
        return GREEN if x > 1e-9 else RED if x < -1e-9 else "white"

    def table(y, cols, rows):
        x0 = pad
        x = x0
        for name, cw in cols:
            d.rectangle([x, y, x + cw, y + rowh], fill=HEAD, outline=GRID)
            d.text((x + 10, y + rowh / 2), name, fill="black", font=F(15, True), anchor="lm"); x += cw
        for r in rows:
            y += rowh; x = x0
            for j, ((name, cw), cell) in enumerate(zip(cols, r)):
                text, fill = (cell if isinstance(cell, tuple) else (cell, "white"))
                fill = fill or "white"
                d.rectangle([x, y, x + cw, y + rowh], fill=fill, outline=GRID)
                left = j == 0 or name == "Implementation"
                d.text((x + 10 if left else x + cw - 12, y + rowh / 2), text, fill="black",
                       font=F(15, name == "Total" or text.startswith("geo")), anchor="lm" if left else "rm"); x += cw
        return y + rowh
    d.text((pad, pad + 14), title, fill="black", font=F(19, True), anchor="lm")
    y = pad + 50
    r1 = []
    for row in rows1:
        cells = [row[0], row[1]] + [(scoring.fmt_pts(x), tint(x)) for x in row[2:5]]
        if opt:
            cells += [(scoring.fmt_pts(row[5]), tint(row[5])), (fmt_x(row[6]), "white")]
        r1.append(cells)
    y = table(y, cols1, r1) + 20
    d.text((pad, y + 14), "Per day (speed points / memory points)", fill="black", font=F(17, True), anchor="lm")
    y = table(y + 34, cols2, [[r[0]] + [(c[0], tint(c[1])) if isinstance(c, tuple) else c for c in r[1:]] for r in rows2]) + 20
    if rows3:
        d.text((pad, y + 14), "Speed-up vs baseline (scored in-process time, same language)", fill="black", font=F(17, True), anchor="lm")
        y = table(y + 34, cols2, rows3) + 20
    for k, line in enumerate(caption):
        d.text((pad, y + 8 + 20 * k), line, fill=(90, 90, 90), font=F(13), anchor="lm")
    y += 20 * (len(caption) - 1)
    img.crop((0, 0, w, y + 30)).save(out)
    print("wrote", out)


if __name__ == "__main__":
    s = sets.init()
    if "--png" in sys.argv:
        render_png(sys.argv[sys.argv.index("--png") + 1], s)
    else:
        update_readme()
