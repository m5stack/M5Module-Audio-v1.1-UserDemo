"""Pack processed icons, menu gradients and the default cover for Audio Deck."""
import argparse
from pathlib import Path
import re
from tempfile import NamedTemporaryFile
import zlib

import numpy as np
from PIL import Image, ImageEnhance

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'main' / 'assets'
ICONS = (
    '01_bluetooth.png', '02_voicememo.png', '03_localmusic.png', '04_radio.png',
    '05_spectrum.png', '06_monitor.png', '07_generator.png', '08_loopback.png',
)
BAYER = np.array([
    [0, 32, 8, 40, 2, 34, 10, 42],
    [48, 16, 56, 24, 50, 18, 58, 26],
    [12, 44, 4, 36, 14, 46, 6, 38],
    [60, 28, 52, 20, 62, 30, 54, 22],
    [3, 35, 11, 43, 1, 33, 9, 41],
    [51, 19, 59, 27, 49, 17, 57, 25],
    [15, 47, 7, 39, 13, 45, 5, 37],
    [63, 31, 55, 23, 61, 29, 53, 21],
], dtype=np.float32) / 64 - 0.5


def rgb565(rgb):
    height, width = rgb.shape[:2]
    noise = np.tile(BAYER, (height // 8 + 1, width // 8 + 1))[:height, :width] * 0.75
    pixels = np.zeros((height, width), dtype=np.uint16)
    for channel, levels, shift in ((0, 31, 11), (1, 63, 5), (2, 31, 0)):
        values = rgb[:, :, channel].astype(np.float32) * (levels / 255.0)
        pixels |= np.clip(np.rint(values + noise), 0, levels).astype(np.uint16) << shift
    return pixels.astype('<u2').tobytes()


def load_rgb(path):
    with Image.open(path) as image:
        if image.convert('RGBA').getchannel('A').getextrema()[0] != 255:
            raise ValueError(f'{path.name} needs an opaque background')
        return image.convert('RGB')


def artwork(tints):
    icons = [load_rgb(ASSETS / 'icons' / name) for name in ICONS]
    for size in (130, 26, 38, 32):
        for index, image in enumerate(icons):
            if size <= 38:
                width, height = image.size
                margin = round(width * 0.10)
                image = image.crop((margin, margin, width - margin, height - margin))
            tile = image.resize((size, size), Image.Resampling.LANCZOS)
            if size <= 38:
                tile = ImageEnhance.Sharpness(tile).enhance(1.3)
            yield f'A_ICON_{size}_{index}', rgb565(np.asarray(tile))

    y = np.linspace(0, 1, 240, dtype=np.float32)[:, None, None]
    for index, tint in enumerate(tints):
        top = np.array([tint >> 16, (tint >> 8) & 255, tint & 255], dtype=np.float32)
        stripe = (top + (18 - top) * y).astype(np.uint8)
        yield f'A_THEME_{index}', rgb565(np.broadcast_to(stripe, (240, 32, 3)))


def cover():
    image = load_rgb(ASSETS / 'covers' / 'default_cover.png')
    if image.size != (130, 130):
        raise ValueError('default_cover.png must be 130 x 130')
    # The reference PNG already encodes display colors. Avoid a second dither pass.
    r, g, b = np.asarray(image, dtype=np.uint16).transpose(2, 0, 1)
    return (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)).astype('<u2').tobytes()


def pack(song_bank=None):
    header = (ASSETS / 'assets.h').read_bytes()
    layout = header.decode('utf-8')
    offset = int(re.search(r'kSongFontOffset = (\d+)u', layout)[1])
    tints = re.search(r'kTints\[\] = \{([^}]+)\}', layout)[1]
    entries = re.findall(r'\{(\d+)u, (\d+), (\d+), (\d+), G_COMMON\}, // (A_\w+)', layout)
    blob = bytearray(offset)
    images = artwork([int(color, 0) for color in tints.split(',')])
    for entry, (name, data) in zip(entries, images, strict=True):
        start, width, height, stride = map(int, entry[:4])
        if (entry[4] != name or stride != width * 2 or len(data) != stride * height
                or start + len(data) > offset):
            raise ValueError(f'Unexpected layout for {name} in assets.h')
        blob[start:start + len(data)] = data

    if song_bank is None:
        # Validate the old bank before including it in a new image.
        original = (ASSETS / 'assets.bin').read_bytes()
        expected = int(re.search(r'kBlobCrc32 = (0x[0-9a-fA-F]+)u', layout)[1], 16)
        if zlib.crc32(original) != expected:
            raise ValueError('Restore the matching assets.bin or run build_fonts.py --song')
        song_bank = original[offset:]
    count = int(re.search(r'kSongGlyphs = (\d+)u', layout)[1])
    if not song_bank.startswith(b'M5T2') or len(song_bank) != 4 + count * (2 + 144 + 64 + 49):
        raise ValueError('Unexpected song font format or glyph count')
    blob.extend(song_bank)
    if len(blob) != int(re.search(r'kBlobSize = (\d+)u', layout)[1]):
        raise ValueError('Resource size differs from assets.h')
    checksum = f'kBlobCrc32 = 0x{zlib.crc32(blob):08x}u'.encode()
    header = re.sub(rb'kBlobCrc32 = 0x[0-9a-fA-F]+u', checksum, header, count=1)
    return {ASSETS / 'vinyl.rgb565': cover(), ASSETS / 'assets.bin': blob, ASSETS / 'assets.h': header}


def publish(outputs, check):
    changed = []
    for path, data in outputs.items():
        if path.exists() and path.read_bytes() == data:
            continue
        changed.append(path.name)
        if not check:
            with NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
                tmp.write(data)
            Path(tmp.name).replace(path)
    if check and changed:
        raise SystemExit('Generated files differ: ' + ', '.join(changed))
    print('Updated ' + ', '.join(changed) if changed else f'{len(outputs)} files match')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Compare outputs without writing')
    args = parser.parse_args()
    publish(pack(), args.check)
