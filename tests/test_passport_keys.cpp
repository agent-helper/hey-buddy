#include <cassert>
#include "../src/boards/passport_keys.h"

int main() {
    using Key = PassportKey;
    assert(passportKeyForVoltage(-1) == Key::None);
    assert(passportKeyForVoltage(0) == Key::Up);
    assert(passportKeyForVoltage(149) == Key::Up);
    assert(passportKeyForVoltage(150) == Key::Down);
    assert(passportKeyForVoltage(446) == Key::Down);
    assert(passportKeyForVoltage(447) == Key::Ok);
    assert(passportKeyForVoltage(1899) == Key::Ok);
    assert(passportKeyForVoltage(1900) == Key::None);

    PassportKeys keys;
    assert(keys.sample(0, 600) == Key::None);
    assert(keys.sample(20, 300) == Key::None);
    assert(keys.sample(30, 0) == Key::None);
    assert(keys.sample(69, 0) == Key::None);
    assert(keys.sample(70, 0) == Key::Up);
    assert(keys.sample(80, 600) == Key::Up);
    assert(keys.sample(140, -1) == Key::Up);
    assert(keys.sample(170, 0) == Key::Up);
    assert(keys.sample(200, 3300) == Key::Up);
    assert(keys.sample(319, 3300) == Key::Up);
    assert(keys.sample(320, 3300) == Key::None);
    assert(keys.sample(350, 600) == Key::None);
    assert(keys.sample(390, 600) == Key::Ok);

    PassportKeys rollover;
    assert(rollover.sample(UINT32_MAX - 19, 300) == Key::None);
    assert(rollover.sample(19, 300) == Key::None);
    assert(rollover.sample(20, 300) == Key::Down);
}
