# Hey Buddy

Hey Buddy 是基于 ESP32 的桌面 Agent 伴侣。通过 BLE 连接 Meerkat Desktop 后，你可以在设备上完成以下操作。

- 通过猫咪动画查看 Agent 的任务状态。
- 批准或拒绝请求，回答选择题。
- 查看 Codex 和 Claude 的剩余配额与重置时间，以及 Antigravity（agy）各模型组的剩余额度。

日常使用时，设备通过 BLE 连接 Meerkat Desktop。桌面端将审批决定和答案转发给运行 Agent 的 Meerkat Host。

本仓库包含 ESP32 固件、板级驱动和 BLE 测试客户端。没有安装 Meerkat Desktop 时，可以用测试客户端[模拟一次审批](#验证首次连接)。没有开发板也可以[运行本机测试](CONTRIBUTING.md#验证改动)。

## 选择固件

| 设备 | PlatformIO 环境 | 交互 |
| --- | --- | --- |
| M5Stack StickS3 (K150) | `m5stack-sticks3` | 竖屏、实体按键 |
| Waveshare ESP32-S3-Touch-AMOLED-2.16 | `waveshare-amoled-216` | 480 × 480 触屏、实体按键 |
| FoloToy AI Passport（8 MB ESP32-C3） | `folotoy-ai-passport` | 240 × 320 竖屏、A / B / Menu 三键 |

## 构建与烧录

安装 Git 和 uv，然后在终端运行以下命令。已有 PlatformIO Core 6.2.0 的开发者可以直接使用 `pio`。

```sh
git clone https://github.com/agent-helper/hey-buddy.git
cd hey-buddy
uv tool install --python 3.14.3 'platformio==6.2.0'
pio run -e m5stack-sticks3
```

若终端找不到 `pio`，运行 `uv tool update-shell` 后重新打开终端。示例使用 StickS3。为其他设备构建时，将环境名替换为表中对应的值。首次构建需要下载工具链和板级库。构建成功后可以在 `.pio/build/<环境名>/firmware.bin` 找到固件。

**AI Passport 烧录前请核对分区。** 此目标只更新位于 `0x10000` 的 factory app，依赖设备已有的 bootloader 和足够大的应用分区。各板卡的下载模式和 AI Passport 的布局要求见[设备使用指南](docs/devices.md)。

用 USB 数据线连接设备，通过第一条命令找出端口，再将后两条命令中的 `PORT` 换成实际端口名。

```sh
pio device list
pio run -e m5stack-sticks3 -t upload --upload-port PORT
pio device monitor --port PORT --baud 115200
```

## 验证首次连接

在 Meerkat Desktop 的 **设置 → Hey Buddy** 中选择设备，按系统提示输入设备屏幕上的六位配对码。若设备已绑定另一台电脑，在设备上选择 **Menu → Bluetooth → Pair new computer**，再从目标电脑连接。

也可以用带蓝牙的电脑直接模拟一次审批。先断开占用设备的客户端，在仓库根目录运行以下命令。

```sh
uv sync --locked
uv run --locked python tools/send_text.py '允许执行此操作？'
```

设备显示问题后，短按 A 批准或 B 拒绝。终端会打印设备返回的决定，屏幕随后显示确认结果。附近有多台 Buddy 时，用 `--device 'Hey Buddy-xxxx'` 指定屏幕上的设备名。

## 文档

- [设备使用指南](docs/devices.md)涵盖各板卡的刷机要求、输入、配对、息屏和用量页。
- [BLE v1 协议](docs/meerkat-ble-v1.md)说明 GATT、握手、消息格式及审批往返，供客户端开发者使用。
- [贡献指南](CONTRIBUTING.md)介绍源码结构、本机测试和三板构建。
- [StickS3 原型记录](docs/sticks3-prototype.md)和[音频诊断](docs/sticks3-audio-diagnostics.md)保留了早期硬件验证结果。

## 许可与致谢

本项目原创代码采用 [MIT License](LICENSE)。第三方依赖和素材保留各自的许可。

猫咪动画改编自 claude-desktop-buddy，详见[来源及移植范围](third_party/claude-desktop-buddy/README.md)和[上游许可证](third_party/claude-desktop-buddy/LICENSE)。

各产品名称、商标及品牌图标归各自权利人所有。

如发现安全问题，请按[安全报告指南](SECURITY.md)私下联系维护者。
