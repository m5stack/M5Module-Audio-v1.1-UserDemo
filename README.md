# Module Audio V1.1 User Demo — M5 Audio Deck

**English** · [简体中文](README_CN.md) · [Quick Start](#quick-start) · [Controls](#controls) · [Internet Radio](#internet-radio) · [Development](#development) · [Changelog](CHANGELOG.md)

![M5 Audio Deck on BASIC v2.7 and Module Audio v1.1](img/banner.png)

**M5 Audio Deck** is an eight-app audio demo built on **Module Audio V1.1** with **BASIC v2.7** as the host. Use the three buttons to play music from a phone over Bluetooth, record a microphone to a TF card, or check both audio channels with a 1 kHz loopback test. Audio goes to the module’s **J2** jack.

| Startup | Select Recorder with C, then open it with B |
| :---: | :---: |
| ![The record slides into the Bluetooth home tile](img/startup.gif) | ![The home tile and background change, then Voice Memos opens](img/open-app.gif) |

The 320 × 240 screens were read back from a BASIC running a capture build. It supplies sample track names, filenames and signal data to the firmware UI. GIFs replay sampled transition frames with pauses for readability. The recording timer, levels and track position are illustrative.

## Overview

### SKU:M144-V11

**Module Audio v1.1** is an audio input and output expansion module with an **STM32G030F6P6** microcontroller and an **ES8388** audio codec. It has two 3.5 mm jacks, one for stereo LINE/MIC input and one for a stereo headset.

Compared with the original Module Audio, **Module Audio v1.1** adds **dual-channel recording** through the LINE/MIC jack and an independent switch for the headset microphone channel. When recording through LINE/MIC, you can turn off the headset microphone channel to prevent interference from the headset circuit.

The module detects headset insertion, supports CTIA and OMTP wiring, and includes three programmable WS2812C RGB LEDs. Onboard switches let you select the I2S pins to match the host controller. The module stacks with the host via M5-Bus for applications such as smart voice interfaces, interactive art, education, entertainment, and portable recording and playback.

## Related Link

- [Module Audio v1.1 documentation and datasheet](https://docs.m5stack.com/en/module/Module_Audio_v1.1)

## Quick Start

### Flash the prebuilt firmware

Download the [complete ESP32 firmware](firmware/M5Stack-Module_Audio_Userdemo-M5_Audio_Deck_V1.0.bin) for the 16 MiB BASIC v2.7. In a flash tool, select ESP32 and write this single file at **0x000000**. It contains the bootloader, partition table, application and UI assets. Writing this image clears saved preferences and Bluetooth bonds. To keep those settings on a device with the current layout, flash from source instead.

[Verify and flash the download](firmware/README.md) · [SHA256SUMS](firmware/SHA256SUMS)

### Build from source

1. With power off, stack Module Audio v1.1 on the BASIC. Connect headphones to **J2** and use a USB data cable to connect the BASIC to your computer. [BASIC v2.7 documentation](https://docs.m5stack.com/en/core/Basic_v2.7) · [Module Audio v1.1 documentation](https://docs.m5stack.com/en/module/Module_Audio_v1.1)
2. Install and activate **ESP-IDF v5.5.4**. The target is the original ESP32 with 16 MiB flash. The first configuration resolves M5GFX 0.2.17, LVGL 9.4.0 and ESP Audio Codec 2.5.0 through the IDF Component Manager. [ESP-IDF installation](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32/get-started/index.html)
3. From the repository root, run these commands. Replace `COM56` with the actual serial port, such as `/dev/ttyUSB0` on Linux.

~~~sh
idf.py set-target esp32
idf.py -p COM56 flash monitor
~~~

`idf.py set-target esp32` backs up the current configuration to `sdkconfig.old` and regenerates it from `sdkconfig.defaults`. For later builds, use `idf.py menuconfig` to adjust local settings. The build checks the target, flash layout, Bluetooth features and fonts, and warns about timing or memory settings that differ from the tested configuration.

**Use a full flash for the first installation and when upgrading from the 4 MiB development layout.** It builds and writes the bootloader, partition table, application and UI assets. Look for `M5 Audio Deck v1.0.0`, `Verified assets CRC32` and `assets=1`. Exit the monitor with **Ctrl+]**.

For a first listen, press **B** on the Bluetooth tile, select **M5 Audio Deck** on your phone and start playback. Bluetooth works without a TF card. For recording, local files or radio, insert a FAT32 TF card into the BASIC.

## Controls

The three buttons below the display are **A**, **B** and **C** from left to right. Tap **A/C** to move and **B** to open or confirm. A hold takes **0.8 seconds**. Follow the bottom row for the current actions. Hold **B** to go back, cancel a selection or open the save prompt during recording.

![Home controls with the three physical button positions](img/controls-en.png)

| Hold on Home | Setting | How to change it |
| --- | --- | --- |
| A | Three RGB LEDs | Tap A/C for Audio sync, Color flow, Solid RGB or Off. Hold A/C to dim or brighten when enabled. |
| B | Language | Select English or Simplified Chinese. The first boot uses English. Track metadata, lyrics and filenames retain their original language. |
| C | Headset wiring | A selects CTIA. C selects OMTP. Match the headset on J2. |

Tap **B** to save, or hold **B** to cancel. Saved preferences survive a restart.

![Lighting, language and headset wiring panels](img/settings-en.png)

## Eight Apps

![Bluetooth, Voice Memos, TF Music, Radio, Spectrum, Monitor, Generator and Loopback](img/overview-en.png)

| App | A / C | B | Additional actions |
| --- | --- | --- | --- |
| [Bluetooth](main/apps/bluetooth/) | Previous / next track with AVRCP | Play / pause | A opens volume. C switches artwork and lyrics when track details are available. |
| [Recorder](main/apps/recorder/) | Gain −3 / +3 dB | Record, pause or resume | A selects input while idle or paused. B opens the save prompt. |
| [TF Music](main/apps/tf_player/) | Move in the list or skip tracks | Open a folder, play or pause | A/C jumps four rows in long lists. During playback, A opens volume and B returns to files. |
| [Radio](main/apps/radio/) | Tune previous / next station | Start / stop | A opens volume. |
| [Spectrum](main/apps/spectrum/) | Cycle spectrum, waveform and levels | Freeze / resume | A selects input. |
| [Monitor](main/apps/monitor/) | Lower / raise volume | Start / stop monitoring | A selects input. |
| [Generator](main/apps/generator/) | Choose one of nine frequencies from 50 Hz to 10 kHz | Start / stop | A/C selects sine, square or triangle at −24 dBFS. |
| [Loopback](main/apps/loopback/) | Select stereo, left or right | Start / stop the 2.5 s test | Read the L/R levels in dBFS after the 1 kHz test. |

### Bluetooth & Audio Inputs

| Hold A during playback | Hold A in Recorder, Spectrum or Monitor |
| :---: | :---: |
| ![Adjust volume, close the panel and switch to lyrics](img/playback.gif) | ![Select J1 line input, J1 external microphone or J2 headset microphone](img/inputs.gif) |
| Tap A/C to change volume, B to close. Hold C on the track screen for lyrics. | Tap A/C to select, B to apply. Pause an active recording first. |

- **J1 · TRS** accepts a line-level source in **Line in** mode or an external microphone in **Line mic** mode. Choose the mode that matches the source.
- **J2 · TRRS** carries the headset microphone and stereo output. Insert the headset before choosing **Headset mic**. From tip to sleeve, CTIA uses L/R/GND/MIC and OMTP uses L/R/MIC/GND.
- **Pair again** if you forgot the speaker on your phone. Open Bluetooth, wait for **Hold: Re-pair** and hold C. When **Ready to pair** appears, select **M5 Audio Deck** on the phone. This action can clear the previous phone’s saved bond.

The device uses Classic Bluetooth A2DP/SBC and AVRCP. Playback controls, metadata and cover art depend on the phone and player. Some players send live lyrics through Bluetooth metadata. You can also supply a matching JPEG and timestamped LRC on the card. The vinyl image appears while artwork is unavailable.

## TF Card

~~~text
TF card root
├── RADIO.TXT
├── BT/
│   ├── Audio Deck - Afterglow.jpg
│   └── Audio Deck - Afterglow.lrc
├── Music/
│   ├── Afterglow.mp3
│   └── Night Walk.aac
└── REC0001.WAV
~~~

**Record and play back.** In Recorder, press B to start. Hold B to open the prompt. A cancels and leaves the recording paused, B saves and C discards. The device writes 48 kHz, 16-bit stereo WAV files named `REC0001.WAV` onwards in the root. Open TF Music to audition them. Hold B to return from playback to the list, go up a folder, then return home from the root.

**Local playback.** Supported formats are PCM16 WAV, MP3, AAC-LC in ADTS (`.aac`, `.adts`, `.acc`) and simple single-track AAC-LC M4A. Use mono or stereo audio at 16–48 kHz. The browser retains four rows and keeps the next entry visible when possible.

**Bluetooth companion files.** In `BT/`, match the phone’s metadata using `Artist - Title.jpg` and `Artist - Title.lrc`. The player also looks for title-only names. Use JPEG up to 1024 × 1024 and UTF-8 LRC with timestamps such as `[00:12.50]`. LRC files are limited to 12 KiB and 256 cues. Timed lyrics require playback position information from the phone.

## Internet Radio

Copy [RADIO.TXT](TF.example/RADIO.TXT) from the `TF.example` folder to the root of the TF card. Replace the first two lines with your 2.4 GHz Wi-Fi SSID and password. Use plain text without a BOM, one value per line. Keep the second line empty for an open network. Start station URLs on line three.

~~~text
YOUR_2_4_GHZ_WIFI_SSID
YOUR_WIFI_PASSWORD
http://ngcdn001.cnr.cn/live/zgzs/index.m3u8
http://ngcdn002.cnr.cn/live/jjzs/index.m3u8
~~~

Press **B** in Radio to start. The station number follows the URL order. Use direct HTTP MP3 or ADTS AAC streams, or an unencrypted HTTP HLS media playlist with MPEG-TS audio segments and a media sequence. HTTPS, master playlists, byte ranges and fragmented MP4 segments are unsupported. Station availability varies by network and region.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Invalid UI assets or missing icons | Run the full flash command. Match the partition table, application and asset image from the same revision. |
| No sound | Check J2, the phone’s media output and the app volume. The BASIC speaker is muted. |
| Headset input error | Insert a four-pole headset in J2 and check CTIA/OMTP. Use J1 for a separate microphone. |
| TF file fails to play | Check the codec and actual file size. A zero-byte WAV or unsupported AAC profile cannot play. |
| Station offline or read failed | Verify the SSID, password and HTTP media URL. A broken live stream gets one automatic retry. After a sustained outage press B to retry or A/C to switch. |

## Development

For subsequent builds with the current partition table, use `idf.py build` to compile, `idf.py -p COM56 app-flash` for code changes or `idf.py -p COM56 assets-flash` to restore the matching asset image. The 6 MiB app starts at `0x10000` and the 9 MiB asset partition starts at `0x610000`. [Partition table](partitions.csv) · [Component manifest](main/idf_component.yml) · [Locked versions](dependencies.lock)

| Area | Entry points |
| --- | --- |
| Startup and configuration | [Main loop](main/main.cpp), [device defaults](main/deck_config.h), [pins and buses](main/board/hardware.h), [display timing](main/board/display_config.h) |
| UI | [Lifecycle](main/ui/controller.cpp), [button routing](main/ui/input.cpp), [scene dispatch](main/ui/scene.cpp), [partial refresh](main/ui/local_refresh.cpp) |
| Audio and files | [Audio worker](main/audio/local_audio.cpp), [media API](main/media/media.h), [TF hot-plug](main/storage/tf_card.cpp), [card paths](main/storage/paths.h) |
| Graphics and fonts | [Processed icons](main/assets/icons/), [default cover](main/assets/covers/default_cover.png), [fonts](main/fonts/), [resource checks](main/assets/check_assets.py) |

ESP-IDF uses prebuilt resources. If you edit the eight 326 × 326 RGB icons or the 130 × 130 cover, run `python tools/build_assets.py` and flash the full project. Use `build_icons.py` only to prepare a new set of raw icons. Use `build_fonts.py` to regenerate the UI and song fonts. [Resource tools, font sources and versions](tools/README.md)

<details>
<summary>Adding an app and sharing memory</summary>

1. Append a page before `Count` in [deck.h](main/ui/deck.h). Page IDs survive profile restarts. Set the menu order independently in [context.h](main/ui/context.h).
2. Add the app under [main/apps](main/apps/), register its sources in [CMake](main/CMakeLists.txt), then add its drawing function to [pages.h](main/ui/pages.h) and the scene dispatcher.
3. Update [menu labels and icons](main/ui/shared/menu_art.h), [status text](main/ui/menu.cpp) and the eight-item layout bounds. Keep `assets.h` and `assets.bin` in sync, including offsets, size and the whole-file CRC32. Use a full flash after changing the layout.
4. Route input through the UI task. Send commands to the audio worker and read its status snapshots. Check both languages, held keys, rapid navigation and switching between Bluetooth and local audio.

The display task owns LVGL. For AAC or radio, it switches from a 56-row DMA buffer to a 10-row buffer and lends the original buffer to the decoder. Close the decoder before returning the buffer. Local playback also reuses the Bluetooth cover buffer. Stop the download task before releasing HTTP and HLS state. [DMA handoff](main/board/display.cpp) · [AAC workspace](main/media/aac_arena.cpp)

</details>

## License

The project code is licensed under MIT. Third-party components and fonts retain their respective licenses. [MIT License](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)

## Acknowledgments

Thanks to Braven Chiam for sharing Tab5Spotify and the design behind it. Its use of album colors, track layout and lyrics inspired the M5 Audio Deck player. [Tab5Spotify source](https://github.com/New-Kringster/Tab5Spotify) · [Player design](https://www.chiambucket.com/zh/tab5spotify#player)
