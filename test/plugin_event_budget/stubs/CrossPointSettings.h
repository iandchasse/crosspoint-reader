#pragma once
struct MockSettings {
  unsigned long getSleepTimeoutMs() const { return 300000; }
};
inline MockSettings SETTINGS;
