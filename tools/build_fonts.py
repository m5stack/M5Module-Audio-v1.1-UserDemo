"""Generate LVGL subsets and the packed song glyph bank from local OFL fonts."""
import argparse
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
import numpy as np
from PIL import Image, ImageDraw, ImageFont

from build_assets import ROOT, pack, publish

TOOLS = Path(__file__).resolve().parent
FONTS = ROOT / 'main' / 'fonts'
LVGL_FONTS = ROOT / 'managed_components' / 'lvgl__lvgl' / 'scripts' / 'built_in_font'
FAMILIES = {
    'Figtree': ('Figtree', '2.002'),
    'Inter': ('Inter', '4.001'),
    'JBMono': ('JetBrainsMono', '2.211'),
    'NotoSC': ('NotoSansSC', '2.04'),
}
LATIN = ''.join(chr(i) for i in range(32, 127))
UI_FACES = (
    ('ui_disp26', 26, 'Figtree-800', 800),
    ('ui_disp20', 20, 'Figtree-800', 800),
    ('ui_title15', 15, 'Inter-600', 600),
    ('ui_body13', 13, 'Inter-600', 500),
    ('ui_small11', 11, 'Inter-600', 400),
    ('ui_mono10', 10, 'JBMono-500', None),
    ('ui_mono9', 9, 'JBMono-500', None),
    ('ui_num34', 34, 'Figtree-700', None),
)
SONG_FACES = ((800, 24), (600, 16), (500, 14))


def verify_font(font, family, version):
    names = font['name']
    name = names.getDebugName(16) or names.getDebugName(1) or ''
    revision = names.getDebugName(5) or ''
    license_text = names.getDebugName(13) or ''
    if name.replace(' ', '') not in {family, family + 'Normal'} or revision.split(';')[0] != 'Version ' + version:
        raise ValueError(f'Expected {family} {version}, found {name} {revision}')
    if 'open font license' not in license_text.lower():
        raise ValueError(f'Check the OFL notice for {name} before converting')


def font_instance(source, work, face):
    key, weight = face.split('-')
    family, version = FAMILIES[key]
    static = source / f'{face}.ttf'
    variable = source / f'{family}.ttf'
    path = static if static.exists() else variable
    if not path.is_file():
        raise FileNotFoundError(f'Provide {static} or {variable}. See tools/README.md')
    with TTFont(path) as font:
        verify_font(font, family, version)
        if 'fvar' not in font:
            if font['OS/2'].usWeightClass != int(weight):
                raise ValueError(f'Incorrect weight for {face}')
            return path
        axes = {'wght': int(weight)}
        if key == 'Inter':
            axes['opsz'] = 14
        output = work / f'{face}.ttf'
        instantiateVariableFont(font, axes, inplace=True)
        font.save(output)
        return output


def song_bank(faces):
    # All sizes share a sorted, little-endian BMP codepoint table.
    codes = set(range(0x3000, 0x3040)) | set(range(0x3400, 0x4DC0))
    codes.update(range(0x4E00, 0xA000))
    codes.update(range(0xFF01, 0xFF61))
    for weight, _ in SONG_FACES:
        with TTFont(faces[f'NotoSC-{weight}']) as font:
            codes.intersection_update(font.getBestCmap())
    ordered = sorted(codes)
    bank = bytearray(b'M5T2')
    bank.extend(np.array(ordered, dtype='<u2').tobytes())
    shifts = np.array([6, 4, 2, 0], dtype=np.uint8)
    for weight, size in SONG_FACES:
        font = ImageFont.truetype(str(faces[f'NotoSC-{weight}']), size, layout_engine=ImageFont.Layout.BASIC)
        print(f'Song font: {len(ordered)} glyphs at {size}px', flush=True)
        for code in ordered:
            cell = Image.new('L', (size, size))
            ImageDraw.Draw(cell).text((0, round(size * 0.875)), chr(code), font=font, anchor='ls', fill=255)
            levels = ((np.asarray(cell, dtype=np.uint16) + 42) // 85).astype(np.uint8)
            packed = np.bitwise_or.reduce(levels.reshape(-1, 4) << shifts, axis=1)
            bank.extend(packed.tobytes())
    return bank


def convert(converter, work, name, size, bpp, options):
    output = work / f'{name}.c'
    subprocess.run(['node', str(converter), '--size', str(size), '--bpp', str(bpp), *options,
                    '--format', 'lvgl', '--lv-include', 'lvgl.h', '--lv-font-name', name,
                    '--no-compress', '-o', str(output)], check=True)
    text = output.read_text(encoding='utf-8')
    # Remove temporary paths from lv_font_conv's option comment.
    return re.sub(r'^ \* Opts:.*$', ' * Generated font subset. See THIRD_PARTY_NOTICES.md for attribution.',
                  text, count=1, flags=re.MULTILINE)


def ui_fonts(converter, work, faces):
    symbols = set((TOOLS / 'ui_symbols.txt').read_text(encoding='utf-8').strip())
    for path in (ROOT / 'main').rglob('*'):
        if path.suffix in {'.cpp', '.h', '.inc'}:
            symbols.update(char for char in path.read_text(encoding='utf-8') if ord(char) >= 128)
    for name, size, face, weight in UI_FACES:
        latin = LATIN + '·→' if face == 'JBMono-500' else LATIN
        options = ['--font', str(faces[face]), '--symbols', latin]
        if weight:
            options.extend(['--font', str(faces[f'NotoSC-{weight}']), '--symbols', ''.join(sorted(symbols))])
        text = convert(converter, work, name, size, 4, options)
        yield FONTS / f'{name}.c', text.encode('utf-8')


def fallback_font(converter, work, source):
    with TTFont(source) as font:
        verify_font(font, 'SourceHanSansSC', '2.004')
    ranges = (TOOLS / 'fallback_ranges.txt').read_text(encoding='ascii').splitlines()
    fallback = 'lv_font_source_han_sans_sc_14_cjk'
    options = ['--font', str(source), '-r', ','.join(ranges), '--no-kerning', '--lv-fallback', fallback]
    text = convert(converter, work, 'deck_cn', 14, 2, options)
    # LVGL already declares this built-in face. Keep the existing file header.
    body = text[text.index('#ifndef DECK_CN'):].replace(f'extern const lv_font_t {fallback};\n', '')
    header = '/* Source Han Sans SC Normal, SIL OFL 1.1 (OFL.txt). 14 px, 2 bpp. */\n#include "lvgl.h"\n\n'
    return (header + body).encode('utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--font-dir', type=Path, default=TOOLS / 'fonts')
    parser.add_argument('--converter', type=Path, default=TOOLS / 'node_modules/lv_font_conv/lv_font_conv.js')
    parser.add_argument('--source-han', type=Path, default=LVGL_FONTS / 'SourceHanSansSC-Normal.otf')
    parser.add_argument('--ui', action='store_true', help='Generate the eight UI fonts')
    parser.add_argument('--fallback', action='store_true', help='Generate deck_cn.c')
    parser.add_argument('--song', action='store_true', help='Rebuild the song bank and repack assets')
    parser.add_argument('--check', action='store_true', help='Compare outputs without writing')
    args = parser.parse_args()
    if not (args.ui or args.fallback or args.song):
        parser.error('Select --ui, --fallback and/or --song')
    if (args.ui or args.fallback) and not args.converter.is_file():
        parser.error('Install lv_font_conv 1.5.3 as described in tools/README.md')
    required = set()
    if args.ui:
        required.update(face for _, _, face, _ in UI_FACES)
        required.update(f'NotoSC-{weight}' for _, _, _, weight in UI_FACES if weight)
    if args.song:
        required.update(f'NotoSC-{weight}' for weight, _ in SONG_FACES)
    with TemporaryDirectory() as temp:
        work = Path(temp)
        faces = {name: font_instance(args.font_dir, work, name) for name in sorted(required)}
        outputs = {}
        if args.ui:
            outputs.update(ui_fonts(args.converter, work, faces))
        if args.fallback:
            outputs[FONTS / 'deck_cn.c'] = fallback_font(args.converter, work, args.source_han)
        if args.song:
            outputs.update(pack(song_bank(faces)))
        for path, data in outputs.items():
            if path.suffix == '.c' and path.exists() and b'\r\n' in path.read_bytes():
                outputs[path] = data.replace(b'\n', b'\r\n')
        publish(outputs, args.check)


if __name__ == '__main__':
    main()
