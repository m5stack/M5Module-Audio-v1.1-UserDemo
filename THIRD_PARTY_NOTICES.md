# M5 Audio Deck third-party notices

M5Stack licenses its project code under the [MIT License](LICENSE). Third-party components and fonts have separate terms. Include these notices, the [license texts](licenses/), the [Source Han Sans notice](main/fonts/OFL.txt) and the applicable linked SDK notices with firmware distributions.

## Firmware components

Versions follow [dependencies.lock](dependencies.lock).

| Component | Terms and attribution |
| --- | --- |
| [ESP-IDF 5.5.4](https://github.com/espressif/esp-idf/tree/v5.5.4) | [Apache 2.0](licenses/ESP-IDF.txt) for the framework. Individual SDK components carry their own notices. |
| [M5GFX 0.2.17](https://components.espressif.com/components/m5stack/m5gfx/versions/0.2.17) | [MIT](licenses/M5GFX.txt) |
| [LVGL 9.4.0](https://github.com/lvgl/lvgl/tree/v9.4.0) | [MIT](licenses/LVGL.txt), [TLSF](licenses/LVGL-TLSF.txt), [sprintf](licenses/LVGL-SPRINTF.txt) |
| [ESP Audio Codec 2.5.0](https://components.espressif.com/components/espressif/esp_audio_codec/versions/2.5.0) | [Espressif Modified MIT](licenses/esp_audio_codec.txt). Use and redistribution are restricted to use with Espressif products. See the [Espressif codec notices](https://docs.espressif.com/projects/esp-adf/en/latest/COPYRIGHT.html). |

The firmware also includes FreeRTOS, lwIP, HTTP Parser, FatFs and TJpgDec. Their redistribution notices accompany the firmware. The ESP32 controller, Wi-Fi, coexistence and PHY libraries use Apache 2.0. Mbed TLS is distributed here under its Apache 2.0 option. The ESP-IDF TLSF allocator includes work by Matthew Conte (2006–2016, 2024) under BSD-3-Clause. [SDK and component notices](licenses/SDK-NOTICES.txt) · [Apache 2.0](licenses/ESP-IDF.txt) · [TLSF terms](licenses/LVGL-TLSF.txt)

## Fonts

The UI includes converted bitmap subsets and a packed song glyph bank. These font derivatives retain the SIL Open Font License 1.1. Keep the corresponding copyright notices and license texts with distributions. The project uses the identifiers `ui_*` and `deck_cn` for its converted faces. [Font sources and build inputs](tools/README.md#font-sources)

| Resource | Font and terms |
| --- | --- |
| Display text and numbers | [Figtree 2.002, SIL OFL 1.1](licenses/Figtree-OFL.txt) |
| Titles and body text | [Inter 4.001, SIL OFL 1.1](licenses/Inter-OFL.txt) |
| Monospaced labels | [JetBrains Mono 2.211, SIL OFL 1.1](licenses/JetBrainsMono-OFL.txt) |
| Chinese UI subsets and the song glyph bank in main/assets/assets.bin | [Noto Sans SC 2.04, SIL OFL 1.1](licenses/NotoSansSC-OFL.txt) |
| main/fonts/deck_cn.c and LVGL CJK fallback | [Source Han Sans SC Normal 2.004, SIL OFL 1.1](main/fonts/OFL.txt) |
| LVGL built-in font and symbols | [Montserrat Medium 7.200](licenses/Montserrat-OFL.txt) and [Font Awesome Free 5.9.0 by Fonticons, Inc.](licenses/FontAwesome5.txt) |

## Artwork and references

The project author used AI to create the artwork for the [eight processed application icons](main/assets/icons/) and the [default album cover](main/assets/covers/default_cover.png). The firmware stores these in `main/assets/assets.bin` and `main/assets/vinyl.rgb565`.

The Bluetooth® word mark and logos are registered trademarks owned by Bluetooth SIG, Inc. Use of the marks is subject to the [Bluetooth SIG brand guidelines](https://www.bluetooth.com/develop-with-bluetooth/marketing-branding/).

The player UI takes design inspiration from [Tab5Spotify](https://github.com/New-Kringster/Tab5Spotify) and [Braven Chiam’s project write-up](https://www.chiambucket.com/zh/tab5spotify#player).
