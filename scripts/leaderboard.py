#!/usr/bin/env python3
"""Cumulative points leaderboard, generated from every dayNN/bench/results.json (rules in scoring.py).

  leaderboard.py                 rewrite the block between <!-- LEADERBOARD:START --> and <!-- LEADERBOARD:END --> in README.md
  leaderboard.py --png OUT.png   additionally render the standings as an image (white background)
Called by update_index.py, so `python3 scripts/update_index.py` refreshes the index and the leaderboard together."""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scoring, variants

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def compute():
    """Returns (days, totals): days = [(n, {cat: {variant: pts}})], totals = {variant: {'speed','memory','total'}}."""
    days = [(n, scoring.day_points(r)) for n, r in scoring.all_days(root)]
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


def markdown():
    days, totals = compute()
    rk = ranked(totals)
    hi, lo = max(t["total"] for t in totals.values()), min(t["total"] for t in totals.values())
    mark = lambda v: " 🟩" if totals[v]["total"] == hi and hi != lo else " 🟥" if totals[v]["total"] == lo and hi != lo else ""
    lab = variants.label
    out = ["| # | Implementation | Speed | Memory | **Total** |", "|--:|---|--:|--:|--:|"]
    for i, v in enumerate(rk, 1):
        t = totals[v]
        out.append(f"| {i} | {lab(v)}{mark(v)} | {scoring.fmt_pts(t['speed'])} | {scoring.fmt_pts(t['memory'])} | **{scoring.fmt_pts(t['total'])}** |")
    tt = titles()
    out += ["", "Per day (each cell: speed points / memory points):", "",
            "| Day | " + " | ".join(lab(v) for v in scoring.MAIN) + " |", "|---|" + "---:|" * len(scoring.MAIN)]
    for n, pts in days:
        cells = []
        for v in scoring.MAIN:
            s = pts.get("speed", {}).get(v); m = pts.get("memory", {}).get(v)
            cells.append(f"{scoring.fmt_pts(s)} / {scoring.fmt_pts(m)}" if s is not None and m is not None else "–")
        out.append(f"| [{n}. {tt.get(n, '')}](day{n:02d}/README.md) | " + " | ".join(cells) + " |")
    return "\n".join(out)


def update_readme():
    p = os.path.join(root, "README.md")
    s = open(p).read()
    block = "<!-- LEADERBOARD:START -->\n" + markdown() + "\n<!-- LEADERBOARD:END -->"
    if "LEADERBOARD:START" in s:
        s = re.sub(r"<!-- LEADERBOARD:START -->.*<!-- LEADERBOARD:END -->", lambda _: block, s, flags=re.S)
    else:
        raise SystemExit("README.md has no LEADERBOARD markers")
    open(p, "w").write(s)
    print("updated leaderboard in", p)


TITLE = "Advent of Code 2026: points leaderboard"
CAPTION = ["Speed (weighted, in-process medians): part 1 best +0.25 / worst -0.25, part 2 best +0.25 / worst -0.25,",
           "total parse+P1+P2 best +0.5 / worst -0.5. Memory (peak RSS of the whole process): best +1 / worst -1.",
           "Ties on the displayed value share the points. Scored: C# (AOT), C# (JIT), C++, Go, Rust, Python, Haskell;",
           "extra variants (e.g. Go (fast)) are not scored."]


def render_png(out):
    from PIL import Image, ImageDraw, ImageFont
    days, totals = compute()
    rk = ranked(totals)
    F = lambda n, b=False: ImageFont.truetype("DejaVuSans-Bold.ttf" if b else "DejaVuSans.ttf", n)
    GREEN, RED, GRID, HEAD = (198, 239, 206), (255, 199, 206), (200, 200, 200), (235, 239, 245)
    lab = variants.label
    tt = titles()
    pad, rowh = 16, 40
    cols1 = [("#", 50), ("Implementation", 230), ("Speed", 110), ("Memory", 110), ("Total", 110)]
    rows1 = [(str(i), lab(v), scoring.fmt_pts(totals[v]["speed"]), scoring.fmt_pts(totals[v]["memory"]), scoring.fmt_pts(totals[v]["total"]), v)
             for i, v in enumerate(rk, 1)]
    cols2 = [("Day", 300)] + [(lab(v), 125) for v in scoring.MAIN]
    rows2 = []
    for n, pts in days:
        r = [f"{n}. {tt.get(n, '')}"]
        for v in scoring.MAIN:
            s = pts.get("speed", {}).get(v); m = pts.get("memory", {}).get(v)
            r.append((f"{scoring.fmt_pts(s)} / {scoring.fmt_pts(m)}", (s or 0) + (m or 0)) if s is not None and m is not None else ("–", 0))
        rows2.append(r)
    w = int(max(sum(c[1] for c in cols1), sum(c[1] for c in cols2), *(F(13).getlength(t) for t in CAPTION),
                F(19, True).getlength(TITLE)) + 2 * pad + 4)
    h = pad + 50 + (len(rows1) + 1) * rowh + 50 + (len(rows2) + 1) * rowh + 60 + 20 * len(CAPTION) + pad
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
                d.rectangle([x, y, x + cw, y + rowh], fill=fill, outline=GRID)
                d.text((x + 10 if j == 0 or name == "Implementation" else x + cw - 12, y + rowh / 2), text, fill="black",
                       font=F(15, name == "Total"), anchor="lm" if j == 0 or name == "Implementation" else "rm"); x += cw
        return y + rowh
    d.text((pad, pad + 14), TITLE, fill="black", font=F(19, True), anchor="lm")
    y = pad + 50
    r1 = []
    for i, nm, s, m, t, v in rows1:
        val = lambda x: tint(float(x.replace("−", "-").replace("+", "") or 0)) if x != "0" else "white"
        r1.append([i, nm, (s, val(s)), (m, val(m)), (t, val(t))])
    y = table(y, cols1, r1) + 20
    d.text((pad, y + 14), "Per day (speed points / memory points)", fill="black", font=F(17, True), anchor="lm")
    y = table(y + 34, cols2, [[r[0]] + [(c[0], tint(c[1])) if isinstance(c, tuple) else c for c in r[1:]] for r in rows2]) + 20
    for k, line in enumerate(CAPTION):
        d.text((pad, y + 8 + 20 * k), line, fill=(90, 90, 90), font=F(13), anchor="lm")
    y += 20 * (len(CAPTION) - 1)
    img.crop((0, 0, w, y + 30)).save(out)
    print("wrote", out)


if __name__ == "__main__":
    if "--png" in sys.argv:
        render_png(sys.argv[sys.argv.index("--png") + 1])
    else:
        update_readme()
