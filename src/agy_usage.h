#pragma once

#include "usage.h"
#include <array>
#include <cstdint>
#include <string_view>

// A usage.agy frame carries pairs of lines: the group name, then its windows.
struct AgyWindow {
    std::string_view group, period;
    int remaining;
};

constexpr int MaxAgyWindows = 16;

// Slots follow the displayed group/window order in the same BLE frame.
struct AgyCountdowns {
    std::array<int64_t, MaxAgyWindows> at{};
    std::array<int, MaxAgyWindows> minutes{};

    bool update(int64_t sampledAt, uint64_t elapsedMs) {
        bool changed = false;
        for (size_t i = 0; i < at.size(); ++i) {
            const int next = resetMinutes(at[i], sampledAt, elapsedMs);
            if (minutes[i] != next) {
                minutes[i] = next;
                changed = true;
            }
        }
        return changed;
    }
};

struct AgyChart {
    AgyWindow windows[MaxAgyWindows];
    int count = 0, groups = 0;
    bool truncated = false, failed = false;
};

inline std::string_view takeAgyLine(std::string_view& text) {
    const auto end = text.find('\n');
    const auto line = text.substr(0, end);
    text.remove_prefix(end == text.npos ? text.size() : end + 1);
    return line;
}

inline AgyChart readAgyChart(std::string_view text) {
    AgyChart chart{};
    if (takeAgyLine(text) != "AGY quota left") return chart;
    while (!text.empty()) {
        const auto group = takeAgyLine(text);
        if (group == "...") { chart.truncated = true; continue; }
        if (group == "Refresh failed") { chart.failed = true; continue; }
        auto values = takeAgyLine(text);
        if (group.empty() || values.empty()) return {};
        ++chart.groups;
        while (!values.empty()) {
            std::string_view period;
            if (values.substr(0, 3) == "5h " || values.substr(0, 3) == "7d ") {
                period = values.substr(0, 2);
                values.remove_prefix(3);
            }
            const auto end = values.find('%');
            if (end == values.npos || end == 0 || end > 3 || chart.count >= MaxAgyWindows) return {};
            int percent = 0;
            for (char c : values.substr(0, end)) {
                if (c < '0' || c > '9') return {};
                percent = percent * 10 + c - '0';
            }
            if (percent > 100) return {};
            chart.windows[chart.count++] = {group, period, percent};
            values.remove_prefix(end + 1);
            if (!values.empty() && values.front() != ' ') return {};
            while (!values.empty() && values.front() == ' ') values.remove_prefix(1);
        }
    }
    return chart;
}
