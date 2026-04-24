# ESP32-C3 英语单词学习设备

基于 ESP32-C3 SuperMini 的便携式英语单词学习设备，通过 TFT 显示屏显示单词及中文释义，配合 MAX98357A 功放模块播放单词发音。

## 功能特点

- **单词显示**: 240x280 TFT 屏幕显示英文单词（大字体）
- **中文释义**: 按键后显示对应中文翻译
- **音频播放**: 通过 MAX98357A 播放单词标准发音
- **单词切换**: 按键循环切换单词库（20 个单词）
- **可自定义**: 支持自定义单词列表和音频文件

## 硬件清单

| 序号 | 名称 | 规格 |
|------|------|------|
| 1 | ESP32-C3 SuperMini | RISC-V 160MHz |
| 2 | ST7789 TFT 屏幕 | 1.6寸 240x280 |
| 3 | MAX98357A 功放模块 | I2S 3W |
| 4 | 扬声器 | 4Ω 3W |
| 5 | 按键模块 | 轻触开关 |

## 快速开始

### 环境要求

- PlatformIO
- Python 3.8+
- ffmpeg

### 编译与烧录

```bash
# 编译固件
pio run

# 烧录固件
pio run --target upload

# 上传音频文件
pio run --target uploadfs
```

### 自定义单词列表

1. 编辑 `data/wordlist.json` 文件
2. 生成音频文件：`python generate_audio.py`
3. 上传到设备：`pio run --target uploadfs`

## 文档

- [设计文档](docs/设计文档.md) - 完整的设计方案和技术细节
- [引脚与功能说明](docs/引脚与功能说明.md) - 硬件配置和驱动说明

## 许可证

Apache License 2.0
