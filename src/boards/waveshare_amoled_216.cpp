#ifdef BUDDY_WAVESHARE_AMOLED_216
#include "board.h"
#include "waveshare_layout.h"
#include "es8311_cue.h"
#include <Wire.h>
#include <atomic>
#include <lgfx/v1/panel/Panel_CO5300.hpp>

namespace {
constexpr int BootKey = 0;  // KEY2 (BOOT), sampled only at runtime
constexpr int UserKey = 18; // KEY3 (IO18)
constexpr int SpeakerEnable = 46;
constexpr int DisplayReset = 39;
constexpr int TouchInterrupt = 11;
constexpr int TouchReset = 40;
constexpr uint8_t TouchAddress = 0x5a;
constexpr uint8_t PmuAddress = 0x34;
constexpr uint8_t PowerKeyDown = 0x02, PowerKeyUp = 0x01, PowerKeyShort = 0x08;
constexpr uint8_t PowerKeyIrqs = PowerKeyDown | PowerKeyUp | PowerKeyShort;
constexpr uint32_t ShutdownCueAfterMs = 3700;  // Hardware cuts power at 4000 ms.
constexpr uint8_t ImuAddress = 0x6b;

class WavesharePanel : public lgfx::Panel_CO5300 {
    const uint8_t* getInitCommands(uint8_t list) const override {
        // Waveshare's 480×480 panel has no RAM offset. The default CO5300
        // sequence in M5GFX targets a different glass size and offset.
        static constexpr uint8_t commands[] = {
            0x11, CMD_INIT_DELAY, 120,   // Sleep out
            0xfe, 1, 0x00,              // Command page 0
            0xc4, 1, 0x80,              // QSPI
            0x3a, 1, 0x55,              // RGB565
            0x53, 1, 0x20,              // Enable brightness control
            0x63, 1, 0xff,              // High brightness limit
            0x29, CMD_INIT_DELAY, 10,    // Display on
            0x58, 1, 0x00,              // Normal contrast
            0xff, 0xff
        };
        return list == 0 ? commands : nullptr;
    }
};

class WaveshareDisplay : public lgfx::LGFX_Device {
public:
    WaveshareDisplay() {
        auto bus = spi.config();
        bus.spi_host = SPI2_HOST;
        bus.freq_write = 40000000;
        bus.pin_sclk = 38;
        bus.pin_io0 = 4;
        bus.pin_io1 = 5;
        bus.pin_io2 = 6;
        bus.pin_io3 = 7;
        spi.config(bus);

        auto config = panel.config();
        config.pin_cs = 12;
        config.pin_rst = DisplayReset;
        config.memory_width = config.panel_width = WaveshareLayout::Width;
        config.memory_height = config.panel_height = WaveshareLayout::Height;
        config.readable = false;
        config.bus_shared = false;
        panel.config(config);
        panel.setBus(&spi);
        setPanel(&panel);
    }

private:
    lgfx::Bus_SPI spi;
    WavesharePanel panel;
};

m5::Button_Class keyA, keyB;
std::atomic<bool> touchPending{false};
bool touchReady = false;
bool touchActive = false;
bool imuReady = false;

void IRAM_ATTR onTouch() {
    touchPending.store(true, std::memory_order_relaxed);
}

bool writeI2c(uint8_t address, const uint8_t* data, size_t size) {
    Wire.beginTransmission(address);
    Wire.write(data, size);
    return Wire.endTransmission() == 0;
}

bool readI2c(uint8_t address, const uint8_t* reg, size_t regSize, uint8_t* data, size_t size) {
    Wire.beginTransmission(address);
    Wire.write(reg, regSize);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, size) != size) return false;
    for (size_t i = 0; i < size; ++i) data[i] = Wire.read();
    return true;
}

bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) {
    const uint8_t data[] = {reg, value};
    return writeI2c(address, data, sizeof(data));
}

bool readRegisters(uint8_t address, uint8_t reg, uint8_t* data, size_t size) {
    return readI2c(address, &reg, 1, data, size);
}

void beginTouch() {
    pinMode(TouchReset, OUTPUT);
    digitalWrite(TouchReset, LOW);
    delay(10);
    digitalWrite(TouchReset, HIGH);
    delay(50);
    const uint8_t normalMode[] = {0xd1, 0x09};
    touchReady = writeI2c(TouchAddress, normalMode, sizeof(normalMode));
    if (!touchReady) {
        Serial.println("[Touch] CST92xx initialization failed");
        return;
    }
    pinMode(TouchInterrupt, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(TouchInterrupt), onTouch, FALLING);
    touchPending = true;
}

bool beginImu() {
    uint8_t who;
    return readRegisters(ImuAddress, 0x00, &who, 1) && who == 0x05 &&
        writeRegister(ImuAddress, 0x08, 0x00) && // Disable sensors while configuring
        writeRegister(ImuAddress, 0x02, 0x40) && // Auto-increment register address
        writeRegister(ImuAddress, 0x03, 0x16) && // Accelerometer at ±4 g, 125 Hz
        writeRegister(ImuAddress, 0x08, 0x01);   // Enable accelerometer
}

}

namespace Board {
lgfx::LGFX_Device& display() {
    static WaveshareDisplay screen;
    return screen;
}
m5::Button_Class& buttonA() { return keyA; }
m5::Button_Class& buttonB() { return keyB; }

void begin() {
    // The CO5300 driver holds reset low for 10 ms and waits 150 ms
    // after release before sending commands, including after a warm boot.
    pinMode(DisplayReset, OUTPUT);
    digitalWrite(DisplayReset, LOW);
    delay(10);
    digitalWrite(DisplayReset, HIGH);
    delay(150);
    if (display().init_without_reset(true)) {
        // M5GFX rotation 3 writes MADCTL 0xA0, as in Waveshare's example.
        display().setRotation(3);
    } else {
        Serial.println("[Display] CO5300 initialization failed");
    }

    pinMode(BootKey, INPUT_PULLUP);
    pinMode(UserKey, INPUT_PULLUP);
    keyA.setDebounceThresh(15);
    keyB.setDebounceThresh(15);
    pinMode(SpeakerEnable, OUTPUT);
    digitalWrite(SpeakerEnable, LOW);
    if (!Wire.begin(15, 14, 400000)) {
        Serial.println("[Board] I2C initialization failed");
        return;
    }
    Wire.setTimeOut(10);
    beginTouch();

    uint8_t batteryDetect;
    if (readRegisters(PmuAddress, 0x68, &batteryDetect, 1)) {
        writeRegister(PmuAddress, 0x68, batteryDetect | 0x01);
    }
    // Enable AXP2101 PWRON shutdown after a four-second hold. Preserve the
    // power-on and IRQ timing fields, along with the other shutdown sources.
    uint8_t timing, sources;
    if (readRegisters(PmuAddress, 0x27, &timing, 1) &&
        writeRegister(PmuAddress, 0x27, timing & ~0x0c) &&
        readRegisters(PmuAddress, 0x22, &sources, 1)) {
        writeRegister(PmuAddress, 0x22, (sources & ~0x01) | 0x02);
    }
    uint8_t interrupts;
    if (readRegisters(PmuAddress, 0x41, &interrupts, 1)) {
        writeRegister(PmuAddress, 0x49, PowerKeyIrqs);
        writeRegister(PmuAddress, 0x41, interrupts | PowerKeyIrqs);
    }
    imuReady = beginImu();
    if (!imuReady) Serial.println("[IMU] QMI8658 initialization failed");
}

void update() {
    const uint32_t now = millis();
    keyA.setRawState(now, digitalRead(BootKey) == LOW);
    keyB.setRawState(now, digitalRead(UserKey) == LOW);
}

PowerPress readPowerPress() {
    constexpr uint8_t keyIrqRegister = 0x49;
    static bool held = false;
    static uint32_t pressedAt = 0;
    static uint32_t checkedAt = 0;
    const uint32_t now = millis();
    if (now - checkedAt < 40) return PowerPress::None;
    checkedAt = now;
    uint8_t status;
    if (!readRegisters(PmuAddress, keyIrqRegister, &status, 1)) return PowerPress::None;
    status &= PowerKeyIrqs;
    if (status && !writeRegister(PmuAddress, keyIrqRegister, status)) return PowerPress::None;
    if (status & PowerKeyDown) {
        pressedAt = now;
        held = true;
    }
    if (status & (PowerKeyUp | PowerKeyShort)) held = false;
    if (status & PowerKeyShort) return PowerPress::Short;
    if (held && now - pressedAt >= ShutdownCueAfterMs) {
        held = false;
        return PowerPress::ShutdownCue;
    }
    return PowerPress::None;
}

bool readTouch(WaveshareTouchPoint& point) {
    if (!touchReady) return false;
    static uint32_t lastPoll = 0;
    const uint32_t now = millis();
    const bool interrupt = touchPending.exchange(false, std::memory_order_relaxed);
    if (!interrupt && (!touchActive || now - lastPoll < 12)) return false;
    lastPoll = now;

    static constexpr uint8_t reportRegister[] = {0xd0, 0x00};
    uint8_t report[12];
    // As in the Waveshare BSP, leave the report intact between reads.
    if (!readI2c(TouchAddress, reportRegister, sizeof(reportRegister), report, sizeof(report)) ||
        report[6] != 0xab) return false;

    using Contact = WaveshareTouchPoint::Contact;
    const uint8_t contacts = report[5] & 0x7f;
    if (contacts > 1) {
        point = {Contact::Multiple, 0, 0};
    } else if (contacts == 0 || (report[0] & 0x0f) != 0x06) {
        point = {Contact::Released, 0, 0};
    } else {
        const int rawX = (report[1] << 4) | (report[3] >> 4);
        const int rawY = (report[2] << 4) | (report[3] & 0x0f);
        if (rawX >= WaveshareLayout::Height || rawY > WaveshareLayout::Width) return false;
        // Mirror raw Y then swap axes to match the panel's MADCTL 0xA0.
        point = {Contact::Down, WaveshareLayout::Width - rawY, rawX};
    }
    touchActive = point.contact != Contact::Released;
    return true;
}

bool readAccel(float& x, float& y, float& z) {
    uint8_t data[6];
    if (!imuReady || !readRegisters(ImuAddress, 0x35, data, sizeof(data))) return false;
    auto accel = [&](int i) {
        return static_cast<int16_t>(data[i] | (data[i + 1] << 8)) / 8192.0f;
    };
    x = accel(0);
    y = accel(2);
    z = -accel(4); // QMI8658 on this board reports negative Z face-up.
    return true;
}

int readBattery(bool& charging) {
    charging = false;
    uint8_t status[2];
    if (!readRegisters(PmuAddress, 0x00, status, sizeof(status)) || !(status[0] & 0x08)) return -1;
    charging = (status[1] >> 5) == 1;

    uint8_t level;
    return readRegisters(PmuAddress, 0xa4, &level, 1) && level <= 100 ? level : -1;
}

void setVolume(uint8_t value) { Es8311Cue::setVolume(value); }
bool playCue(uint16_t frequency, uint8_t duration) {
    return Es8311Cue::play(frequency, duration);
}

void primeSpeaker() {
    if (Es8311Cue::begin(9, 45, 8, 42)) digitalWrite(SpeakerEnable, HIGH);
}
}
#endif
