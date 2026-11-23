#pragma once

namespace fake {
inline bool batteryCutoff = false;
}

class HalPowerManager {
 public:
  bool lowBatteryCutoffTripped() const { return fake::batteryCutoff; }
};

inline HalPowerManager powerManager;
