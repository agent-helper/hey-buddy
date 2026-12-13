#include <cassert>
#include "../src/volume_settings.h"
int main() {
    VolumeSettings settings;
    int saved = -1, writes = 0;
    auto persist = [&](int value) { saved = value; ++writes; return true; };
    assert(settings.percent() == 50 && settings.hardwareLevel() == 128);
    assert(!settings.set(-1, persist));
    assert(!settings.set(101, persist));
    assert(writes == 0 && settings.percent() == 50);
    assert(settings.set(0, persist));
    assert(saved == 0 && settings.hardwareLevel() == 0);
    assert(settings.set(0, persist) && writes == 1);
    assert(!settings.set(65, [](int) { return false; }));
    assert(settings.percent() == 0);
    assert(settings.set(100, persist));
    assert(settings.hardwareLevel() == 255);
    VolumeSettings rebooted;
    rebooted.load(saved);
    assert(rebooted.percent() == 100);
    rebooted.load(255);
    assert(rebooted.percent() == 50);
    assert(rebooted.steppedPercent(true) == 60);
    rebooted.load(23);
    assert(rebooted.steppedPercent(true) == 30);
    assert(rebooted.steppedPercent(false) == 20);
    rebooted.load(100);
    assert(rebooted.steppedPercent(true) == 100);
    assert(rebooted.steppedPercent(false) == 90);
    rebooted.load(0);
    assert(rebooted.steppedPercent(false) == 0);
    SoundSettings sound;
    auto saveSound = [](bool) { return true; };
    assert(sound.enabled(SoundKind::Key));
    assert(sound.enabled(SoundKind::Notification));
    assert(sound.set(SoundKind::Key, true, saveSound));
    assert(sound.set(SoundKind::Notification, false, saveSound));
    assert(sound.enabled(SoundKind::Key));
    assert(!sound.enabled(SoundKind::Notification));
    assert(!sound.set(SoundKind::Key, false, [](bool) { return false; }));
    assert(sound.enabled(SoundKind::Key));
}
