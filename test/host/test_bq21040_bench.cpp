#include <ChargeLadderDecoder.h>

#include <cstdio>
#include <initializer_list>

#include "../../src/activities/testsuite/tests/ChargeBench.h"

using namespace testsuite::chargebench;
using Decoder = freeink::battery_detail::ChargeLadderDecoder<BoardConfig::ChargeLadderWindow>;

int main() {
  const auto ladder = bq21040::compatibleReaderLadder();
  const Decoder::Params p = {ladder.windows,         ladder.count,
                             ladder.debounceSamples, ladder.completeStableSamples,
                             ladder.blinkDeltaMv,    ladder.unknownHoldSamples};
  struct Reading {
    Setup setup;
    int stat;
    int pplus;
    bool pass;
  };
  const Reading bench[] = {{Setup::Battery, 2200, 3800, true},      {Setup::StrongUsb, 1115, 3740, true},
                           {Setup::WeakUsb, 954, 3730, true},       {Setup::Terminated, 3300, 4200, true},
                           {Setup::OpenedOnUsb, 3300, 4100, true},  {Setup::OpenedOnUsb, 3300, 100, true},
                           {Setup::ColdEmpty, 3300, 125, true},     {Setup::ColdEmpty, 3300, 4190, false},
                           {Setup::OpenedOnUsb, 3300, 4251, false}, {Setup::Terminated, 550, 4170, true},
                           {Setup::Terminated, 3300, 3400, false},  {Setup::StrongUsb, 2200, 3800, false},
                           {Setup::WeakUsb, 3300, 3800, false},     {Setup::Battery, 1115, 3800, false},
                           {Setup::ColdEmpty, 410, 0, false},       {Setup::OpenedOnUsb, 410, 4100, false}};
  unsigned failures = 0;
  const auto check = [&](bool ok) {
    if (!ok) ++failures;
  };
  struct Sample {
    bool sampled, lost, disproved;
    State published, decoded;
    uint32_t lastSampleMs, lastMv;
  };
  Sample sample{true, false, false, State::Charging, State::Charging, 1000, 954};
  check(current(sample, 2500));
  check(!current(sample, 2501));
  sample.lastMv = 1500;
  check(!current(sample, 1200));
  sample.lastMv = 1115;
  sample.published = State::OnBattery;
  check(!current(sample, 1200));
  sample.published = sample.decoded = State::NoBattery;
  sample.lastMv = 410;
  check(current(sample, 1200));
  sample.lastMv = 1115;
  check(!current(sample, 1200));
  check(matchesState(Setup::Terminated, State::Complete));
  check(matchesState(Setup::OpenedOnUsb, State::NoBattery));
  check(acceptsNode(Setup::OpenedOnUsb, State::NoBattery, 4200));
  check(!acceptsNode(Setup::Terminated, State::Complete, 3900));
  check(statusSettleLimitMs(State::Charging) == 3000);
  check(statusSettleLimitMs(State::Complete) == 10000);
  check(statusSettleLimitMs(State::NoBattery) == 10000);
  check(8000 <= statusSettleLimitMs(State::Complete));
  check(8000 > statusSettleLimitMs(State::Charging));
  Decoder blink;
  bool sawBlink = false;
  for (uint32_t sequence = 1; sequence <= 12; ++sequence) {
    const int mv = sequence % 2 ? 550 : 410;
    const auto raw = Decoder::classify(p, mv);
    const auto before = blink.state();
    const auto published = blink.feed(p, mv);
    if (published != before && published == State::NoBattery) {
      const uint32_t sampleAt = sequence * 1000;
      check(settled(raw, published, 1000, sampleAt));
      check(sampleAt - 1000 <= statusSettleLimitMs(published));
      sawBlink = true;
    }
  }
  check(sawBlink);
  check(settled(State::Complete, State::NoBattery, 1000, 12000));
  check(11000 > statusSettleLimitMs(State::NoBattery));
  SampleRun run{UINT32_MAX, 2000, 0};
  check(!run.observe(0, 3000, State::Charging, State::Charging) && run.matches == 1);
  check(!run.observe(1, 4000, State::Charging, State::Charging) && run.matches == 2);
  check(run.observe(3, 6000, State::Charging, State::Charging) && run.matches == 1);
  check(!run.observe(4, 7000, State::Unknown, State::Charging) && run.matches == 0);
  check(run.observe(5, 11000, State::Charging, State::Charging) && run.matches == 1);
  for (auto setup : {Setup::Battery, Setup::StrongUsb, Setup::WeakUsb}) {
    const auto state = expectedState(setup);
    for (int mv : {0, 999, 1000, 4250, 4251}) {
      check(acceptsNode(setup, state, mv) == (mv >= 1000 && mv <= 4250));
    }
  }
  for (const Reading& r : bench) {
    const auto raw = Decoder::classify(p, r.stat);
    const bool pass = matchesState(r.setup, raw) && acceptsNode(r.setup, raw, r.pplus);
    if (pass != r.pass) ++failures;
  }
  std::printf("Compatible T2/P4: %zu bench setups plus 40 sample/voltage/timing checks, %u failures\n",
              sizeof(bench) / sizeof(bench[0]), failures);
  return failures != 0;
}
