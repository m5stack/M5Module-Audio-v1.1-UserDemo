#pragma once
#include <cstdio>
#include <cstring>

// Only UI-owned strings pass through this catalog. Song metadata, lyrics,
// station names and filesystem entries are passed directly to the renderer.
namespace ui_language {
inline bool english = true;
inline const char *pick(const char *zh, const char *en)
{
    return english ? en : zh;
}

struct Label {
    const char *zh, *en;
    const char *get() const
    {
        return pick(zh, en);
    }
};
inline constexpr Label waves[]    = {{"正弦波", "Sine"}, {"方波", "Square"}, {"三角波", "Triangle"}};
inline constexpr Label channels[] = {{"立体声", "Stereo"}, {"左声道", "Left"}, {"右声道", "Right"}};
inline constexpr Label modes[]    = {
    {"音频联动", "Audio sync"}, {"流光渐变", "Color flow"}, {"三色常亮", "Solid RGB"}, {"关闭灯光", "Lights off"}};
inline constexpr Label sources[] = {{"线路输入", "Line in"}, {"外接麦克风", "Line mic"}, {"耳麦麦克风", "Headset mic"}};

inline const char *message(const char *status)
{
    if (english || !status[0]) return status;
    static constexpr Label messages[] = {
        {"文件夹 · 3 项", "Folder · 3 items"},
        {"文本 · 1 KB", "Text · 1 KB"},
        {"TF 卡写入失败", "TF write failed"},
        {"空闲", "Idle"},
        {"音频芯片错误", "Codec error"},
        {"请插入 FAT32 TF 卡", "Insert FAT32 TF card"},
        {"TF 卡 RADIO.TXT · 按 B 开始", "TF: RADIO.TXT  /  B to start"},
        {"1 kHz · 按 B 测试", "1 kHz   /   B to test"},
        {"就绪", "Ready"},
        {"已暂停", "Paused"},
        {"已保存", "Saved"},
        {"已丢弃", "Discarded"},
        {"录音中", "REC"},
        {"ADC 错误", "ADC error"},
        {"已停止", "Stopped"},
        {"正在连接…", "Connecting..."},
        {"正在测量 1 kHz", "Measuring 1 kHz"},
        {"按 B 测试", "B to test"},
        {"读取或格式错误", "Read / format error"},
        {"音频流或格式错误", "Stream / format error"},
        {"音频缓冲区不足", "Audio buffer failed"},
        {"需要 AAC-LC 音频", "Need AAC-LC audio"},
        {"电台读取失败", "Station read failed"},
        {"播放结束", "End"},
        {"采样率错误", "Rate error"},
        {"ADC 超时", "ADC timeout"},
        {"I2S 写入失败", "I2S write error"},
        {"请检查 ES8388", "Check ES8388"},
        {"录音缓冲区不足", "Record buffer failed"},
        {"无法创建 WAV 文件", "Cannot create WAV"},
        {"TF 卡不可用", "TF unavailable"},
        {"文件夹为空", "Empty folder"},
        {"文件夹", "Folder"},
        {"读取错误", "Read error"},
        {"路径过长", "Path too long"},
        {"无法打开文件", "Cannot open file"},
        {"需要 PCM16 WAV 16–48 kHz", "Need PCM16 WAV 16-48k"},
        {"ID3 读取失败", "ID3 read failed"},
        {"可预览 WAV / MP3 / AAC / M4A", "Preview: WAV / MP3 / AAC / M4A"},
        {"未找到 RADIO.TXT", "Missing RADIO.TXT"},
        {"需要 HTTP 地址", "Need HTTP URL"},
        {"请检查 2.4 GHz Wi-Fi", "Check 2.4 GHz Wi-Fi"},
        {"电台离线", "Station offline"},
        {"请检查直播流地址", "Check direct stream URL"},
        {"直播中 / MP3", "LIVE  /  MP3"},
        {"直播中 / AAC", "LIVE  /  AAC"},
        {"直播中 / HLS · AAC", "LIVE  /  HLS · AAC"},
        {"直播中 / HLS · MP3", "LIVE  /  HLS · MP3"},
        {"HLS 格式错误", "Unsupported HLS"},
    };
    if (!strncmp(status, "File   /   ", 11)) {
        static char file_size[48];
        snprintf(file_size, sizeof(file_size), "文件 · %.32s", status + 11);
        return file_size;
    }
    for (const auto &msg : messages)
        if (!strcmp(status, msg.en)) return msg.zh;
    return status;
}
}  // namespace ui_language
