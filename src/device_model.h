#pragma once

#include <cstddef>

#ifndef BUDDY_DEVICE_MODEL
#if defined(BUDDY_FOLOTOY_AI_PASSPORT)
#define BUDDY_DEVICE_MODEL "FoloToy AI Passport"
#elif defined(BUDDY_WAVESHARE_AMOLED_216)
#define BUDDY_DEVICE_MODEL "Waveshare ESP32-S3-Touch-AMOLED-2.16"
#else
#define BUDDY_DEVICE_MODEL "M5Stack StickS3 (K150)"
#endif
#endif

constexpr char BuddyModel[] = BUDDY_DEVICE_MODEL;

constexpr bool validBuddyModel() {
    bool hasVisibleByte = false;
    for (std::size_t i = 0; i + 1 < sizeof(BuddyModel); ++i) {
        const auto byte = static_cast<unsigned char>(BuddyModel[i]);
        if (byte < 0x20 || byte == 0x7f ||
            (i > 0 && static_cast<unsigned char>(BuddyModel[i - 1]) == 0xc2 &&
             byte >= 0x80 && byte <= 0x9f)) return false;
        hasVisibleByte |= byte != ' ';
    }
    return sizeof(BuddyModel) <= 65 && hasVisibleByte;
}

static_assert(validBuddyModel(),
              "BUDDY_DEVICE_MODEL must be 1–64 printable UTF-8 bytes");
