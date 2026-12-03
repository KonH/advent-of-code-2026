#!/usr/bin/env bash
# Usage: scripts/render.sh <day> [out.png]
# Renders dayNN/bench/chart-*.mmd with mermaid-cli (mmdc) on a white background and tiles them 2 per row
# into one PNG. Default output: $AOC_REPORTS_DIR/dayNN.png (AOC_REPORTS_DIR defaults to /workspace/aoc-reports).
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); B="$ROOT/day$D/bench"; T="$ROOT/.bin/day$D/png"
DEST="${2:-${AOC_REPORTS_DIR:-/workspace/aoc-reports}/day$D.png}"; mkdir -p "$(dirname "$DEST")" "$T"
rm -f "$T"/*.png
CFG="$ROOT/.bin/puppeteer.json"; echo '{"args":["--no-sandbox","--disable-setuid-sandbox"]}' > "$CFG"
for f in "$B"/chart-*.mmd; do
  mmdc -q -p "$CFG" -c "$ROOT/scripts/mermaid-config.json" -b white -s 2 -i "$f" -o "$T/$(basename "${f%.mmd}").png"
done
python3 - "$DEST" "$T"/chart-*.png <<'PY'
import sys
from PIL import Image
imgs = [Image.open(p).convert("RGB") for p in sys.argv[2:]]
cw, ch, gap, cols = max(i.width for i in imgs), max(i.height for i in imgs), 30, 2
rows = (len(imgs) + cols - 1) // cols
out = Image.new("RGB", (cols * cw + (cols + 1) * gap, rows * ch + (rows + 1) * gap), "white")
for k, im in enumerate(imgs):
    r, c = divmod(k, cols)
    out.paste(im, (gap + c * (cw + gap) + (cw - im.width) // 2, gap + r * (ch + gap)))
out.save(sys.argv[1])
print("wrote", sys.argv[1], out.size)
PY
