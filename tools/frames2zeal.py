"""
frames2zeal: convert skater animation frames to a Zeal frame table (.zfr) and palette (.ztp).

Input is an animated GIF, a horizontal strip image (frames side by side) or a directory of
PNG files (sorted by name). Every frame is 16*cols x 16*rows pixels (48x48 by default).

.zfr layout (little endian):
    4 bytes  magic "ZFR1"
    2 bytes  frame count
    1 byte   tile columns
    1 byte   tile rows
    frames, back to back. A frame is cols*rows tiles of 256 bytes (8-bit tiles), stored
    column by column (each column top to bottom), so the tiles of a 16x32 sprite plus the
    16x16 sprite under it are contiguous, and a whole frame is one DMA transfer.

.ztp layout: 256 RGB565 colors, 2 bytes each, little endian. Index 0 is the transparent /
backdrop color, so it must be used for transparent pixels.
"""
import argparse
import struct
import sys
from pathlib import Path

from PIL import Image, ImageSequence

TILE = 16
PAGE_BYTES = 0x4000
ALPHA_THRESHOLD = 128


def load_frames(path, width, height):
    path = Path(path)
    if path.is_dir():
        files = sorted(path.glob("*.png"))
        if not files:
            sys.exit(f"no PNG files in {path}")
        return [Image.open(f).convert("RGBA") for f in files]

    image = Image.open(path)
    frames = [f.convert("RGBA") for f in ImageSequence.Iterator(image)]
    if len(frames) == 1 and frames[0].width > width:
        strip = frames[0]
        if strip.width % width or strip.height != height:
            sys.exit(f"strip is {strip.size}, expected a multiple of {width} wide and {height} tall")
        return [strip.crop((x, 0, x + width, height)) for x in range(0, strip.width, width)]
    return frames


def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def build_palette(frames, background):
    # Index 0 is reserved for transparent pixels, the rest are in order of first use
    colors = {}
    for frame in frames:
        data = frame.tobytes()
        for i in range(0, len(data), 4):
            r, g, b, a = data[i:i + 4]
            if a >= ALPHA_THRESHOLD and (r, g, b) not in colors:
                colors[(r, g, b)] = len(colors) + 1
    if len(colors) > 255:
        sys.exit(f"{len(colors)} colors used, at most 255 plus transparency are allowed: reduce the colors first")

    palette = [rgb565(*background)] + [rgb565(*c) for c in colors]
    palette += [0] * (256 - len(palette))
    return colors, palette


def frame_bytes(frame, colors, cols, rows):
    pixels = frame.load()
    data = bytearray()
    for tx in range(cols):
        for ty in range(rows):
            for y in range(TILE):
                for x in range(TILE):
                    r, g, b, a = pixels[tx * TILE + x, ty * TILE + y]
                    data.append(colors[(r, g, b)] if a >= ALPHA_THRESHOLD else 0)
    return bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-i", "--input", required=True, help="GIF, strip image or directory of PNGs")
    parser.add_argument("-o", "--output", required=True, help="frame table (.zfr)")
    parser.add_argument("-p", "--palette", required=True, help="palette (.ztp)")
    parser.add_argument("--cols", type=int, default=3, help="tile columns per frame")
    parser.add_argument("--rows", type=int, default=3, help="tile rows per frame")
    parser.add_argument("--background", default="5DCEE8", help="RRGGBB color of palette index 0")
    args = parser.parse_args()

    width, height = args.cols * TILE, args.rows * TILE
    frame_size = args.cols * args.rows * TILE * TILE
    frames_per_page = PAGE_BYTES // frame_size
    background = tuple(bytes.fromhex(args.background))

    frames = load_frames(args.input, width, height)
    for i, frame in enumerate(frames):
        if frame.size != (width, height):
            sys.exit(f"frame {i} is {frame.size}, expected {(width, height)}")
    if len(frames) > 255:
        sys.exit(f"{len(frames)} frames, the player supports at most 255")

    colors, palette = build_palette(frames, background)

    with open(args.output, "wb") as out:
        out.write(b"ZFR1" + struct.pack("<HBB", len(frames), args.cols, args.rows))
        for frame in frames:
            out.write(frame_bytes(frame, colors, args.cols, args.rows))

    with open(args.palette, "wb") as out:
        out.write(b"".join(struct.pack("<H", c) for c in palette))

    pages = -(-len(frames) // frames_per_page)
    print(f"{len(frames)} frames of {width}x{height}, {len(colors) + 1} colors, "
          f"{frame_size} bytes per frame, {pages} RAM pages at {frames_per_page} frames per page")


if __name__ == "__main__":
    main()
