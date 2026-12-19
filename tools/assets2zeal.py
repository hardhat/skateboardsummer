"""
assets2zeal: build the game's runtime assets from the source art.

    scene.zsc   palette, the two 20x15 tile maps and the shared tile set (tiles 0..N-1)
    skater.zfr  the skater frame table, indexed with the same palette

All art shares one 256-color palette. Index 0 is transparent on layer 1 and on sprites, so no
opaque pixel uses it. The last `--reserve` tiles are left free for the skater's double buffer.

scene.zsc layout (little endian):
    4 bytes  magic "ZSC1"
    2 bytes  tile count (including tile 0, which is blank)
    1 byte   map columns (20)
    1 byte   map rows (15)
    512      palette, 256 RGB565 colors
    cols*rows bytes  layer 0 tile map, row by row
    cols*rows bytes  layer 1 tile map
    tiles    count * 256 bytes, each 16x16 pixels row by row

skater.zfr layout:
    4 bytes  magic "ZFR1", 2 bytes frame count, 1 byte tile columns, 1 byte tile rows,
    then the frames. A frame is cols*rows tiles of 256 bytes stored column by column (each
    column top to bottom), so the tiles of a 16x32 sprite plus the 16x16 sprite under it are
    contiguous, and a whole frame is one DMA transfer.
"""
import argparse
import struct
import sys
from pathlib import Path

from PIL import Image, ImageSequence

TILE = 16
PAGE_BYTES = 0x4000
ALPHA_THRESHOLD = 128
SCREEN_W, SCREEN_H = 320, 240


def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def rgba_bytes(image):
    return image.convert("RGBA").tobytes()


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


class Palette:
    def __init__(self, backdrop):
        self.backdrop = backdrop
        self.index = {}

    def add(self, image, name):
        data = rgba_bytes(image)
        for i in range(0, len(data), 4):
            r, g, b, a = data[i:i + 4]
            if a >= ALPHA_THRESHOLD and (r, g, b) not in self.index:
                self.index[(r, g, b)] = len(self.index) + 1
        if len(self.index) > 255:
            sys.exit(f"{len(self.index)} colors after adding {name}: at most 255 plus transparency are allowed")

    def pixels(self, image):
        """Palette index of every pixel, row by row. Transparent pixels are 0."""
        data = rgba_bytes(image)
        out = bytearray(len(data) // 4)
        for i in range(0, len(data), 4):
            r, g, b, a = data[i:i + 4]
            out[i // 4] = self.index[(r, g, b)] if a >= ALPHA_THRESHOLD else 0
        return bytes(out)

    def table(self):
        colors = [rgb565(*self.backdrop)] + [rgb565(*c) for c in self.index]
        colors += [0] * (256 - len(colors))
        return b"".join(struct.pack("<H", c) for c in colors)


def tile_bytes(indices, width, tx, ty):
    rows = []
    for y in range(TILE):
        start = (ty * TILE + y) * width + tx * TILE
        rows.append(indices[start:start + TILE])
    return b"".join(rows)


def build_layer(indices, width, height, tiles, tile_ids):
    """Append the layer's unique tiles to `tiles` and return its tile map."""
    layer_map = bytearray()
    for ty in range(height // TILE):
        for tx in range(width // TILE):
            tile = tile_bytes(indices, width, tx, ty)
            if tile not in tile_ids:
                tile_ids[tile] = len(tiles)
                tiles.append(tile)
            layer_map.append(tile_ids[tile])
    return bytes(layer_map)


def skater_frame_bytes(indices, width, cols, rows):
    data = bytearray()
    for tx in range(cols):
        for ty in range(rows):
            data += tile_bytes(indices, width, tx, ty)
    return bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--background", required=True, help="320x240 layer 0 image")
    parser.add_argument("--pipe", required=True, help="320x240 layer 1 image, transparent where nothing is drawn")
    parser.add_argument("--skater", required=True, help="GIF, strip image or directory of PNG frames")
    parser.add_argument("--scene-out", required=True, help="scene file (.zsc)")
    parser.add_argument("--skater-out", required=True, help="skater frame table (.zfr)")
    parser.add_argument("--cols", type=int, default=3, help="skater tile columns")
    parser.add_argument("--rows", type=int, default=3, help="skater tile rows")
    parser.add_argument("--backdrop", default="5DCEE8", help="RRGGBB color of palette index 0")
    args = parser.parse_args()

    background = Image.open(args.background).convert("RGBA")
    pipe = Image.open(args.pipe).convert("RGBA")
    for name, image in (("background", background), ("pipe", pipe)):
        if image.size != (SCREEN_W, SCREEN_H):
            sys.exit(f"{name} is {image.size}, expected {(SCREEN_W, SCREEN_H)}")

    width, height = args.cols * TILE, args.rows * TILE
    frames = load_frames(args.skater, width, height)
    for i, frame in enumerate(frames):
        if frame.size != (width, height):
            sys.exit(f"skater frame {i} is {frame.size}, expected {(width, height)}")
    if len(frames) > 255:
        sys.exit(f"{len(frames)} skater frames, the player supports at most 255")

    palette = Palette(tuple(bytes.fromhex(args.backdrop)))
    for i, frame in enumerate(frames):
        palette.add(frame, f"skater frame {i}")
    skater_colors = len(palette.index)
    palette.add(pipe, "the pipe")
    pipe_colors = len(palette.index) - skater_colors
    palette.add(background, "the background")
    background_colors = len(palette.index) - skater_colors - pipe_colors

    tiles = [bytes(TILE * TILE)]  # tile 0 is blank: transparent on layer 1
    tile_ids = {tiles[0]: 0}
    layer0 = build_layer(palette.pixels(background), SCREEN_W, SCREEN_H, tiles, tile_ids)
    layer1 = build_layer(palette.pixels(pipe), SCREEN_W, SCREEN_H, tiles, tile_ids)

    skater_tiles = args.cols * args.rows * 2
    limit = 256 - skater_tiles
    if len(tiles) > limit:
        sys.exit(f"{len(tiles)} unique tiles, at most {limit} fit next to the skater's {skater_tiles} tiles")

    with open(args.scene_out, "wb") as out:
        out.write(b"ZSC1" + struct.pack("<HBB", len(tiles), SCREEN_W // TILE, SCREEN_H // TILE))
        out.write(palette.table())
        out.write(layer0 + layer1)
        out.write(b"".join(tiles))

    with open(args.skater_out, "wb") as out:
        out.write(b"ZFR1" + struct.pack("<HBB", len(frames), args.cols, args.rows))
        for frame in frames:
            out.write(skater_frame_bytes(palette.pixels(frame), width, args.cols, args.rows))

    frame_size = args.cols * args.rows * TILE * TILE
    pages = -(-len(frames) // (PAGE_BYTES // frame_size))
    print(f"palette: {len(palette.index) + 1} of 256 colors "
          f"(skater {skater_colors}, pipe {pipe_colors}, background {background_colors})")
    print(f"tiles: {len(tiles)} of {limit} (+{skater_tiles} reserved for the skater)")
    print(f"skater: {len(frames)} frames of {width}x{height}, {pages} RAM pages")


if __name__ == "__main__":
    main()
