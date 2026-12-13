#pragma once

class VolumeSettings {
public:
    static constexpr int DefaultPercent = 50;

    void load(int stored) { value_ = valid(stored) ? stored : DefaultPercent; }
    int percent() const { return value_; }
    int hardwareLevel() const { return (value_ * 255 + 50) / 100; }
    int steppedPercent(bool increase) const {
        if (increase) return value_ == 100 ? 100 : (value_ / 10 + 1) * 10;
        return value_ == 0 ? 0 : ((value_ - 1) / 10) * 10;
    }
    template <typename Save> bool set(int value, Save save) {
        if (!valid(value)) return false;
        if (value == value_) return true;
        if (!save(value)) return false;
        value_ = value;
        return true;
    }
private:
    static bool valid(int value) { return value >= 0 && value <= 100; }
    int value_ = DefaultPercent;
};

enum class SoundKind { Key, Notification };

class SoundSettings {
public:
    void load(bool key, bool notification) {
        key_ = key;
        notification_ = notification;
    }

    bool enabled(SoundKind kind) const { return kind == SoundKind::Key ? key_ : notification_; }

    template <typename Save> bool set(SoundKind kind, bool enabled, Save save) {
        auto& current = kind == SoundKind::Key ? key_ : notification_;
        if (current == enabled) return true;
        if (!save(enabled)) return false;
        current = enabled;
        return true;
    }

private:
    bool key_ = true;
    bool notification_ = true;
};
