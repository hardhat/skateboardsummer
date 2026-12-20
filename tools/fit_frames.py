# Copyright (c) 2026 Dale Wick
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE for the full license text.

"""
fit_frames: scale and crop generated skater frames into the game's 48x48 frame size.

Every animation uses the same scale and the same anchor, so the skater does not change size
or jump between animations. They come from a reference animation (the pump, by default) the
first time the tool runs and are saved in a JSON file next to the source frames:

    scale        the factor that makes the tallest extent of the reference figure `--figure-height`
    bottom       the source row of the board's lowest painted pixel, which lands `--bottom-margin`
                 pixels above the bottom edge of the frame
    center_x     the source column of the reference figure's center, which lands in the middle

Later runs read that file, so new animations only need their frames added to `--src`. Delete the
file to choose the scale again. Frames are scaled with nearest-neighbor sampling to keep a hard
pixel outline, and alpha is never blended.

Fitted frames that already exist in `--out` are left alone, so they can be cleaned up by hand
after fitting. Pass `--force` to refit them from the source.

    python tools/fit_frames.py --src assets/skater_src --out assets/skater
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image

ALPHA_THRESHOLD = 128


def painted_bbox(image):
    return image.getchannel("A").point(lambda a: 255 if a >= ALPHA_THRESHOLD else 0).getbbox()


def load(files):
    frames = [Image.open(f).convert("RGBA") for f in files]
    boxes = [painted_bbox(f) for f in frames]
    if any(box is None for box in boxes):
        sys.exit("a frame has no painted pixels")
    return frames, boxes


def reference_params(src, pattern, figure_height):
    files = sorted(src.glob(pattern))
    if not files:
        sys.exit(f"no reference frames matching {pattern} in {src}")
    _, boxes = load(files)
    top = min(b[1] for b in boxes)
    bottom = max(b[3] for b in boxes)
    left = min(b[0] for b in boxes)
    right = max(b[2] for b in boxes)
    return {"scale": figure_height / (bottom - top), "bottom": bottom, "center_x": (left + right) / 2}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--src", required=True, help="directory of source PNG frames, named <animation>_NNN.png")
    parser.add_argument("--out", required=True, help="directory for the fitted frames")
    parser.add_argument("--params", help="JSON file for the shared scale and anchor (default: <src>/fit.json)")
    parser.add_argument("--reference", default="pump_*.png", help="frames that set the scale when there is no params file")
    parser.add_argument("--size", type=int, default=48, help="output frame size (square)")
    parser.add_argument("--figure-height", type=int, default=44, help="target height of the reference figure")
    parser.add_argument("--bottom-margin", type=int, default=2, help="empty rows under the board")
    parser.add_argument("--force", action="store_true",
                        help="overwrite fitted frames that already exist (by default they are kept, so hand edits survive)")
    args = parser.parse_args()

    src = Path(args.src)
    params_path = Path(args.params) if args.params else src / "fit.json"
    if params_path.exists():
        params = json.loads(params_path.read_text())
    else:
        params = reference_params(src, args.reference, args.figure_height)
        params_path.write_text(json.dumps(params, indent=2) + "\n")
        print(f"wrote {params_path}: scale {params['scale']:.4f}")

    files = sorted(src.glob("*.png"))
    if not files:
        sys.exit(f"no PNG files in {src}")
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    if not args.force:
        kept = [f for f in files if (out_dir / f.name).exists()]
        files = [f for f in files if not (out_dir / f.name).exists()]
        if kept:
            print(f"kept {len(kept)} existing frames in {out_dir} (use --force to refit them)")
        if not files:
            print("nothing new to fit")
            return
    frames, _ = load(files)

    scale, bottom, center_x = params["scale"], params["bottom"], params["center_x"]
    clipped = 0
    for file, frame in zip(files, frames):
        scaled = frame.resize((round(frame.width * scale), round(frame.height * scale)), Image.NEAREST)
        x = args.size // 2 - round(center_x * scale)
        y = args.size - args.bottom_margin - round(bottom * scale)
        fitted = Image.new("RGBA", (args.size, args.size), (0, 0, 0, 0))
        fitted.paste(scaled, (x, y))
        if painted_bbox(scaled) is not None:
            box = painted_bbox(scaled)
            left, top, right, low = box[0] + x, box[1] + y, box[2] + x, box[3] + y
            if left < 0 or top < 0 or right > args.size or low > args.size:
                clipped += 1
                print(f"warning: {file.name} is clipped by the frame: x {left}..{right}, y {top}..{low}")
        fitted.save(out_dir / file.name)

    print(f"{len(files)} frames fitted at scale {scale:.4f}, {clipped} clipped")


if __name__ == "__main__":
    main()
