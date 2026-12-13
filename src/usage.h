#pragma once

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>

struct UsagePercentages {
    int fiveHour = -1;
    int week = -1;
    bool refreshFailed = false;

    bool hasPercentages() const { return fiveHour >= 0 || week >= 0; }
};

// BLE v1 sends display strings. Only show a window for an explicit percentage
// on a line formatted by the bridge. Other messages stay available as text.
inline UsagePercentages readUsagePercentages(const char* text) {
    UsagePercentages usage;
    for (const char* line = text; line;) {
        const char* newline = std::strchr(line, '\n');
        const char* end = newline ? newline : line + std::strlen(line);
        constexpr char FiveHour[] = "5h used: ";
        constexpr char Week[] = "Week used: ";
        constexpr char RefreshFailed[] = "Refresh failed";
        int* output = nullptr;
        const char* value = line;
        if (std::strncmp(line, FiveHour, sizeof(FiveHour) - 1) == 0) {
            output = &usage.fiveHour;
            value += sizeof(FiveHour) - 1;
        } else if (std::strncmp(line, Week, sizeof(Week) - 1) == 0) {
            output = &usage.week;
            value += sizeof(Week) - 1;
        } else if (end - line == sizeof(RefreshFailed) - 1 &&
                   std::strncmp(line, RefreshFailed, sizeof(RefreshFailed) - 1) == 0) {
            usage.refreshFailed = true;
        }
        if (output && end - value >= 2 && end - value <= 5) {
            int percent = 0;
            while (value < end && *value >= '0' && *value <= '9') {
                percent = 10 * percent + (*value++ - '0');
            }
            if (value == end - 1 && *value == '%' && percent <= 1000) *output = percent;
        }
        line = newline ? newline + 1 : nullptr;
    }
    return usage;
}

constexpr uint8_t UsageAgentCount = 3;
constexpr uint8_t NoUsageAgent = UsageAgentCount;

inline uint8_t nextUsageAgent(const bool (&available)[UsageAgentCount], int start, int step) {
    if (start == NoUsageAgent && step < 0) --start;
    for (int agent = start; agent >= 0 && agent < UsageAgentCount; agent += step) {
        if (available[agent]) return agent;
    }
    return NoUsageAgent;
}

constexpr uint8_t UsageHomeScreen = NoUsageAgent + 1;

inline uint8_t nextUsageScreen(const bool (&available)[UsageAgentCount], uint8_t current, int step) {
    if (current == UsageHomeScreen) {
        return nextUsageAgent(available, step > 0 ? 0 : UsageAgentCount - 1, step);
    }
    if (current == NoUsageAgent) return UsageHomeScreen;
    const auto next = nextUsageAgent(available, current + step, step);
    return next == NoUsageAgent ? UsageHomeScreen : next;
}

inline int resetMinutes(int64_t resetsAt, int64_t sampledAt, uint64_t elapsedMs) {
    if (resetsAt <= 0 || sampledAt <= 0) return -1;
    const auto elapsedSeconds = static_cast<int64_t>(elapsedMs / 1000);
    const int64_t remaining = resetsAt - sampledAt;
    if (remaining <= elapsedSeconds) return 0;
    const int64_t seconds = remaining - elapsedSeconds;
    const int64_t minutes = seconds / 60 + (seconds % 60 != 0);
    return minutes > INT_MAX ? INT_MAX : static_cast<int>(minutes);
}

inline void formatReset(char* output, size_t size, int minutes) {
    if (minutes < 0) {
        std::snprintf(output, size, "--");
    } else if (minutes == 0) {
        std::snprintf(output, size, "now");
    } else if (minutes >= 1440) {
        std::snprintf(output, size, "%dd %dh", minutes / 1440, minutes % 1440 / 60);
    } else if (minutes >= 60) {
        std::snprintf(output, size, "%dh %dm", minutes / 60, minutes % 60);
    } else {
        std::snprintf(output, size, "%dm", minutes);
    }
}

// Visible-page checks are independent of the longer-lived Home/Usage subscription.
struct VisibleUsageChecks {
    uint8_t agent = NoUsageAgent;
    uint32_t since = 0;
    bool sent = false;
    int64_t lastReset = 0;

    bool due(uint8_t visible, uint32_t now, int64_t mostRecentReset) {
        if (visible != agent) {
            agent = visible;
            since = now;
            sent = false;
            lastReset = 0;
        }
        if (agent == NoUsageAgent || now - since < 500) return false;
        const uint32_t interval = agent == 2 ? 120000 : 60000;
        if (sent && now - since < interval && mostRecentReset <= lastReset) return false;
        sent = true;
        since = now;
        lastReset = mostRecentReset;
        return true;
    }
};
