# 设备使用指南

## 支持的硬件

| 设备 | 屏幕与操作 |
| --- | --- |
| M5Stack StickS3 (K150) | 竖屏、实体按键 |
| Waveshare ESP32-S3-Touch-AMOLED-2.16 | 480 × 480 AMOLED 触屏、实体按键 |
| FoloToy AI Passport | 240 × 320 竖屏、A / B / Menu 三键 |

各设备共享 Meerkat BLE v1 和业务状态逻辑，使用各自的固件目标、板级驱动、屏幕布局和输入。BLE 用于日常连接，USB 用于刷机与调试。

固件在 BLE 握手中上报编译目标对应的官方型号。Meerkat 的 **设置 → Hey Buddy** 按型号显示设备图和按键。用已有目标自行编译时会自动继承型号。适配其他硬件时，可在自定义 PlatformIO 环境的 `build_flags` 添加 `-D BUDDY_DEVICE_MODEL='"Example Labs Buddy X1"'`，将型号设为 1–64 个可打印 UTF-8 字节。

硬件资料：[StickS3 官方文档](https://docs.m5stack.com/en/core/StickS3)、[Waveshare 官方文档](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.16)、[FoloToy AI Passport BSP](https://github.com/FoloToy/ai-passport/tree/main/components/bsp)。

## M5Stack StickS3 (K150)

按[快速开始](../README.md)构建并上传。如果串口未自动进入下载模式，连接 USB 后长按电源键，直到绿灯闪烁再松开。重新运行 `pio device list` 确认端口后上传。烧录校验通过后，若屏幕未回到主页且未出现 BLE 广播，可重新上电。

## Waveshare ESP32-S3-Touch-AMOLED-2.16

该固件目标使用 16 MB Flash 和 8 MB PSRAM，适配 480 × 480 AMOLED、CST92xx 触控、实体按键、AXP2101 电量与充电状态、QMI8658 摇动检测及 ES8311 提示音。猫咪、审批、配对码和 Agent 用量共用现有 Hey Buddy 功能。板级引脚和初始化参考 [Waveshare 官方示例](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/tree/main/examples/arduino)。显示方向和按键引脚也对照了 [Claude Desktop Buddy ESP32](https://github.com/vthinkxie/claude-desktop-buddy-esp32) 和 [VibePulse](https://github.com/niclasvestlund-YT/vibepulse) 的 2.16 实现。

```bash
pio run -e waveshare-amoled-216
pio device list
pio run -e waveshare-amoled-216 -t upload --upload-port /dev/cu.usbmodemXXXX
```

需要手动进入下载模式时，连接 USB，按住 BOOT 并复位或重新上电，松开 BOOT 后重新列举串口。若写入校验通过后板卡仍显示 `waiting for download`，松开 BOOT 后复位或重新上电。板卡下载模式见 [Waveshare 刷机说明](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.16/Firmware-Flashing)。

Waveshare 使用 A、B 和 PWR。左右滑动可在主页和可用的 Agent 用量页间轮转，底部圆点标出当前页。两个 Agent 都不可用时，主页后只保留一张用量不可用提示页。从用量页底部向上滑可回到主页，收到新审批时显示审批画面。

长按 A 打开全屏设置，在主菜单再长按 A 可退出。轻触条目选中，再点同一行或顶栏 **Confirm** 执行。音量页的 **Volume +** 和 **Volume −** 每点一次就调整 10%。顶栏 **Back** 返回上一层，从底边向上滑退出设置。超出一屏的内容可在内容区上下拖动，电量只显示。审批也可用屏幕上的 **Approve** 和 **Deny** 操作。

2026-11-18 实机验证通过 USB 烧录及写入校验、自动复位、配对码显示、Meerkat BLE v1 认证和握手、重启后复用配对、实体 KEY2/KEY3 的审批回传及提示音。电池供电、充电状态和摇动手势仍待实机验证。

## FoloToy AI Passport

`folotoy-ai-passport` 面向 8 MB Flash 的 ESP32-C3 版本。ST7789P3 通过 ESP-IDF SPI 驱动并分区绘制，复用 Hey Buddy 的猫咪动画、Meerkat BLE v1 配对和审批、Agent 用量以及 ES8311 提示音。CW2017 通过设备已有的电池 profile 读取电量。USB 供电与充电标识在此板上不可用，屏幕遵循 30 秒空闲熄屏规则，配对期间保持点亮。硬件细节见 [FoloToy 硬件开发指南](https://github.com/FoloToy/ai-passport/blob/main/docs/hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.md)。

AI Passport 右侧从上到下是 **A**、**B**、**Menu**。单击 Menu 打开设置，在设置内再单击 Menu 直接回主页。独立的 **PWR** 直接控制设备供电，由硬件处理。

AI Passport 用量页采用环形显示。有每周配额时显示 7 天剩余额度，否则显示 5 小时剩余额度。已提供的重置时间显示在圆环下方。

```bash
pio run -e folotoy-ai-passport
pio device list
pio run -e folotoy-ai-passport -t upload --upload-port /dev/cu.usbmodemXXXX
```

上传会把 `.pio/build/folotoy-ai-passport/firmware.bin` 写到 `0x10000`。适用条件是设备的 bootloader 从该地址启动 factory app，且该分区能容纳镜像。首次刷入前核对设备现有分区布局。对空白开发板，可使用构建生成的 `bootloader.bin` 和 `partitions.bin`，分别写入 `0x0` 和 `0x8000`，再上传 app。

2026-11-18 在 8 MB ESP32-C3 实机确认 factory app 分区为 `0x10000`、3 MiB。仅写入 app，写入校验通过。已验证 BLE 认证、Meerkat BLE v1 握手、重启后复用配对、OK / DOWN 的批准与拒绝回包，以及 UP 打开与关闭用量页的回包。

## 操作与息屏

- A 轮转主页和可用的 Agent 用量页，B 在主页滚动消息，在 Usage 内切换 Agent。没有可用 Agent 时显示一张不可用提示页。
- StickS3 和 Waveshare 长按 A 打开 Menu。AI Passport 单击 Menu 打开设置，在设置内单击 Menu 回主页。
- 菜单内 A 选择下一项，B 确认。菜单依次显示 Bluetooth、Volume、Key sound、Notify sound、About 和电量，StickS3 和 AI Passport 还会在电量前显示 Back。Volume 显示当前百分比，进入后可选 Volume +、Volume − 或 Exit。音量每档 10%，初始默认 50%。Waveshare 通过顶栏 Back 返回主菜单，StickS3 和 AI Passport 通过列表里的 Back 返回。Exit 回主页。电量只显示。按键音与通知音默认开启，共用桌面端设置的设备音量。蓝牙关闭会停止广播并断开当前连接。声音和蓝牙设置重启后保留。
- **Menu → Bluetooth** 打开蓝牙设置，可以切换开关。与 Meerkat 完成连接后，可通过 **Clear pairings → Clear & restart** 同步清除配对。Meerkat 回复后移除自己的设备记录，Buddy 收到回复后清除设备上的全部配对并重启。
- 审批页 A 批准、B 拒绝。通过 **Menu → Bluetooth → Pair new computer** 打开限时配对窗口。

30 秒无交互后自动息屏，BLE 继续运行。StickS3 关闭 LCD 所在的 L3B 电源轨，唤醒时重新初始化面板并完整绘制后点亮背光。配对和待审批时屏幕保持点亮。任意可读功能键第一次按下只唤醒。StickS3 和 Waveshare 短按 PWR 可手动息屏或唤醒。StickS3 双击 PWR 关机，长按进入下载模式。Waveshare 长按 PWR 约 4 秒关机。

支持 IMU 的机型在 Normal 页稳定面朝下时降低亮度、暂停动画，翻回时恢复亮度和动画。

## 电量与 BLE 音量

顶部显示蓝牙和电池图标。电池填充表示剩余电量，低于 20% 变红，充电时显示闪电。蓝牙青色表示已认证、橙色表示已连接待认证、灰色表示未连接。

电量每 5 秒采样，使用 5 点中值和 EMA 滤波。连续 3 次读取失败显示灰色电池轮廓。

在 macOS Meerkat 的 **设置 → Hey Buddy** 配对并连接后，可查看设备音量并以 5 个百分点为步长调整。音量接受 0–100 的整数，0 为静音，默认 50%。更新成功后，设备立即应用音量并在重启时加载保存值。BLE 消息见 [Meerkat BLE v1](meerkat-ble-v1.md)。

升级时，有旧 REST token 的设备会尝试重置 Wi-Fi 持久设置并删除该 token，保留已有音量和 BLE 配对。

## 配对管理

- **切换电脑**：打开蓝牙后，选择设备上的 **Menu → Bluetooth → Pair new computer**，设备断开当前电脑并开启 60 秒配对窗口。请在目标电脑的 Meerkat **设置 → Hey Buddy** 中扫描并选中设备，首次配对时输入屏幕上的六位码。窗口内拒绝当前电脑自动重连。目标电脑认证成功后成为当前电脑，旧配对保留。短按 B 取消或等待超时，原电脑即可重连。
- **清除配对**：进入 **Menu → Bluetooth → Clear pairings** 并选择 **Clear & restart**。设备清除全部 BLE 配对和当前电脑，生成新的 BLE 身份后重启。下次连接需要重新配对。
- **停止自动连接**：Meerkat 断开本应用会话并忘记自动连接目标。系统蓝牙配对由 macOS 管理。

## 用量显示

用量取自 Meerkat 首个在线 Host（本机 Host 优先）。A 依次切换主页和可用的 Codex、Claude、Antigravity 用量页。所有 Agent 都不可用时只保留一张提示页。用量页内可按 B 切换 Agent。

Antigravity 在单页上按模型组显示横向额度条。每条的填充长度表示该窗口的剩余百分比，5h 和 7d 分别代表 5 小时和 7 天窗口。有重置时间的窗口同时显示 Reset 倒计时，到期显示 now。

Codex 和 Claude 显示实际存在的 5 小时和 7 天配额及重置倒计时。StickS3 和 Waveshare 用 Logo 和名称标识 Agent，单窗口显示大字剩余百分比，多窗口分行显示进度条。Codex 使用浅蓝色，Claude 使用珊瑚色，Antigravity 使用绿色。AI Passport 用圆环显示 Codex 和 Claude 的剩余额度。Meerkat **设置 → Hey Buddy** 提供当前按键说明。

## Buddy 审批与答题

升级 Buddy 和 Meerkat Desktop 后，审批时短按 A 通过、短按 B 拒绝，长按 B 跳过。AI Passport 上 A、B 分别对应上、下键，Waveshare 也可点屏幕上的 Skip。

答题时，AI Passport 用上下键移动、OK 选择。StickS3 和 Waveshare 用 A 浏览、B 选择，Waveshare 也支持触屏 Next / Select。单选题选择一项，多选题可逐项勾选或取消。完成一题后选 Next question，最后选 Review answers 逐题核对或返回修改，再选 Submit all answers 一次提交。选 Skip 或需要打字的 Other 时，整组留给客户端。只支持文字输入的题组会直接提示到客户端处理。
