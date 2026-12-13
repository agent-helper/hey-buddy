#pragma once
#include <stdint.h>
#include <string.h>

using StateFn = void (*)(uint32_t);
struct Species {
    const char* name;
    uint16_t bodyColor;
    StateFn states[7];
};
enum PetState : uint8_t { Sleep, Idle, Busy, Attention, Celebrate, Dizzy, Heart };

inline PetState buddySnapshotAnimation(const char* state) {
    if (strcmp(state, "idle") == 0) return PetState::Idle;
    if (strcmp(state, "running") == 0) return PetState::Busy;
    if (strcmp(state, "waiting_approval") == 0 || strcmp(state, "waiting_question") == 0) return PetState::Attention;
    if (strcmp(state, "completed") == 0) return PetState::Celebrate;
    return PetState::Sleep;
}

inline bool buddySnapshotWakesScreen(PetState animation, bool wakeRequested) {
    return animation == PetState::Attention || animation == PetState::Celebrate ||
           (animation == PetState::Busy && wakeRequested);
}

namespace m5gfx { class M5Canvas; }
bool buddyInit();
void buddyTick(uint8_t state);
void buddyDraw(uint8_t state, m5gfx::M5Canvas* frame = nullptr);
