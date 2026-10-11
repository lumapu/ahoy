#!/usr/bin/env python3
#-----------------------------------------------------------------------------
# Ahoy, https://ahoydtu.de
# Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
#-----------------------------------------------------------------------------
#
# Converts a TrueType font into a monochrome bitmap font header for OledDriver.
# The license text of the font (e.g. OFL.txt) is mandatory and is copied
# verbatim into the generated header.
#
#   pip install pillow
#   python3 fontgen.py "OpenSans-VariableFont_wdth,wght.ttf" --license OFL.txt --size 24 --weight 450 --name OledFontLarge
#   python3 fontgen.py "OpenSans-VariableFont_wdth,wght.ttf" --license OFL.txt --size 24 --weight 450 --name OledFontLarge --preview out.png
#   python3 fontgen.py "Inter-VariableFont_opsz,wght.ttf" --license OFL.txt --size 24 --name OledFontLarge --weight 420
#   python3 fontgen.py "Inter-VariableFont_opsz,wght.ttf" --license OFL.txt --size 24 --name OledFontLarge --weight 420 --preview out.png
#
# The header is written to plugins/display/<name>.h (or --out).

import argparse
import os
import sys
from PIL import Image, ImageDraw, ImageFont

DEFAULT_CHARS = "".join(chr(c) for c in range(0x20, 0x7F)) + "äöüÄÖÜß°"


def load_font(path, size, weight, width):
    font = ImageFont.truetype(path, size)
    try:
        axes = font.get_variation_axes()
    except Exception:
        return font # static font

    values = []
    for a in axes:
        name = a["name"].decode() if isinstance(a["name"], bytes) else a["name"]
        name = name.lower()
        val = a["default"]
        if "weight" in name and weight is not None:
            val = weight
        elif "width" in name and width is not None:
            val = width
        elif "optical" in name:
            val = size
        values.append(min(max(val, a["minimum"]), a["maximum"]))
    font.set_variation_by_axes(values)
    return font


def raster(font, ch, threshold, mono):
    """returns (rows, xOff, yOff, advance); yOff is relative to the baseline"""
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
    adv = int(round(font.getlength(ch)))
    if x1 <= x0 or y1 <= y0:
        return [], 0, 0, adv

    im = Image.new("L", (x1 - x0, y1 - y0), 0)
    d = ImageDraw.Draw(im)
    d.fontmode = "1" if mono else "L"
    d.text((-x0, -y0), ch, font=font, fill=255, anchor="ls")

    px = im.load()
    rows = [[1 if px[x, y] >= threshold else 0 for x in range(im.width)] for y in range(im.height)]

    # trim empty border
    while rows and not any(rows[0]):
        rows.pop(0)
        y0 += 1
    while rows and not any(rows[-1]):
        rows.pop()
    if not rows:
        return [], 0, 0, adv
    cols = [x for x in range(len(rows[0])) if any(r[x] for r in rows)]
    left, right = cols[0], cols[-1] + 1
    rows = [r[left:right] for r in rows]
    return rows, x0 + left, y0, adv


def pack(rows):
    """bit stream, MSB first, row after row, padded to a full byte at the end"""
    bits = [b for r in rows for b in r]
    bits += [0] * (-len(bits) % 8)
    return [int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8)]


def main():
    ap = argparse.ArgumentParser(description="TTF -> OledDriver bitmap font header")
    ap.add_argument("font")
    ap.add_argument("--license", required=True, help="license text of the font (e.g. OFL.txt), copied into the header")
    ap.add_argument("--size", type=int, required=True, help="font size in pixels")
    ap.add_argument("--name", default="OledFontLarge", help="C symbol and file name")
    ap.add_argument("--out", help="output file (default: <name>.h)")
    ap.add_argument("--weight", type=int, help="variable fonts: weight axis")
    ap.add_argument("--width", type=int, help="variable fonts: width axis")
    ap.add_argument("--chars", default=DEFAULT_CHARS, help="characters to include")
    ap.add_argument("--ref", default="0123456789", help="characters defining the font height (y of text() = top of these)")
    ap.add_argument("--threshold", type=int, default=128, help="0..255, lower = bolder")
    ap.add_argument("--mono", action="store_true", help="hinted 1 bit rendering instead of threshold")
    ap.add_argument("--preview", help="write a PNG preview")
    a = ap.parse_args()

    lic = open(a.license, encoding="utf-8").read().strip()
    if "license" not in lic.lower():
        sys.exit("--license does not look like a license text")
    if "*/" in lic:
        sys.exit("license text contains '*/'")

    font = load_font(a.font, a.size, a.weight, a.width)
    family = " ".join(font.getname())

    chars = sorted(set(a.chars))
    glyphs, bitmap = [], []
    for ch in chars:
        rows, xo, yo, adv = raster(font, ch, a.threshold, a.mono)
        glyphs.append(dict(ch=ch, cp=ord(ch), off=len(bitmap), w=len(rows[0]) if rows else 0,
                           h=len(rows), xo=xo, yo=yo, adv=adv, rows=rows))
        bitmap += pack(rows)

    ascent = 0
    for ch in a.ref:
        r, _, yo, _ = raster(font, ch, a.threshold, a.mono)
        ascent = max(ascent, -yo)
    # shift y offsets so that they are relative to the top of the reference characters
    for g in glyphs:
        g["yo"] += ascent
    height = max([g["yo"] + g["h"] for g in glyphs] + [ascent])
    top = min([g["yo"] for g in glyphs if g["h"]] + [0])

    for g in glyphs:
        if not (-128 <= g["xo"] <= 127 and -128 <= g["yo"] <= 127 and g["w"] < 256 and g["h"] < 256 and g["adv"] < 256):
            sys.exit("glyph '%s' does not fit the glyph format, reduce size" % g["ch"])
    if len(bitmap) > 0xFFFF:
        sys.exit("bitmap too large (> 64 KiB), reduce size or characters")

    out = a.out or (a.name + ".h")
    guard = "__" + a.name.upper() + "_H__"
    with open(out, "w", encoding="utf-8") as f:
        w = f.write
        w("//-----------------------------------------------------------------------------\n")
        w("// Ahoy, https://ahoydtu.de\n")
        w("// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed\n")
        w("//-----------------------------------------------------------------------------\n\n")
        w("// Autmatically generated, do not edit\n")
        w("// Bitmap font derived from %s, %dpx%s.\n" % (os.path.basename(a.font), a.size, ", weight %d" % a.weight if a.weight else ""))
        w("// The font is licensed as stated below. Keep this notice when redistributing.\n\n")
        w("/*\n" + lic + "\n*/\n\n")
        w("#pragma once\n\n#ifndef %s\n#define %s\n\n" % (guard, guard))
        w('#include "plugins/display/OledDriver.h"\n\n')
        w("// include in a single translation unit only\n")
        w("static const uint8_t %s_Bitmap[] PROGMEM = {" % a.name)
        for i, b in enumerate(bitmap):
            w(("\n    " if i % 16 == 0 else " ") + "0x%02X," % b)
        w("\n};\n\n")
        w("static const OledGlyph %s_Glyphs[] PROGMEM = {\n" % a.name)
        for g in glyphs:
            label = {"\\": "backslash"}.get(g["ch"], g["ch"]) if g["ch"].isprintable() else "U+%04X" % g["cp"]
            w("    {0x%04X, %d, %d, %d, %d, %d, %d}, // %s\n" % (g["cp"], g["off"], g["w"], g["h"], g["xo"], g["yo"], g["adv"], label))
        w("};\n\n")
        w("// y of OledDriver::text() is the top of the digits, glyphs may reach up to %d px above and %d px below\n" % (-top, max(0, height - ascent)))
        w("static const OledFont %s = {%s_Bitmap, %s_Glyphs, %d, %d};\n\n" % (a.name, a.name, a.name, len(glyphs), ascent))
        w("#endif /*%s*/\n" % guard)

    print("%s: %d glyphs, %d bytes bitmap, digit height %d px -> %s" % (family, len(glyphs), len(bitmap), ascent, out))

    if a.preview:
        text = ["0123456789 .kWMh", "12.5 kW offline", "Ääöü Überspannung ß"]
        sc = 4
        im = Image.new("RGB", (330 * sc, (height + 4) * len(text) * sc), (0, 0, 0))
        px = im.load()
        by = 0
        for line in text:
            x = 2
            for ch in line:
                g = next((g for g in glyphs if g["ch"] == ch), None)
                if not g:
                    continue
                for ry, row in enumerate(g["rows"]):
                    for rx, v in enumerate(row):
                        if v:
                            for sy in range(sc):
                                for sx in range(sc):
                                    X, Y = (x + g["xo"] + rx) * sc + sx, (by + 2 + g["yo"] - top + ry) * sc + sy
                                    if 0 <= X < im.width and 0 <= Y < im.height:
                                        px[X, Y] = (120, 200, 255)
                x += g["adv"]
            by += height + 4
        im.save(a.preview)


if __name__ == "__main__":
    main()
