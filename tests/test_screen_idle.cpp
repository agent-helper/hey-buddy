#include <cassert>
#include "../src/screen_idle.h"

int main() {
    ScreenIdle screen;
    screen.activity(10);
    assert(!screen.shouldBlank(30009, false));
    assert(!screen.shouldBlank(30010, true));
    assert(screen.shouldBlank(30010, false));
    screen.blank();
    assert(screen.activity(31000)); // Consume the press that wakes the screen.
    assert(!screen.activity(31001));
    screen.activity(UINT32_MAX - 100);
    assert(screen.shouldBlank(29900, false));
}
