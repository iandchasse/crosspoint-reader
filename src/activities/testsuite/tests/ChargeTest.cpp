#if CROSSPOINT_TEST_SUITE
// T2 records shared ST/CHG and legacy TP4056 STDBY at the SDK's sampling rate.
// P+ adds context when CHG is released; the operator supplies the actual setup.
#include <Arduino.h>
#include <BatteryMonitor.h>
#include <BoardConfig.h>
#include <ChargeLadderDecoder.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>

#include "ChargeBench.h"
#include "TestFactories.h"
#include "TestNames.h"
#include "TextBuffer.h"
#include "activities/testsuite/TestCatalog.h"
#include "activities/testsuite/TestScreen.h"

namespace testsuite {
namespace {

using State = BoardConfig::ChargeState;
using Decoder = freeink::battery_detail::ChargeLadderDecoder<BoardConfig::ChargeLadderWindow>;

constexpr unsigned long REDRAW_MS = 5000;
constexpr unsigned long MIN_SETTLE_MS = 1000;
constexpr int QUESTION_D2 = 1;
constexpr uint8_t HISTORY = 4;

// Stage 1 (HW-08, BRING_UP §4): on the cell the ladder sits at 2.20 V. Each
// sample since the stage was picked or the published state last changed (so the
// set-up's own transition is not counted) falls in one band:
// - at most 1350 mV, the low or charging band: the unpowered charger's
//   status path can pull down the node, so firmware cannot tell the cell from USB (FAIL,
//   at any sample count: a clamp seen once is a clamp);
// - 1350-2100 mV: a partial clamp by the unpowered charger (WARN);
// - 2300-2600 mV: above nominal, ladder tolerance or a weak ST (WARN; a clamp
//   only pulls the node down);
// - above 2600 mV, about 3.3 V: ST is not asserting (U2.8/R17; WARN beside the
//   state's FAIL).
// PASS or WARN needs RECENT samples; fewer record INFO.
constexpr uint16_t ON_BATTERY_NOMINAL_MIN_MV = 2100;
constexpr uint16_t ON_BATTERY_NOMINAL_MAX_MV = 2300;
constexpr uint16_t CLAMP_MAX_MV = 1350;
constexpr uint16_t ST_HIGH_ABOVE_MV = 2600;
constexpr uint8_t RECENT = 10;

constexpr char HW08_NOTE[] = "USB_STAT low on battery: check U2 ST, U11 CHG, D2 and USB_VBUS against a meter.";
constexpr char ST_NOTE[] =
    "USB_STAT at about 3.3 V on the cell: ST is not asserting. Check U2.8/R17 (BRING_UP section 4).";
constexpr char PARTIAL_NOTE[] =
    "USB_STAT at 1350-2100 mV on the cell: a partial clamp by the unpowered charger? Check USB_VBUS and D2.";
constexpr char ABOVE_NOTE[] =
    "USB_STAT at 2300-2600 mV on the cell: above nominal, not a clamp. Ladder tolerance, or a weak ST.";

// One bench state to set up and check. D2 lights whenever USB power is present,
// whatever the charger does (HARDWARE.md §3).
struct Stage {
  const char* title;
  const char* setup;
  chargebench::Setup setupKind;
  State expected() const { return chargebench::expectedState(setupKind); }
  bool usbConnected;
  bool d2Lit;
  bool clampCheck;
};

constexpr Stage STAGES[] = {
    {"1 Battery only", "Remove VBUS, keep the data path if collecting live. Check USB_VBUS near 0 V. Wait 10 samples.",
     chargebench::Setup::Battery, false, false, true},
    {"2 Charging", "Apply strong USB to a partly discharged cell/emulator. Verify actual charge current separately.",
     chargebench::Setup::StrongUsb, true, true, false},
    {"3 Weak USB",
     "Select this stage on battery. Wait for OnBattery, then apply weak USB. Verify the source on a meter.",
     chargebench::Setup::WeakUsb, true, true, false},
    {"4 Full / CHG released", "Verify float and taper. TP4056 has Complete; BQ21040 only reports CHG released.",
     chargebench::Setup::Terminated, true, true, false},
    {"5 Cell path opened",
     "Use the fixture's approved switched removal setup. A charged open P+ can resemble a full cell.",
     chargebench::Setup::OpenedOnUsb, true, true, false},
    {"6 Cold USB, empty J5", "De-energize, verify J5 empty, then cold start on USB. P+ should be below 1 V.",
     chargebench::Setup::ColdEmpty, true, true, false},
};
constexpr int STAGE_COUNT = static_cast<int>(sizeof(STAGES) / sizeof(STAGES[0]));

constexpr const char* D2_ANSWERS[] = {"D2 dark", "D2 lit"};
constexpr char D2_HEADING[] = "D2 (USB power LED)";
constexpr char D2_BODY[] = "Is D2 lit right now?";

Decoder::Params ladderParams() {
  const auto& ladder = BoardConfig::ACTIVE.chargeLadder;
  return {ladder.windows,         ladder.count,
          ladder.debounceSamples, ladder.completeStableSamples,
          ladder.blinkDeltaMv,    ladder.unknownHoldSamples};
}

class ChargeTest final : public TestScreen {
 public:
  ChargeTest(const TestInfo& info, GfxRenderer& renderer, MappedInputManager& mappedInput)
      : TestScreen(info, renderer, mappedInput) {}

 private:
  struct Change {
    unsigned long atMs;
    State from;
    State to;
    uint16_t mv;
    bool settleKnown;
    unsigned long settleMs;
  };

  void onStart() override {
    openedAt = millis();
    drawnAt = openedAt;
    diag = BatteryMonitor::chargeLadderDiagnostics();
    published = diag.published;
    runWindow = Decoder::classify(ladderParams(), static_cast<int32_t>(diag.lastMv));
    runStartMs = diag.lastSampleMs;
    usbConnected = gpio.isUsbConnected();
    noCellNotice = powerManager.noChargeableCell();
    startStage();
  }

  void onTick() override { observe(true); }
  void onQuestionTick() override { observe(false); }

  void observe(bool repaint) {
    const unsigned long now = millis();
    diag = BatteryMonitor::chargeLadderDiagnostics();
    bool changed = false;
    if (diag.samples != run.sequence) {
      const bool wasArmed = sawBattery;
      const State window = Decoder::classify(ladderParams(), static_cast<int32_t>(diag.lastMv));
      const auto setup = STAGES[stage].setupKind;
      const auto expected = chargebench::matchesWindow(setup, window) ? window : STAGES[stage].expected();
      const bool skipped = run.observe(diag.samples, diag.lastSampleMs, window, expected);
      if (skipped) {
        clearRecent();
        stageReached = false;
        sawBattery = false;
        runWindow = State::Unknown;
      }
      dirty = true;
      noteSample(static_cast<uint16_t>(diag.lastMv));
      // The run of samples in one window starts at its first sample.
      if (!chargebench::matchesWindow(setup, window)) stageReached = false;
      if (window == State::OnBattery && diag.published == State::OnBattery) sawBattery = true;
      if (window != State::OnBattery && window != State::Charging) sawBattery = false;
      changed = wasArmed != sawBattery;
      if (window != runWindow) {
        runWindow = window;
        runStartMs = diag.lastSampleMs;
      }
    }
    if (diag.published != published) {
      noteChange(now);
      changed = true;
    }
    if (gpio.wasUsbStateChanged()) {
      ++usbEdges;
      changed = true;
    }
    usbConnected = gpio.isUsbConnected();
    const bool noCell = powerManager.noChargeableCell();
    if (noCell != noCellNotice) {
      noCellNotice = noCell;
      changed = true;
    }
    if (repaint && (changed || (dirty && now - drawnAt >= REDRAW_MS))) {
      dirty = false;
      drawnAt = now;
      requestUpdate();
    }
  }

  // Stage 1's recent samples, since the stage was picked or the state last changed.
  void noteSample(const uint16_t mv) {
    recent[recentHead] = mv;
    recentHead = static_cast<uint8_t>((recentHead + 1) % RECENT);
    if (recentCount < RECENT) ++recentCount;
  }

  void clearRecent() {
    recentHead = 0;
    recentCount = 0;
  }

  struct RecentLevels {
    uint16_t lo = 0;
    uint16_t hi = 0;
    uint8_t clamped = 0;  // at most 1350 mV: the low or charging band
    uint8_t partial = 0;  // 1350-2100 mV
    uint8_t above = 0;    // 2300-2600 mV
    uint8_t stHigh = 0;   // above 2600 mV: ST not asserting
  };

  RecentLevels recentLevels() const {
    RecentLevels r;
    r.lo = UINT16_MAX;
    for (uint8_t i = 0; i < recentCount; ++i) {
      const uint16_t mv = recent[i];
      if (mv < r.lo) r.lo = mv;
      if (mv > r.hi) r.hi = mv;
      if (mv <= CLAMP_MAX_MV) {
        ++r.clamped;
      } else if (mv < ON_BATTERY_NOMINAL_MIN_MV) {
        ++r.partial;
      } else if (mv > ST_HIGH_ABOVE_MV) {
        ++r.stHigh;
      } else if (mv > ON_BATTERY_NOMINAL_MAX_MV) {
        ++r.above;
      }
    }
    if (recentCount == 0) r.lo = 0;
    return r;
  }

  void noteChange(const unsigned long now) {
    Change& c = history[historyHead];
    historyHead = static_cast<uint8_t>((historyHead + 1) % HISTORY);
    if (historyCount < HISTORY) ++historyCount;
    c.atMs = now;
    c.from = published;
    c.to = diag.published;
    c.mv = static_cast<uint16_t>(diag.lastMv);
    c.settleKnown = chargebench::settled(runWindow, c.to, runStartMs, diag.lastSampleMs);
    c.settleMs = c.settleKnown ? diag.lastSampleMs - runStartMs : 0;
    published = diag.published;
    clearRecent();
    stageReached = false;
    if (chargebench::matchesState(STAGES[stage].setupKind, published) &&
        (STAGES[stage].setupKind != chargebench::Setup::WeakUsb || (c.from == State::OnBattery && sawBattery))) {
      // Reject an ADC run which started before this stage was selected.
      stageReached = c.settleKnown && (now - runStartMs <= now - stageStartMs);
      stageSettle = c;
    }
  }

  void startStage() {
    diag = BatteryMonitor::chargeLadderDiagnostics();
    published = diag.published;
    stageReached = false;
    run = {diag.samples, diag.lastSampleMs, 0};
    sawBattery = false;
    runWindow = State::Unknown;
    runStartMs = diag.lastSampleMs;
    stageStartMs = millis();
    clearRecent();
  }

  const char* slotLabel(const Slot slot) const override {
    switch (slot) {
      case Slot::Confirm:
        return "Record";
      case Slot::Left:
        return "< Stage";
      case Slot::Right:
        return "Stage >";
      default:
        return nullptr;
    }
  }

  void onSlot(const Slot slot) override {
    if (slot == Slot::Confirm) {
      ask(QUESTION_D2, D2_HEADING, D2_BODY, D2_ANSWERS, 2, true);
      return;
    }
    const int step = slot == Slot::Left ? -1 : +1;
    stage = (stage + step + STAGE_COUNT) % STAGE_COUNT;
    startStage();
    drawnAt = millis();
    requestUpdate();
  }

  // --- the record --------------------------------------------------------------

  void onAnswer(const int question, const int answer) override {
    if (question != QUESTION_D2 || answer < 0) return;
    // The ladder kept going while the question was open: judge it as it is now.
    onTick();
    const Stage& s = STAGES[stage];
    const bool d2Lit = answer == 1;
    char fails[64] = "";
    char warns[48] = "";
    const auto fail = [&fails](const char* what) { addFailure(fails, sizeof(fails), what); };
    if (!chargebench::matchesState(s.setupKind, published) || diag.decoded != published || diag.disproved || diag.lost)
      fail("state");
    if (!chargebench::current(diag, millis())) fail("window");
    const uint16_t pplusMv = BatteryMonitor().readMillivoltsAveraged(16);
    const auto hint = bq21040::evidence(Decoder::classify(ladderParams(), diag.lastMv), pplusMv);
    if (!chargebench::acceptsNode(s.setupKind, published, pplusMv)) fail("pplus");
    if (usbConnected != s.usbConnected) fail("usb");
    if (d2Lit != s.d2Lit) fail("d2");
    const auto settleLimit = chargebench::statusSettleLimitMs(published);
    if (stageReached && (stageSettle.settleMs < MIN_SETTLE_MS || stageSettle.settleMs > settleLimit)) fail("settle");
    const RecentLevels recentNow = recentLevels();
    if (s.clampCheck) {
      if (recentNow.clamped > 0) fail("hw08_clamp");
      if (recentNow.stHigh > 0) addFailure(warns, sizeof(warns), "st_not_asserting");
      if (recentNow.partial > 0) addFailure(warns, sizeof(warns), "partial_clamp");
      if (recentNow.above > 0) addFailure(warns, sizeof(warns), "above_nominal");
    }
    // Stage 1 passes or warns only on RECENT samples since the last change.
    const bool tooFew = run.matches < (s.clampCheck ? RECENT : 2) || (s.clampCheck && recentCount < RECENT);
    const bool needsTransition = s.setupKind == chargebench::Setup::WeakUsb && !stageReached;
    char settle[16];
    if (stageReached && stageSettle.settleKnown) {
      snprintf(settle, sizeof(settle), "%lums", stageSettle.settleMs);
    } else {
      snprintf(settle, sizeof(settle), "n/a");
    }
    char extra[112] = "";
    if (s.clampCheck) {
      snprintf(extra, sizeof(extra), " recent=%u-%u/%u clamped=%u partial=%u above=%u st_high=%u", recentNow.lo,
               recentNow.hi, recentCount, recentNow.clamped, recentNow.partial, recentNow.above, recentNow.stHigh);
      if (tooFew) appendf(extra, sizeof(extra), " too_few_samples=%u/%u", recentCount, RECENT);
    }
    const Verdict verdict = fails[0] != '\0'              ? Verdict::Fail
                            : (tooFew || needsTransition) ? Verdict::Info
                            : warns[0] != '\0'            ? Verdict::Warn
                                                          : Verdict::Pass;
    record(verdict,
           "stage=%d charger=compatible pplus_mv=%u bq_hint=%s stage_s=%lu state=%s decoded=%s mv=%lu usb=%d d2=%s "
           "settle=%s lost=%d disproved=%d samples=%lu no_cell=%d%s warns=%s fails=%s",
           stage + 1, pplusMv, bq21040::name(hint), (millis() - stageStartMs) / 1000UL, chargeStateName(published),
           chargeStateName(diag.decoded), static_cast<unsigned long>(diag.lastMv), usbConnected ? 1 : 0,
           d2Lit ? "lit" : "dark", settle, diag.lost ? 1 : 0, diag.disproved ? 1 : 0,
           static_cast<unsigned long>(run.matches), noCellNotice ? 1 : 0, extra, warns[0] == '\0' ? "none" : warns,
           fails[0] == '\0' ? "none" : fails);
  }

  // --- the screen --------------------------------------------------------------

  void drawBody(TestPage& page) const override {
    const Stage& s = STAGES[stage];
    const auto& ladder = BoardConfig::ACTIVE.chargeLadder;
    page.heading(s.title);
    if (s.setupKind == chargebench::Setup::WeakUsb && !stageReached) {
      page.paragraph(sawBattery
                         ? "Battery sample captured. Apply weak USB now."
                         : "Wait on the cell for a fresh battery sample. Return to the cell after a sampling gap.",
                     2);
    }
    page.paragraph(s.setup, 3);
    page.setCompact(true);
    const char* expected = s.setupKind == chargebench::Setup::Terminated    ? "complete or USB idle"
                           : s.setupKind == chargebench::Setup::OpenedOnUsb ? "no battery or USB idle"
                                                                            : chargeStateName(s.expected());
    page.rowf("Expect", "%s, USB %s, D2 %s", expected, s.usbConnected ? "yes" : "no", s.d2Lit ? "lit" : "dark");
    page.gap(4);
    if (!diag.sampled) {
      page.row("USB_STAT", "not sampled yet");
    } else {
      const State window = Decoder::classify(ladderParams(), static_cast<int32_t>(diag.lastMv));
      page.rowf("USB_STAT (16 samples, 1 Hz)", "%lu mV, window %s", static_cast<unsigned long>(diag.lastMv),
                chargeStateName(window));
    }
    page.rowf("Published / decoded", "%s / %s", chargeStateName(published), chargeStateName(diag.decoded));
    page.rowf("Candidate / outside", "%s %u/%u, %u/%u", chargeStateName(diag.candidate), diag.candidateRun,
              ladder.debounceSamples, diag.unknownRun, ladder.unknownHoldSamples);
    page.rowf("isUsbConnected / changes", "%s / %u", usbConnected ? "yes" : "no", usbEdges);
    // The reader's header and status bar on external power with no chargeable cell.
    if (noCellNotice) {
      page.rowf("Reader's battery label", "%s (no cell, or one too flat to charge)", tr(STR_NO_BATTERY));
    } else {
      page.row("Reader's battery label", "the percentage");
    }
    char trend[32];
    if (diag.trendSamples > 0) {
      snprintf(trend, sizeof(trend), "%u of 5 from %u mV", diag.trendSamples, diag.trendStartMv);
    } else {
      snprintf(trend, sizeof(trend), "idle");
    }
    page.rowf("Lost / P+ cross-check", "%s / %s%s", diag.lost ? "YES" : "no", diag.disproved ? "DISPROVED, " : "",
              trend);
    page.rowf("Samples / last", "%lu / %.1f s ago", static_cast<unsigned long>(diag.samples),
              diag.sampled ? static_cast<double>(millis() - diag.lastSampleMs) / 1000.0 : 0.0);
    RecentLevels recentNow{};
    if (s.clampCheck) {
      recentNow = recentLevels();
      if (recentCount == 0) {
        page.rowf("Recent samples (2100-2300 mV)", "0 of %u since the change, wait", RECENT);
      } else {
        page.rowf("Recent samples (2100-2300 mV)", "%u of %u%s, %u-%u mV", recentCount, RECENT,
                  recentCount < RECENT ? ", wait" : "", recentNow.lo, recentNow.hi);
        page.rowf("Clamped / partial / above / 3.3 V", "%u / %u / %u / %u", recentNow.clamped, recentNow.partial,
                  recentNow.above, recentNow.stHigh);
      }
    }
    page.setCompact(false);
    const char* note = nullptr;
    if (s.clampCheck) {
      note = recentNow.clamped > 0   ? HW08_NOTE
             : recentNow.stHigh > 0  ? ST_NOTE
             : recentNow.partial > 0 ? PARTIAL_NOTE
             : recentNow.above > 0   ? ABOVE_NOTE
                                     : nullptr;
    }
    if (note != nullptr) {
      page.gap(4);
      page.paragraph(note, 4);
    }
    page.gap(4);
    page.setCompact(true);
    page.heading("Changes (time on this screen)");
    if (historyCount == 0) page.row("none yet", "");
    for (uint8_t i = 0; i < historyCount; ++i) {
      // Newest first.
      const Change& c = history[(historyHead + HISTORY - 1 - i) % HISTORY];
      const unsigned long t = (c.atMs - openedAt) / 1000UL;
      char label[48];
      snprintf(label, sizeof(label), "%lu:%02lu %s > %s", t / 60UL, t % 60UL, chargeStateName(c.from),
               chargeStateName(c.to));
      if (c.settleKnown) {
        page.rowf(label, "%u mV, %.1f s", c.mv, static_cast<double>(c.settleMs) / 1000.0);
      } else {
        page.rowf(label, "%u mV", c.mv);
      }
    }
    page.setCompact(false);
  }

  BatteryMonitor::ChargeLadderDiagnostics diag;
  unsigned long openedAt = 0;
  unsigned long drawnAt = 0;
  State published = State::Unknown;
  State runWindow = State::Unknown;
  uint32_t runStartMs = 0;
  bool dirty = false;
  bool usbConnected = false;
  bool noCellNotice = false;  // HalPowerManager::noChargeableCell()
  unsigned usbEdges = 0;
  int stage = 0;
  unsigned long stageStartMs = 0;
  chargebench::SampleRun run;
  bool sawBattery = false;
  bool stageReached = false;
  Change stageSettle{};
  Change history[HISTORY] = {};
  uint8_t historyHead = 0;
  uint8_t historyCount = 0;
  uint16_t recent[RECENT] = {};
  uint8_t recentHead = 0;
  uint8_t recentCount = 0;
};

}  // namespace

std::unique_ptr<Activity> createChargeTest(const TestInfo& info, GfxRenderer& renderer,
                                           MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<ChargeTest>(info, renderer, mappedInput);
}

}  // namespace testsuite
#endif
