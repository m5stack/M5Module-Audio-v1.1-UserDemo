"""Check the prebuilt partition against the layout used by the firmware."""
from pathlib import Path
import re
import sys
import zlib


def check(folder, capacity):
    layout = (folder / "assets.h").read_text(encoding="utf-8")

    def constant(name):
        field = re.search(rf"\b{name}\s*=\s*(0x[0-9a-fA-F]+|[0-9]+)u?\b", layout)
        if not field:
            raise ValueError(f"Missing {name} in assets.h")
        return int(field.group(1), 0)

    blob = folder / "assets.bin"
    size = blob.stat().st_size
    if size > capacity:
        raise ValueError(f"{size} bytes exceed the {capacity}-byte assets partition")
    if size != constant("kBlobSize"):
        raise ValueError("Size mismatch between assets.bin and assets.h")
    data = blob.read_bytes()
    offset = constant("kSongFontOffset")
    if data[offset:offset + 4] != b"M5T2":
        raise ValueError("Missing M5T2 glyph bank at kSongFontOffset")
    crc = zlib.crc32(data)
    if crc != constant("kBlobCrc32"):
        raise ValueError(f"CRC32 mismatch between assets.bin ({crc:08x}) and assets.h")
    print(f"Audio Deck assets: {size}/{capacity} bytes, CRC32 {crc:08x}")


if __name__ == "__main__":
    try:
        check(Path(__file__).parent, int(sys.argv[1], 0))
    except (OSError, ValueError) as error:
        sys.exit(f"Invalid UI resources: {error}")
