# Changelog

## v1.0.0 (2026-12-26)

Initial M5 Audio Deck firmware for M5Stack BASIC v2.7 and Module Audio v1.1, built with ESP-IDF v5.5.4.

- Receive stereo Bluetooth audio with AVRCP controls, reconnect and manual pairing. Display track metadata, artwork and lyrics when available.
- Record WAV audio, browse a removable TF card and play WAV, MP3, ADTS AAC and supported AAC-LC M4A files.
- Stream HTTP radio and supported MPEG-TS HLS playlists using the TF card configuration.
- Inspect spectra, monitor inputs, generate test tones and measure a 1 kHz stereo loopback signal.
- Select line input, external microphone or headset microphone, configure CTIA or OMTP and control three RGB LEDs.
- Switch between English and Simplified Chinese using the three-button interface.

### Installation

Write the [complete image](firmware/README.md) at `0x000000` for a fresh installation. This resets preferences and Bluetooth pairings. To keep settings on the current partition layout, build from source and use `idf.py flash`. The 16 MiB layout reserves 6 MiB for the application and 9 MiB for artwork and fonts. The firmware verifies the asset CRC32 on cold boot.
