#include "device_services.h"
#include "battery_display.h"
#include "input_bindings.h"
#include "boards/board.h"
#include <Preferences.h>
#include <esp_wifi.h>

namespace {
Preferences preferences;
VolumeSettings volume;
SoundSettings sound;
BatteryDisplay batteryDisplay;
int battery = -1;
bool charging = false;
bool storageReady = false;
uint32_t bindings = DefaultBindings;
bool bluetoothEnabled = true;

void clearLegacyNetworkSettings() {
    if (!storageReady || !preferences.isKey("api-token")) return;
    // The legacy firmware stored this token before starting Wi-Fi provisioning.
    // Initialize the driver for its NVS reset API without starting the radio.
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&config) != ESP_OK) {
        Serial.println("[Settings] could not initialize legacy Wi-Fi cleanup");
        return;
    }
    const esp_err_t restored = esp_wifi_restore();
    const esp_err_t stopped = esp_wifi_deinit();
    if (restored != ESP_OK || stopped != ESP_OK || !preferences.remove("api-token")) {
        Serial.println("[Settings] could not finish legacy network cleanup");
    }
}
}

void servicesBegin() {
    storageReady = preferences.begin("hey-buddy", false);
    constexpr int defaultVolume = VolumeSettings::DefaultPercent;
    volume.load(storageReady ? preferences.getUChar("volume", defaultVolume) : defaultVolume);
    Board::setVolume(volume.hardwareLevel());
    if (storageReady) {
        bluetoothEnabled = preferences.getBool("bluetooth", true);
        sound.load(preferences.getBool("key-sound", true), preferences.getBool("notify-sound", true));
        const uint32_t stored = preferences.getUInt("bindings", DefaultBindings);
        if (validBindings(stored)) bindings = stored;
    }
    clearLegacyNetworkSettings();
}

bool servicesSetVolume(int requested) {
    if (!volume.set(requested, [](int value) {
        return storageReady && preferences.putUChar("volume", value) == 1;
    })) return false;
    Board::setVolume(volume.hardwareLevel());
    return true;
}

bool servicesStepVolume(bool increase) {
    return servicesSetVolume(volume.steppedPercent(increase));
}

bool servicesSoundEnabled(SoundKind kind) { return sound.enabled(kind); }

bool servicesToggleSound(SoundKind kind) {
    const char* key = kind == SoundKind::Key ? "key-sound" : "notify-sound";
    return sound.set(kind, !sound.enabled(kind), [key](bool enabled) {
        return storageReady && preferences.putBool(key, enabled) == 1;
    });
}

bool servicesBluetoothEnabled() { return bluetoothEnabled; }

bool servicesSetBluetoothEnabled(bool enabled) {
    if (enabled == bluetoothEnabled) return true;
    if (!storageReady || preferences.putBool("bluetooth", enabled) != 1) return false;
    bluetoothEnabled = enabled;
    return true;
}

bool servicesTick() {
    static uint32_t lastBattery = 0;
    static bool sampled = false;
    const uint32_t now = millis();
    if (sampled && now - lastBattery < 5000) return false;
    sampled = true;
    lastBattery = now;
    bool charge;
    const int level = batteryDisplay.update(Board::readBattery(charge), now);
    const bool changed = level != battery || charge != charging;
    battery = level;
    charging = charge;
    return changed;
}

int servicesVolume() { return volume.percent(); }
int servicesBattery() { return battery; }
bool servicesCharging() { return charging; }


uint32_t servicesBindings() { return bindings; }

bool servicesSetBindings(uint32_t value) {
    if (!validBindings(value)) return false;
    if (value == bindings) return true;
    if (!storageReady || preferences.putUInt("bindings", value) != sizeof(value)) return false;
    bindings = value;
    return true;
}

bool servicesLoadBluetoothAddress(uint8_t (&address)[6]) {
    return storageReady && preferences.getBytesLength("ble-identity") == sizeof(address) &&
        preferences.getBytes("ble-identity", address, sizeof(address)) == sizeof(address);
}

bool servicesSaveBluetoothAddress(const uint8_t (&address)[6]) {
    return storageReady &&
        preferences.putBytes("ble-identity", address, sizeof(address)) == sizeof(address);
}

bool servicesLoadCurrentBluetoothPeer(uint64_t& peer) {
    if (!storageReady || !preferences.isKey("ble-peer")) return false;
    peer = preferences.getULong64("ble-peer", 0);
    return true;
}

bool servicesSaveCurrentBluetoothPeer(uint64_t peer) {
    return storageReady && preferences.putULong64("ble-peer", peer) == sizeof(peer);
}
