#pragma once
#include <cstddef>

// A bounded newline frame, independent of BLE packet boundaries.
template <size_t BufferSize>
class LineReceiver {
public:
    static constexpr size_t Capacity = BufferSize;
    enum Result { Pending, Complete, Rejected };
    Result feed(char c) {
        if (c == '\n') {
            data_[size_] = '\0';
            return overflow_ || size_ == 0 ? Rejected : Complete;
        }
        if (c == '\0' || c == '\r') { overflow_ = true; return Pending; }
        if (size_ < Capacity - 1) data_[size_++] = c;
        else overflow_ = true;
        return Pending;
    }
    void reset() { size_ = 0; overflow_ = false; data_[0] = '\0'; }
    const char* text() const { return data_; }
private:
    char data_[Capacity] = {};
    size_t size_ = 0;
    bool overflow_ = false;
};

using BuddyFrameReceiver = LineReceiver<4097>;
using TextReceiver = LineReceiver<193>;
