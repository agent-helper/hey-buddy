#if defined(BUDDY_WAVESHARE_AMOLED_216) || defined(BUDDY_FOLOTOY_AI_PASSPORT)
#include "es8311_cue.h"

#include <ESP_I2S.h>
#include <Wire.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr uint8_t CodecAddress = 0x18;
constexpr uint32_t SampleRate = 16000;
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
constexpr auto SlotMode = I2S_SLOT_MODE_MONO;
constexpr auto SlotMask = I2S_STD_SLOT_LEFT;
constexpr int Channels = 1;
#else
constexpr auto SlotMode = I2S_SLOT_MODE_STEREO;
constexpr auto SlotMask = I2S_STD_SLOT_BOTH;
constexpr int Channels = 2;
#endif
I2SClass audio;
TaskHandle_t audioTask = nullptr;
uint8_t volume = 0;

bool beginCodec() {
    // ES8311 slave playback, 16-bit Philips I2S, MCLK = 256 × 16 kHz.
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    // Playback path from FoloToy's BSP / esp_codec_dev 1.6.2. Bias the analog
    // output before enabling the DAC, and keep it muted during configuration.
    constexpr uint8_t config[][2] = {
        {0x0d, 0xfa}, {0x44, 0x08}, {0x44, 0x08}, {0x01, 0x30},
        {0x0b, 0x00}, {0x0c, 0x00}, {0x10, 0x1f}, {0x11, 0x7f},
        {0x00, 0x80}, {0x31, 0x60},
        {0x01, 0x3f}, {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x20},
        {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xff},
        {0x09, 0x0c}, {0x0a, 0x0c}, {0x13, 0x10}, {0x0e, 0x02},
        {0x12, 0x00}, {0x0d, 0x01}, {0x37, 0x08}, {0x45, 0x00},
        {0x32, 0xbf}, {0x31, 0x00},
    };
#else
    constexpr uint8_t config[][2] = {
        {0x00, 0x1f}, {0x00, 0x00}, {0x00, 0x80}, // Reset and power on
        {0x01, 0x3f}, {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10}, // Clocks
        {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xff},
        {0x09, 0x0c}, {0x0a, 0x0c}, // 16-bit I2S slots
        {0x0d, 0x01}, {0x0e, 0x02}, {0x12, 0x00}, {0x13, 0x10}, // Analog and DAC power
        {0x1c, 0x6a}, {0x31, 0x00}, {0x32, 0xbf}, {0x37, 0x08}
    };
#endif
    for (const auto& setting : config) {
        Wire.beginTransmission(CodecAddress);
        Wire.write(setting, sizeof(setting));
        if (const auto error = Wire.endTransmission(); error != 0) {
            Serial.printf("[Audio] ES8311 write %02x failed: %u\n", setting[0], error);
            return false;
        }
    }
    return true;
}

void playAudio(void*) {
    constexpr int Fade = SampleRate / 200;
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    // ESP_I2S uses 240-frame DMA blocks. Short writes can leave gaps if
    // the driver advances to a new block before the previous one is full.
    constexpr int BufferFrames = 240;
#else
    constexpr int BufferFrames = 128;
#endif
    int16_t pcm[BufferFrames * Channels];
    for (;;) {
        uint32_t tone = 0;
        if (!xTaskNotifyWait(0, UINT32_MAX, &tone, portMAX_DELAY)) continue;
        const int frameCount = SampleRate * ((tone >> 8) & 0xff) / 1000;
        const float amplitude = 8192.0f * (tone & 0xff) / 255.0f;
        const float phaseStep = (2.0f * PI / SampleRate) * (tone >> 16);
        for (int offset = 0; offset < frameCount; offset += BufferFrames) {
            const int frames = std::min(BufferFrames, frameCount - offset);
            for (int i = 0; i < frames; ++i) {
                const int index = offset + i;
                const float envelope = std::min(Fade, std::min(index, frameCount - 1 - index)) /
                    static_cast<float>(Fade);
                const auto sample = static_cast<int16_t>(
                    amplitude * envelope * sinf((index % SampleRate) * phaseStep));
                pcm[i * Channels] = sample;
                if constexpr (Channels == 2) pcm[i * Channels + 1] = sample;
            }
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
            std::fill(pcm + frames * Channels, pcm + BufferFrames * Channels, 0);
            const size_t bytes = sizeof(pcm);
#else
            const size_t bytes = frames * Channels * sizeof(pcm[0]);
#endif
            if (audio.write(pcm, bytes) != bytes) {
                Serial.println("[Audio] I2S write failed");
                break;
            }
        }
    }
}
}

namespace Es8311Cue {
bool begin(int bclk, int ws, int dout, int mclk) {
    audio.setPins(bclk, ws, dout, -1, mclk);
    if (!audio.begin(I2S_MODE_STD, SampleRate, I2S_DATA_BIT_WIDTH_16BIT, SlotMode, SlotMask)) {
        Serial.println("[Audio] I2S initialization failed");
        return false;
    }
    audio.setTimeout(100);
    if (!beginCodec() || xTaskCreate(playAudio, "buddy-audio", 3072, nullptr, 2, &audioTask) != pdPASS) {
        audio.end();
        Serial.println("[Audio] ES8311 output initialization failed");
        return false;
    }
    return true;
}

void setVolume(uint8_t value) { volume = value; }

bool play(uint16_t frequency, uint8_t duration) {
    const uint32_t tone = (static_cast<uint32_t>(frequency) << 16) |
                          (static_cast<uint32_t>(duration) << 8) | volume;
    return audioTask && xTaskNotify(audioTask, tone, eSetValueWithoutOverwrite) == pdPASS;
}
}
#endif
