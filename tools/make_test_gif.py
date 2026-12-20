# Copyright (c) 2026 Dale Wick
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE for the full license text.

"""
Generate a placeholder skater animation (assets/skater.gif) to exercise the frame pipeline.

Each frame is a round-cornered 48x48 figure with transparent corners, a marker bar that moves
with the frame number (so mirroring is visible), and the frame number stamped as three base 8
digit squares. Replace assets/skater.gif with real art when it exists.
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

FRAMES = 105
DIGITS = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0),
          (255, 0, 255), (0, 255, 255), (255, 165, 0), (132, 132, 132)]
BASES = [(57, 60, 57), (74, 77, 74), (90, 93, 90), (107, 110, 107)]


def frame(n):
    image = Image.new("RGBA", (48, 48), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle((0, 0, 47, 47), radius=12, fill=BASES[n & 3], outline=(0, 0, 0))
    x = 8 + (n & 3) * 8
    draw.rectangle((x, 20, x + 7, 27), fill=(255, 255, 255))
    for (cx, cy), digit in zip([(14, 14), (30, 14), (14, 30)], (n & 7, (n >> 3) & 7, n >> 6)):
        draw.rectangle((cx, cy, cx + 3, cy + 3), fill=DIGITS[digit])
    return image


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "assets/skater.gif")
    frames = [frame(n) for n in range(FRAMES)]
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=100, loop=0,
                   disposal=2, optimize=False)
    print(f"wrote {out} with {FRAMES} frames")


if __name__ == "__main__":
    main()
