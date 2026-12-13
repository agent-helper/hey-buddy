# 参与 Hey Buddy 开发

从仓库根目录运行以下命令。编译固件需要 PlatformIO，运行本机测试需要 Python 3 和支持 C++17 的 C++ 编译器。只有连接真实 BLE 设备时才需要安装测试客户端的 bleak 依赖。[安装与首次连接](README.md)

## 在哪里修改

| 路径 | 职责 |
| --- | --- |
| `src/main.cpp` | Arduino 入口、BLE 连接生命周期、页面切换和绘制 |
| `src/text_receiver.h`、`src/ble_message.cpp` | 输入分帧、JSON 字段读取和题组校验 |
| `src/question_form.h`、`src/input_bindings.h`、`src/usage.h` | 答题状态、输入映射、用量数据和页面逻辑 |
| `src/boards/`、`src/device_services.cpp` | 板级显示、输入、声音及设备设置 |
| `src/pet/` | 猫咪动画、共用画布和绘图函数 |
| `platformio.ini`、`partitions/` | 板卡构建参数、烧录方式和分区 |
| `tests/`、`tools/` | 本机 C++ 测试、测试运行器、BLE 模拟客户端和编译数据库工具 |

## 验证改动

运行本机测试无需开发板。脚本会分别编译和执行每个 `tests/test_*.cpp`，并在退出时清理临时产物。可用环境变量 `CXX` 指定编译器的可执行文件。

```sh
python3 tools/test_host.py
pio run -e m5stack-sticks3 -e waveshare-amoled-216 -e folotoy-ai-passport
```

使用 clangd 开发 StickS3 时，运行 `pio run -e m5stack-sticks3 -t compiledb` 生成本机的编译数据库。修改 BLE 消息时，同步更新[协议说明](docs/meerkat-ble-v1.md)，并用 `tools/send_text.py` 在设备上核对返回的决定。加上 `--questions` 可测试整组答题。

修改 AI Passport 的 Usage 绘制时，保留 LCD 当前画面，在离屏 sprite 中合成整帧或完整区块后再推送。实机检查打开用量页、BLE 用量更新、倒计时、切换 Agent、返回主页和审批打断时的画面连续性。[显示约束](AGENTS.md)

## 提交问题或改动

报告问题时，请提供板卡型号、固件提交、复现步骤和实际结果。提交改动时，请注明受影响的板卡、运行过的测试，以及哪些行为经过实机验证。涉及外部代码或素材时，请随改动附上来源和许可声明。

安全问题请参阅[私密报告流程](SECURITY.md)。提交普通 Issue 前也请检查截图和串口日志，移除配对码、设备标识及真实审批内容。

## 公开发布前检查

- [ ] 确认 Git 历史中的作者邮箱可以公开，检查历史提交、分支、标签和发布附件中是否有凭据或私人数据。
- [ ] 核对发布包中的 MIT 声明、[动画上游许可](third_party/claude-desktop-buddy/LICENSE)及所用库和品牌素材的再分发要求。
- [ ] 在 GitHub 开启私密漏洞报告并验证入口。
- [ ] 从干净检出运行本机测试和三板构建，确认所有新增头文件均已纳入版本控制。记录实际使用的 M5Unified 和 M5PM1 提交，当前配置跟随上游 Git 分支。
- [ ] 在目标硬件验证首次配对、审批、答题、用量刷新及解绑，注明未覆盖的板卡和已知限制。
