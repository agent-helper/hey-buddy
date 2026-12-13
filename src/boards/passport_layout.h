#pragma once

namespace PassportLayout {
constexpr int Width = 240;
constexpr int Height = 320;
constexpr int SideInset = 16;
constexpr int BottomInset = 20;
constexpr int ContentWidth = Width - 2 * SideInset;
constexpr int StatusY = 16;
constexpr int StatusHeight = 20;
constexpr int PetY = 52;
constexpr int PetWidth = 168;
constexpr int PetHeight = 104;
constexpr int TextY = PetY + PetHeight + 20;
constexpr int FooterY = 288;
constexpr int FooterHeight = 12;
constexpr int UsageCenterY = 150;
constexpr int UsageOuterRadius = 80;
constexpr int UsageInnerRadius = 70;
constexpr int UsageResetY = 236;
constexpr int UsageDotsY = 268;
constexpr int UsageHintY = 284;
}
