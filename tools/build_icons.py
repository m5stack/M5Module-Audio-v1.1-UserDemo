"""Prepare raw app artwork for main/assets/icons. Run build_assets.py to pack it."""
import argparse
from io import BytesIO
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from build_assets import ASSETS, ICONS, publish

ICON_DIR = ASSETS / 'icons'
# Rounded-square silhouette: radius / side measured from the supplied 330 px tiles.
RADIUS_RATIO = 78.0 / 326.0
# Normalized output side so every icon PNG has the same dimensions.
ICON_SIZE = 326


def process(path):
    """Crop the rounded-square tile and fill outside the silhouette with the
    tile's own diagonal gradient so it can be stored as an opaque RGB PNG."""
    with Image.open(path) as source:
        image = source.convert('RGBA')
    arr = np.asarray(image).astype(np.int32)
    rgb, alpha = arr[..., :3], arr[..., 3]
    sat = rgb.max(2) - rgb.min(2)
    if alpha.min() < 200:
        mask = (alpha > 200) & (sat > 10)
    else:
        mask = (sat > 35) & (rgb.min(2) < 235)
    ys, xs = np.where(mask)
    if not xs.size:
        raise ValueError(f'{path.name}: no colored tile found. Supply a prepared RGB icon instead.')
    x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    inset = 2
    cx, cy = (x0 + x1) / 2.0, (y0 + y1) / 2.0
    side = min(x1 - x0 + 1, y1 - y0 + 1) - 2 * inset
    if side < 32:
        raise ValueError(f'{path.name}: detected tile is too small for corner sampling')
    box = (int(round(cx - side / 2)), int(round(cy - side / 2)),
           int(round(cx + side / 2)), int(round(cy + side / 2)))
    crop = image.crop(box)
    w, h = crop.size
    ca = np.asarray(crop).astype(np.float32)
    # Sample the tile's own diagonal gradient for corner fill.
    c_tl = np.median(ca[int(h * 0.04):int(h * 0.10), int(w * 0.25):int(w * 0.35), :3].reshape(-1, 3), axis=0)
    c_br = np.median(ca[int(h * 0.90):int(h * 0.96), int(w * 0.65):int(w * 0.75), :3].reshape(-1, 3), axis=0)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    t = np.clip((xx / (w - 1) + yy / (h - 1)) * 0.5, 0, 1)[..., None]
    bg = c_tl[None, None, :] * (1 - t) + c_br[None, None, :] * t
    # Geometric rounded-square mask (supersampled for clean edges).
    m = Image.new('L', (w * 2, h * 2), 0)
    rad = int(round(w * 2 * RADIUS_RATIO))
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w * 2 - 1, h * 2 - 1], radius=rad, fill=255)
    gm = np.asarray(m.resize((w, h), Image.Resampling.BOX)).astype(np.float32) / 255.0
    a = gm * (ca[..., 3] / 255.0 if ca[..., 3].min() < 250 else 1.0)
    out = ca[..., :3] * a[..., None] + bg * (1 - a[..., None])
    tile = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), 'RGB')
    if tile.size != (ICON_SIZE, ICON_SIZE):
        tile = tile.resize((ICON_SIZE, ICON_SIZE), Image.Resampling.LANCZOS)
    return tile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--src', type=Path, required=True, help='folder with the 8 source PNGs named like 01_bluetooth.png')
    parser.add_argument('--dst', type=Path, default=ICON_DIR, help='output folder (default: main/assets/icons)')
    parser.add_argument('--check', action='store_true', help='Compare with the outputs without writing')
    args = parser.parse_args()
    if args.src.resolve() == args.dst.resolve():
        parser.error('Choose separate source and output directories to avoid cropping the same icons twice')

    # Validate all eight inputs before replacing any of the prepared PNGs.
    outputs = {}
    for name in ICONS:
        try:
            out = process(args.src / name)
        except (OSError, ValueError) as error:
            parser.error(str(error))
        target = args.dst / name
        if target.exists():
            with Image.open(target) as old:
                if old.mode == 'RGB' and old.size == out.size and old.tobytes() == out.tobytes():
                    continue
        encoded = BytesIO()
        out.save(encoded, format='PNG', optimize=True)
        outputs[target] = encoded.getvalue()
    if not outputs:
        print(f'{len(ICONS)} files match')
        return
    if not args.check:
        args.dst.mkdir(parents=True, exist_ok=True)
    publish(outputs, args.check)


if __name__ == '__main__':
    main()
