#pragma once

namespace WaveshareLayout {
constexpr int Width = 480;
constexpr int Height = 480;
// Keep content inside the panel's rounded corners. CO5300 transfers use
// even origins and dimensions.
constexpr int SideInset = 40;
constexpr int BottomInset = 40;
constexpr int ContentWidth = Width - 2 * SideInset;
constexpr int StatusY = 16;
constexpr int StatusHeight = 48;
constexpr int PetY = StatusY + StatusHeight;
constexpr int TextY = 218;
constexpr int PageIndicatorY = Height - BottomInset - 24;
constexpr int TextHeight = PageIndicatorY - 10 - TextY;
constexpr int BottomSwipeStart = Height - 60;

struct TouchRect {
    int x, y, width, height;

    constexpr bool contains(int px, int py) const {
        return px >= x && px < x + width && py >= y && py < y + height;
    }
};

constexpr int SettingsRowHeight = 46;
constexpr int SettingsButtonWidth = 136;
constexpr int SettingsTitleHeight = 60;
constexpr int SettingsContentY = StatusY + SettingsTitleHeight + 8;
constexpr int SettingsContentBottom = BottomSwipeStart - 4;
constexpr int MenuRowCount = 5, VolumeRowCount = 3, BluetoothRowCount = 3, BluetoothResetRowCount = 2;
constexpr TouchRect SettingsContent{SideInset, SettingsContentY,
                                    ContentWidth, SettingsContentBottom - SettingsContentY};
constexpr TouchRect BackButton{SideInset, StatusY, SettingsButtonWidth, SettingsTitleHeight};
constexpr TouchRect ConfirmButton{Width - SideInset - SettingsButtonWidth, StatusY,
                                  SettingsButtonWidth, SettingsTitleHeight};
constexpr TouchRect ApproveButton{SideInset, BottomSwipeStart - 60, SettingsButtonWidth, 60};
constexpr TouchRect DenyButton{ConfirmButton.x, ApproveButton.y, SettingsButtonWidth, 60};

constexpr TouchRect SkipButton{ApproveButton.x + ApproveButton.width + 8, ApproveButton.y,
                               DenyButton.x - (ApproveButton.x + ApproveButton.width) - 16, 60};

constexpr int settingsScrollLimit(int contentHeight) {
    return contentHeight > SettingsContent.height ? contentHeight - SettingsContent.height : 0;
}
}
