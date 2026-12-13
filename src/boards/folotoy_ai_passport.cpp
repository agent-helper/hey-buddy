#ifdef BUDDY_FOLOTOY_AI_PASSPORT
#include "board.h"
#include "es8311_cue.h"
#include "passport_keys.h"
#include "passport_layout.h"

#include <Wire.h>
#include <cstring>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_adc/adc_oneshot.h>
#include <lgfx/v1/panel/Panel_ST7789.hpp>

namespace {
// Pin assignments and panel timings follow FoloToy's AI Passport BSP.
constexpr adc_channel_t KeyChannel = ADC_CHANNEL_0; // GPIO0, external pull-up
constexpr adc_atten_t KeyAttenuation = ADC_ATTEN_DB_12;
constexpr int LcdCs = 1;
constexpr int LcdClock = 8;
constexpr int LcdMosi = 9;
constexpr int LcdDc = 20;
constexpr int LcdBacklight = 21;
constexpr int I2cSda = 10;
constexpr int I2cScl = 7;
constexpr int AudioData = 2;
constexpr int AudioWs = 3;
constexpr int AudioClock = 5;
constexpr int AudioMclk = 6;
constexpr uint8_t BatteryAddress = 0x63;
constexpr uint8_t BatteryVoltage = 0x02;
constexpr uint8_t BatteryMode = 0x08;

// M5GFX supplies the panel drawing primitives. ESP-IDF owns SPI2 and
// performs the actual transfers on this board, as in the FoloToy BSP.
class PassportSpi : public lgfx::Bus_NULL {
public:
    lgfx::bus_type_t busType() const override { return lgfx::bus_spi; }

    bool init() override {
        if (device) return true;
        spi_bus_config_t bus{};
        bus.mosi_io_num = LcdMosi;
        bus.miso_io_num = -1;
        bus.sclk_io_num = LcdClock;
        bus.quadwp_io_num = bus.quadhd_io_num = -1;
        bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
        bus.max_transfer_sz = BufferSize;
        auto error = gpio_set_direction(static_cast<gpio_num_t>(LcdDc), GPIO_MODE_OUTPUT);
        if (error == ESP_OK) error = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
        if (error == ESP_OK) {
            spi_device_interface_config_t config{};
            config.mode = 0;
            config.clock_speed_hz = 40000000;
            config.spics_io_num = -1; // Chip select is controlled by Panel_LCD.
            config.queue_size = 1;
            config.flags = SPI_DEVICE_HALFDUPLEX;
            error = spi_bus_add_device(SPI2_HOST, &config, &device);
            if (error != ESP_OK) spi_bus_free(SPI2_HOST);
        }
        if (error != ESP_OK) Serial.printf("[Display] SPI2 init: %s\n", esp_err_to_name(error));
        return error == ESP_OK;
    }

    uint8_t* getDMABuffer(uint32_t length) override { return length <= BufferSize ? buffer : nullptr; }

    bool writeCommand(uint32_t data, uint_fast8_t bits) override {
        return transfer(reinterpret_cast<const uint8_t*>(&data), bits / 8, false);
    }

    void writeData(uint32_t data, uint_fast8_t bits) override {
        transfer(reinterpret_cast<const uint8_t*>(&data), bits / 8, true);
    }

    void writeDataRepeat(uint32_t data, uint_fast8_t bits, uint32_t count) override {
        const size_t bytes = bits / 8;
        const uint32_t capacity = BufferSize / bytes;
        for (uint32_t i = 0; i < std::min(count, capacity); ++i) {
            memcpy(buffer + i * bytes, &data, bytes);
        }
        while (count) {
            const uint32_t pixels = std::min(count, capacity);
            if (!transfer(buffer, pixels * bytes, true)) return;
            count -= pixels;
        }
    }

    void writePixels(lgfx::pixelcopy_t* copy, uint32_t count) override {
        const size_t bytes = copy->dst_bits / 8;
        const uint32_t capacity = BufferSize / bytes;
        while (count) {
            const uint32_t pixels = std::min(count, capacity);
            copy->fp_copy(buffer, 0, pixels, copy);
            if (!transfer(buffer, pixels * bytes, true)) return;
            count -= pixels;
        }
    }

    void addDMAQueue(const uint8_t* data, uint32_t length) override {
        writeBytes(data, length, true, false);
    }

    void writeBytes(const uint8_t* data, uint32_t length, bool dc, bool) override {
        while (length) {
            const uint32_t chunk = std::min(length, BufferSize);
            if (!transfer(data, chunk, dc)) return;
            data += chunk;
            length -= chunk;
        }
    }

    bool healthy() const { return !transferFailed; }

private:
    bool transfer(const uint8_t* data, size_t bytes, bool dc) {
        gpio_set_level(static_cast<gpio_num_t>(LcdDc), dc);
        spi_transaction_t transaction{};
        transaction.length = bytes * 8;
        if (bytes <= sizeof(transaction.tx_data)) {
            transaction.flags = SPI_TRANS_USE_TXDATA;
            memcpy(transaction.tx_data, data, bytes);
        } else {
            if (data != buffer) memcpy(buffer, data, bytes);
            transaction.tx_buffer = buffer;
        }
        const auto error = spi_device_polling_transmit(device, &transaction);
        if (error != ESP_OK && !transferFailed) {
            transferFailed = true;
            Serial.printf("[Display] SPI2 transfer: %s\n", esp_err_to_name(error));
        }
        return error == ESP_OK;
    }

    static constexpr uint32_t BufferSize = PassportLayout::Height * 2;
    alignas(4) uint8_t buffer[BufferSize];
    spi_device_handle_t device = nullptr;
    bool transferFailed = false;
};

class PassportPanel : public lgfx::Panel_ST7789 {
    bool init(bool reset) override {
        if (!getBus()->init() || !lgfx::Panel_Device::init(reset)) return false;
        // ST7789P3 reset, wake, porch, power and gamma settings from the
        // Passport BSP. Release CS after each command, including SWRESET.
        struct Command {
            uint8_t code, size, pause;
            uint8_t args[14];
        };
        static constexpr Command commands[] = {
            {0x01, 0, 150, {}},
            {0x11, 0, 120, {}},
            {0x3a, 1, 0, {0x55}},
            {0xb0, 2, 0, {0x00, 0xc0}},
            {0xb2, 5, 0, {0x05, 0x05, 0x00, 0x33, 0x33}},
            {0xb7, 1, 0, {0x35}},
            {0xbb, 1, 0, {0x21}},
            {0xc0, 1, 0, {0x2c}},
            {0xc2, 1, 0, {0x01}},
            {0xc3, 1, 0, {0x0b}},
            {0xc4, 1, 0, {0x20}},
            {0xc6, 1, 0, {0x0f}},
            {0xd0, 2, 0, {0xa7, 0xa1}},
            {0xd0, 2, 0, {0xa4, 0xa1}},
            {0xd6, 1, 0, {0xa1}},
            {0xe0, 14, 0, {0xd0, 0x04, 0x08, 0x0a, 0x09, 0x05, 0x2d, 0x43,
                           0x49, 0x09, 0x16, 0x15, 0x26, 0x2b}},
            {0xe1, 14, 10, {0xd0, 0x03, 0x09, 0x0a, 0x0a, 0x06, 0x2e, 0x44,
                            0x40, 0x3a, 0x15, 0x15, 0x26, 0x2a}},
            {0x29, 0, 0, {}},
        };
        for (const auto& command : commands) {
            startWrite(true);
            const bool sent = getBus()->writeCommand(command.code, 8);
            if (sent && command.size) getBus()->writeBytes(command.args, command.size, true, false);
            endWrite();
            if (!static_cast<PassportSpi*>(getBus())->healthy()) return false;
            if (command.pause) delay(command.pause);
        }
        return true;
    }
};

class PassportDisplay : public lgfx::LGFX_Device {
public:
    PassportDisplay() {
        // M5GFX reapplies this cached value at the end of panel init.
        setBrightness(0);
        auto config = panel.config();
        config.pin_cs = LcdCs;
        config.pin_rst = -1;
        config.memory_width = config.panel_width = PassportLayout::Width;
        config.memory_height = config.panel_height = PassportLayout::Height;
        config.readable = false;
        config.bus_shared = false;
        config.invert = true;
        config.rgb_order = true;
        panel.config(config);
        panel.setBus(&spi);

        auto light = backlight.config();
        light.pin_bl = LcdBacklight;
        light.freq = 5000;
        light.pwm_channel = 0;
        backlight.config(light);
        panel.setLight(&backlight);
        setPanel(&panel);
    }

private:
    PassportSpi spi;
    PassportPanel panel;
    lgfx::Light_PWM backlight;
};

m5::Button_Class keyOk, keyDown, keyUp;
PassportKeys keys;
adc_oneshot_unit_handle_t adc = nullptr;
adc_cali_handle_t calibration = nullptr;
bool i2cReady = false;

bool beginKeys() {
    adc_oneshot_unit_init_cfg_t unit{};
    unit.unit_id = ADC_UNIT_1;
    if (adc_oneshot_new_unit(&unit, &adc) != ESP_OK) return false;

    adc_oneshot_chan_cfg_t channel{};
    channel.atten = KeyAttenuation;
    channel.bitwidth = ADC_BITWIDTH_DEFAULT;
    adc_cali_curve_fitting_config_t curve{};
    curve.unit_id = ADC_UNIT_1;
    curve.chan = KeyChannel;
    curve.atten = channel.atten;
    curve.bitwidth = channel.bitwidth;
    if (adc_oneshot_config_channel(adc, KeyChannel, &channel) == ESP_OK &&
        adc_cali_create_scheme_curve_fitting(&curve, &calibration) == ESP_OK) {
        keyOk.setDebounceThresh(0);
        keyDown.setDebounceThresh(0);
        keyUp.setDebounceThresh(0);
        return true;
    }
    adc_oneshot_del_unit(adc);
    adc = nullptr;
    return false;
}

int readKeysMv() {
    if (!calibration) return -1;
    constexpr int SampleCount = 4;
    int sum = 0;
    for (int i = 0; i < SampleCount; ++i) {
        int raw, mv;
        if (adc_oneshot_read(adc, KeyChannel, &raw) != ESP_OK ||
            adc_cali_raw_to_voltage(calibration, raw, &mv) != ESP_OK) return -1;
        sum += mv;
    }
    return sum / SampleCount;
}

bool readBatteryRegisters(uint8_t reg, uint8_t* data, size_t size) {
    if (!i2cReady) return false;
    Wire.beginTransmission(BatteryAddress);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(BatteryAddress, size) != size) {
        return false;
    }
    for (size_t i = 0; i < size; ++i) data[i] = Wire.read();
    return true;
}

void wakeBatteryGauge() {
    uint8_t mode;
    if (!readBatteryRegisters(BatteryMode, &mode, 1) || (mode & 0xf0) == 0) return;
    auto setMode = [](uint8_t value) {
        Wire.beginTransmission(BatteryAddress);
        Wire.write(BatteryMode);
        Wire.write(value);
        return Wire.endTransmission() == 0;
    };
    if (setMode(0x30)) {
        delay(20);
        setMode(0x00);
    }
}
}

namespace Board {
lgfx::LGFX_Device& display() {
    static PassportDisplay screen;
    return screen;
}

// Right edge, top to bottom: UP, DOWN, OK.
m5::Button_Class& buttonA() { return keyUp; }
m5::Button_Class& buttonB() { return keyDown; }
m5::Button_Class& buttonMenu() { return keyOk; }

void begin() {
    gpio_deep_sleep_hold_dis();
    gpio_set_level(static_cast<gpio_num_t>(LcdBacklight), 0);
    gpio_config_t backlightOff{};
    backlightOff.pin_bit_mask = 1ULL << LcdBacklight;
    backlightOff.mode = GPIO_MODE_OUTPUT;
    gpio_config(&backlightOff);
    for (int pin : {LcdCs, LcdClock, LcdMosi, LcdDc, LcdBacklight}) {
        gpio_hold_dis(static_cast<gpio_num_t>(pin));
    }
    if (display().init()) {
        display().setRotation(0);
        Serial.println("[Display] ST7789P3 initialized");
    } else {
        display().setPanel(nullptr);
        Serial.println("[Display] ST7789P3 initialization failed");
    }

    if (!beginKeys()) Serial.println("[Input] Passport ADC initialization failed");
    i2cReady = Wire.begin(I2cSda, I2cScl, 100000);
    if (i2cReady) {
        Wire.setTimeOut(10);
        wakeBatteryGauge();
    } else {
        Serial.println("[Board] I2C initialization failed");
    }
}

void update() {
    const uint32_t now = millis();
    const auto key = keys.sample(now, readKeysMv());
    keyOk.setRawState(now, key == PassportKey::Ok);
    keyDown.setRawState(now, key == PassportKey::Down);
    keyUp.setRawState(now, key == PassportKey::Up);
}

bool readAccel(float&, float&, float&) { return false; }

int readBattery(bool& charging) {
    charging = false;
    uint8_t data[3];
    if (!readBatteryRegisters(BatteryVoltage, data, sizeof(data))) return -1;
    const int voltage = ((data[0] & 0x3f) << 8) | data[1];
    return voltage >= 8000 && data[2] <= 100 ? data[2] : -1; // At least 2.5 V.
}

void setVolume(uint8_t value) { Es8311Cue::setVolume(value); }
bool playCue(uint16_t frequency, uint8_t duration) {
    return Es8311Cue::play(frequency, duration);
}

void primeSpeaker() {
    if (i2cReady) Es8311Cue::begin(AudioClock, AudioWs, AudioData, AudioMclk);
}
}
#endif
