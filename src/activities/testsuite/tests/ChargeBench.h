#pragma once

#include <Bq21040Status.h>

namespace testsuite::chargebench {

using bq21040::Evidence;
using bq21040::State;

constexpr State windowState(State state) { return state == State::NoBattery ? State::Complete : state; }

constexpr uint32_t statusSettleLimitMs(State state) {
  return state == State::Complete || state == State::NoBattery ? 10000U : 3000U;
}

constexpr bool settled(State rawWindow, State published, uint32_t firstAt, uint32_t lastAt) {
  return published != State::Unknown && rawWindow == windowState(published) && firstAt != lastAt;
}

enum class Setup { Battery, StrongUsb, WeakUsb, Terminated, OpenedOnUsb, ColdEmpty };

constexpr State expectedState(Setup setup) {
  switch (setup) {
    case Setup::Battery:
      return State::OnBattery;
    case Setup::StrongUsb:
    case Setup::WeakUsb:
      return State::Charging;
    default:
      return State::ExternalIdle;
  }
}

constexpr bool matchesState(Setup setup, State state) {
  if (setup == Setup::Terminated && state == State::Complete) return true;
  if (setup == Setup::OpenedOnUsb && state == State::NoBattery) return true;
  return state == expectedState(setup);
}

constexpr bool matchesWindow(Setup setup, State state) {
  return matchesState(setup, state) || (setup == Setup::OpenedOnUsb && state == State::Complete);
}

// A published status may be retained through transient invalid voltages.
template <typename Sample>
bool current(const Sample& sample, uint32_t now) {
  if (!sample.sampled || now - sample.lastSampleMs > 1500 || sample.published != sample.decoded || sample.lost ||
      sample.disproved)
    return false;
  constexpr auto ladder = bq21040::compatibleReaderLadder();
  const auto state = windowState(sample.published);
  for (uint8_t i = 0; i < ladder.count; ++i) {
    const auto& window = ladder.windows[i];
    if (window.state == state) return sample.lastMv >= window.minMv && sample.lastMv <= window.maxMv;
  }
  return false;
}

// The SDK sequence is unsigned and can wrap. A lost sample cannot be reconstructed
// from the newest ADC value. Restart the run and require a new source edge.
struct SampleRun {
  uint32_t sequence = 0;
  uint32_t atMs = 0;
  uint32_t matches = 0;

  bool observe(uint32_t next, uint32_t now, State raw, State expected) {
    const bool gap = next - sequence != 1 || now - atMs > 3000;
    if (gap || raw != expected) matches = 0;
    if (raw == expected && matches != UINT32_MAX) ++matches;
    sequence = next;
    atMs = now;
    return gap;
  }
};

constexpr bool acceptsNode(Setup setup, State state, uint16_t pplusMv) {
  if (!matchesState(setup, state)) return false;
  const auto hint = bq21040::evidence(state, pplusMv);
  if (pplusMv > bq21040::MAX_EXPECTED_MV) return false;
  if (setup != Setup::OpenedOnUsb && setup != Setup::ColdEmpty && pplusMv < bq21040::LOW_NODE_MV) return false;
  switch (setup) {
    case Setup::Battery:
      return hint == Evidence::MuxBattery;
    case Setup::StrongUsb:
    case Setup::WeakUsb:
      return hint == Evidence::ChgAsserted;
    case Setup::Terminated:
      return state == State::Complete ? pplusMv >= bq21040::FULL_NODE_MIN_MV : hint == Evidence::FullTopupOrRemoved;
    case Setup::OpenedOnUsb:
      return state == State::NoBattery || hint == Evidence::LowNode || hint == Evidence::ChargeOffLow ||
             hint == Evidence::FullTopupOrRemoved;
    case Setup::ColdEmpty:
      return hint == Evidence::LowNode;
  }
  return false;
}

}  // namespace testsuite::chargebench
