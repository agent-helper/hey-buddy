#pragma once

#include <cstdint>

enum class PassportKey : uint8_t { None, Up, Down, Ok };

inline PassportKey passportKeyForVoltage(int millivolts) {
    // GPIO0 ladder windows from the FoloToy AI Passport BSP.
    if (millivolts < 0 || millivolts >= 1900) return PassportKey::None;
    if (millivolts < 150) return PassportKey::Up;
    if (millivolts < 447) return PassportKey::Down;
    return PassportKey::Ok;
}

class PassportKeys {
public:
    PassportKey sample(uint32_t now, int millivolts) {
        const auto key = passportKeyForVoltage(millivolts);
        if (key != candidate_) {
            candidate_ = key;
            candidateSince_ = now;
        }
        // Reseating a held button may briefly cross another voltage window.
        const uint32_t stableMs = active_ == PassportKey::None ? 40 : 120;
        if (now - candidateSince_ >= stableMs) active_ = candidate_;
        return active_;
    }

private:
    PassportKey candidate_ = PassportKey::None;
    PassportKey active_ = PassportKey::None;
    uint32_t candidateSince_ = 0;
};
