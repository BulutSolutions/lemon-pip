"""The letters (Fredoka, OFL) and icons -> src/pip_assets.h. 4 bits per point.
usage: python3 tools/make_assets.py   (needs Pillow, numpy)"""
from pathlib import Path
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
A = Path(__file__).resolve().parent.parent
out = ["// Made by tools/make_assets.py. Do not edit.", "#pragma once", "#include <stdint.h>", "typedef struct { uint16_t c; int16_t w, h, dx, dy, adv; uint32_t at; } pip_glyph_t;", "typedef struct { int16_t up, line, n; const pip_glyph_t *g; const uint8_t *px; } pip_font_t;"]


TEXT = "".join(chr(c) for c in range(32, 127)) + "…"
for name, size, wght, chars in (("f_time", 112, 500, "0123456789:"), ("f_huge", 104, 500, "0123456789:"), ("f_big", 66, 500, "0123456789:"), ("f_title", 38, 500, TEXT), ("f_text", 28, 450, TEXT), ("f_small", 21, 450, TEXT)):
    f = ImageFont.truetype(str(A / "tools/fonts/Fredoka.ttf"), size); f.set_variation_by_axes([wght, 100] if f.get_variation_axes()[0]["name"] in (b"Weight", "Weight") else [100, wght]); up, down = f.getmetrics(); g, px = [], bytearray(); wide = max(round(f.getlength(c)) for c in "0123456789")
    for c in chars:
        l, t, r, b = f.getbbox(c); w, h = max(0, r - l), max(0, b - t); adv = wide if c.isdigit() and size > 60 else round(f.getlength(c)); im = Image.new("L", (w + w % 2, h or 1)); ImageDraw.Draw(im).text((-l, -t), c, font=f, fill=255); v = (np.asarray(im).astype(int) * 15 + 127) // 255
        g.append((ord(c), im.width, h, l + (adv - round(f.getlength(c))) // 2, t, adv, len(px))); px += bytes((v[:, ::2] << 4 | v[:, 1::2]).astype(np.uint8).ravel()) if w else b""
    out.append(f"static const uint8_t {name}_px[] = {{{','.join(map(str, px))}}};"); out.append(f"static const pip_glyph_t {name}_g[] = {{{','.join('{%d,%d,%d,%d,%d,%d,%d}' % x for x in g)}}};"); out.append(f"static const pip_font_t {name} = {{{up}, {up + down}, {len(g)}, {name}_g, {name}_px}};"); print(name, len(px), "bytes")
# icons: Google Material Symbols Rounded, one letter each
f = ImageFont.truetype(str(A / "../deskbuddy/tools/fonts/MaterialSymbolsRounded[FILL,GRAD,opsz,wght].ttf"), 36); f.set_variation_by_axes([{b"FILL": 1, b"GRAD": 0, b"Fill": 1, b"Grade": 0}.get(a["name"], 500 if b"eight" in a["name"] or a["name"] == b"wght" else 40) for a in f.get_variation_axes()]); g, px = [], bytearray()
for c, code in {"s": 0xE8B8, "x": 0xE5CD, "-": 0xE15B, "+": 0xE145, "<": 0xE5CB, ">": 0xE5CC, "b": 0xE5C4, "V": 0xE050, "A": 0xE855, "M": 0xE029, "m": 0xE02B, "B": 0xE518, "N": 0xEF44, "F": 0xE425, "T": 0xE8B5, "O": 0xE429, "?": 0xE887}.items():
    im = Image.new("L", (96, 96)); ImageDraw.Draw(im).text((24, 24), chr(code), font=f, fill=255); l, t, r, b = im.getbbox(); h = b - t; im = im.crop((l, t, r + (r - l) % 2, b)); v = (np.asarray(im).astype(int) * 15 + 127) // 255
    g.append((ord(c), im.width, h, -im.width // 2, -h // 2, 0, len(px))); px += bytes((v[:, ::2] << 4 | v[:, 1::2]).astype(np.uint8).ravel())  # placed by its middle
out.append(f"static const uint8_t f_icon_px[] = {{{','.join(map(str, px))}}};"); out.append(f"static const pip_glyph_t f_icon_g[] = {{{','.join('{%d,%d,%d,%d,%d,%d,%d}' % x for x in g)}}};"); out.append(f"static const pip_font_t f_icon = {{36, 36, {len(g)}, f_icon_g, f_icon_px}};"); print("f_icon", len(px), "bytes")
(A / "src/pip_assets.h").write_text("\n".join(out) + "\n")
