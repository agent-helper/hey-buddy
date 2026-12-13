#include <cassert>
#include "../src/battery_display.h"
int main() {
    BatteryDisplay filter;
    assert(filter.update(60, 0) == 60);
    assert(filter.update(100, 5000) == 60); // a load/charging spike must not jump the UI
    for (unsigned t=10000; t<=120000; t+=5000)
        assert(filter.update(t % 10000 ? 61 : 59, t) == 60);
    for (unsigned t=125000; t<=300000; t+=5000) filter.update(80, t);
    assert(filter.value() >= 77 && filter.value() <= 80); // real sustained change catches up
    const int stable = filter.value();
    assert(filter.update(-1, 305000) == stable);
    assert(filter.update(-1, 310000) == stable);
    assert(filter.update(-1, 315000) == -1); // do not show stale battery indefinitely
    assert(filter.update(50, 320000) == 50);
}
