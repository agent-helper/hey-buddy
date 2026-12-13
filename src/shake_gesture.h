#pragma once

#include <cmath>
#include <cstdint>

class ShakeGesture {
public:
    bool sample(uint32_t now, float x, float y, float z) {
        const float values[] = {x, y, z};
        int axis = 0;
        for (int i = 1; i < 3; ++i) {
            if (std::fabs(values[i]) > std::fabs(values[axis])) axis = i;
        }
        if (std::fabs(values[axis]) < 1.6f) return false;
        if (triggered_ && now - lastTrigger_ < 1500) return false;
        const int direction = values[axis] > 0 ? 1 : -1;
        const uint32_t elapsed = now - peakAt_;
        if (axis == peakAxis_ && direction != peakDirection_ && elapsed <= 400) {
            if (elapsed < 40) return false;
            peakAxis_ = -1;
            triggered_ = true;
            lastTrigger_ = now;
            return true;
        }
        if (axis == peakAxis_ && elapsed <= 400) return false;
        peakAxis_ = axis;
        peakDirection_ = direction;
        peakAt_ = now;
        return false;
    }

private:
    int peakAxis_ = -1;
    int peakDirection_ = 0;
    uint32_t peakAt_ = 0;
    uint32_t lastTrigger_ = 0;
    bool triggered_ = false;
};
