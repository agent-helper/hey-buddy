#pragma once

#include <cstdint>

class MenuHold {
public:
    void press(uint32_t now, bool wakeOnly) {
        started_ = now;
        active_ = !wakeOnly;
    }

    bool menu(uint32_t now) {
        if (!active_ || now - started_ < 600) return false;
        cancel();
        return true;
    }

    bool release() {
        const bool shortPress = active_;
        cancel();
        return shortPress;
    }

    void cancel() { active_ = false; }

private:
    uint32_t started_ = 0;
    bool active_ = false;
};
