#!/usr/bin/env python3
# Copyright (c) 2026 Dale Wick
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE for the full text.

"""
make_font: write the HUD font strip assets/font.png from the glyph table below.

The font is a 5x7 bitmap drawn at 2x, so a glyph is 10x14 px inside a 16x16 tile,
with a 1 px dark shadow. tools/assets2zeal.py appends the tiles to the scene tile
set in this exact order and writes HUD_FONT_FIRST_TILE to the generated header;
src/hud.c maps the same ranges with ascii_map().

The strip is one row of 16x16 cells in this order:
    ' ' '!'                     (0x20, 0x21)
    '-' '.'                     (0x2D, 0x2E)
    '0'..'9' ':'                (0x30..0x3A)
    'A'..'Z'                    (0x41..0x5A)
"""
from pathlib import Path

TILE = 16
INK = (250, 248, 238, 255)     # glyph color
SHADOW = (43, 30, 22, 255)     # 1 px down-right shadow, the dark plywood tone

# 5x7 glyphs, one list of 7 rows per character, bit 4 is the left pixel.
GLYPHS = {
    " ": [0, 0, 0, 0, 0, 0, 0],
    "!": [4, 4, 4, 4, 4, 0, 4],
    "-": [0, 0, 0, 16, 16, 0, 0],
    ".": [0, 0, 0, 0, 0, 0, 4],
    "0": [14, 17, 19, 21, 25, 17, 14],
    "1": [4, 12, 4, 4, 4, 4, 14],
    "2": [14, 17, 1, 2, 4, 8, 31],
    "3": [31, 2, 4, 2, 1, 17, 14],
    "4": [2, 6, 10, 18, 31, 2, 2],
    "5": [31, 16, 30, 1, 1, 17, 14],
    "6": [6, 8, 16, 30, 17, 17, 14],
    "7": [31, 1, 2, 4, 8, 8, 8],
    "8": [14, 17, 17, 14, 17, 17, 14],
    "9": [14, 17, 17, 15, 1, 2, 12],
    ":": [0, 0, 4, 0, 0, 4, 0],
    "A": [14, 17, 17, 31, 17, 17, 17],
    "B": [30, 17, 17, 30, 17, 17, 30],
    "C": [14, 17, 16, 16, 16, 17, 14],
    "D": [28, 18, 17, 17, 17, 18, 28],
    "E": [31, 16, 16, 30, 16, 16, 31],
    "F": [31, 16, 16, 30, 16, 16, 16],
    "G": [14, 17, 16, 23, 17, 17, 15],
    "H": [17, 17, 17, 31, 17, 17, 17],
    "I": [14, 4, 4, 4, 4, 4, 14],
    "J": [2, 2, 2, 2, 2, 18, 12],
    "K": [17, 18, 20, 24, 20, 18, 17],
    "L": [16, 16, 16, 16, 16, 16, 31],
    "M": [17, 17, 27, 21, 17, 17, 17],
    "N": [17, 17, 25, 21, 19, 17, 17],
    "O": [14, 17, 17, 17, 17, 17, 14],
    "P": [30, 17, 17, 30, 16, 16, 16],
    "Q": [14, 17, 17, 17, 21, 18, 13],
    "R": [30, 17, 17, 30, 20, 18, 17],
    "S": [15, 16, 16, 14, 1, 1, 30],
    "T": [31, 4, 4, 4, 4, 4, 4],
    "U": [17, 17, 17, 17, 17, 17, 14],
    "V": [17, 17, 17, 17, 17, 10, 4],
    "W": [17, 17, 17, 21, 27, 17, 17],
    "X": [17, 17, 10, 4, 10, 17, 17],
    "Y": [17, 17, 10, 4, 4, 4, 4],
    "Z": [31, 1, 2, 4, 8, 16, 31],
}

# The exact strip order, and the ascii ranges hud.c maps with ascii_map().
ORDER = (" ", "!") + tuple("-.") + tuple("0123456789:") + tuple("ABCDEFGHIJKLMNOPQRSTUVWXYZ")


def main():
    from PIL import Image

    out = Path(__file__).resolve().parent.parent / "assets" / "font.png"
    strip = Image.new("RGBA", (TILE * len(ORDER), TILE), (0, 0, 0, 0))
    for cell, char in enumerate(ORDER):
        glyph = GLYPHS[char]
        x0 = cell * TILE + 3
        y0 = 1
        # shadow first, ink over it, every bitmap pixel drawn at 2x
        for color, dx, dy in ((SHADOW, 1, 1), (INK, 0, 0)):
            for row, bits in enumerate(glyph):
                for col in range(5):
                    if bits & (1 << (4 - col)):
                        for py in range(2):
                            for px in range(2):
                                strip.putpixel((x0 + col * 2 + px + dx, y0 + row * 2 + py), color)
    strip.save(out)
    print(f"{out}: {len(ORDER)} glyphs, {strip.size[0]}x{strip.size[1]}")
    ink = sum(1 for char in ORDER for row in GLYPHS[char] for col in range(5) if row & (1 << (4 - col)))
    print(f"ranges: ' ' '!' , '-' '.' , '0'..':' , 'A'..'Z'  ({len(ORDER)} tiles, {ink} lit cells)")


if __name__ == "__main__":
    main()
