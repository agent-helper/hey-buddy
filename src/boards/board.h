#pragma once

#include <M5Unified.h>
#ifdef BUDDY_WAVESHARE_AMOLED_216
#include "waveshare_touch.h"
#elif !defined(BUDDY_FOLOTOY_AI_PASSPORT)
#include <M5PM1.h>
#endif

namespace Board {
#if defined(BUDDY_WAVESHARE_AMOLED_216) || defined(BUDDY_FOLOTOY_AI_PASSPORT)
lgfx::LGFX_Device& display();
m5::Button_Class& buttonA();
m5::Button_Class& buttonB();

void begin();
void update();
#ifdef BUDDY_WAVESHARE_AMOLED_216
bool readTouch(WaveshareTouchPoint& point);
enum class PowerPress { None, Short, ShutdownCue };
PowerPress readPowerPress();
#else
m5::Button_Class& buttonMenu();
#endif
bool readAccel(float& x, float& y, float& z);
int readBattery(bool& charging);
void setVolume(uint8_t value);
bool playCue(uint16_t frequency = 1200, uint8_t duration = 180);
void primeSpeaker();
#else
inline lgfx::LGFX_Device& display() { return M5.Display; }
inline m5::Button_Class& buttonA() { return M5.BtnA; }
inline m5::Button_Class& buttonB() { return M5.BtnB; }

inline M5PM1& powerController() {
    static M5PM1 pmic;
    return pmic;
}

inline void begin() {
    auto config = M5.config();
    config.internal_spk = true;
    config.internal_mic = false;
    config.pmic_button = false; // Use raw PM1 state for the firmware short press.
    // The first complete frame will reveal the backlight in setup().
    display().setBrightness(0);
    M5.begin(config);
    auto& pmic = powerController();
    if (pmic.begin(&M5.In_I2C) == M5PM1_OK) {
        pmic.setSingleResetDisable(true);
    }
    display().setRotation(0);
}

inline void update() { M5.update(); }
inline bool powerClicked() {
    static m5::Button_Class key;
    static uint32_t lastPoll = 0;
    const uint32_t now = millis();
    if (now - lastPoll < 10) return false;
    lastPoll = now;

    auto& pmic = powerController();
    bool pressed;
    if (pmic.btnGetState(&pressed) != M5PM1_OK) return false;
    key.setRawState(now, pressed);
    // M5PM1 retains its native double-click shutdown and hold-to-download behavior.
    return key.wasReleased() && !key.wasReleaseFor(600);
}

inline bool& displayRailOff() {
    static bool off = false;
    return off;
}

inline void sleepDisplay() {
    display().sleep();
    // PYG2 gates L3B, which powers both the LCD and the audio codec.
    M5.Speaker.end();
    displayRailOff() = M5.Power.M5pm1.setGPIOOutput(m5::M5PM1_Class::gpio2, false);
}

inline bool wakeDisplay() {
    if (!displayRailOff()) {
        display().wakeup();
        return true;
    }
    if (!M5.Power.M5pm1.setGPIOOutput(m5::M5PM1_Class::gpio2, true)) return false;
    delay(10);
    auto* panel = display().panel();
    auto* light = panel->light();
    // Keep the ESP32's existing LEDC pin routing. Reinitializing Light_PWM
    // drives the pin as GPIO, then Arduino rejects attaching it a second time.
    panel->setLight(nullptr);
    const bool ready = panel->init(true);
    panel->setLight(light);
    if (!ready) return false;
    // Panel reset clears controller registers that M5GFX normally applies
    // after initialization, including the StickS3 panel's color inversion.
    display().invertDisplay(panel->getInvert());
    display().setColorDepth(panel->getWriteDepth());
    display().setRotation(0);
    displayRailOff() = false;
    return true;
}

inline bool readAccel(float& x, float& y, float& z) {
    return M5.Imu.isEnabled() && M5.Imu.getAccel(&x, &y, &z);
}

inline int readBattery(bool& charging) {
    const int level = M5.Power.getBatteryLevel();
    charging = M5.Power.isCharging();
    return level;
}

inline void setVolume(uint8_t value) { M5.Speaker.setVolume(value); }
inline bool playCue(uint16_t frequency = 1200, uint8_t duration = 180) {
    return M5.Speaker.tone(frequency, duration, 0, false);
}

inline void primeSpeaker() {
    M5.Speaker.begin();
}
#endif
}
