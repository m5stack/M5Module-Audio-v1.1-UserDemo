# Module Audio V1.1 应用示例 — M5 Audio Deck

[English](README.md) · **简体中文** · [快速开始](#快速开始) · [按键操作](#按键操作) · [网络电台](#网络电台) · [二次开发](#二次开发) · [版本记录](CHANGELOG.md)

![M5 Audio Deck 蓝牙播放器与频谱界面](img/banner.png)

**M5 Audio Deck** 是基于 **Module Audio V1.1** 开发的音频示例，以 **BASIC v2.7** 为主机，集成了八个音频应用。你可以用三颗按键控制手机蓝牙播放、将麦克风输入录到 TF 卡，或用 1 kHz 回环测试检查左右声道。声音从模块的 **J2** 耳机接口输出。

| 开机进入主菜单 | 按 C 选中录音，再按 B 进入 |
| :---: | :---: |
| ![黑胶唱片收起，蓝牙图标移动到主菜单](img/startup.gif) | ![切换菜单图标和主题色，展开语音备忘录](img/open-app.gif) |

图中界面由 BASIC 实机运行采集版固件绘制，从 320 × 240 屏幕逐帧读回。曲目信息、文件名、计时和信号数据使用示例值。GIF 按界面过渡顺序回放，在关键画面延长了停留时间，便于查看按键提示。

## 产品概述

### SKU:M144-V11

**Module Audio v1.1** 是一款音频输入输出扩展模块，内置 **STM32G030F6P6** 微控制器与 **ES8388** 音频编解码器。模块配备两个 3.5mm 音频插座，分别用于立体声 LINE/MIC 输入和立体声耳麦连接。

与 Module Audio 相比，**Module Audio v1.1** 的 LINE/MIC 接口新增**双声道录音**功能，耳机麦克风通道也增设了独立开关。通过 LINE/MIC 接口录音时，可关闭耳机麦克风通道，避免耳机电路干扰录音。

模块支持耳机插入检测和 CTIA/OMTP 耳机线序切换，板载 3 颗可编程 WS2812C RGB 指示灯。通过板载开关可切换 I2S 引脚，以适配不同主控。模块可通过 M5-Bus 与主控堆叠使用，适用于智能语音、交互艺术、教育娱乐、便携录播等应用场景。

## 相关链接

- [Module Audio v1.1 官方文档与数据手册](https://docs.m5stack.com/zh_CN/module/Module_Audio_v1.1)

## 快速开始

### 烧录预编译固件

下载适用于 16 MiB BASIC v2.7 的 [ESP32 全量固件](firmware/M5Stack-Module_Audio_Userdemo-M5_Audio_Deck_V1.0.bin)。在烧录工具中选择 ESP32，将这一个文件写入 **0x000000**。镜像包含引导程序、分区表、应用和界面资源。写入该镜像会清除已保存的偏好设置和蓝牙配对记录。使用当前分区布局的设备如需保留设置，请按下方步骤从源码烧录。

[固件校验与烧录说明](firmware/README.md) · [SHA256SUMS 校验文件](firmware/SHA256SUMS)

### 从源码构建

1. 断电后，将 Module Audio v1.1 堆叠到 BASIC。把耳机接到模块 **J2**，用 USB 数据线连接 BASIC 和电脑。[BASIC v2.7 官方文档](https://docs.m5stack.com/zh_CN/core/Basic_v2.7) · [Module Audio v1.1 官方文档](https://docs.m5stack.com/zh_CN/module/Module_Audio_v1.1)
2. 安装并激活 **ESP-IDF v5.5.4**。目标芯片为 ESP32，Flash 容量 16 MiB。首次配置时，IDF 组件管理器会获取 M5GFX 0.2.17、LVGL 9.4.0 和 ESP Audio Codec 2.5.0。[ESP-IDF 安装指南](https://docs.espressif.com/projects/esp-idf/zh_CN/v5.5.4/esp32/get-started/index.html)
3. 在工程根目录执行以下命令。将 `COM56` 换成实际串口，例如 Linux 下的 `/dev/ttyUSB0`。

~~~sh
idf.py set-target esp32
idf.py -p COM56 flash monitor
~~~

`idf.py set-target esp32` 会把已有配置备份为 `sdkconfig.old`，并根据 `sdkconfig.defaults` 重新生成配置。后续可通过 `idf.py menuconfig` 调整本地设置。构建时会检查目标芯片、Flash 布局、蓝牙功能和字体，并提示时序或内存配置与已测试值的差异。

**首次安装或从 4 MiB 应用分区的开发版升级时，请完整烧录。** `flash` 会编译并写入引导程序、分区表、应用和界面资源。启动日志中应出现 `M5 Audio Deck v1.0.0`、`Verified assets CRC32` 和 `assets=1`。按 **Ctrl+]** 退出串口监视器。

第一次试听时，在蓝牙音箱图标上按 **B**，用手机蓝牙设置连接 **M5 Audio Deck**，随后在手机上播放音乐。蓝牙播放可免插卡使用。录音、本地播放和电台配置需要在 BASIC 中插入 FAT32 格式的 TF 卡。

## 按键操作

屏幕下方的三个按键从左到右依次为 **A、B、C**。短按 **A/C** 切换选项，按 **B** 进入或确认。长按阈值为 **0.8 秒**。底栏会显示当前功能的按键提示。长按 **B** 通常返回上一级，在设置中取消选择，在录音时打开保存确认框。

![主菜单三键位置及短按和长按操作](img/controls-cn.png)

| 主菜单长按 | 设置 | 操作 |
| --- | --- | --- |
| A | 三颗 RGB 灯 | 短按 A/C 切换音频联动、流光渐变、三色常亮或关闭。灯光开启时长按 A/C 调暗或调亮。 |
| B | 界面语言 | 选择英文或简体中文。首次启动默认为英文，歌名、作者、歌词和文件名保留原文。 |
| C | 耳机标准 | 按 A 选择 CTIA 美标，按 C 选择 OMTP 欧标。根据 J2 上的耳麦选择。 |

按 **B** 保存，长按 **B** 取消。设备重启后会恢复已保存的设置。

![灯光设置、界面语言与耳机标准](img/settings-cn.png)

## 八个应用

![蓝牙音箱、语音备忘录、TF 音乐、网络电台、频谱分析、直通监听、信号发生与回环测试](img/overview-cn.png)

| 应用 | 短按 A / C | 短按 B | 补充操作 |
| --- | --- | --- | --- |
| [蓝牙音箱](main/apps/bluetooth/) | 手机支持 AVRCP 时切换上一曲 / 下一曲 | 播放或暂停 | 长按 A 调音量，收到曲目信息后长按 C 切换封面和歌词。 |
| [语音备忘录](main/apps/recorder/) | 增益降低 / 提高 3 dB | 开始、暂停或继续录制 | 待机或暂停时长按 A 选音源，录制后长按 B 打开保存确认框。 |
| [TF 音乐](main/apps/tf_player/) | 移动光标或切歌 | 进入文件夹、播放或暂停 | 长列表中长按 A/C 移动四行。播放时长按 A 调音量，长按 B 回列表。 |
| [网络电台](main/apps/radio/) | 上一台 / 下一台 | 开始或停止 | 长按 A 调音量。 |
| [频谱分析](main/apps/spectrum/) | 切换频谱、波形和电平 | 冻结或恢复 | 长按 A 选音源。 |
| [直通监听](main/apps/monitor/) | 降低 / 提高音量 | 开启或停止监听 | 长按 A 选音源。 |
| [信号发生](main/apps/generator/) | 在 50 Hz 至 10 kHz 之间选择九档频率 | 开启或停止输出 | 长按 A/C 切换正弦波、方波和三角波，幅度为 −24 dBFS。 |
| [回环测试](main/apps/loopback/) | 切换立体声、左声道和右声道 | 启动或停止 2.5 秒测试 | 测试完成后可查看 1 kHz 信号的左右声道电平，单位为 dBFS。 |

### 蓝牙与音频输入

| 播放时长按 A | 录音、频谱或监听界面长按 A |
| :---: | :---: |
| ![展开音量面板，调整后收起并切换到歌词](img/playback.gif) | ![在线路输入、外接麦克风和耳麦麦克风之间切换](img/inputs.gif) |
| 按 A/C 调音量，按 B 关闭。在蓝牙曲目页长按 C 切换歌词。 | 按 A/C 选择音源，按 B 确认。正在录音时先按 B 暂停。 |

- **J1 · TRS** 接线路电平信号时选“线路输入”，接独立麦克风时选“外接麦克风”。
- **J2 · TRRS** 可同时连接耳机输出和耳麦麦克风。先插入四段式耳麦，再选“耳麦麦克风”。从插头尖端到尾部，CTIA 依次为左、右、地、麦克风，OMTP 依次为左、右、麦克风、地。
- **重新配对** 如果手机上已忽略设备，进入蓝牙音箱，等右下角显示“长按:重配”后长按 C。设备会尝试清除上次连接手机的配对记录。显示“可配对”后，在手机上选择 **M5 Audio Deck**。

设备使用经典蓝牙 A2DP/SBC 和 AVRCP。能否控制播放、获取曲目信息及封面取决于手机和播放器。部分播放器支持通过蓝牙元数据发送实时歌词。也可将匹配的 JPEG 封面和带时间戳的 LRC 文件放到卡上。等候封面或缺少封面时显示默认黑胶唱片。

## TF 卡

~~~text
TF 卡根目录
├── RADIO.TXT
├── BT/
│   ├── Audio Deck - Afterglow.jpg
│   └── Audio Deck - Afterglow.lrc
├── Music/
│   ├── Afterglow.mp3
│   └── Night Walk.aac
└── REC0001.WAV
~~~

**录音与回放**　在语音备忘录中按 B 开始录制，长按 B 打开确认框。按 A 取消并保持暂停，按 B 保存，按 C 丢弃。录音以 48 kHz、16 位、立体声 WAV 格式保存在根目录，从 `REC0001.WAV` 开始编号。打开 TF 音乐即可回放。播放时长按 B 回到列表，在子目录中长按 B 返回上一级，在根目录中长按 B 返回主菜单。

**本地播放**　支持 PCM16 WAV、MP3、ADTS 封装的 AAC-LC（`.aac`、`.adts`、`.acc`）以及普通单音轨 AAC-LC M4A。使用 16–48 kHz 单声道或双声道文件。浏览器只缓存四行，滚动时尽量保留下一项预览。

**蓝牙歌曲的配套文件**　在 `BT/` 目录按手机传来的信息命名为 `歌手 - 歌名.jpg` 和 `歌手 - 歌名.lrc`，也可以只用歌名。JPEG 每边最多 1024 像素。歌词请使用 UTF-8 编码的 LRC，时间戳格式如 `[00:12.50]`。文件上限 12 KiB，最多读取 256 个时间点。同步显示需要手机提供播放进度。

## 网络电台

将 `TF.example` 文件夹中的 [RADIO.TXT](TF.example/RADIO.TXT) 复制到 TF 卡根目录。把前两行替换为 2.4 GHz Wi-Fi 名称和密码。用无 BOM 的纯文本保存，每行一个值。开放网络的第二行留空，从第三行开始每行填写一个电台地址。

~~~text
YOUR_2_4_GHZ_WIFI_SSID
YOUR_WIFI_PASSWORD
http://ngcdn001.cnr.cn/live/zgzs/index.m3u8
http://ngcdn002.cnr.cn/live/jjzs/index.m3u8
~~~

进入电台后按 **B** 播放，电台序号按地址排列。支持 HTTP MP3、ADTS AAC 直连流，以及包含媒体序号、使用 MPEG-TS 音频分片的未加密 HTTP HLS 媒体列表。暂不支持 HTTPS、主播放列表、字节范围和分片 MP4。示例电台的可用性取决于网络和地区。

## 常见问题

| 现象 | 处理方法 |
| --- | --- |
| 提示 UI 资源错误或缺少图标 | 完整烧录同一版本的分区表、应用和资源镜像。 |
| 播放无声 | 检查 J2 接线、手机媒体输出设备和应用音量。BASIC 自带扬声器在本示例中已静音。 |
| 耳麦音源报错 | 先把四段式耳麦插入 J2，核对 CTIA/OMTP。独立麦克风使用 J1。 |
| TF 文件播放失败 | 检查实际编码和文件大小。空 WAV 或不支持的 AAC 编码规格会导致播放失败。 |
| 电台离线或读取失败 | 检查 Wi-Fi 名称、密码及 HTTP 地址。直播断流后设备会尝试自动重连一次。持续断网后可按 B 重试或按 A/C 切台。 |

## 二次开发

使用当前分区表时，执行 `idf.py build` 编译。只改应用代码可用 `idf.py -p COM56 app-flash`，单独恢复配套资源可用 `idf.py -p COM56 assets-flash`。应用分区为 6 MiB，起始地址 `0x10000`。资源分区为 9 MiB，起始地址 `0x610000`。[分区表](partitions.csv) · [组件清单](main/idf_component.yml) · [锁定版本](dependencies.lock)

| 模块 | 代码入口 |
| --- | --- |
| 启动和配置 | [主循环](main/main.cpp)、[公共参数](main/deck_config.h)、[引脚和总线](main/board/hardware.h)、[显示时序](main/board/display_config.h) |
| 界面 | [生命周期](main/ui/controller.cpp)、[按键分发](main/ui/input.cpp)、[页面绘制](main/ui/scene.cpp)、[局部刷新](main/ui/local_refresh.cpp) |
| 音频和存储 | [音频工作任务](main/audio/local_audio.cpp)、[媒体接口](main/media/media.h)、[TF 热插拔](main/storage/tf_card.cpp)、[文件路径](main/storage/paths.h) |
| 图像和字库 | [处理版图标](main/assets/icons/)、[默认封面](main/assets/covers/default_cover.png)、[字体源码](main/fonts/)、[资源校验](main/assets/check_assets.py) |

ESP-IDF 直接使用预生成资源。修改八张 326 × 326 RGB 图标或 130 × 130 默认封面后，执行 `python tools/build_assets.py`，再完整烧录工程。只有从一套新原图制作图标时才需要运行 `build_icons.py`。重新生成界面和歌词字库请使用 `build_fonts.py`。[资源生成工具、字体来源及版本](tools/README.md)

<details>
<summary>添加应用与共享内存</summary>

1. 在 [deck.h](main/ui/deck.h) 的 `Count` 前追加页面 ID。切换音频模式重启时会使用页面 ID。菜单顺序在 [context.h](main/ui/context.h) 中单独配置。
2. 在 [main/apps](main/apps/) 下创建应用目录，在 [CMake](main/CMakeLists.txt) 注册源文件，在 [pages.h](main/ui/pages.h) 声明绘制函数并接入页面分发。
3. 更新[菜单名称和图标](main/ui/shared/menu_art.h)、[状态文字](main/ui/menu.cpp)以及八项菜单的布局和索引边界。同步更新 `assets.h` 与 `assets.bin` 的偏移、大小和整个镜像的 CRC32。变更资源布局后完整烧录。
4. UI 任务处理按键，向音频任务发送命令并读取状态快照。检查中英文、长按返回、快速切换以及蓝牙和本地应用往返。

显示任务独占 LVGL。AAC 或网络播放时，显示任务从 56 行 DMA 缓冲切换至 10 行缓冲，将原缓冲借给解码器。关闭解码器后归还缓冲。本地播放还会复用蓝牙封面缓冲。释放 HTTP 和 HLS 状态前需先结束下载任务。[显示缓冲交接](main/board/display.cpp) · [AAC 工作区](main/media/aac_arena.cpp)

</details>

## 许可证

项目代码采用 MIT 许可证。第三方组件和字体沿用各自的许可证。[项目许可证](LICENSE) · [第三方许可声明](THIRD_PARTY_NOTICES.md)

## 鸣谢

感谢 Braven Chiam 分享 Tab5Spotify 项目及设计思路。M5 Audio Deck 的播放界面参考了该项目的封面取色、信息布局和歌词展示方式。[Tab5Spotify 源码](https://github.com/New-Kringster/Tab5Spotify) · [播放器设计介绍](https://www.chiambucket.com/zh/tab5spotify#player)
