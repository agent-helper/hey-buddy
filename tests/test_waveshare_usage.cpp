#include <cassert>
#include <cstring>
#include "../src/usage.h"
#include "../src/agy_usage.h"

int main() {
    const auto chart = readAgyChart("AGY quota left\nClaude / GPT\n5h 90%  7d 100%\nGemini\n0%\n...\nRefresh failed");
    assert(chart.count == 3 && chart.groups == 2 && chart.truncated && chart.failed);
    assert(chart.windows[0].group == "Claude / GPT" && chart.windows[0].period == "5h");
    assert(chart.windows[0].remaining == 90 && chart.windows[1].remaining == 100);
    assert(chart.windows[1].period == "7d" && chart.windows[2].group == "Gemini");
    assert(chart.windows[2].period.empty() && chart.windows[2].remaining == 0);
    assert(!readAgyChart("AGY quota left\nGemini\n5h 101%").count);
    assert(!readAgyChart("AGY quota left\nGemini\n5h 25%oops").count);
    assert(!readAgyChart("AGY quota left\nReading...").count);
    AgyCountdowns resets{};
    resets.at[0] = 221;
    resets.at[2] = 160;
    assert(resets.update(100, 0));
    assert(resets.minutes[0] == 3 && resets.minutes[1] == -1 && resets.minutes[2] == 1);
    assert(!resets.update(100, 999));
    assert(resets.update(100, 1000) && resets.minutes[0] == 2);
    assert(resets.update(100, 60000) && resets.minutes[2] == 0);
    assert(resets.update(0, 0) && resets.minutes[0] == -1);
    const auto both = readUsagePercentages("Codex usage\n5h used: 35%\nWeek used: 100%");
    assert(both.fiveHour == 35 && both.week == 100 && !both.refreshFailed);
    const auto partial = readUsagePercentages("Claude usage\n5h used: -\nWeek used: 105%\nRefresh failed");
    assert(partial.fiveHour == -1 && partial.week == 105 && partial.refreshFailed);
    const auto missing = readUsagePercentages("Codex usage\nReading...");
    assert(!missing.hasPercentages());
    assert(!readUsagePercentages("5h used: 2% extra\nWeek used: 12345%").hasPercentages());
    assert(!readUsagePercentages("old 5h used: 50%\nWeek used: -4%").hasPercentages());
    assert(readUsagePercentages("Week used: 1000%").week == 1000);
    assert(!readUsagePercentages("Week used: 1001%").hasPercentages());

    assert(resetMinutes(160, 100, 1) == 1);
    assert(resetMinutes(161, 100, 0) == 2);
    assert(resetMinutes(161, 100, 1000) == 1);
    assert(resetMinutes(100, 100, 0) == 0);
    assert(resetMinutes(0, 100, 0) == -1);
    assert(resetMinutes(161, 0, 0) == -1);
    assert(resetMinutes(100 + 8 * 86400, 100, 0) == 8 * 1440);
    assert(resetMinutes(100 + 8 * 86400, 100, 50ULL * 86400 * 1000) == 0);
    char countdown[24];
    formatReset(countdown, sizeof(countdown), 5 * 1440 + 18 * 60);
    assert(std::strcmp(countdown, "5d 18h") == 0);
    formatReset(countdown, sizeof(countdown), 5 * 60 + 9);
    assert(std::strcmp(countdown, "5h 9m") == 0);
    formatReset(countdown, sizeof(countdown), 0);
    assert(std::strcmp(countdown, "now") == 0);
}
