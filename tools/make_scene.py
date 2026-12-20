# Copyright (c) 2026 Dale Wick
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE for the full license text.

"""
make_scene: draw the half-pipe (layer 1) and compose the background (layer 0).

Writes two 320x240 images:
    assets/pipe.png        RGBA, transparent everywhere the skater should be visible
    assets/background.png  RGB, the sky (top 96 px) over the plywood back wall

The geometry (all in pixels, measured at the pipe surface) is shared with the game physics
through assets/pipe_profile.h, which this script also writes.

    deck       0..16 and 304..320 wide, top at y = LIP_Y
    wall       vertical from LIP_Y down to TRANS_TOP_Y at x = 16 / 304
    transition quarter circle of radius R, centered on (16 + R, TRANS_TOP_Y)
    floor      flat at FLOOR_Y between the two transitions
"""
import argparse
import math
from pathlib import Path

from PIL import Image

W, H = 320, 240
LIP_Y = 96
TRANS_TOP_Y = 128
R = 80
FLOOR_Y = TRANS_TOP_Y + R
DECK_W = 16
LEFT_CX = DECK_W + R
RIGHT_CX = W - DECK_W - R

COLORS = {
    "outline": (0x3A, 0x24, 0x14),
    "coat_hi": (0xFF, 0xF1, 0xC4),
    "coat": (0xE7, 0xC9, 0x8F),
    "wood_a": (0xB5, 0x77, 0x3C),
    "wood_b": (0xA2, 0x6A, 0x34),
    "seam": (0x7A, 0x4A, 0x24),
    "deep": (0x6B, 0x41, 0x22),
    "metal_hi": (0xFF, 0xFF, 0xFF),
    "metal": (0xC9, 0xCC, 0xD4),
    "metal_lo": (0x7E, 0x85, 0x94),
    "wall_a": (0xD9, 0xA5, 0x66),
    "wall_b": (0xCC, 0x98, 0x5A),
    "wall_seam": (0x9A, 0x6A, 0x35),
    "wall_screw": (0x5A, 0x3A, 0x1E),
}

DEEP_AFTER = 14  # beyond this depth the plywood is flat, so those tiles repeat


def is_solid(x, y):
    if y < LIP_Y:
        return False
    if x < DECK_W or x >= W - DECK_W or y >= FLOOR_Y:
        return True
    px, py = x + 0.5, y + 0.5
    if py >= TRANS_TOP_Y and px < LEFT_CX:
        return math.hypot(px - LEFT_CX, py - TRANS_TOP_Y) >= R
    if py >= TRANS_TOP_Y and px > RIGHT_CX:
        return math.hypot(px - RIGHT_CX, py - TRANS_TOP_Y) >= R
    return False


def depth(x, y):
    """Distance from a solid pixel to the riding surface."""
    px, py = x + 0.5, y + 0.5
    if py < TRANS_TOP_Y:
        side = DECK_W - px if px < W / 2 else px - (W - DECK_W)
    elif px < LEFT_CX:
        side = math.hypot(px - LEFT_CX, py - TRANS_TOP_Y) - R
    elif px > RIGHT_CX:
        side = math.hypot(px - RIGHT_CX, py - TRANS_TOP_Y) - R
    else:
        side = py - FLOOR_Y
    if x < DECK_W or x >= W - DECK_W:
        side = min(side, py - LIP_Y)
    return side


def surface_color(d):
    if d < 1:
        return COLORS["coat_hi"]
    if d < 3:
        return COLORS["coat"]
    if d < 4:
        return COLORS["outline"]
    if d >= DEEP_AFTER:
        return COLORS["deep"]
    band = int((d - 4) // 5)
    if (d - 4) % 5 < 1:
        return COLORS["seam"]
    return COLORS["wood_a"] if band % 2 == 0 else COLORS["wood_b"]


def draw_coping(img, cx, cy, r):
    for y in range(int(cy - r) - 1, int(cy + r) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            dist = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if dist > r:
                continue
            shade = (y + 0.5 - cy) / r
            if dist > r - 1:
                color = COLORS["outline"]
            elif shade < -0.45:
                color = COLORS["metal_hi"]
            elif shade < 0.35:
                color = COLORS["metal"]
            else:
                color = COLORS["metal_lo"]
            img.putpixel((x, y), color + (255,))


def make_pipe():
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    for y in range(H):
        for x in range(W):
            if is_solid(x, y):
                img.putpixel((x, y), surface_color(depth(x, y)) + (255,))
    draw_coping(img, DECK_W + 1, LIP_Y + 4.5, 4.5)
    draw_coping(img, W - DECK_W - 1, LIP_Y + 4.5, 4.5)
    return img


def make_wall(width, height):
    """Plywood sheets of 48x48 px, so the wall repeats every three tiles."""
    img = Image.new("RGB", (width, height))
    for y in range(height):
        for x in range(width):
            sx, sy = x % 48, y % 48
            color = COLORS["wall_a"] if (x // 48 + y // 48) % 2 == 0 else COLORS["wall_b"]
            if sx == 0 or sy == 0:
                color = COLORS["wall_seam"]
            elif sx in (3, 44) and sy in (3, 44):
                color = COLORS["wall_screw"]
            img.putpixel((x, y), color)
    return img


def surface_point(u):
    """Position and unit tangent at arc length u along the left half of the riding surface.

    The path runs down the left wall and along the left transition onto the floor. The tangent
    points in the direction of increasing u. Beyond the transition, the floor is sampled one
    pixel per entry from where the arc ends, so the half ends exactly at the middle of the floor.
    """
    arc = R * math.pi / 2
    wall = TRANS_TOP_Y - LIP_Y
    if u <= wall:
        return DECK_W, LIP_Y + u, 0.0, 1.0
    u -= wall
    if u < arc:
        t = u / R
        return LEFT_CX - R * math.cos(t), TRANS_TOP_Y + R * math.sin(t), math.sin(t), math.cos(t)
    u -= math.ceil(arc)
    return LEFT_CX + u, FLOOR_Y, 1.0, 0.0


def surface_table():
    """The left half of the surface, one entry per pixel of arc length, ending at the floor's middle.

    The full table has 2 * half - 1 entries: the middle entry is shared, and the right half is the
    left half mirrored (x -> W - x, ty -> -ty).
    """
    arc = R * math.pi / 2
    wall = TRANS_TOP_Y - LIP_Y
    middle = wall + math.ceil(arc) + (W // 2 - LEFT_CX)
    points = [surface_point(u) for u in range(middle + 1)]
    assert round(points[-1][0]) == W // 2
    half = len(points)
    return {
        "x": [round(p[0]) for p in points],
        "y": [round(p[1]) for p in points],
        "tx": [round(p[2] * 64) for p in points],
        "ty": [round(p[3] * 64) for p in points],
        "half": half,
        "count": 2 * half - 1,
        "arc_first": wall,
        "arc_last": 2 * half - 2 - wall,
    }


def c_array(ctype, name, values, per_line=16):
    lines = []
    for i in range(0, len(values), per_line):
        lines.append("    " + ", ".join(str(v) for v in values[i:i + per_line]) + ",")
    return f"const {ctype} {name}[{len(values)}] = {{\n" + "\n".join(lines) + "\n};\n\n"


def write_profile(header_path, source_path):
    table = surface_table()
    count, half = table["count"], table["half"]
    assert max(table["x"]) < 256
    header_path.write_text(
        "// Copyright (c) 2026 Dale Wick\n"
        "// SPDX-License-Identifier: BSD-3-Clause\n"
        "// See LICENSE for the full license text.\n\n"
        "/* Generated by tools/make_scene.py, do not edit. Pixel units, screen coordinates. */\n"
        "#ifndef PIPE_PROFILE_H\n#define PIPE_PROFILE_H\n\n"
        "#include <stdint.h>\n\n"
        f"#define PIPE_LIP_Y       {LIP_Y}\n"
        f"#define PIPE_TRANS_TOP_Y {TRANS_TOP_Y}\n"
        f"#define PIPE_RADIUS      {R}\n"
        f"#define PIPE_FLOOR_Y     {FLOOR_Y}\n"
        f"#define PIPE_LEFT_WALL_X {DECK_W}\n"
        f"#define PIPE_RIGHT_WALL_X {W - DECK_W}\n"
        f"#define PIPE_LEFT_CX     {LEFT_CX}\n"
        f"#define PIPE_RIGHT_CX    {RIGHT_CX}\n"
        f"#define PIPE_SCREEN_W    {W}\n\n"
        "/*\n"
        " * The riding surface, one entry per pixel of arc length, from the left lip (index 0) down the\n"
        " * left wall, across the floor and up the right wall to the right lip. x and y are the screen\n"
        " * position of the board, tx and ty the unit tangent scaled by 64 (towards higher indices).\n"
        " * x never decreases between PIPE_ARC_FIRST and PIPE_ARC_LAST, so a column can be searched.\n"
        " *\n"
        " * The pipe is symmetric about the middle of the floor, so only the left half (PIPE_HALF\n"
        " * entries, the last one being the middle of the floor) is stored; the accessors mirror it\n"
        " * for the right half.\n"
        " */\n"
        f"#define PIPE_LEN       {count}\n"
        f"#define PIPE_HALF      {half}\n"
        f"#define PIPE_ARC_FIRST {table['arc_first']}\n"
        f"#define PIPE_ARC_LAST  {table['arc_last']}\n\n"
        "extern const uint8_t pipe_half_x[PIPE_HALF];\n"
        "extern const uint8_t pipe_half_y[PIPE_HALF];\n"
        "extern const int8_t pipe_half_tx[PIPE_HALF];\n"
        "extern const int8_t pipe_half_ty[PIPE_HALF];\n\n"
        "uint16_t pipe_x(uint16_t index);\n"
        "uint8_t pipe_y(uint16_t index);\n"
        "int8_t pipe_tx(uint16_t index);\n"
        "int8_t pipe_ty(uint16_t index);\n\n"
        "#endif\n"
    )
    source_path.write_text(
        "// Copyright (c) 2026 Dale Wick\n"
        "// SPDX-License-Identifier: BSD-3-Clause\n"
        "// See LICENSE for the full license text.\n\n"
        "/* Generated by tools/make_scene.py, do not edit. */\n"
        '#include "pipe_profile.h"\n\n'
        + c_array("uint8_t", "pipe_half_x", table["x"])
        + c_array("uint8_t", "pipe_half_y", table["y"])
        + c_array("int8_t", "pipe_half_tx", table["tx"])
        + c_array("int8_t", "pipe_half_ty", table["ty"])
        + "uint16_t pipe_x(uint16_t index) {\n"
        "    if (index < PIPE_HALF) return pipe_half_x[index];\n"
        "    return PIPE_SCREEN_W - pipe_half_x[PIPE_LEN - 1 - index];\n"
        "}\n\n"
        "uint8_t pipe_y(uint16_t index) {\n"
        "    return pipe_half_y[index < PIPE_HALF ? index : PIPE_LEN - 1 - index];\n"
        "}\n\n"
        "int8_t pipe_tx(uint16_t index) {\n"
        "    return pipe_half_tx[index < PIPE_HALF ? index : PIPE_LEN - 1 - index];\n"
        "}\n\n"
        "int8_t pipe_ty(uint16_t index) {\n"
        "    if (index < PIPE_HALF) return pipe_half_ty[index];\n"
        "    return -pipe_half_ty[PIPE_LEN - 1 - index];\n"
        "}\n"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sky", required=True, help="320x96 sky image for the top of the screen")
    parser.add_argument("--out", default="assets", help="output directory")
    args = parser.parse_args()

    out = Path(args.out)
    sky = Image.open(args.sky).convert("RGB")
    if sky.size != (W, LIP_Y):
        raise SystemExit(f"sky must be {W}x{LIP_Y}, got {sky.size}")

    background = Image.new("RGB", (W, H))
    background.paste(sky, (0, 0))
    background.paste(make_wall(W, H - LIP_Y), (0, LIP_Y))
    background.save(out / "background.png")
    make_pipe().save(out / "pipe.png")
    write_profile(out / "pipe_profile.h", out / "pipe_profile.c")
    print(f"wrote background.png, pipe.png, pipe_profile.h and pipe_profile.c to {out}")


if __name__ == "__main__":
    main()
