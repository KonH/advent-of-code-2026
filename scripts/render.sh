#!/usr/bin/env bash
# Usage: scripts/render.sh [--optimized] <day> [out-dir]
# Renders with mermaid-cli (mmdc) on a white background into $AOC_REPORTS_DIR (default /workspace/aoc-reports);
# for the optimized set the files are called optimized-dayNN-time.png / optimized-dayNN-mem.png (/ -algo.png if the
# optimized README has a flowchart):
#   dayNN-time.png  the time charts (all dayNN/bench/chart-*.mmd except memory: speed total, parse, part 1, part 2, whole process), 2 per row
#   dayNN-mem.png   the peak-memory chart (chart-5-memory.mmd), if the day has memory data
#   dayNN-algo.png  the algorithm flowchart: the first ```mermaid block of dayNN/README.md starting with "flowchart"
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); SRC="$(day_src "$1")"; B="$SRC/bench"; T="$(day_out "$1")/png"
PREFIX=""; [[ $AOC_SET == optimized ]] && PREFIX="optimized-"
DEST="${2:-${AOC_REPORTS_DIR:-/workspace/aoc-reports}}"; mkdir -p "$DEST" "$T"
rm -f "$T"/*.png
CFG="$ROOT/.bin/puppeteer.json"; echo '{"args":["--no-sandbox","--disable-setuid-sandbox"]}' > "$CFG"
mm() { mmdc -q -p "$CFG" -c "$ROOT/scripts/mermaid-config.json" -b white -s 2 -i "$1" -o "$2"; }
# (mermaid prints harmless "<rect> negative height" errors for the clipped filler values of the highlight series)
for f in "$B"/chart-*.mmd; do mm "$f" "$T/$(basename "${f%.mmd}").png" 2>&1 | grep -v 'negative value is not valid' || true; done
# algorithm flowchart from the README (single source of truth)
rm -f "$T/algo.mmd"
python3 - "$SRC/README.md" "$T/algo.mmd" <<'PY'
import re, sys
m = re.search(r"```mermaid\n(flowchart.*?)```", open(sys.argv[1]).read(), re.S)
if m: open(sys.argv[2], "w").write(m.group(1))
PY
[[ -f "$T/algo.mmd" ]] && mm "$T/algo.mmd" "$T/algo.png"
python3 - "$DEST" "${PREFIX}day$D" "$T" <<'PY'
import glob, os, sys
from PIL import Image
dest, day, t = sys.argv[1:4]
def tile(paths, out, cols=2, gap=30):
    imgs = [Image.open(p).convert("RGB") for p in paths]
    cw, ch = max(i.width for i in imgs), max(i.height for i in imgs)
    cols = min(cols, len(imgs)); rows = (len(imgs) + cols - 1) // cols
    img = Image.new("RGB", (cols * cw + (cols + 1) * gap, rows * ch + (rows + 1) * gap), "white")
    for k, im in enumerate(imgs):
        r, c = divmod(k, cols)
        img.paste(im, (gap + c * (cw + gap) + (cw - im.width) // 2, gap + r * (ch + gap)))
    img.save(out); print("wrote", out, img.size)
time = sorted(p for p in glob.glob(f"{t}/chart-*.png") if not p.endswith("-memory.png"))
tile(time, f"{dest}/{day}-time.png")
mem = glob.glob(f"{t}/chart-*-memory.png")
if mem: tile(mem, f"{dest}/{day}-mem.png", cols=1)
if os.path.exists(f"{t}/algo.png"):
    img = Image.open(f"{t}/algo.png").convert("RGB")
    out = Image.new("RGB", (img.width + 60, img.height + 60), "white"); out.paste(img, (30, 30))
    out.save(f"{dest}/{day}-algo.png"); print("wrote", f"{dest}/{day}-algo.png", out.size)
PY
