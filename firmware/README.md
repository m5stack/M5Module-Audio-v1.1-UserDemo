# M5 Audio Deck v1.0.0

**M5Stack BASIC v2.7 · Module Audio v1.1 (M144-V11) · ESP32 · 16 MiB**

[English](#english) · [简体中文](#简体中文) · [BIN](M5Stack-Module_Audio_Userdemo-M5_Audio_Deck_V1.0.bin) · [SHA256SUMS](SHA256SUMS)

## English

**Writing the complete image clears saved preferences and Bluetooth pairings.** To keep those settings on a device with the current partition layout, use the [source build instructions](https://github.com/m5stack/M5Module-Audio-v1.1-UserDemo/blob/v1.0.0/README.md#build-from-source).

1. Extract the ZIP if you downloaded the bundle. Open a terminal in the folder containing the BIN and `SHA256SUMS`. Run the check below for your OS. Continue only if the result is `True` or `OK`.
2. Power off the BASIC, stack the module, plug headphones into **J2** and connect a USB data cable. Close any serial monitor.
3. In an ESP32 flash tool, select **ESP32, DIO, 40 MHz, 16 MB** and write the single BIN at **0x000000**. The image includes the bootloader, partition table, app and UI assets. Alternatively, use the esptool command below with your serial port.
4. After the board restarts, press **B** on Bluetooth. Pair your phone with **M5 Audio Deck** and play a track. For Simplified Chinese, hold **B** on Home, select the language with **A/C** and tap **B** to save.

For Radio, copy `TF.example/RADIO.TXT` to the root of a FAT32 TF card. Edit the copy with your 2.4 GHz network name and password on the first two lines. Insert the card and press **B** in Radio. [App controls and file formats](https://github.com/m5stack/M5Module-Audio-v1.1-UserDemo/blob/v1.0.0/README.md#controls) · [Licenses](https://github.com/m5stack/M5Module-Audio-v1.1-UserDemo/blob/v1.0.0/THIRD_PARTY_NOTICES.md)

## 简体中文

**全量烧录会清除设备偏好设置和蓝牙配对记录。** 使用当前分区布局的设备如需保留设置，请按[源码烧录步骤](https://github.com/m5stack/M5Module-Audio-v1.1-UserDemo/blob/v1.0.0/README_CN.md#从源码构建)操作。

1. 如下载的是 ZIP，请先解压。在 BIN 和 `SHA256SUMS` 所在的目录打开终端，按下方对应系统的命令校验。结果为 `True` 或 `OK` 时再继续。
2. 断电后将模块堆叠到 BASIC，耳机接 **J2**，用 USB 数据线连接电脑。关闭占用串口的监视器。
3. 烧录工具选择 **ESP32、DIO、40 MHz、16 MB**，将单个 BIN 写入 **0x000000**。引导程序、分区表、应用和界面资源均已包含在内。也可使用下方 esptool 命令，将串口号替换为实际端口。
4. 重启后在蓝牙入口按 **B**，手机配对 **M5 Audio Deck** 即可播放。默认界面为英文，在主菜单长按 **B**，用 **A/C** 选择简体中文，短按 **B** 保存。

使用网络电台时，将 `TF.example/RADIO.TXT` 复制到 FAT32 格式的 TF 卡根目录，在卡上的副本前两行分别填写 2.4 GHz Wi-Fi 名称和密码。插卡后进入电台，按 **B** 开始播放。[按键操作与格式支持](https://github.com/m5stack/M5Module-Audio-v1.1-UserDemo/blob/v1.0.0/README_CN.md#按键操作) · [许可与鸣谢](https://github.com/m5stack/M5Module-Audio-v1.1-UserDemo/blob/v1.0.0/THIRD_PARTY_NOTICES.md)

## SHA-256

The first line of `SHA256SUMS` identifies the BIN. The release page also provides a second line for the ZIP. To verify the ZIP before extraction, use its filename and replace `-TotalCount 1` with `-Tail 1` in PowerShell, or replace `head -n 1` with `tail -n 1` on Linux and macOS.

`SHA256SUMS` 的第一行对应 BIN，发布页单独下载的校验文件还在第二行列出 ZIP。解压前校验 ZIP 时，PowerShell 命令中的文件名改用 ZIP 文件名并将 `-TotalCount 1` 改为 `-Tail 1`，Linux 和 macOS 将 `head -n 1` 改为 `tail -n 1`。

Windows PowerShell

~~~powershell
$bin = 'M5Stack-Module_Audio_Userdemo-M5_Audio_Deck_V1.0.bin'
$expected = ((Get-Content -LiteralPath SHA256SUMS -TotalCount 1) -split ' ')[0]
(Get-FileHash -Algorithm SHA256 -LiteralPath $bin).Hash -eq $expected
~~~

Linux

~~~sh
head -n 1 SHA256SUMS | sha256sum -c -
~~~

macOS

~~~sh
head -n 1 SHA256SUMS | shasum -a 256 -c -
~~~

## esptool 4.x

Windows · `COM56` / Linux · `/dev/ttyUSB0` / macOS · `/dev/cu.usbserial-…`

~~~sh
python -m pip install "esptool>=4.8,<5"
python -m esptool --chip esp32 --port COM56 --baud 460800 write_flash --flash_mode dio --flash_freq 40m --flash_size 16MB 0x000000 M5Stack-Module_Audio_Userdemo-M5_Audio_Deck_V1.0.bin
~~~

Serial monitor / 串口监视器 · **115200 baud** · `App version: v1.0.0` · `Verified assets CRC32 7a005f96` · `assets=1`
