#pragma once

// Use the same mount point for FatFs, directory traversal and companion files.
#define DECK_TF_ROOT "/tf"
namespace storage {
inline constexpr char companion_dir[]     = DECK_TF_ROOT "/BT/";
inline constexpr char radio_config[]      = DECK_TF_ROOT "/RADIO.TXT";
inline constexpr char recording_pattern[] = DECK_TF_ROOT "/REC%04d.WAV";
}  // namespace storage
