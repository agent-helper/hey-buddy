# 动画来源

上游为 Anthropic 的 [claude-desktop-buddy（移植所用提交）](https://github.com/anthropics/claude-desktop-buddy/tree/a280c6421931431ba6905aee9d2b50b2bfd8c103)。

- `src/buddies/cat.cpp` → `src/pet/buddies/cat.cpp`
- `src/buddy_common.h` → `src/pet/buddy_common.h`
- `src/buddy.cpp` 的共用绘图函数 → `src/pet/buddy.cpp`

适配：使用 M5Unified/M5GFX 替换 M5StickCPlus/TFT_eSPI，增加独立画布、定时刷新和 BLE 消息状态映射。
只复用猫咪字符动画，未复制其他宠物或 Bufo GIF。上游 LICENSE 原样保留于本目录。
