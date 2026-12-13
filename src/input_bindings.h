#pragma once

#include <cstdint>

enum class Gesture : uint8_t { Shake, ASingle, ADouble, BSingle, BDouble, None };
enum class InputAction : uint8_t {
    OpenUsage, NextAgent, ExitUsage, None, PreviousAgent,
    NextScreen, PreviousScreen, Back, Confirm, SelectRow, Scroll, Approve, Deny, Skip
};

constexpr uint32_t DefaultBindings = 0x040300;

inline bool validBindings(uint32_t value) {
    if (value > 0xffffff) return false;
    const auto open = value & 0xff;
    const auto next = (value >> 8) & 0xff;
    const auto exit = value >> 16;
    return open < 5 && next < 5 && exit < 5 &&
        open != next && open != exit && next != exit;
}

inline InputAction actionForGesture(uint32_t value, Gesture gesture) {
    for (uint8_t i = 0; i < 3; ++i) {
        if (((value >> (8 * i)) & 0xff) == static_cast<uint8_t>(gesture)) {
            return static_cast<InputAction>(i);
        }
    }
    return InputAction::None;
}
