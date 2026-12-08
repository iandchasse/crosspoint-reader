#pragma once
#include <Arduino.h>

struct MockPowerManager {
  bool stop = false;
  uint32_t stopAtMs = 0;
  bool backgroundNetworkMustStop(unsigned long) const { return stop || (stopAtMs != 0 && millis() >= stopAtMs); }
};
inline MockPowerManager powerManager;
