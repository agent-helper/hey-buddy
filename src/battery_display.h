#pragma once
#include <stdint.h>
#include <algorithm>
#include <cmath>

// Display estimate only: median rejects spikes, EMA smooths trends, hysteresis
// prevents adjacent percentages from flickering. Raw voltage remains available.
class BatteryDisplay {
public:
    int value() const { return displayed_; }
    int update(int raw, uint32_t now) {
        if (raw < 0 || raw > 100) {
            if (++invalid_ >= 3) { displayed_ = -1; initialized_ = false; invalid_ = 3; }
            return displayed_;
        }
        invalid_ = 0;
        if (!initialized_) {
            std::fill(samples_, samples_ + 5, raw);
            filtered_ = raw; displayed_ = raw; lastDisplay_ = now;
            initialized_ = true;
            return displayed_;
        }
        samples_[next_] = raw;
        next_ = (next_ + 1) % 5;
        int sorted[5];
        std::copy(samples_, samples_ + 5, sorted);
        std::sort(sorted, sorted + 5);
        filtered_ += (sorted[2] - filtered_) / 8.0f;
        if (now - lastDisplay_ >= 30000) {
            lastDisplay_ = now;
            const int candidate = static_cast<int>(std::round(filtered_));
            if (std::abs(candidate - displayed_) >= 2) displayed_ = candidate;
        }
        return displayed_;
    }
private:
    int samples_[5] = {};
    unsigned next_ = 0;
    int invalid_ = 0, displayed_ = -1;
    float filtered_ = 0;
    uint32_t lastDisplay_ = 0;
    bool initialized_ = false;
};
