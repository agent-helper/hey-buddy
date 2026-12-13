#include "../src/input_bindings.h"
#include "../src/shake_gesture.h"
#include "../src/usage.h"
#include <cassert>

int main() {
    VisibleUsageChecks checks;
    assert(!checks.due(NoUsageAgent, 0, 0));
    assert(!checks.due(0, 100, 0));
    assert(!checks.due(1, 400, 0)); // Scrolling past Codex.
    assert(!checks.due(1, 899, 0));
    assert(checks.due(1, 900, 0));
    assert(!checks.due(1, 60899, 0));
    assert(checks.due(1, 60900, 0));
    assert(checks.due(1, 61900, 100));
    assert(!checks.due(1, 62900, 100));
    assert(!checks.due(2, 63000, 0));
    assert(checks.due(2, 63500, 0));
    assert(!checks.due(2, 183499, 0));
    assert(checks.due(2, 183500, 0));
    assert(!checks.due(NoUsageAgent, 184000, 0));
    assert(!checks.due(NoUsageAgent, 500000, 0));
    assert(validBindings(DefaultBindings));
    assert(actionForGesture(DefaultBindings, Gesture::Shake) == InputAction::OpenUsage);
    assert(actionForGesture(DefaultBindings, Gesture::BSingle) == InputAction::NextAgent);
    assert(actionForGesture(DefaultBindings, Gesture::BDouble) == InputAction::ExitUsage);
    assert(actionForGesture(DefaultBindings, Gesture::ASingle) == InputAction::None);
    assert(validBindings(0x000302));
    assert(actionForGesture(0x000302, Gesture::ADouble) == InputAction::OpenUsage);
    assert(actionForGesture(0x000302, Gesture::Shake) == InputAction::ExitUsage);
    assert(!validBindings(0x040303));
    assert(!validBindings(0x040500));
    assert(!validBindings(0x01040300));

    ShakeGesture shake;
    assert(!shake.sample(0, 0, 0, 1));
    assert(!shake.sample(20, 2, 0, 0));
    assert(!shake.sample(40, 2, 0, 0));
    assert(shake.sample(80, -2, 0, 0));
    assert(!shake.sample(400, 2, 0, 0));
    assert(!shake.sample(480, -2, 0, 0));
    assert(!shake.sample(1600, 2, 0, 0));
    assert(!shake.sample(2050, -2, 0, 0));
    assert(shake.sample(2130, 2, 0, 0));
    const bool onlyClaude[UsageAgentCount] = {false, true};
    assert(nextUsageAgent(onlyClaude, 0, 1) == 1);
    assert(nextUsageAgent(onlyClaude, 2, 1) == NoUsageAgent);
    const bool neither[UsageAgentCount] = {false, false};
    assert(nextUsageAgent(neither, 0, 1) == NoUsageAgent);
    const bool both[UsageAgentCount] = {true, true};
    assert(nextUsageAgent(both, 0, 1) == 0);
    assert(nextUsageAgent(both, 1, 1) == 1);
    assert(nextUsageAgent(both, 2, -1) == 1);

    assert(nextUsageScreen(both, UsageHomeScreen, 1) == 0);
    assert(nextUsageScreen(both, UsageHomeScreen, -1) == 1);
    assert(nextUsageScreen(both, 1, -1) == 0);
    assert(nextUsageScreen(both, 0, -1) == UsageHomeScreen);
    assert(nextUsageScreen(both, 1, 1) == UsageHomeScreen);
    assert(nextUsageScreen(onlyClaude, UsageHomeScreen, 1) == 1);
    assert(nextUsageScreen(onlyClaude, UsageHomeScreen, -1) == 1);
    assert(nextUsageScreen(onlyClaude, 1, -1) == UsageHomeScreen);
    assert(nextUsageScreen(neither, UsageHomeScreen, -1) == NoUsageAgent);
    assert(nextUsageScreen(neither, NoUsageAgent, 1) == UsageHomeScreen);
    const bool withAgy[] = {true, false, true};
    assert(nextUsageScreen(withAgy, 0, 1) == 2);
    assert(nextUsageScreen(withAgy, 2, 1) == UsageHomeScreen);
    assert(nextUsageScreen(withAgy, UsageHomeScreen, -1) == 2);
    assert(nextUsageScreen(withAgy, 2, -1) == 0);
}
