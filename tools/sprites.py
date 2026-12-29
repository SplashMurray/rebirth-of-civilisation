#!/usr/bin/env python3
"""Cuts the painted unit sheets in art/sprites into the game's sprites (assets/sprites).

Each sheet shows units on flat green (#00FF00) with the owner's colour painted in magenta (#FF00FF).
For every unit in art/sprites/sheets.json this writes <unit>.qoi, twice as wide as the picture: on the left the
unit with a clear background and its magenta cloth turned to grey light and shade; on the right, in red, how much
of each pixel is cloth. The game paints that part in the owner's colour. sprites.txt lists them:
    file|unit|size|base width|foot x|foot y      (the last two in pixels of the picture)
    ... then |people if the picture is for one people only (a "variants" sheet: one unit as each people), and |right or
    |left if its flag must go on that side ("flag right" and "flag left" in sheets.json), clear of what identifies it

The sheet of "Leader" pictures gives the peoples' portraits, and title.jpg the title screen (title.qoi).

The palace<style>.jpg sheets hold the parts of the palace in each style (1 Tribal ... 8 Rebirth), and palace_grounds.jpg the
scene they stand in: see palace(). They are listed as "Palace Hall" and so on, with the style in the people's place.

Usage: tools/sprites.py [preview.png]   or, to cut the palace again only:  tools/sprites.py --palace          Needs Python 3 with numpy, scipy and Pillow.
SPDX-License-Identifier: MIT
"""
import json, os, re, struct, sys
import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC, OUT = os.path.join(ROOT, "art/sprites"), os.path.join(ROOT, "assets/sprites")
CELL = 832          # pixels of a grid cell at which the sizes are measured
SCALE = 0.42        # of that, kept in the game's files: enough for the closest zoom on a high-DPI screen


def qoi(px):
    """Encodes an RGBA array in the QOI format (qoiformat.org)."""
    h, w, _ = px.shape
    out = bytearray(b"qoif" + struct.pack(">IIBB", w, h, 4, 0))
    seen, prev, run = [(0, 0, 0, 0)] * 64, (0, 0, 0, 255), 0
    for p in map(tuple, px.reshape(-1, 4).tolist()):
        if p == prev:
            run += 1
            if run == 62:
                out.append(0xC0 | 61); run = 0
            continue
        if run:
            out.append(0xC0 | (run - 1)); run = 0
        r, g, b, a = p
        i = (r * 3 + g * 5 + b * 7 + a * 11) % 64
        if seen[i] == p:
            out.append(i)
        else:
            seen[i] = p
            if a == prev[3]:
                dr, dg, db = [((x - y + 128) & 255) - 128 for x, y in zip(p[:3], prev[:3])]
                if -2 <= dr < 2 and -2 <= dg < 2 and -2 <= db < 2:
                    out.append(0x40 | (dr + 2) << 4 | (dg + 2) << 2 | (db + 2))
                elif -32 <= dg < 32 and -8 <= dr - dg < 8 and -8 <= db - dg < 8:
                    out += bytes((0x80 | (dg + 32), (dr - dg + 8) << 4 | (db - dg + 8)))
                else:
                    out += bytes((0xFE, r, g, b))
            else:
                out += bytes((0xFF, r, g, b, a))
        prev = p
    if run:
        out.append(0xC0 | (run - 1))
    return bytes(out + b"\0\0\0\0\0\0\0\1")


def smooth(x, lo, hi):
    return np.clip((x - lo) / (hi - lo), 0, 1)


def resize(planes, w, h):
    return [np.asarray(Image.fromarray(p.astype(np.float32), "F").resize((w, h), Image.LANCZOS)) for p in planes]


PARTS = ["Hall", "Tower", "Wing", "Garden", "Court", "Wall"]
GATE = [316, 297, 313, 320, 323, 323, 330, 320]   # where the gate begins on each wall, in pixels from its left end


def splash():
    """The opening splash: the logo from a tall picture, on a black square, its edges faded out so that it suits any window."""
    im = np.asarray(Image.open(os.path.join(SRC, "splash.png")).convert("RGB")).astype(np.float32)[190:1630]
    h, w = im.shape[:2]
    ramp = lambda n, d: smooth(np.minimum(np.arange(n), np.arange(n)[::-1]).astype(np.float32), 0, d)
    im = np.clip((im - 3) * 255 / 252, 0, 255) * ramp(w, 130)[None, :, None] * ramp(h, 130)[:, None, None]
    out = np.zeros((h, h, 4), np.uint8)
    out[..., 3] = 255
    x = h // 2 - 470                                       # the middle of the logo in the middle of the square
    out[:, x:x + w, :3] = np.round(im)
    open(os.path.join(OUT, "splash.qoi"), "wb").write(qoi(out))


def palace():
    """The parts of the palace: 3 x 2 on each sheet. The wall is made longer by repeating the stretch beside its gate."""
    lines, k = [], 0.62
    for style in range(1, 9):
        im = np.asarray(Image.open(os.path.join(SRC, f"palace{style}.jpg")).convert("RGB")).astype(np.float32)
        H, W, _ = im.shape
        r, g, b = im[..., 0], im[..., 1], im[..., 2]
        alpha = 1 - smooth(g - np.maximum(r, b), 22, 205)
        magenta = smooth(np.minimum(r, b) - g, 25, 60)
        shade = np.clip(np.maximum(r, b) / 250, 0, 1.45)
        g = np.minimum(g, np.maximum(r, b) + 14 * (alpha > 0.98))       # no green rims, but leaves stay green
        for n, part in enumerate(PARTS):
            # not an even grid: the hall and the wing are wider than the tower between them
            x0, x1 = [(0, 1095), (1095, 1640), (1640, W)][n % 3]
            middle = 930 if style == 1 else 790
            y0, y1 = (0, middle) if n < 3 else (middle, H)
            a = alpha[y0:y1, x0:x1].copy()
            if part == "Court" and style in (1, 2, 6):                      # no halo around fires and lamps
                a = np.clip((a - 0.5) / 0.5, 0, 1)
            a[a < 0.06] = 0
            # a thin line under some of them stands for the ground: away with it
            solid = a > 0.4
            thin = solid & ~ndimage.binary_dilation(ndimage.binary_erosion(solid, np.ones((7, 1))), np.ones((7, 1)))
            bottom = np.where(solid.any(1))[0].max()
            thin[:bottom - 14] = False
            run = ndimage.binary_opening(thin, np.ones((1, 25)))
            a[ndimage.binary_dilation(run, np.ones((3, 3))) & (np.arange(a.shape[0])[:, None] > bottom - 16)] *= 0
            ys, xs = np.where(a > 0.3)
            if part == "Court":
                lab, m = ndimage.label(ndimage.binary_dilation(a > 0.3, iterations=12))
                big = 1 + np.argmax(ndimage.sum(a > 0.3, lab, range(1, m + 1)))
                ys, xs = np.where((lab == big) & (a > 0.3))
            box = (slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1))
            cut = lambda p: p[y0:y1, x0:x1][box]
            A, m, s = a[box], cut(magenta), cut(shade)
            if not (part == "Tower" or (part == "Court" and style == 7)):
                m = m * 0
            planes = [cut(c) / 255 * (1 - m) + s / 1.5 * m for c in (r, g, b)]
            planes = [p * A for p in planes] + [A, m * A]
            if part == "Wall":
                edge = 30 if style == 8 else 4                          # leave out the cut ends
                gate = GATE[style - 1]
                tile = [p[:, edge:gate] for p in planes]
                mid = [p[:, edge:p.shape[1] - edge] for p in planes]
                high = A.shape[0] - np.where(A[:, edge:gate // 2].max(1) > 0.5)[0].min()    # the plain wall, without its gate
                want = high * 960 / 62 / 2 - mid[0].shape[1] / 2        # the whole is 960 units long, the wall 62 high
                side = [[], [], [], [], []]
                have, flip = 0, True
                while have < want:                                      # outwards from the gate, every other one a mirror image
                    for q, t in zip(side, tile):
                        q.append(t if not flip else t[:, ::-1])
                    have += tile[0].shape[1]
                    flip = not flip
                right = [np.hstack(q)[:, :int(want)] for q in side]
                # beyond the wall's own end comes its mirror image, whose near end is that same end
                planes = [np.hstack([q[:, ::-1], c, q]) for q, c in zip(right, mid)]
            h0, w0 = planes[0].shape
            kk = min(k, 2000 / w0)                                      # the game reads pictures up to 4096 wide, cloth included
            w, h = round(w0 * kk), round(h0 * kk)
            pr, pg, pb, pa, pm = resize(planes, w, h)
            pa = np.clip(pa, 0, 1)
            pa[pa < 0.02] = 0
            un = lambda p: np.clip(p / np.maximum(pa, 1e-3), 0, 1) * (pa > 0)
            px = np.hstack([np.dstack([un(pr), un(pg), un(pb), pa]), np.dstack([un(pm), 0 * pa, 0 * pa, np.ones_like(pa)])])
            file = f"palace_{part.lower()}_{style}.qoi"
            data = qoi(np.round(px * 255).astype(np.uint8))
            open(os.path.join(OUT, file), "wb").write(data)
            lines.append(f"{file}|Palace {part}|1|1|{w // 2}|{h}|{style}")
            print(f"Palace {part} {style}  {w}x{h}  {len(data) // 1024} KB")
    scene = Image.open(os.path.join(SRC, "palace_grounds.jpg")).convert("RGBA")
    scene = scene.crop((0, 100, 2720, 1460)).resize((2000, 1000), Image.LANCZOS)
    open(os.path.join(OUT, "palace_grounds.qoi"), "wb").write(qoi(np.asarray(scene)))
    return lines


def main():
    os.makedirs(OUT, exist_ok=True)
    if sys.argv[1:] == ["--palace"]:
        p = os.path.join(OUT, "sprites.txt")
        old = [l for l in open(p, encoding="utf-8").read().splitlines() if "|Palace " not in l]
        lines = old + palace()
        open(p, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
        return
    conf = json.load(open(os.path.join(SRC, "sheets.json"), encoding="utf-8"))
    lines, previews = [], []
    for sheet in conf["sheets"]:
        im = np.asarray(Image.open(os.path.join(SRC, sheet["file"])).convert("RGB")).astype(np.float32)
        H, W, _ = im.shape
        r, g, b = im[..., 0], im[..., 1], im[..., 2]
        green = g - np.maximum(r, b)                      # how much of the screen shows through
        alpha = 1 - smooth(green, 22, 205)
        cloth = smooth(np.minimum(r, b) - g, 10, 32) * (alpha > 0)
        shade = np.clip(np.maximum(r, b) / 214, 0, 1.45)  # the light on the cloth: 1 = the owner's colour itself
        g = np.minimum(g, np.maximum(r, b))               # no green rims
        # cut by shape, not by grid: a weapon may reach over into the next cell
        lab, n = ndimage.label(alpha > 0.35)
        idx = np.arange(1, n + 1)
        area = ndimage.sum(np.ones_like(lab), lab, idx)
        centre = ndimage.center_of_mass(np.ones_like(lab), lab, idx)
        cols, rows = sheet["cols"], sheet["rows"]
        cell = np.full(n + 1, -1)
        for i in range(n):
            if area[i] >= 60:
                cell[i + 1] = int(centre[i][0] * rows / H) * cols + int(centre[i][1] * cols / W)
        k = SCALE * CELL * cols / W * sheet.get("scale", 1)
        magenta = np.minimum(r, b) - im[..., 1]
        for u, (name, size, base, *least) in enumerate(sheet["units"]):
            if not name:
                continue
            people, flag = "", ""
            if "variants" in sheet:
                people, name = name, sheet["variants"]
            for side in ("left", "right"):
                if name in conf["flag " + side]:
                    flag = side
            mine = ndimage.binary_dilation(cell[lab] == u, iterations=3)
            ys, xs = np.where(mine)
            y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
            cut = lambda p: p[y0:y1, x0:x1]
            a, m, s = cut(alpha * mine), cut(cloth), cut(shade)
            if least:
                m = cut(smooth(magenta, least[0], least[0] + 12) * (alpha > 0))
            col = [cut(c) / 255 * (1 - m) + s / 1.5 * m for c in (r, g, b)]
            w, h = max(1, round((x1 - x0) * k)), max(1, round((y1 - y0) * k))
            pr, pg, pb, pa, pm = resize([c * a for c in col] + [a, m * a], w, h)
            pa = np.clip(pa, 0, 1)
            pa[pa < 0.02] = 0
            un = lambda p: np.clip(p / np.maximum(pa, 1e-3), 0, 1) * (pa > 0)
            left = np.dstack([un(pr), un(pg), un(pb), pa])
            right = np.dstack([un(pm), 0 * pa, 0 * pa, np.ones_like(pa)])
            px = np.round(np.hstack([left, right]) * 255).astype(np.uint8)
            low = pa[int(h * 0.8):]                       # where the feet are
            foot = (low.sum(0) * np.arange(w)).sum() / low.sum()
            foot = 0.6 * foot + 0.4 * w / 2
            file = re.sub(r"[^a-z0-9]+", "_", f"{name} {people}".lower()).strip("_") + ".qoi"
            data = qoi(px)
            open(os.path.join(OUT, file), "wb").write(data)
            lines.append(f"{file}|{name}|{size}|{base}|{foot:.0f}|{h - 6}" + (f"|{people}" if people or flag else "") + (f"|{flag}" if flag else ""))
            print(f"{name + ' ' + people:28s} {w}x{h}  cloth {100 * (un(pm) > .5).sum() / (pa > .5).sum():.0f}%  {len(data) // 1024} KB")
            previews.append(Image.fromarray(px[:, :w], "RGBA"))
    lines += palace()
    splash()
    # the title scene: a whole picture, not cut
    scene = Image.open(os.path.join(SRC, "title.jpg")).convert("RGBA").resize((2560, 1440), Image.LANCZOS)
    open(os.path.join(OUT, "title.qoi"), "wb").write(qoi(np.asarray(scene)))
    open(os.path.join(OUT, "sprites.txt"), "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
    if len(sys.argv) > 1:
        c = 6
        sheet = Image.new("RGB", (c * 340, -(-len(previews) // c) * 340), (110, 130, 70))
        for i, p in enumerate(previews):
            sheet.paste(p, (i % c * 340 + 5, i // c * 340 + 5), p)
        sheet.save(sys.argv[1])


if sys.argv[1:] == ["--splash"]:
    splash()                                               # only the opening splash
else:
    main()
