# M5 Audio Deck resource tools

Run these optional commands from the repository root. ESP-IDF uses the committed firmware assets directly. Use a separate Python 3.12+ environment for the pinned resource dependencies.

~~~sh
python -m pip install -r tools/requirements.txt
python tools/build_assets.py --check
~~~

## Icons and cover

For edits to the [eight prepared icons](../main/assets/icons/) or the [default cover](../main/assets/covers/default_cover.png), keep the filenames and use opaque RGB PNGs. The icons are 326 × 326 and the cover is 130 × 130.

~~~sh
python tools/build_assets.py
python tools/build_assets.py --check
idf.py -p COM56 flash
~~~

Replace COM56 with your port. The packer creates 130, 26, 38 and 32 px versions of each icon, rebuilds the theme gradients, preserves the verified song glyph bank and updates the CRC32 in [assets.h](../main/assets/assets.h). It also converts the cover to `vinyl.rgb565`. Flash the application and assets together after the CRC changes.

### Starting with raw artwork

Use [build_icons.py](build_icons.py) only when importing eight new colored tiles with surrounding margins. Place the originals in a separate folder with the same names as the prepared icons. To preview the result, use a separate output directory.

~~~sh
python tools/build_icons.py --src ../raw-icons --dst ../preview-icons
~~~

After reviewing the preview, omit `--dst` to write the prepared PNGs to `main/assets/icons/`, then run the packer. The import step crops and fills corners, so skip it for ready-to-use icons. Both commands accept `--check` to compare their outputs without writing.

## Font sources

Supply local copies of the following fonts in `tools/fonts/` or pass `--font-dir PATH`. Use either the named variable file or the matching static instances. Static instances take precedence. Project links identify the upstream families. Match the recorded font metadata for reproducible output.

| Family | Version used | Variable filename | Static inputs |
| --- | --- | --- | --- |
| [Figtree](https://github.com/erikdkennedy/figtree) | 2.002 | Figtree.ttf | Figtree-700.ttf, Figtree-800.ttf |
| [Inter](https://github.com/rsms/inter) | 4.001, git-66647c0bb | Inter.ttf | Inter-600.ttf, optical size 14 |
| [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) | 2.211 | JetBrainsMono.ttf | JBMono-500.ttf |
| [Noto Sans SC](https://github.com/notofonts/noto-cjk) | 2.04, 241114210130, non-release | NotoSansSC.ttf | NotoSC-400.ttf, NotoSC-500.ttf, NotoSC-600.ttf, NotoSC-800.ttf |

The reference Noto Sans SC input was a locally installed `NotoSansSC-VF.ttf`. The fallback uses Source Han Sans SC Normal 2.004 from [LVGL 9.4.0](https://github.com/lvgl/lvgl/tree/v9.4.0/scripts/built_in_font). Run `idf.py reconfigure` to populate managed components or pass `--source-han PATH` to select the OTF. LVGL also supplies Montserrat Medium 7.200 and Font Awesome Free 5.9.0 through its built-in fonts.

The converted fonts retain the SIL Open Font License 1.1. Include the relevant copyright notices and license texts with distributions. [Third-party notices](../THIRD_PARTY_NOTICES.md) · [Source Han Sans license](../main/fonts/OFL.txt)

## Rebuilding fonts

Install Node.js and the pinned converter for the UI and fallback fonts. Each option can run independently.

~~~sh
npm install --prefix tools --no-save --package-lock=false lv_font_conv@1.5.3
python tools/build_fonts.py --ui --fallback --song --check
~~~

- `--ui` scans the firmware sources and [additional UI symbols](ui_symbols.txt) to generate eight LVGL fonts.
- `--fallback` uses the [fallback ranges](fallback_ranges.txt) to generate `deck_cn.c`.
- `--song` builds the 24, 16 and 14 px song fonts and repacks the artwork. It requires only the three Noto Sans SC weights 800, 600 and 500. The current layout expects 27,718 glyphs per size.

Omit `--check` to write outputs. Review the changes and run a full flash. The reference build used Python 3.14, Node.js 24 and FreeType 2.14.3. Font revisions and rasterizer versions can affect glyph pixels.
