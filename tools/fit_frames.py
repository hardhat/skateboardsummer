"""
fit_frames: scale and crop generated skater frames into the game's 48x48 frame size.

All frames share one scale and one anchor, so the skater does not jitter or change size between
frames: the scale is chosen so the tallest extent of the figure across all frames is
`--figure-height` pixels, and the lowest painted pixel (the board) lands `--bottom-margin`
pixels above the bottom edge of the frame. Frames are scaled with nearest-neighbor sampling to
keep a hard pixel outline, and alpha is never blended.

    python tools/fit_frames.py --src assets/skater_src --out assets/skater
"""
import argparse
import sys
from pathlib import Path

from PIL import Image

ALPHA_THRESHOLD = 128


def painted_bbox(image):
    return image.getchannel("A").point(lambda a: 255 if a >= ALPHA_THRESHOLD else 0).getbbox()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--src", required=True, help="directory of source PNG frames, sorted by name")
    parser.add_argument("--out", required=True, help="directory for the fitted frames")
    parser.add_argument("--size", type=int, default=48, help="output frame size (square)")
    parser.add_argument("--figure-height", type=int, default=44, help="target height of the figure")
    parser.add_argument("--bottom-margin", type=int, default=2, help="empty rows under the board")
    args = parser.parse_args()

    files = sorted(Path(args.src).glob("*.png"))
    if not files:
        sys.exit(f"no PNG files in {args.src}")
    frames = [Image.open(f).convert("RGBA") for f in files]
    boxes = [painted_bbox(f) for f in frames]
    if any(box is None for box in boxes):
        sys.exit("a frame has no painted pixels")

    top = min(b[1] for b in boxes)
    bottom = max(b[3] for b in boxes)
    left = min(b[0] for b in boxes)
    right = max(b[2] for b in boxes)
    scale = args.figure_height / (bottom - top)
    center_x = (left + right) / 2

    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    widest = 0
    for file, frame in zip(files, frames):
        scaled = frame.resize((round(frame.width * scale), round(frame.height * scale)), Image.NEAREST)
        x = args.size // 2 - round(center_x * scale)
        y = args.size - args.bottom_margin - round(bottom * scale)
        fitted = Image.new("RGBA", (args.size, args.size), (0, 0, 0, 0))
        fitted.paste(scaled, (x, y))
        box = painted_bbox(fitted)
        if box is None or box[0] <= 0 or box[2] >= args.size or box[1] < 0:
            print(f"warning: {file.name} touches the frame edge: {box}")
        widest = max(widest, box[2] - box[0])
        fitted.save(out_dir / file.name)

    print(f"{len(frames)} frames: scale {scale:.3f}, figure {args.figure_height} tall, "
          f"widest {widest}, board bottom at row {args.size - args.bottom_margin}")


if __name__ == "__main__":
    main()
