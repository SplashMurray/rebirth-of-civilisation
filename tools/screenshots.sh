#!/bin/sh
# Regenerates the README screenshots in docs/screenshots from a build of rebirth_screens.
# Needs rsvg-convert (librsvg) and Python 3 with Pillow.
# Usage: tools/screenshots.sh [build dir]   (default: build)
set -e
root=$(cd "$(dirname "$0")/.." && pwd)
build=${1:-build}
out="$root/docs/screenshots"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

"$build/rebirth_screens" "$tmp" "$root/assets/sprites/" > "$tmp/log.txt"
grep -v '^wrote' "$tmp/log.txt" || true

# the pictures the README shows (the screenshot tool renders a few more, to check the interface)
shots="01_title 02_setup 04_start_map 05_roaming_band 06_nuke_anim 07b_first_settlement 10_tech_tree 11b_evolution_mid
13_city_midgame 16_lategame 19_naval 20_diplomacy 20b_negotiate 22_combat 24_trade_routes 26_rivers 30_tribes 33_tutorial
34_advisors 36_empire 41_religion 42_council 44_timeline 44b_timeline_graphs 45_palace 46_saves"
for s in $shots; do
    if [ -f "$tmp/$s.svg" ]; then
        rsvg-convert --unlimited "$tmp/$s.svg" -o "$out/$s.png" &
    else
        echo "missing: $s"
    fi
done
wait

python3 - "$tmp/39_map_types.txt" "$out" <<'EOF'
import sys
from PIL import Image, ImageDraw
src, out = sys.argv[1], sys.argv[2]
# the battle: the middle of the zoomed-in map, without the interface around it
im = Image.open(out + "/22_combat.png")
w, h = im.size
im.crop((w // 4, h // 4 - 20, w * 3 // 4, h * 3 // 4 - 20)).save(out + "/22_combat.png")
# every map type (columns) at every sea level (rows), one block of colour per tile
COL = {"O": (28, 52, 96), "C": (58, 98, 150), "G": (78, 140, 60), "P": (168, 150, 90), "D": (220, 200, 140),
       "T": (150, 150, 130), "S": (235, 235, 240), "H": (130, 110, 80), "M": (110, 105, 105), "F": (40, 100, 45)}
maps, cur = [], None
for line in open(src):
    p = line.split()
    if p[0] == "map":
        cur = {"sea": int(p[1]), "type": int(p[2]), "w": int(p[3]), "h": int(p[4]), "rows": [], "starts": []}
        maps.append(cur)
    elif p[0] == "start":
        cur["starts"].append((int(p[1]), int(p[2])))
    else:
        cur["rows"].append(line.rstrip("\n"))
px, gap = 4, 6
mw = max(m["w"] for m in maps) * px + px // 2
mh = max(m["h"] for m in maps) * px
cols = max(m["type"] for m in maps) + 1
rows = max(m["sea"] for m in maps) + 1
sheet = Image.new("RGB", (cols * mw + (cols - 1) * gap, rows * mh + (rows - 1) * gap), (0, 0, 0))
d = ImageDraw.Draw(sheet)
for m in maps:
    ox, oy = m["type"] * (mw + gap), m["sea"] * (mh + gap)
    d.rectangle([ox, oy, ox + mw - 1, oy + mh - 1], fill=COL["O"])
    for y, row in enumerate(m["rows"]):
        sx = ox + (px // 2 if y % 2 else 0)  # odd rows sit half a tile across, as on the hex map
        for x, ch in enumerate(row):
            d.rectangle([sx + x * px, oy + y * px, sx + x * px + px - 1, oy + y * px + px - 1], fill=COL.get(ch, COL["O"]))
    for x, y in m["starts"]:
        cx, cy = ox + x * px + (px // 2 if y % 2 else 0) + px // 2, oy + y * px + px // 2
        d.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], fill=(220, 30, 30))
sheet.save(out + "/39_map_types.png")
EOF
echo "screenshots written to $out"
