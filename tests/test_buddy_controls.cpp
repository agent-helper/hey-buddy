#include <cassert>
#include "../src/buddy_controls.h"

int main() {
    MenuHold key;
    key.press(100, false);
    assert(!key.menu(699));
    assert(key.release());

    key.press(1000, false);
    assert(key.menu(1600));
    assert(!key.menu(1700));
    assert(!key.release());

    key.press(2000, true);
    assert(!key.menu(2600));
    assert(!key.release());

    key.press(3000, false);
    key.cancel();
    assert(!key.menu(3600));
    assert(!key.release());
}
