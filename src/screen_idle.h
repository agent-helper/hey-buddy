#pragma once

#include <cstdint>

class ScreenIdle {
public:
    bool activity(uint32_t now) {
        lastActivity_ = now;
        const bool woke = blanked_;
        blanked_ = false;
        return woke;
    }

    bool shouldBlank(uint32_t now, bool keepAwake) const {
        return !blanked_ && !keepAwake && now - lastActivity_ >= 30000;
    }

    void blank() { blanked_ = true; }
    bool blanked() const { return blanked_; }

private:
    uint32_t lastActivity_ = 0;
    bool blanked_ = false;
};
