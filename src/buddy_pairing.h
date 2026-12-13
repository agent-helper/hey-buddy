#pragma once

#include <cstdint>

class BuddyPairing {
public:
    static constexpr uint32_t WindowMs = 60000;

    void load(uint64_t peer) { current_ = peer; }
    void begin(uint32_t now) { started_ = now; open_ = true; }
    bool open() const { return open_; }

    uint32_t remainingMs(uint32_t now) const {
        const uint32_t elapsed = now - started_;
        return open_ && elapsed < WindowMs ? WindowMs - elapsed : 0;
    }

    bool cancel() {
        if (!open_) return false;
        open_ = false;
        return true;
    }

    bool expire(uint32_t now) { return remainingMs(now) == 0 && cancel(); }

    bool accepts(uint64_t peer) const {
        return peer != 0 && (current_ == 0 || (open_ ? peer != current_ : peer == current_));
    }

    template <typename Save>
    bool authenticate(uint64_t peer, Save save) {
        if (!accepts(peer)) return false;
        if (peer != current_ && !save(peer)) return false;
        current_ = peer;
        open_ = false;
        return true;
    }

    template <typename Clear>
    bool forget(uint64_t peer, Clear clear) {
        if (peer == 0 || peer != current_ || !clear()) return false;
        load(0);
        open_ = false;
        return true;
    }

private:
    uint64_t current_ = 0;
    uint32_t started_ = 0;
    bool open_ = false;
};
