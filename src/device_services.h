#pragma once

#include <cstdint>
#include "volume_settings.h"

void servicesBegin();
bool servicesTick();
bool servicesSetVolume(int requested);
bool servicesStepVolume(bool increase);
int servicesVolume();
bool servicesSoundEnabled(SoundKind kind);
bool servicesToggleSound(SoundKind kind);
bool servicesBluetoothEnabled();
bool servicesSetBluetoothEnabled(bool enabled);
int servicesBattery();
bool servicesCharging();

uint32_t servicesBindings();
bool servicesSetBindings(uint32_t value);

bool servicesLoadBluetoothAddress(uint8_t (&address)[6]);
bool servicesSaveBluetoothAddress(const uint8_t (&address)[6]);

bool servicesLoadCurrentBluetoothPeer(uint64_t& peer);
bool servicesSaveCurrentBluetoothPeer(uint64_t peer);
