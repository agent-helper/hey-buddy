#pragma once

#include <cstdint>

namespace Es8311Cue {
bool begin(int bclk, int ws, int dout, int mclk);
void setVolume(uint8_t value);
bool play(uint16_t frequency, uint8_t duration);
}
