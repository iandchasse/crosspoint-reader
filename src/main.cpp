#include <Arduino.h>
#include <BatteryMonitor.h>
#include <BlePageTurner.h>
#include <BoardConfig.h>
#include <Epub.h>
#include <FontCacheManager.h>
#include <FontDecompressor.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalMemory.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <HalSystem.h>
#include <HalTiltSensor.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <PowerManager.h>
#include <SPI.h>
#include <TrustedTime.h>
#include <VectorFontSupport.h>
#include <WiFi.h>
#include <XteinkDetect.h>
#ifdef CROSSPOINT_PACKED_BUILTIN_FONTS
#include <BuiltinFontsShared.generated.h>
#else
// Builds and runs, but without the shared tables and compact glyph records.
#warning "share_builtin_tables.py did not run; built-in fonts are unpacked and use more flash"
#include <builtinFonts/all.h>
#endif
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "KOReaderCredentialStore.h"
#include "LcpPassphraseStore.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "OpdsTokenStore.h"
#include "RecentBooksStore.h"
#include "SdCardFontSystem.h"
#include "WifiCredentialStore.h"
#include "activities/Activity.h"
#include "activities/ActivityManager.h"
#include "activities/settings/SdFirmwareUpdateActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/CrossPointWebServer.h"
#include "platform/UsbSerialJtagHandoff.h"
#include "sync/SyncEngine.h"
#include "util/ButtonNavigator.h"
#include "util/PluginEvents.h"
#include "util/ScreenshotUtil.h"
#include "util/SlideSwitch.h"
#include "util/TaskWatchdog.h"
#include "util/Timezones.h"
#if FREEINK_CAP_POWER_POLICY
#include "util/RenderWatchdog.h"
#endif
#if CROSSPOINT_TEST_SUITE
#include "activities/testsuite/TestSuite.h"
#include "activities/testsuite/tests/RenderWatchdogTest.h"
#endif
#if SILKSCREEN_BATLOG
#include <BatteryLog.h>

#include "util/BatteryLogWriter.h"
#endif

#if CROSSPOINT_VECTOR_FONTS
// Rendering (incl. FreeType TTF rasterization) runs on the Arduino loop task.
// The default 8 KB stack overflows inside FreeType's FT_Open_Face / variable-font
// parsing. This runtime override applies even with the prebuilt (dio_opi) core,
// where CONFIG_ARDUINO_LOOP_STACK_SIZE from sdkconfig is baked in and ignored.
// Vector-font boards only: without TTF the stock loop stack has always sufficed,
// and non-PSRAM boards need the 16KB back in DRAM.
SET_LOOP_TASK_STACK_SIZE(24 * 1024)
#endif

GfxRenderer renderer(display);
MappedInputManager mappedInputManager(gpio, renderer);
ActivityManager activityManager(renderer, mappedInputManager);
FontDecompressor fontDecompressor;
SdCardFontSystem sdFontSystem;
FontCacheManager fontCacheManager(renderer.getFontMap(), renderer.getSdCardFonts(), renderer.getTtfFonts());
static unsigned long allowSleepAt = 0;

#if !CROSSPOINT_TEST_SUITE
// Debug hook: CMD:WIFI:<ssid>:<password> over serial joins WiFi and starts
// the web server directly, bypassing on-device button navigation. Useful for
// exercising the web server (e.g. reproducing network-related bugs) without
// physical access to the device.
static bool debugWifiConnecting = false;
static unsigned long debugWifiStartedAt = 0;
// A join that has not finished by then is a bad network or credentials; the
// hook gives up so the device can return to its normal sleep behavior.
static constexpr unsigned long kWifiDebugConnectTimeoutMs = 30000;
static std::unique_ptr<CrossPointWebServer> debugWebServer;
#endif

// Fonts
EpdFont notosans14RegularFont(&notosans_14_regular);
EpdFont notosans14BoldFont(&notosans_14_bold);
EpdFont notosans14ItalicFont(&notosans_14_italic);
EpdFont notosans14BoldItalicFont(&notosans_14_bolditalic);
EpdFontFamily notosans14FontFamily(14, &notosans14RegularFont, &notosans14BoldFont, &notosans14ItalicFont,
                                   &notosans14BoldItalicFont);
#ifndef OMIT_FONTS
EpdFont notosans12RegularFont(&notosans_12_regular);
EpdFont notosans12BoldFont(&notosans_12_bold);
EpdFont notosans12ItalicFont(&notosans_12_italic);
EpdFont notosans12BoldItalicFont(&notosans_12_bolditalic);
EpdFontFamily notosans12FontFamily(12, &notosans12RegularFont, &notosans12BoldFont, &notosans12ItalicFont,
                                   &notosans12BoldItalicFont);
EpdFont notosans16RegularFont(&notosans_16_regular);
EpdFont notosans16BoldFont(&notosans_16_bold);
EpdFont notosans16ItalicFont(&notosans_16_italic);
EpdFont notosans16BoldItalicFont(&notosans_16_bolditalic);
EpdFontFamily notosans16FontFamily(16, &notosans16RegularFont, &notosans16BoldFont, &notosans16ItalicFont,
                                   &notosans16BoldItalicFont);
EpdFont notosans18RegularFont(&notosans_18_regular);
EpdFont notosans18BoldFont(&notosans_18_bold);
EpdFont notosans18ItalicFont(&notosans_18_italic);
EpdFont notosans18BoldItalicFont(&notosans_18_bolditalic);
EpdFontFamily notosans18FontFamily(18, &notosans18RegularFont, &notosans18BoldFont, &notosans18ItalicFont,
                                   &notosans18BoldItalicFont);

#endif  // OMIT_FONTS

EpdFont smallFont(&ubuntu_8_regular);
EpdFontFamily smallFontFamily(8, &smallFont);

EpdFont ui10RegularFont(&ubuntu_10_regular);
EpdFont ui10BoldFont(&ubuntu_10_bold);
EpdFontFamily ui10FontFamily(10, &ui10RegularFont, &ui10BoldFont);

EpdFont ui12RegularFont(&ubuntu_12_regular);
EpdFont ui12BoldFont(&ubuntu_12_bold);
EpdFontFamily ui12FontFamily(12, &ui12RegularFont, &ui12BoldFont);

// Definitions for SilentRestart.h. RTC_NOINIT survives ESP.restart() but not power loss.
RTC_NOINIT_ATTR uint32_t silentRebootMagic;
RTC_NOINIT_ATTR uint32_t silentRebootTarget;
RTC_NOINIT_ATTR uint32_t silentRebootPayload;
constexpr uint32_t SILENT_REBOOT_MAGIC = 0xC1EAB007;
constexpr uint32_t SILENT_REBOOT_TARGET_HOME = 0;
constexpr uint32_t SILENT_REBOOT_TARGET_READER = 1;
constexpr uint32_t SILENT_REBOOT_TARGET_SETTINGS = 2;
constexpr uint32_t SILENT_REBOOT_TARGET_JOIN_NETWORK = 3;
constexpr uint32_t SILENT_REBOOT_TARGET_MAX = SILENT_REBOOT_TARGET_JOIN_NETWORK;
constexpr uint32_t SILENT_REBOOT_LIGHT_ON = 1U << 0;
constexpr uint32_t SILENT_REBOOT_SUPPRESS_POWER = 1U << 1;

// PowerConfig::earlyWakeDecision: Short Power Button Press lives on SD, which the
// early sleep-or-boot decision must not wait for. Every sleep entry that had the
// settings loaded leaves its wake rule here (RTC memory survives deep sleep);
// any other value, such as a power-on's garbage, means unknown.
RTC_NOINIT_ATTR uint32_t sleepWakePolicy;
constexpr uint32_t WAKE_POLICY_HOLD = 0x57414B48;   // "WAKH": the button must still be held at verification
constexpr uint32_t WAKE_POLICY_CLICK = 0x57414B43;  // "WAKC": a click wakes (Short Power Button Press = Sleep)
static bool settingsLoaded = false;

// PowerConfig::abnormalResetLimit counts resets in a row; a session that stays up
// this long ends the run.
constexpr unsigned long HEALTHY_UPTIME_MS = 60UL * 1000UL;

// Consume the release of the power button that woke the device.
static bool wakePowerReleasePending = false;

// PowerConfig::wakeNoInputTimeoutS: armed by a power-button wake that boots,
// disarmed by the first key, touch or tilt input after it.
static bool wakeNoInputArmed = false;
// PowerConfig::storageErrorSleepS: setup() ended on the SD-card error screen.
static bool storageErrorScreen = false;

// FrontlightConfig::monitorAdc: a tripped light is switched off and the saved
// preference with it, so no wake, restart or power cycle turns the boost on
// into the fault again; the user switching it on is the retry. A switch-on still
// deciding its load (FrontlightConfig::loadProbeWindowMs) is not a trip: its
// result is settled first, and a "no light" one is the HAL's notice instead.
// Returns true when it switched a tripped light off. From the loop task only (the
// trip itself happens on the esp_timer task).
static bool handleFrontlightTrip() {
  if (!Frontlight.present()) return false;
  Frontlight.update();
  if (!Frontlight.fault() || Frontlight.switchOnPending()) return false;
  Frontlight.setOn(false);
  LOG_ERR("LIGHT", "Front light tripped its LED over-voltage monitor; switched off until switched on again");
  if (SETTINGS.frontlightOn != 0) {
    SETTINGS.frontlightOn = 0;
    SETTINGS.saveToFile();
  }
  return true;
}

#if FREEINK_CAP_FRONTLIGHT_PROBE && !CROSSPOINT_TEST_SUITE
// "No front light detected. Wait about 10 s before connecting a light." The
// boost has just run with no load, or a trip took it off near its OVP level
// (HARDWARE.md 13.1), and plugging a light in before C9 has fallen discharges it
// through one string.
static void showFrontlightNotFound() {
  RenderLock lock;
  GUI.drawWrappedPopup(renderer, tr(STR_FRONTLIGHT_NOT_DETECTED), 3);
}

// FrontlightConfig::loadProbeWindowMs: the one message, with the wait the boost's
// charged output needs before a light is plugged in, for every way the boost ran
// with nothing to light or went off near its OVP level (an over-voltage trip
// means no light connected):
// - a switch-on the user asked for that found no light (HalFrontlight has already
//   left it off): the light is saved as off, as it now is. The light panel shows
//   the message itself while it is open (Activity::showsFrontlightNotice()).
// - a restore at boot that found none (Restore Light on Wake, or a silent
//   restart's replay): the saved "on" stays for the next eligible wake.
// - a trip in use, or a switch-on whose second string the rail blocked
//   (handleFrontlightTrip() saves the light as off).
// The light controls stay where they are, so switching it on again is the retry.
// The popup waits for the second loop pass, once the first pass has started the
// first screen's render, which it must not go under. The screen is first drawn
// again from the settled state, so a light checkbox drawn while the switch-on
// was still deciding (or before a trip) does not stay checked beside the popup.
// From the loop task only.
static void handleFrontlightNotices() {
  static bool firstPassDone = false;
  static bool startupNoticeDue = false;
  if (Frontlight.takeStartupNotice()) startupNoticeDue = true;
#if FREEINK_DEVICE_SILKSCREEN
  if (startupNoticeDue && firstPassDone && display.firstPaintMs() != 0) {
    startupNoticeDue = false;
    activityManager.requestUpdateAndWait();
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_FRONTLIGHT_STARTUP_FAILED));
  }
#endif
  static bool noticeDue = false;
  if (handleFrontlightTrip()) noticeDue = true;
  if (Frontlight.takeRestoreNoLightNotice()) noticeDue = true;
  if (!activityManager.showsFrontlightNotice() && Frontlight.takeNoLightNotice()) {
    if (SETTINGS.frontlightOn != 0) {
      SETTINGS.frontlightOn = 0;
      SETTINGS.saveToFile();
    }
    noticeDue = true;
  }
  if (noticeDue && firstPassDone) {
    noticeDue = false;
    activityManager.requestUpdateAndWait();
    showFrontlightNotFound();
  }
  firstPassDone = true;
}

// FrontlightConfig::loadProbeWindowMs: a single-colour light. The SDK records the
// missing string until a cold boot; saving the warmth on the string that is
// there keeps a cold boot (and Restore Light on Wake) from selecting the missing
// one again. Only a warmth that selects the missing string changes, so the
// user's own value otherwise stays. From the loop task only.
static void keepWarmthOnPresentString() {
  uint8_t warmth = SETTINGS.frontlightWarmth;
  if (Frontlight.stringMissing(true) && warmth >= 50) warmth = 0;
  if (Frontlight.stringMissing(false) && warmth < 50) warmth = 100;
  if (warmth == SETTINGS.frontlightWarmth) return;
  LOG_INF("LIGHT", "Warmth saved as %u%%: the %s string is missing", warmth, warmth == 0 ? "warm" : "cool");
  SETTINGS.frontlightWarmth = warmth;
  SETTINGS.saveToFile();
}
#endif

// How the device is coming back to life, resolved once at boot. Both resume
// flows suppress the splash and leave the panel holding its pre-boot frame; a
// plain boot shows the splash. See setup() for the resolution.
enum class BootResume : uint8_t {
  Splash,          // cold boot, flash, panic, or plain reboot
  Silent,          // heap-defrag ESP.restart() (RTC flag; lost on power loss)
  SplashlessWake,  // wake from deep sleep with the splash suppressed by the SD flag
};

// Latched true once enterDeepSleep() commits to sleeping, before it tears down
// the current activity. WiFi activities call silentRestart() in onExit() to
// clear heap fragmentation on the way out, but deep sleep is a full chip reset
// on wake and already clears the heap, so rebooting here would just power the
// device back up against the user's sleep gesture. Never cleared:
// startDeepSleep() does not return, so a set latch only ends at the wakeup reset.
static bool deepSleepInProgress = false;
static unsigned long lastInputTime = 0;

// Screens that block auto-sleep can hold one static image for as long as they
// run. Once input stops, power the panel down as sleep does; the next paint wakes it.
// The EEGO A4 does this on every screen, as its stock firmware does: its panel
// fuzzes and shows earlier screens when left powered. Its driver times the
// power-off itself, 500 ms after the last refresh, whatever the input does.
static void idleDisplayWhileAwake() {
  if (!BoardConfig::isEegoA4() && (!activityManager.preventAutoSleep() || millis() - lastInputTime < 30000)) return;
  RenderLock lock(RenderLock::Mode::Try);
  if (lock.ownsLock()) display.controllerIdle();
}

// A silent restart is internal maintenance, so the light must come back exactly
// as the user left it. SETTINGS.frontlightOn is the saved preference and
// legitimately diverges from the live state (a wake with Restore Light on Wake
// off leaves the light off while the saved "was on" preference is kept), so
// carry the live state across the reboot instead of re-deriving it from
// settings. Cleared with the magic in setup().
static void armSilentReboot(const uint32_t target) {
#if SILKSCREEN_BATLOG
  freeink::batterylog::carry();
#endif
  silentRebootTarget = target;
  silentRebootPayload = Frontlight.isOn() ? SILENT_REBOOT_LIGHT_ON : 0;
  if (mappedInputManager.suppressPowerAfterRestart()) silentRebootPayload |= SILENT_REBOOT_SUPPRESS_POWER;
  silentRebootMagic = SILENT_REBOOT_MAGIC;
}

// Returns instead of rebooting when sleep supersedes the reboot; callers keep
// running in that case.
static void silentRestartTo(const uint32_t target, const char* targetName) {
  if (deepSleepInProgress) return;  // sleeping supersedes the heap-defrag reboot
  armSilentReboot(target);
  LOG_DBG("MAIN", "Silent restart (target=%s)", targetName);
  // E-ink retains the previous frame until the target's first paint lands
  // (~2-3s). Without an overlay, users don't see the reboot and fire input
  // through to the new activity. On Home, Select on the default
  // selectorIndex=0 opens the most-recent book, looking like a trampoline back
  // to the reader they just exited.
  GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  delay(50);
  ESP.restart();
}

void silentRestart() { silentRestartTo(SILENT_REBOOT_TARGET_HOME, "home"); }

void silentRestartToReader() { silentRestartTo(SILENT_REBOOT_TARGET_READER, "reader"); }

void silentRestartToSettings() { silentRestartTo(SILENT_REBOOT_TARGET_SETTINGS, "settings"); }

void silentRestartToJoinNetwork() {
  if (deepSleepInProgress) return;
#if FREEINK_CAP_TOUCH
  // A software reset would cycle touch/frontlight rails; those boards proceed
  // into Join Network without the fresh-heap reboot (return, don't stop WiFi —
  // this runs on the way *in*, unlike the exit-time silentRestart()).
  if (BoardConfig::hasTouch()) return;
#endif
  armSilentReboot(SILENT_REBOOT_TARGET_JOIN_NETWORK);
  LOG_DBG("MAIN", "Silent restart (target=join-network)");
  GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  delay(50);
  ESP.restart();
}

void restartToHomeAfterStorageHandoff() {
  if (deepSleepInProgress) return;  // sleeping supersedes the storage handoff reboot
  armSilentReboot(SILENT_REBOOT_TARGET_HOME);
  LOG_DBG("MAIN", "Restart after storage handoff (target=home)");
  GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  delay(50);
  handoffUsbOtgToSerialJtag();
  ESP.restart();
}

void toggleFrontlight() {
  if (!Frontlight.present()) return;
  const bool lightOn = !Frontlight.isOn();
  Frontlight.setOn(lightOn);
  SETTINGS.frontlightOn = lightOn ? 1 : 0;
  SETTINGS.saveToFile();
  LOG_INF("LIGHT", "Frontlight toggled %s", lightOn ? "on" : "off");
}

// Applies the slide switch's position to the bound function at boot, on each
// change, and when its binding changes; the physical position stays the source
// of truth, as on stock.
void handleSlideSwitch() {
  static int appliedAction = -1;
  static int appliedOn = -1;
  if (!gpio.hasToggleSwitch()) return;
  // Compare the position, not the change edge: transfer loops poll input and
  // clear the edge before this runs.
  const bool on = gpio.isToggleSwitchOn();
  if (appliedAction == SETTINGS.slideSwitchAction && appliedOn == static_cast<int>(on)) return;
  appliedAction = SETTINGS.slideSwitchAction;
  appliedOn = on;
  switch (SETTINGS.slideSwitchAction) {
    case CrossPointSettings::SLIDE_SWITCH_NIGHT_MODE:
      if ((SETTINGS.screenInverted != 0) == on) return;
      SETTINGS.screenInverted = on ? 1 : 0;
      break;
    case CrossPointSettings::SLIDE_SWITCH_TOUCH_CONTROLS:
      if ((SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF) == on) return;
      SETTINGS.touchReaderControls = on ? CrossPointSettings::TOUCH_READER_ON : CrossPointSettings::TOUCH_READER_OFF;
      break;
    default:
      // Also compare the saved state: setup() lit the light from the switch
      // without updating it.
      if (!Frontlight.present() || (Frontlight.isOn() == on && (SETTINGS.frontlightOn != 0) == on)) return;
      Frontlight.setOn(on);
      SETTINGS.frontlightOn = on ? 1 : 0;
      break;
  }
  SETTINGS.saveToFile();
  activityManager.requestUpdate();
  LOG_INF("SWITCH", "Slide switch %s", on ? "on" : "off");
}

// Bluetooth page turner (lib/BlePageTurner): what the module may ask of this firmware. The module
// owns the radio; loop() tells it what is on screen, and the screen changes and sleep ask it to stop.
namespace pageturner {
std::atomic<bool> holdsCpu{false};

bleturner::Heap heap() {
  const auto h = HalMemory::getInternalHeap();
  return {h.freeBytes, h.largestBlockBytes};
}

// Runs on the radio's start task. Only TRIES the render lock: the render task can hold it through a
// chapter build that is waiting for this very radio.
bool releaseCaches() {
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return false;
  fontCacheManager.releaseSdFontCaches();
  return true;
}

bool deliver(const bleturner::Action action) {
  switch (action) {
    case bleturner::Action::NextPage:
      return activityManager.remoteTurn(true, false);
    case bleturner::Action::PrevPage:
      return activityManager.remoteTurn(false, false);
    case bleturner::Action::NextChapter:
      return activityManager.remoteTurn(true, true);
    case bleturner::Action::PrevChapter:
      return activityManager.remoteTurn(false, true);
    case bleturner::Action::Confirm:
      return activityManager.remoteClick(RemoteButton::Confirm);
    case bleturner::Action::Back:
      return activityManager.remoteClick(RemoteButton::Back);
    case bleturner::Action::ReaderMenu:
      return activityManager.remoteShortcut(true);
    case bleturner::Action::SaveQuote:
      return activityManager.remoteShortcut(false);
    case bleturner::Action::None:
      return false;
  }
  return false;
}

bool yieldForRadio() { return true; }        // the reader keeps no parser alive between pages
bool fileTransferActive() { return false; }  // file transfer is a screen of its own: the radio is off there
void restartIntoBook() { silentRestartToReader(); }

// The radio needs a steady clock while it is up or changing state.
void holdFullSpeed(const bool hold) {
  holdsCpu.store(hold);
  if (hold) powerManager.setPowerSaving(false);
}

void log(const bool error, const char* format, va_list args) {
#ifdef ENABLE_SERIAL_LOG
  if (!error && LOG_LEVEL < 1) return;
  char line[160];
  vsnprintf(line, sizeof(line), format, args);
  logPrintf(error ? "ERR" : "INF", "BLE", "%s", line);
#else
  (void)error;
  (void)format;
  (void)args;
#endif
}

const bleturner::Host host{heap,          releaseCaches, deliver, yieldForRadio, fileTransferActive, restartIntoBook,
                           holdFullSpeed, log,           nullptr};
}  // namespace pageturner

constexpr char SLEEP_FRAME_FILE[] = "/.crosspoint/sleep_frame.bin";

#if !CROSSPOINT_TEST_SUITE
static void saveSleepFrameBuffer() {
  HalFile file;
  if (!Storage.openFileForWrite("SLP", SLEEP_FRAME_FILE, file)) return;
  file.write(renderer.getFrameBuffer(), renderer.getBufferSize());
  file.close();
}
#endif

static bool loadSleepFrameBuffer() {
  HalFile file;
  if (!Storage.openFileForRead("SLP", SLEEP_FRAME_FILE, file)) return false;
  const size_t bufferSize = display.getBufferSize();
  const size_t bytesRead = file.read(display.getFrameBuffer(), bufferSize);
  file.close();
  if (bytesRead != bufferSize) {
    Storage.remove(SLEEP_FRAME_FILE);
    return false;
  }
  Storage.remove(SLEEP_FRAME_FILE);
  return true;
}

#if !CROSSPOINT_TEST_SUITE
// Set while a sleep is in progress once its WiFi join has failed.
static bool sleepJoinFailed = false;

// The saved networks to try at sleep, best first, at most two. One saved
// network is tried directly. With several, a scan finds which are in range:
// the last-used one comes first, then the strongest. The scan costs a few
// seconds but avoids waiting out the join deadline on a network that is not there.
static std::vector<WifiCredential> pickSleepNetworks() {
  std::vector<WifiCredential> picked;
  if (WIFI_STORE.getCredentialCount() <= 1) {
    if (auto only = WIFI_STORE.getCredentialAt(0)) picked.push_back(std::move(*only));
    return picked;
  }
  const std::string last = WIFI_STORE.getLastConnectedSsid();
  std::vector<std::pair<int32_t, WifiCredential>> inRange;
  const int16_t found = WiFi.scanNetworks();
  for (int16_t i = 0; i < found; i++) {
    auto cred = WIFI_STORE.findCredential(WiFi.SSID(i).c_str());
    if (!cred) continue;
    // A network can be listed once per access point; keep its strongest entry.
    const int32_t rssi = cred->ssid == last ? INT32_MAX : WiFi.RSSI(i);
    const auto same = std::find_if(inRange.begin(), inRange.end(),
                                   [&](const auto& entry) { return entry.second.ssid == cred->ssid; });
    if (same == inRange.end()) {
      inRange.emplace_back(rssi, std::move(*cred));
    } else if (rssi > same->first) {
      same->first = rssi;
    }
  }
  WiFi.scanDelete();
  for (size_t i = 0; i < inRange.size() && i < 2; i++) {
    const auto best = std::max_element(inRange.begin(), inRange.end(),
                                       [](const auto& a, const auto& b) { return a.first < b.first; });
    picked.push_back(std::move(best->second));
    best->first = INT32_MIN;  // taken
  }
  return picked;
}

// Joins a saved network for work done on the way into sleep.
// Bounded by a 10-second deadline per network, two networks at most, and
// skipped below 20% battery; every reason
// for not connecting is logged, because sleep itself never reports a failure.
static bool joinWifiForSleep(const bool showPopup) {
  if (powerManager.backgroundNetworkMustStop(SETTINGS.getSleepTimeoutMs())) return false;
  if (WiFi.status() == WL_CONNECTED) return true;
  // Plugin delivery and book sync both call this; a failed join is not repeated in the same sleep.
  if (sleepJoinFailed) return false;
  sleepJoinFailed = true;
  // A failed reading is not a low battery: only a known low level skips the join.
  uint16_t battery = 0;
  if (!powerManager.readBatteryPercentage(battery)) {
    if (BoardConfig::isSilkscreen()) return false;
    LOG_INF("SLP", "Battery level unreadable; joining WiFi anyway");
  } else if (battery < 20) {
    LOG_INF("SLP", "Sleep WiFi join skipped: battery %u%% is below 20%%", battery);
    return false;
  }
  // Sleep can be the first WiFi use since boot or deep-sleep wake.
  WIFI_STORE.loadFromFile();
  if (showPopup) GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  WiFi.mode(WIFI_STA);
  const std::vector<WifiCredential> networks = pickSleepNetworks();
  if (networks.empty()) {
    LOG_INF("SLP", "Sleep WiFi join skipped: no saved network in range");
    return false;
  }
  // A network can be in range and still refuse the join (changed password, weak
  // signal), so a second saved network gets one attempt.
  // Same preparation as the WiFi screen's connect: no SDK-stored network, a
  // clean station state after the scan, and the strongest access point of a
  // network that has several.
  WiFi.persistent(false);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  for (const WifiCredential& network : networks) {
    if (powerManager.backgroundNetworkMustStop(SETTINGS.getSleepTimeoutMs())) return false;
    LOG_INF("SLP", "Joining %s", network.ssid.c_str());
    WiFi.disconnect(true, true);
    delay(100);
    WiFi.begin(network.ssid.c_str(), network.password.c_str());
    const unsigned long joinDeadline = millis() + 10000;
    while (WiFi.status() != WL_CONNECTED && millis() < joinDeadline &&
           !powerManager.backgroundNetworkMustStop(SETTINGS.getSleepTimeoutMs())) {
      delay(100);
    }
    if (WiFi.status() == WL_CONNECTED) break;
    LOG_INF("SLP", "Join of %s timed out (status %d)", network.ssid.c_str(), static_cast<int>(WiFi.status()));
  }
  if (WiFi.status() != WL_CONNECTED) return false;
  // Modem sleep can stall requests for seconds; the radio is torn down right after this work.
  WiFi.setSleep(false);
  trustedtime::startSync();  // snap the clock floor while the network is up
  sleepJoinFailed = false;
  return true;
}

constexpr pluginevents::DrainLimits SLEEP_DRAIN_LIMITS{4, 15000};

// Plugin-event delivery on the way into deep sleep. sleep.enter is delivered
// now — over the live connection, or by bringing WiFi up when a plugin
// subscribes (e.g. fetching a fresh /sleep.bmp so THIS sleep shows it — the
// drain runs before goToSleep() renders the sleep screen). The connect path
// is skipped on low battery or unattended wakes. After joining, the drain
// shares SLEEP_DRAIN_LIMITS; blocking SDK DNS/TCP can exceed its deadline.
// Failed events stay queued. The caller owns radio shutdown; allowNetwork
// is false when Bluetooth did not stop in time.
static void deliverSleepPluginEvents(const bool unattended, const bool allowNetwork) {
  // Activity-owned state must be queued before sleep.enter and before this
  // same-sleep drain. The hook is idempotent with ordinary activity teardown.
  activityManager.prepareForSleep();

  // Nobody is at the device and nothing changed since the last sleep entry: no
  // stale sleep.enter fills the outbox, and no join or drain runs; events
  // already queued wait for the next drain.
  if (unattended) {
    LOG_DBG("MAIN", "Unattended wake sleep; plugin delivery deferred");
    return;
  }

  // Sleeping straight out of a book is the common flow, but the reader's own
  // reader.exit only fires later, inside goToSleep() — after this drain. Carry
  // the book and progress on sleep.enter itself so a sync handler bound to it
  // pushes current progress on THIS connection, not the next one.
  pluginevents::Var vars[3];
  size_t varCount = 0;
  char percent[8];
  char endPercent[8];
  const ScreenshotInfo info = activityManager.getScreenshotInfo();
  if (info.readerType != ScreenshotInfo::ReaderType::None && !APP_STATE.openEpubPath.empty()) {
    snprintf(percent, sizeof(percent), "%d", info.progressPercent);
    snprintf(endPercent, sizeof(endPercent), "%d", info.endProgressPercent);
    vars[varCount++] = {"book", APP_STATE.openEpubPath.c_str()};
    vars[varCount++] = {"percent", percent};
    vars[varCount++] = {"end_percent", endPercent};
  }
  pluginevents::emit(pluginevents::Event::SleepEnter, vars, varCount);
  // At the low-battery cutoff, or once the awake ceiling or the input cap has
  // passed (PowerConfig::lowBatteryCutoffMv, awakeCeilingMin, awakeInputCapMin:
  // nobody is at the device), no network work runs on the way down; the events
  // stay queued for the next drain. The drain stops on the same check.
  if (powerManager.backgroundNetworkMustStop(SETTINGS.getSleepTimeoutMs())) return;
  if (!allowNetwork) {
    LOG_INF("SLP", "Sleep events not delivered: network not allowed");
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    pluginevents::drain(&renderer, 4, SLEEP_DRAIN_LIMITS);
    return;
  }
  // Any connect-flagged queued event justifies the join, not only
  // sleep.enter: reader.session is queued while reading and delivered on this
  // same sleep, and a progress-sync plugin usually subscribes to it alone.
  if (!pluginevents::wantsConnectAny()) {
    LOG_INF("SLP", "Sleep events not delivered: no queued event asks for a connection");
    return;
  }
  if (joinWifiForSleep(true)) pluginevents::drain(&renderer, 4, SLEEP_DRAIN_LIMITS);
}

// Sync On Sleep: syncs the book the reader was showing. Runs after the sleep
// screen is up, so the reader's memory is free and nothing is drawn afterwards.
static void syncBookOnSleep(const bool allowNetwork) {
  if (!syncEngine::sleepSyncPending()) return;
  if (!allowNetwork) {
    LOG_INF("SLP", "Sync on sleep skipped: network not allowed");
    return;
  }
#if FREEINK_DEVICE_PICCO
  // The USB charge strip redraws from the framebuffer, which the sync borrows.
  if (gpio.isUsbConnected()) {
    LOG_INF("SLP", "Sync on sleep skipped on USB power");
    return;
  }
#endif
  if (!joinWifiForSleep(false)) return;
  {
    RenderLock lock;
    GfxRenderer::FrameBufferLoan loan(renderer);
    if (!syncEngine::prepareSleepSync()) return;
  }
  // Other boards run the network without the render lock, as the manual sync does.
#if defined(CONFIG_IDF_TARGET_ESP32C3) && CONFIG_IDF_TARGET_ESP32C3
  RenderLock lock;
  GfxRenderer::FrameBufferLoan loan(renderer);
#endif
  syncEngine::syncOnSleep();
}
#endif

#if FREEINK_DEVICE_PICCO
// Charge strip along the bottom of the retained sleep screen.
static void drawSleepChargeStrip(const bool charging, const uint16_t percent) {
  RenderLock lock;
  const int h = renderer.getLineHeight(SMALL_FONT_ID) + 12;
  const int y = renderer.getScreenHeight() - h;
  renderer.fillRect(0, y, renderer.getScreenWidth(), h, false);
  char text[48];
  snprintf(text, sizeof(text), "%s  %u%%", charging ? tr(STR_CHARGING) : tr(STR_CHARGED), percent);
  renderer.drawCenteredText(SMALL_FONT_ID, y + 6, text);
  if (!renderer.displayRetainedGrayscaleOverlay(0, y, renderer.getScreenWidth(), h)) {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}

// Shows the charge strip while the power HAL holds sleep on USB power, and
// removes it again if USB goes away. Returns true when the power button ended
// the hold.
static bool holdSleepWhileUsbPowered() {
  if (!gpio.isUsbConnected()) return false;
  // Keep the sleep frame so unplugging can remove the strip. 48 KB of PSRAM,
  // freed when the hold ends.
  const size_t frameSize = renderer.getBufferSize();
  auto* const sleepFrame = static_cast<uint8_t*>(heap_caps_malloc(frameSize, MALLOC_CAP_SPIRAM));
  if (sleepFrame) memcpy(sleepFrame, renderer.getFrameBuffer(), frameSize);
  const bool buttonPressed = powerManager.holdWhileUsbPowered(gpio, drawSleepChargeStrip);
  if (!buttonPressed) {
    RenderLock lock;
    if (sleepFrame) memcpy(renderer.getFrameBuffer(), sleepFrame, frameSize);
    const int h = renderer.getLineHeight(SMALL_FONT_ID) + 12;
    const int y = renderer.getScreenHeight() - h;
    if (!renderer.displayRetainedGrayscaleOverlay(0, y, renderer.getScreenWidth(), h, true) && sleepFrame) {
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    }
  }
  heap_caps_free(sleepFrame);
  return buttonPressed;
}
#endif

#if SILKSCREEN_BATLOG
// The battery log's two reads of live state. Both only read: nothing here drives the light, a pin, the radio or the
// card.
//
// What the sleep entry knows at the trigger, staged in RAM for the SDK's tail at the head of
// PowerManager::deepSleep(). The path is the default one; a tagPath() call from the call site overrides it.
static void stageBatteryLogEntry(const bool fromTimeout, const bool unattended) {
  using freeink::batterylog::Path;
  freeink::batterylog::Intent intent;
  intent.path = unattended ? Path::Unattended : (fromTimeout ? Path::Auto : Path::Manual);
  intent.usb = BatteryLogWriter::usbPresent();
  intent.chg = BatteryLogWriter::chargeState();
  intent.uiTenths = static_cast<uint16_t>(powerManager.batteryCachedTenths());
  intent.idleMs = powerManager.msSinceInput();
  intent.lightOn = Frontlight.isOn();
  intent.radioOn = WiFi.getMode() != WIFI_MODE_NULL;
  intent.settingsLoaded = settingsLoaded;  // not on the SD-error boot: SETTINGS then holds struct defaults
  if (settingsLoaded) {
    // cfg: bit 0 Restore Light on Wake, 1 the click-wake rule, 2 touch fitted, 3 front light present, 4 Fading Fix.
    uint8_t cfg = 0;
    if (SETTINGS.frontlightRestoreOnWake != 0) cfg |= 1U << 0;
    if (SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP) cfg |= 1U << 1;
    if (BoardConfig::hasTouch()) cfg |= 1U << 2;
    if (Frontlight.present()) cfg |= 1U << 3;
    if (SETTINGS.fadingFix != 0) cfg |= 1U << 4;
    intent.cfg = cfg;
    const unsigned long timeoutMin = SETTINGS.getSleepTimeoutMs() / 60000UL;  // 0 for Never
    intent.tmoMin = static_cast<uint8_t>(timeoutMin > 255UL ? 255UL : timeoutMin);
  }
  freeink::batterylog::beginEntry(intent);
}

// One loop pass of the session ledger.
static void tickBatteryLog() {
  freeink::batterylog::TickIn in;
  in.lit = Frontlight.isOn();
  in.litPct = Frontlight.brightness();
  in.radioOn = WiFi.getMode() != WIFI_MODE_NULL;
  in.fullClock = powerManager.atFullClock();
  in.usb = gpio.isUsbConnected();
  freeink::batterylog::tick(in);
}
#endif

// Enter deep sleep mode. unattended: a power-button wake that got no input
// (PowerConfig::wakeNoInputTimeoutS) is going back to sleep.
void enterDeepSleep(bool fromTimeout = false, bool unattended = false) {
#if FREEINK_CAP_POWER_POLICY
  // POWER.md AW-04: the sleep entry has begun. It never returns (startDeepSleep() ends it), so it is never cleared; one
  // that has not slept after renderwatchdog::SLEEP_ENTRY_BOUND_MS on the cell is restarted into the driver-free sleep.
  renderwatchdog::beginSleepEntry();
#endif
#if CROSSPOINT_TEST_SUITE
  testsuite::watchdog::hangSleepEntryIfArmed();  // P9: the test that wedges the sleep entry
                                                 // (docs/silkscreen/TEST-SUITE.md)
#endif
#if SILKSCREEN_BATLOG
  stageBatteryLogEntry(fromTimeout, unattended);
#endif
  HalPowerManager::Lock powerLock;  // Ensure we are at normal CPU frequency for sleep preparation
  handleFrontlightTrip();
  // An enable-gated front light goes dark now, not in sleepImpl(): the plugin
  // delivery below may join Wi-Fi and run handlers, and nothing on the way down
  // needs the light. sleepImpl()'s call then returns early; the saved light
  // preference (Restore Light on Wake) is unchanged. No-op on other lights.
  Frontlight.prepareForSleep();
  APP_STATE.lastSleepFromReader = activityManager.isReaderActivity();

  // Light off first: plugin delivery and Sync On Sleep below can hold the device
  // awake for a long time. SETTINGS.frontlightOn keeps the preference for wake.
  Frontlight.setOn(false);

#if !CROSSPOINT_TEST_SUITE
  // Stop the serial-owned server while SD is mounted, including partial uploads.
  debugWifiConnecting = false;
  debugWebServer.reset();
#endif

#if CROSSPOINT_TEST_SUITE  // no plugins, Bluetooth or loan clock in the hardware test firmware
  (void)unattended;
  // Commit to sleeping before goToSleep() runs the outgoing activity's onExit().
  deepSleepInProgress = true;
#else
  // Sleep may end in a power-off (battery death, latch); persist the clock
  // floor now so a later cold boot resumes from it.
  trustedtime::note();

  // Stop Bluetooth before plugin delivery can start WiFi; a timeout defers delivery.
  deepSleepInProgress = true;
  const bool bluetoothStopped = bleturner::beforeSleep(2000);
  if (!bluetoothStopped) LOG_ERR("SLP", "Bluetooth did not stop; deferring sleep-event delivery");
  sleepJoinFailed = false;
  deliverSleepPluginEvents(unattended, bluetoothStopped);
#endif

  const bool isQuickResumeSleep =
      SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME ||
      (fromTimeout &&
       SETTINGS.quickResumeSleepScreen == CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT);
  // Every sleep mode leaves a complete retained frame on the e-ink panel. Keep
  // it visible until the first useful reader or home paint replaces it.
  APP_STATE.showBootScreen = false;

  APP_STATE.saveToFile();

  activityManager.goToSleep(fromTimeout);

#if CROSSPOINT_TEST_SUITE  // the reader's Quick Resume frame is left as the reader wrote it
  (void)isQuickResumeSleep;
#else
  if (isQuickResumeSleep) {
    saveSleepFrameBuffer();
  } else if (Storage.exists(SLEEP_FRAME_FILE)) {
    // A stale Quick Resume frame must not replace the selected sleep screen during wake.
    Storage.remove(SLEEP_FRAME_FILE);
  }
#endif

#if SILKSCREEN_BATLOG
  powerManager.flushBatteryChargeLog();
  BatteryLogWriter::flushAtEntry();  // a row the loop never flushed, with the card still mounted
#endif

#if !CROSSPOINT_TEST_SUITE
  syncBookOnSleep(!unattended && bluetoothStopped);
#endif

  // Tear down WiFi so the modem power domain isn't held alive across deep sleep.
  // Wake from deep sleep is effectively a chip reset, so no state needs to survive.
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }

#if FREEINK_DEVICE_PICCO
  const bool wakeOnHeldButton = holdSleepWhileUsbPowered();
#else
  const bool wakeOnHeldButton = false;
#endif

  halTiltSensor.deepSleep();
  display.deepSleep();
  Storage.prepareForDeepSleep();
  LOG_DBG("MAIN", "Entering deep sleep");

  if (BoardConfig::powerPolicy().earlyWakeDecision && settingsLoaded) {
    sleepWakePolicy =
        SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP ? WAKE_POLICY_CLICK : WAKE_POLICY_HOLD;
  }
  powerManager.startDeepSleep(gpio, wakeOnHeldButton);
}

static void resolvePanelController();

#if FREEINK_CAP_POWER_POLICY
// PowerConfig::powerPinIdleCheck: what the power button's input read at this
// boot, before anything can arm its wake. Between the logic levels (R36 and R72
// both fitted, HARDWARE.md 9.2) the SDK has taken the pin out of service, so
// every sleep from here on has no wake source.
static void checkPowerButtonIdle() {
  const auto check = freeink::PowerManager::checkPowerPinIdle();
  switch (check.idle) {
    case freeink::PowerManager::PowerPinIdle::Undefined:
      LOG_ERR("PWR", "Power button IO%d idles at %u mV, between the logic levels (R36 and R72 both fitted?)", check.pin,
              check.mv);
      LOG_ERR("PWR", "Power button off for this session; sleep has no wake source, the reset button starts the board");
      break;
    case freeink::PowerManager::PowerPinIdle::High:
      LOG_INF("PWR", "Power button IO%d held at boot (%u mV)", check.pin, check.mv);
      break;
    case freeink::PowerManager::PowerPinIdle::Low:
      LOG_DBG("PWR", "Power button IO%d idles at %u mV", check.pin, check.mv);
      break;
    case freeink::PowerManager::PowerPinIdle::NotChecked:
      break;
  }
}
#endif

#if FREEINK_CAP_POWER_POLICY && !CROSSPOINT_TEST_SUITE
void setupDisplayAndFonts(bool seamless);

// PowerConfig::powerPinIdleCheck: the power button cannot wake the board, so the
// reader stops on a message saying why. While USB_STAT shows external power it
// stays there, so the board can still be flashed; on the cell (or once USB is
// unplugged) it sleeps. That sleep has no wake source, and the reset button
// starts the board again. Does nothing unless the check found the fault; call
// it before the display is set up.
static void haltOnPowerButtonFault() {
  if (!BoardConfig::powerPolicy().powerPinIdleCheck) return;
  const auto check = freeink::PowerManager::powerPinCheck();
  if (check.idle != freeink::PowerManager::PowerPinIdle::Undefined) return;
  setupDisplayAndFonts(/*seamless=*/false);
  {
    RenderLock lock;
    char message[224];
    snprintf(message, sizeof(message), tr(STR_POWER_BUTTON_FAULT), static_cast<unsigned>(check.mv / 1000U),
             static_cast<unsigned>(check.mv % 1000U / 100U));
    renderer.clearScreen();
    GUI.drawWrappedPopup(renderer, message, 6);
  }
  // USB_STAT decodes about 1.5 s after boot, or up to about 9.5 s when the cell
  // is already charged; until then the supply is unknown.
  constexpr unsigned long USB_DECODE_WAIT_MS = 12000;
  const BatteryMonitor battery;
  const unsigned long since = millis();
  for (;;) {
    BatteryMonitor::pollChargeStatus();
    bool known = false;
    const bool external = battery.isExternalPowerPresent(&known);
    if (known ? !external : millis() - since >= USB_DECODE_WAIT_MS) break;
    delay(100);
  }
  LOG_ERR("PWR", "Power button fault: sleeping with no wake source");
  display.deepSleep();
  Storage.prepareForDeepSleep();
  powerManager.startDeepSleep(gpio);
}
#endif

#if FREEINK_CAP_POWER_POLICY
// The sleep of a boot that must start nothing: this one and the render
// watchdog's. No sleep entry has put the panel or a touch controller on an
// always-on rail to sleep since the session before ended (a crash, or the
// watchdog's restart), and a session that ended after a fast refresh leaves the
// panel's analog block on. Reset each and send its sleep command without its
// driver. The controller is resolved first so the panel gets its own command;
// at a boot that is a probe, which is only a reset and a register read.
static void sleepWithoutDrivers() {
  resolvePanelController();
  if (freeink::PowerManager::sleepPanelWithoutDriver()) LOG_DBG("PWR", "Panel reset and asleep");
  gpio.resetTouchForSleep();
  powerManager.startDeepSleepMinimal(gpio);
}
#endif

// PowerConfig::abnormalResetLimit (0 on boards without one): after that many
// panics, watchdog resets, brown-outs or aborted sleep entries in a row, go back
// to deep sleep at once, before SD, touch, the panel or the radio start and
// without their drivers (any of them may be what crashed). A crash or brown-out
// loop then costs one short boot per power-button press instead of boot after
// boot at tens of mA; the press's deep-sleep wake starts a new count.
static void sleepIfResetLoop() {
#if FREEINK_CAP_POWER_POLICY
  const uint8_t limit = BoardConfig::powerPolicy().abnormalResetLimit;
  if (limit == 0) return;
  const auto aborted = freeink::PowerManager::takeAbortedSleepInfo();
  if (aborted.aborted) {
    LOG_ERR("PWR", "The last deep-sleep entry aborted (wake cause %d, power pin %d)", aborted.wakeupCause,
            aborted.wakePinLevel);
  }
  const uint8_t count = freeink::PowerManager::countAbnormalResets(aborted.aborted);
  if (count < limit) {
    if (count > 0) LOG_INF("PWR", "Abnormal reset %u in a row (limit %u)", count, limit);
    return;
  }
  LOG_ERR("PWR", "%u abnormal resets in a row; sleeping until the power button", count);
  freeink::PowerManager::clearAbnormalResets();
  // A render watchdog restart that is still waiting for its sleep is spent by this one: the next boot reports it and
  // does not sleep again (a no-op without one).
  renderwatchdog::resetLoopSlept();
  sleepWithoutDrivers();
#endif
}

#if FREEINK_CAP_POWER_POLICY
// POWER.md AW-04: the render watchdog restarted the chip because one render()
// had run for its bound on battery without progress (renderwatchdog::BOUND_MS),
// or one sleep entry had run for its (SLEEP_ENTRY_BOUND_MS) without sleeping,
// which left every sleep path waiting on a lock that task held or the sleep
// screen never finishing. The restart took the lock, the SPI bus, the card and
// the radio with it, and this boot, which has started none of them, sleeps by
// the reset loop's sequence. It is not an abnormal reset: the count stays at
// zero and the wake the power key gives is an ordinary boot.
static void sleepIfRenderWatchdog() {
  renderwatchdog::Event event;
  if (!renderwatchdog::takeSleepRequest(event)) return;
  char what[96];
  renderwatchdog::describe(event, what, sizeof(what));
  LOG_ERR("PWR", "Render watchdog: %s at the restart; sleeping", what);
  sleepWithoutDrivers();
}

// The boot after that sleep, which stays up: the session before it ended in the watchdog's restart. The log line, then
// the last lines that session logged, which the ring in RTC memory kept (setup() holds the ring from the first line, so
// that nothing between the restart and here overwrote it): the hung session's own account of where it was.
static void logWatchdogReport(const renderwatchdog::Event& event) {
  char what[96];
  renderwatchdog::describe(event, what, sizeof(what));
  LOG_ERR("PWR", "The session before the last sleep ended in the render watchdog: %s", what);
#ifdef ENABLE_SERIAL_LOG
  const std::string lines = getLastLogs();
  for (size_t from = 0; from < lines.size();) {
    size_t to = lines.find('\n', from);
    if (to == std::string::npos) to = lines.size();
    if (to > from) LOG_ERR("PWR", "  held: %.*s", static_cast<int>(to - from), lines.c_str() + from);
    from = to + 1;
  }
#endif
}
#endif

#if FREEINK_CAP_DISPLAY_PROBE_POLICY
// DisplayProbeConfig boards: the controller this boot chose and how, with the
// probe's IDs (VER byte 2 is an UltraChip part's LUT_VER), for tuning a panel.
static void logPanelController() {
  const char* source = "not resolved";
  switch (freeink::displayControllerSource()) {
    case freeink::DisplayControllerSource::Probed:
      source = "probed";
      break;
    case freeink::DisplayControllerSource::Cached:
      source = "kept from the probe before the sleep";
      break;
    case freeink::DisplayControllerSource::Forced:
      source = "forced by the build";
      break;
    case freeink::DisplayControllerSource::NotResolved:
      break;
  }
  const char* controller = BoardConfig::controllerPartName(BoardConfig::ACTIVE.displayController);
  const auto& probe = freeink::getXteinkDisplayProbeDiag();
  if (!probe.valid) {
    LOG_INF("MAIN", "Panel controller %s (%s)", controller, source);
    return;
  }
  LOG_INF("MAIN", "Panel controller %s (%s): VER %02X %02X %02X %02X %02X, FLG %02X, variant %02X", controller, source,
          probe.ver[0], probe.ver[1], probe.ver[2], probe.ver[3], probe.ver[4], probe.flg,
          BoardConfig::ACTIVE.displayControllerVariant);
}
#endif

// The panel controller probe some boards need before display.begin().
static void resolvePanelController() {
#if !FREEINK_MCU_C3
  // C3 resolves its controller in HalGPIO::begin() before SPI claims the
  // display pins. X4 Pro skips that C3-only path, so probe here before
  // display.begin() selects and initializes its panel driver.
  static bool controllerResolved = false;
  if (!controllerResolved) {
    controllerResolved = true;
    if (freeink::applyXteinkDisplayController()) {
      LOG_DBG("MAIN", "Panel controller: UltraChip UC81xx variant detected");
    }
#if FREEINK_CAP_DISPLAY_PROBE_POLICY
    logPanelController();
#endif
  }
#endif
}

// Low-battery cutoff at boot (PowerConfig::lowBatteryCutoffMv; 0 on boards
// without one). A normal boot pays for one averaged reading. Only a reading near
// the cutoff takes the slow path: wait for the battery divider (after a cold
// power-on its reservoir capacitor is still charging) and the charge-status
// ladder to settle, then take BatteryMonitor::CUTOFF_SAMPLES readings a second
// apart. A board still below the cutoff goes back to sleep before SD or the
// panel draw any current.
void sleepIfBatteryEmptyAtBoot() {
  const uint16_t cutoffMv = BoardConfig::powerPolicy().lowBatteryCutoffMv;
  if (cutoffMv == 0) return;
  constexpr uint16_t kQuickCheckMarginMv = 100;
  const BatteryMonitor battery;
  const uint16_t quickMv = battery.readMillivoltsAveraged(16);
  if (quickMv >= cutoffMv + kQuickCheckMarginMv) return;

  const unsigned long dividerSettledAt = esp_reset_reason() == ESP_RST_POWERON ? 2500 : 0;
  const unsigned long ladderSettledAt =
      BoardConfig::hasChargeStatusLadder() ? BoardConfig::ACTIVE.chargeLadder.settleAfterBootMs : 0;
  const unsigned long waitUntil = dividerSettledAt > ladderSettledAt ? dividerSettledAt : ladderSettledAt;
  LOG_INF("PWR", "Battery reads %u mV at boot; checking it against the %u mV cutoff", quickMv, cutoffMv);
  while (millis() < waitUntil) delay(10);

  bool below = false;
  for (uint8_t i = 0; i < BatteryMonitor::CUTOFF_SAMPLES; ++i) {
    if (i > 0) delay(1010);  // BatteryMonitor takes at most one reading per second
    BatteryMonitor::pollChargeStatus();
    bool known = false;
    uint16_t mv = 0;
    below = battery.isBelowCutoff(&known, &mv);
    if (!known || mv > cutoffMv) break;  // external power, no cell, or above the cutoff
  }
  if (!below) return;
  LOG_ERR("PWR", "Battery below the %u mV cutoff at boot; sleeping", cutoffMv);
  if (esp_reset_reason() != ESP_RST_DEEPSLEEP) {
    // No sleep entry put the panel into deep sleep before this boot (power-on,
    // brown-out, crash), so it may still be in normal mode. Begin it without a
    // refresh and send it the deep-sleep command.
    resolvePanelController();
    display.begin(/*seamless=*/true);
    display.deepSleep();
  }
#if SILKSCREEN_BATLOG
  freeink::batterylog::early(freeink::batterylog::EarlyKind::Cutoff, millis());
#endif
  Storage.prepareForDeepSleep();
  powerManager.startDeepSleep(gpio);
}

void setupDisplayAndFonts(bool seamless = false) {
  resolvePanelController();
  display.begin(seamless);
#if FREEINK_DEVICE_SILKSCREEN && !FREEINK_SILKSCREEN_368
  display.setStandardHalfRefresh(SETTINGS.standardHalfRefresh != 0);
#endif
  {
    uint8_t levels[4];
    display.imageGrayLevels(levels);
    setPanelGrayLevels(levels);
  }
  renderer.begin();
  activityManager.begin();
  LOG_DBG("MAIN", "Display initialized");

  // Initialize font decompressor for compressed reader fonts
  if (!fontDecompressor.init()) {
    LOG_ERR("MAIN", "Font decompressor init failed");
  }
  fontCacheManager.setFontDecompressor(&fontDecompressor);
  renderer.setFontCacheManager(&fontCacheManager);
  renderer.insertFont(NOTOSANS_14_FONT_ID, notosans14FontFamily);
#ifndef OMIT_FONTS
  renderer.insertFont(NOTOSANS_12_FONT_ID, notosans12FontFamily);
  renderer.insertFont(NOTOSANS_16_FONT_ID, notosans16FontFamily);
  renderer.insertFont(NOTOSANS_18_FONT_ID, notosans18FontFamily);
#endif  // OMIT_FONTS
  renderer.insertFont(UI_10_FONT_ID, ui10FontFamily);
  renderer.insertFont(UI_12_FONT_ID, ui12FontFamily);
  renderer.insertFont(SMALL_FONT_ID, smallFontFamily);

  sdFontSystem.begin(renderer, smallFontFamily, ui10FontFamily, ui12FontFamily);

  LOG_DBG("MAIN", "Fonts setup");
}

void setup() {
  BoardConfig::holdPowerRails();
#if FREEINK_CAP_POWER_POLICY
  // POWER.md AW-04: the render watchdog's restart (and the sleep after it) left the hung session's last log lines in
  // the ring in RTC memory. HalSystem::begin() would clear it as an ordinary boot's; keep it, and keep new lines out of
  // it, until the report below has printed it.
  const bool watchdogLogsHeld = renderwatchdog::holdsLogs();
  if (watchdogLogsHeld) holdLastLogs(true);
#endif

#ifdef ENABLE_SERIAL_LOG
#ifdef CROSSPOINT_WAIT_FOR_USB_SERIAL
  // Development builds preserve reliable early CDC logs; release builds let
  // enumeration proceed asynchronously so users do not pay this startup cost.
  delay(250);
#endif
  Serial.begin(115200);
#if LOG_SERIAL_HAS_TX_TIMEOUT
  logSerial.setTxTimeoutMs(1);  // This is a load-bearing 1. Do not modify.
#endif
#endif

  // PowerConfig::releaseWaitMaxMs: the last sleep began with the power button
  // still held and woke on its release, which asks for nothing. Sleep again
  // before any peripheral starts.
  if (BoardConfig::powerPolicy().releaseWaitMaxMs != 0 && freeink::PowerManager::takeReleaseWake()) {
    LOG_DBG("MAIN", "Woke on the power button's release; sleeping again");
    powerManager.startDeepSleepMinimal(gpio);
  }
#if FREEINK_CAP_POWER_POLICY
  if (BoardConfig::powerPolicy().powerPinIdleCheck) checkPowerButtonIdle();
#endif

  HalSystem::begin();
  // checkPanic() clears the watchdog capture marker after a successful SD
  // dump, so retain the boot classification for the later activity route.
  const bool rebootedFromPanic = HalSystem::isRebootFromPanic();

  // Read-and-clear so a panic later in setup() doesn't loop into silent reboot.
  // Bound the target range too — RTC_NOINIT memory is uninitialized on cold boot.
  const bool isSilentReboot = (silentRebootMagic == SILENT_REBOOT_MAGIC);
  const uint32_t snapshotTarget =
      (isSilentReboot && silentRebootTarget <= SILENT_REBOOT_TARGET_MAX) ? silentRebootTarget : 0;
  const bool validSilentLightRestore = isSilentReboot && silentRebootTarget <= SILENT_REBOOT_TARGET_MAX;
  const bool silentRebootLightOn = isSilentReboot && (silentRebootPayload & SILENT_REBOOT_LIGHT_ON) != 0;
  const bool suppressRestartPower = isSilentReboot && (silentRebootPayload & SILENT_REBOOT_SUPPRESS_POWER) != 0;
  silentRebootMagic = 0;
  silentRebootTarget = 0;
  silentRebootPayload = 0;

  sleepIfResetLoop();
#if FREEINK_CAP_POWER_POLICY
  sleepIfRenderWatchdog();
#endif

  const bool earlyWakeDecision = BoardConfig::powerPolicy().earlyWakeDecision;
  gpio.begin(/*deferTouch=*/earlyWakeDecision);
  powerManager.begin();

  // Board TX-power ceiling. It can only be set once WiFi has started, so it is
  // applied on every STA/AP start rather than at each place that brings WiFi up.
  if (BoardConfig::ACTIVE.wifiMaxTxPower != 0) {
    const auto applyTxCap = [](arduino_event_id_t, arduino_event_info_t) {
      const esp_err_t err = esp_wifi_set_max_tx_power(static_cast<int8_t>(BoardConfig::ACTIVE.wifiMaxTxPower));
      if (err != ESP_OK) LOG_ERR("WIFI", "TX power cap failed: %d", err);
    };
    WiFi.onEvent(applyTxCap, ARDUINO_EVENT_WIFI_STA_START);
    WiFi.onEvent(applyTxCap, ARDUINO_EVENT_WIFI_AP_START);
  }

  const auto wakeupReason = gpio.getWakeupReason();
  // Sample the wake hold now — a click wake is released within milliseconds of
  // boot — but defer the sleep-or-boot decision until SETTINGS is loaded below:
  // click-to-wake is a setting, and an X4 battery power-off cuts all power, so
  // only SD state survives to the next boot.
  constexpr unsigned long WAKE_HOLD_MS = PowerButtonInput::LONG_PRESS_MS;
  const bool wakeHoldVerified =
      wakeupReason != HalGPIO::WakeupReason::PowerButton || gpio.verifyPowerButtonWakeup(WAKE_HOLD_MS);
  const bool unverifiedWake = wakeupReason == HalGPIO::WakeupReason::PowerButton && !wakeHoldVerified;
  if (earlyWakeDecision) {
    // PowerConfig::earlyWakeDecision: decide now, before touch, the RTC, SD, the
    // settings, the light, the panel or the radio start, from the wake rule the
    // last sleep entry left in RTC memory. An unknown rule waits for the
    // settings below, as on other boards.
    if (unverifiedWake && sleepWakePolicy == WAKE_POLICY_HOLD) {
      LOG_DBG("MAIN", "Power-button wake not held through verification, sleeping");
#if SILKSCREEN_BATLOG
      freeink::batterylog::early(freeink::batterylog::EarlyKind::Ghost, millis());
#endif
      powerManager.startDeepSleep(gpio);
    }
#if SILKSCREEN_BATLOG
    // A wake that goes on: an unverified one has passed under the click-wake rule.
    freeink::batterylog::onWake({wakeHoldVerified, unverifiedWake});
    {
      // One line per verified wake, for the bench: serial only, after the wake burst.
      const auto s = freeink::batterylog::status();
      LOG_INF("BATLOG", "wake rst=%d state=%u row=%lu drop=%u bad=%u skip=%u now=%d",
              static_cast<int>(esp_reset_reason()), static_cast<unsigned>(s.state),
              static_cast<unsigned long>(s.nextRow), static_cast<unsigned>(s.drop), static_cast<unsigned>(s.sdBad),
              static_cast<unsigned>(s.sdSkip), freeink::batterylog::sdBackoff() ? 1 : 0);
    }
#endif
    gpio.startTouch();
  }

#if CROSSPOINT_TEST_SUITE
  constexpr bool recoveryFirmwareMode = false;  // no SD firmware picker: switch images over USB
#else
  // X4 Pro and X4 Classic both map BTN_UP to GPIO0 — an ESP32-S3 boot strap — so
  // gate recovery on the non-strap Down key (GPIO7) to avoid a stuck-in-recovery loop.
  const auto recoveryButton = (BoardConfig::isX4Pro() || BoardConfig::isX4Classic()) ? MappedInputManager::Button::Down
                                                                                     : MappedInputManager::Button::Up;
  // The Picco has no second app slot to flash into (partitions_picco.csv).
  const bool recoveryFirmwareMode = wakeupReason == HalGPIO::WakeupReason::PowerButton && !BoardConfig::isPaperMono() &&
                                    !BoardConfig::isPicco() && mappedInputManager.isPressed(recoveryButton);
#endif

  halTiltSensor.begin();
  halClock.begin();

#if FREEINK_DEVICE_X4 || FREEINK_DEVICE_X3
  LOG_INF("MAIN", "Hardware detect: %s", gpio.deviceIsX3() ? "X3" : "X4");
#else
  LOG_INF("MAIN", "Device: %s", BoardConfig::ACTIVE.name);
#endif

  sleepIfBatteryEmptyAtBoot();

  // SD Card Initialization
  // We need 6 open files concurrently when parsing a new chapter
  if (!Storage.begin()) {
    LOG_ERR("MAIN", "SD card initialization failed");
    if (earlyWakeDecision && unverifiedWake && sleepWakePolicy != WAKE_POLICY_CLICK) {
      // No settings can show that a click wakes this device, so an unverified
      // wake is a ghost wake, SD card or not.
      LOG_DBG("MAIN", "Power-button wake not held through verification, sleeping");
#if SILKSCREEN_BATLOG
      freeink::batterylog::early(freeink::batterylog::EarlyKind::Ghost, millis());
#endif
      Storage.prepareForDeepSleep();
      powerManager.startDeepSleep(gpio);
    }
#if !CROSSPOINT_TEST_SUITE  // the test menu opens without a card and says so
#if FREEINK_CAP_POWER_POLICY
    haltOnPowerButtonFault();
#endif
    setupDisplayAndFonts(isSilentReboot);
    activityManager.goToFullScreenMessage("SD card error", EpdFontFamily::BOLD);
    storageErrorScreen = true;
    return;
#endif
  }

  HalSystem::checkPanic();

#if !CROSSPOINT_TEST_SUITE  // no open book or reader resume in the test firmware: a splash on every boot
  APP_STATE.loadFromFile();
#endif
  const bool isSleepWake = wakeupReason == HalGPIO::WakeupReason::PowerButton;
  const bool isPersistedSleepWake = isSleepWake && !APP_STATE.showBootScreen;

  if (recoveryFirmwareMode) {
    LOG_INF("MAIN", "Recovery firmware mode (%s + POWER held at boot)",
            (BoardConfig::isX4Pro() || BoardConfig::isX4Classic()) ? "DOWN" : "UP");
  }

  // Touch boards default the reader menu to the toolbar overlay instead of the
  // full-screen list. Seeded before the load: fromJson() falls back to the
  // in-memory value only when the file carries no readerMenuStyle key, so a
  // user's saved choice (either style) still wins.
  if (gpio.hasTouch()) {
    SETTINGS.readerMenuStyle = CrossPointSettings::READER_MENU_TOOLBAR;
  }
  SETTINGS.loadFromFile();
  settingsLoaded = true;
#if CROSSPOINT_TEST_SUITE
  testsuite::beginAfterSettings();  // pins test values in RAM (never saved); housekeeping on the card
#endif
  // Push the saved timezone's POSIX rule into the clock (migrating the legacy
  // UTC-offset setting on first boot after the update).
  timezones::applyToClock();
  RECENT_BOOKS.loadFromFile();
  I18N.setLanguage(static_cast<Language>(SETTINGS.language));
  KOREADER_STORE.loadFromFile();
  OPDS_STORE.loadFromFile();
  OPDS_TOKENS.loadFromFile();
  LCP_PASSPHRASES.loadFromFile();
  UITheme::getInstance().reload();
  ButtonNavigator::setMappedInputManager(mappedInputManager);
#if FREEINK_CAP_POWER_POLICY && !CROSSPOINT_TEST_SUITE
  haltOnPowerButtonFault();  // in the saved language, before the light or the panel start
#endif
#if !CROSSPOINT_TEST_SUITE  // no plugins or loan clock in the hardware test firmware
  pluginevents::refreshSubscriptions();
  // Seed the system clock from the battery-backed RTC: on RTC boards it is the
  // only real clock across power-off, and time() is what plugin event
  // timestamps, TLS and file dates read. Placed before trustedtime::init(),
  // whose floor restore vetoes a lagging RTC and restores the floor instead.
  struct tm rtcLocal;
  if (halClock.localTime(rtcLocal)) {
    // localTime() renders the RTC's UTC epoch under the TZ rule applied above,
    // so mktime() inverts it exactly (tm_isdst included).
    trustedtime::adopt(static_cast<int64_t>(mktime(&rtcLocal)));
    LOG_INF("CLK", "RTC clock read: %04d-%02d-%02d %02d:%02d", rtcLocal.tm_year + 1900, rtcLocal.tm_mon + 1,
            rtcLocal.tm_mday, rtcLocal.tm_hour, rtcLocal.tm_min);
  }
  // Restore the monotonic clock floor before anything reads time() (event
  // timestamps, loan-expiry checks).
  trustedtime::init();
  bleturner::begin(pageturner::host, SETTINGS.ble);
#endif

  switch (wakeupReason) {
    case HalGPIO::WakeupReason::PowerButton:
      // With Short Power Button Press = Sleep, a single click wakes on any
      // device; otherwise the button must remain held for a long press.
      // Picco: plugging in USB pulses the wake line; power on, as stock does.
      if (!wakeHoldVerified && SETTINGS.shortPwrBtn != CrossPointSettings::SHORT_PWRBTN::SLEEP &&
          !(FREEINK_DEVICE_PICCO && gpio.isUsbConnected())) {
        LOG_DBG("MAIN", "Power-button wake not held for %lu ms, sleeping", WAKE_HOLD_MS);
#if SILKSCREEN_BATLOG
        freeink::batterylog::early(freeink::batterylog::EarlyKind::Ghost, millis());
#endif
        Storage.prepareForDeepSleep();
        powerManager.startDeepSleep(gpio);
      }
#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
      // The SDK consumes the front wake contact before it becomes a logical key.
      wakePowerReleasePending = false;
#else
      wakePowerReleasePending = true;
#endif
      wakeNoInputArmed = BoardConfig::powerPolicy().wakeNoInputTimeoutS > 0;
      break;
    case HalGPIO::WakeupReason::AfterUSBPower:
      // Most devices return to sleep after a USB-powered cold boot.
      LOG_DBG("MAIN", "Wakeup reason: After USB Power");
#if FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || FREEINK_DEVICE_PAPERMONO || FREEINK_DEVICE_EEGO_A4 || \
    FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_PICCO || FREEINK_DEVICE_SILKSCREEN || FREEINK_DEVICE_WS397
      // X4 Pro must stay awake so USB Serial/JTAG remains available after leaving
      // USB Drive and reconnecting the cable. Paper Mono has no armable GPIO wake
      // (its button is behind the PMIC). Metalio also needs native USB available
      // after a USB-powered boot, as does the Picco. EEGO A4's post-flash reset reads as
      // POWERON (native-USB), so a flash would otherwise be misclassified as a
      // USB-power cold boot and sleep. Sleeping any of these here would strand
      // the device in a USB-replug boot loop (or sleep right after a flash).
      // Silkscreen has no hardware off (3V3 always live) and, after a battery-
      // protection trip, restarts only when USB is plugged in. Its USB presence
      // comes from the USB_STAT ladder, which is still unknown this early in
      // boot, so a USB cold boot classifies as Other and boots normally; this
      // term keeps that outcome should the ladder ever be known at boot.
      // Waveshare 3.97 also boots on USB despite its ambiguous PMIC charge status.
      break;
#else
      Storage.prepareForDeepSleep();
      powerManager.startDeepSleep(gpio);
      break;
#endif
    case HalGPIO::WakeupReason::AfterFlash:
      // After flashing, just proceed to boot
    case HalGPIO::WakeupReason::Other:
    default:
      break;
  }

#if FREEINK_CAP_POWER_POLICY
  // The session that ended in the render watchdog's restart left a note for the boot after its sleep, this one.
  if (renderwatchdog::Event watchdogEvent; renderwatchdog::takeReport(watchdogEvent)) logWatchdogReport(watchdogEvent);
  if (watchdogLogsHeld) {
    holdLastLogs(false);
    clearLastLogs();  // the report owns the old lines now; this session's log starts empty
  }
#endif

  // Brightness and warmth are always restored. A deep-sleep wake starts with the
  // light off unless Restore Light on Wake is enabled; silent maintenance
  // reboots replay the live state captured at restart, so they neither go dark
  // nor light up against the user's wake preference. Only after the wake
  // decision above, so a wake that goes straight back to sleep never drives the
  // light.
  const bool restoreResetAllowed =
      !BoardConfig::isSilkscreen() ||
      freeink::frontlight::restoreEligible(esp_reset_reason() == ESP_RST_DEEPSLEEP, esp_reset_reason() == ESP_RST_SW,
                                           validSilentLightRestore);
  const bool restoreLightOn =
      restoreResetAllowed &&
      (isSilentReboot           ? silentRebootLightOn
       : slideSwitchOwnsLight() ? gpio.isToggleSwitchOn()
                                : (SETTINGS.frontlightOn != 0 && SETTINGS.frontlightRestoreOnWake != 0));
#if CROSSPOINT_TEST_SUITE
  // Only a front-light test lights the boost, after the operator confirms a load:
  // no restore on wake and no replay after a silent restart.
  (void)restoreLightOn;
  Frontlight.begin(SETTINGS.frontlightBrightness, SETTINGS.frontlightWarmth, /*on=*/false);
#else
  Frontlight.begin(SETTINGS.frontlightBrightness, SETTINGS.frontlightWarmth, restoreLightOn);
#endif
  if (!BoardConfig::isSilkscreen() && !Frontlight.present() &&
      SETTINGS.doublePwrBtn == CrossPointSettings::PWR_FRONTLIGHT) {
    SETTINGS.doublePwrBtn = CrossPointSettings::IGNORE;
  }
#if FREEINK_DEVICE_SILKSCREEN && !CROSSPOINT_TEST_SUITE
  powerManager.updateBatteryDisplay();
#endif

  LOG_DBG("MAIN", "Starting CrossPoint version " CROSSPOINT_VERSION);

  // Apply a switch moved during sleep before the first paint, so the wake
  // screen does not draw in the old night mode and then repaint.
  handleSlideSwitch();

  // Resolve the single boot-presentation decision. Skipping the splash also
  // skips the panel-clearing pass and the X3 initial-full-sync arming (see
  // HalDisplay::begin), so the first paint is FAST_REFRESH (~500ms) over the
  // retained frame and input dispatches against a visible UI.
  // Only a verified deep-sleep wake may use the one-shot persisted flag.
  // Otherwise a stale flag could suppress the splash on a cold boot.
  const BootResume resume = isSilentReboot         ? BootResume::Silent
                            : isPersistedSleepWake ? BootResume::SplashlessWake
                                                   : BootResume::Splash;
  bool allowFastInitialReaderRefresh = false;
  bool needsWakeRefresh = false;

  setupDisplayAndFonts(resume != BootResume::Splash);

  switch (resume) {
    case BootResume::Silent:
      // Splash skipped: the routing block below picks the target activity; the
      // panel keeps showing the pre-reboot popup until that first paint lands.
      break;
    case BootResume::SplashlessWake:
      // One-shot flag: re-arm the splash for the next ordinary boot. Save
      // before any painting so a hang in the blocking paint path can't strand
      // us in a splashless-with-no-frame loop on the next boot.
      APP_STATE.showBootScreen = true;
      APP_STATE.saveToFile();
      if (Storage.exists(SLEEP_FRAME_FILE) && loadSleepFrameBuffer()) {
        if (display.isX3Panel()) {
          // begin() clears the X3 controller RAM, so restore the saved frame as
          // the baseline for the first reader paint without refreshing the panel.
          renderer.cleanupGrayscaleWithFrameBuffer();
          allowFastInitialReaderRefresh = true;
        }
      } else {
        // With the fading fix the X3 wake refresh is not promoted to HALF, and
        // controller RAM is white; clean the retained sleep image on the first Home paint.
        needsWakeRefresh = true;
      }
      break;
    case BootResume::Splash:
      activityManager.goToBoot();
      break;
  }

  // Output polarity is resolved per render by ActivityManager (night mode
  // inverts only the reading surfaces), so nothing to restore here.

  const bool isSharedBackPower = (BoardConfig::ACTIVE.input.back == BoardConfig::ACTIVE.input.power &&
                                  BoardConfig::ACTIVE.input.back != BoardConfig::PIN_UNASSIGNED);
  if (recoveryFirmwareMode) {
    // Skip normal home/reader routing: jump straight into the SD firmware picker.
    activityManager.replaceActivity(
        std::make_unique<SdFirmwareUpdateActivity>(renderer, mappedInputManager, /*recoveryMode=*/true));
  } else if (rebootedFromPanic) {
    // If we rebooted from a panic, go to crash report screen to show the panic info
    activityManager.goToCrashReport();
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_READER &&
             !APP_STATE.openEpubPath.empty()) {
    activityManager.goToReader(APP_STATE.openEpubPath);
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_JOIN_NETWORK) {
    // Rebooted on the way *into* File Transfer > Join Network for a fresh heap;
    // resume that flow directly instead of landing on home.
    activityManager.goToJoinNetwork();
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_SETTINGS) {
    // Back out of the WiFi rows and the user is where they left off, not on Home.
    activityManager.goToSettings(SettingsSection::Network);
  } else if (resume == BootResume::Silent) {
    // target == home (or reader with no open book): land on home — don't fall
    // through to the sleep-wake "resume reader" logic, which fires on stale
    // openEpubPath + lastSleepFromReader from a prior session.
    activityManager.goHome();
  } else if (APP_STATE.openEpubPath.empty() || !APP_STATE.lastSleepFromReader ||
             (!isSharedBackPower && mappedInputManager.isPressed(MappedInputManager::Button::Back)) ||
             APP_STATE.readerActivityLoadCount > 0) {
    // Boot to home screen if no book is open, last sleep was not from reader, back button is held, or reader activity
    // crashed (indicated by readerActivityLoadCount > 0)
    activityManager.goHome(HomeMenuItem::NONE, needsWakeRefresh);
  } else {
    // Clear app state to avoid getting into a boot loop if the epub doesn't load
    const auto path = APP_STATE.openEpubPath;
    APP_STATE.openEpubPath = "";
    APP_STATE.readerActivityLoadCount++;
    APP_STATE.saveToFile();
    activityManager.goToReader(path, allowFastInitialReaderRefresh);
  }

  if (resume == BootResume::Silent) {
    // Wait for the first paint before dispatching input. A boot-time
    // confirm edge could otherwise open the most recent book before Home is visible.
    activityManager.requestUpdateAndWait();
    // Absorb any button held at this point into currentState as a non-edge:
    // two gpio.update() calls separated by > InputManager's 5ms debounce
    // transition the held bit through lastDebounceTime into currentState
    // without setting pressedEvents, so the first loop()'s own gpio.update()
    // sees state == currentState and emits nothing.
    gpio.update();
    delay(10);
    gpio.update();
  }

  mappedInputManager.beginPowerInput(!isSilentReboot || suppressRestartPower, mappedInputManager.isPowerHeld());
  allowSleepAt = millis() + (isSilentReboot ? 0 : 2000);
}

#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
static bool parseSerialNumber(const char* start, const char* end, long& value) {
  char* next;
  errno = 0;
  value = strtol(start, &next, 10);
  return next != start && next == end && errno != ERANGE && value >= 0;
}
#endif

void loop() {
  static unsigned long maxLoopDuration = 0;
  const unsigned long loopStartTime = millis();
  static unsigned long lastMemPrint = 0;

  gpio.setSharedConfirmPowerShortPressEmitsPower(SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP);
  mappedInputManager.update();
#if FREEINK_CAP_POWER_POLICY
  renderwatchdog::noteLoopPass();  // the render watchdog's proof that this task still runs (POWER.md AW-04)
#endif

#if SILKSCREEN_BATLOG
  tickBatteryLog();  // before the exclusive-storage branch, so USB Drive time counts
#endif

#if CROSSPOINT_TEST_SUITE
  bool remoteActed = false;  // no Bluetooth page turner in the hardware test firmware
#else
  // Bluetooth page turner, before the USB drive's early return: a card handed to USB stops the radio
  // before anything else.
  bleturner::Scene scene{};
  // Home counts only for builds whose radio may start there (the S3 profile, RadioPolicy.h).
  const bool homeShown = activityManager.isForegroundHomeShown();
  const bool remoteContext = activityManager.isRemoteReaderContext();
  scene.where = remoteContext ? bleturner::Where::Reader
                : homeShown   ? bleturner::Where::Home
                              : bleturner::Where::Elsewhere;
  scene.visit = activityManager.visit();
  scene.pageShown = homeShown || remoteContext;
  scene.storageBusy = activityManager.requiresExclusiveStorageLoop();
  scene.wifiOn = WiFi.getMode() != WIFI_MODE_NULL;
  bool remoteActed = bleturner::tick(scene);
#endif

  if (activityManager.requiresExclusiveStorageLoop()) {
    // USB Drive handed the raw SD card to the host. Do not run screenshots,
    // sleep, shortcuts, or normal navigation while its filesystem is detached.
    activityManager.loop();
    if (gpio.wasAnyPressed() || gpio.wasAnyReleased() || gpio.wasTouchActivity() || remoteActed) {
      lastInputTime = millis();
    }
    idleDisplayWhileAwake();
    if (activityManager.preventAutoSleep()) {
      powerManager.setPowerSaving(false);
      delay(10);
    } else {
      // No host is active, so a slower loop is safe. The activity itself times
      // out the raw-storage handoff rather than entering deep sleep detached.
      powerManager.setPowerSaving(true);
      delay(50);
    }
    return;
  }

  // After the exclusive-storage return: it saves settings to the SD card.
  handleSlideSwitch();
  halTiltSensor.update(SETTINGS.tiltPageTurn, SETTINGS.orientation, activityManager.isReaderActivity());

  // Under the render lock, so a step never overlaps the themes' gauge reads.
  static bool gaugeCapacityPending = true;
  if (gaugeCapacityPending) {
    RenderLock lock(RenderLock::Mode::Try);
    if (lock.ownsLock()) gaugeCapacityPending = BatteryMonitor::loadDesignCapacity();
  }

#if FREEINK_DEVICE_SILKSCREEN && !CROSSPOINT_TEST_SUITE
  // Keep the estimate current; ordinary UI redraws pick up battery changes.
  powerManager.updateBatteryDisplay();
#endif

  renderer.setFadingFix(SETTINGS.fadingFix && CrossPointSettings::fadingFixSupported());
#if FREEINK_DEVICE_SILKSCREEN && !FREEINK_SILKSCREEN_368
  display.setStandardHalfRefresh(SETTINGS.standardHalfRefresh != 0);
#endif

#if FREEINK_CAP_FRONTLIGHT_PROBE && !CROSSPOINT_TEST_SUITE
#if FREEINK_DEVICE_SILKSCREEN
  Frontlight.updateRestore(display.firstPaintMs());
#endif
  handleFrontlightNotices();
  keepWarmthOnPresentString();
#else
  handleFrontlightTrip();
#endif

  // The ROM console does not depend on Arduino USB CDC's connection state.
  if ((Serial || FREEINK_LOG_TRANSPORT == FREEINK_LOG_TRANSPORT_ROM_PRINTF) && millis() - lastMemPrint >= 10000) {
    const auto heap = HalMemory::getInternalHeap();
    LOG_INF("MEM", "Free: %zu bytes, Total: %zu bytes, Min Free: %zu bytes, MaxAlloc: %zu bytes", heap.freeBytes,
            heap.totalBytes, heap.minFreeBytes, heap.largestBlockBytes);
#ifdef BOARD_HAS_PSRAM
    const auto psram = HalMemory::getPsramHeap();
    LOG_INF("MEM", "PSRAM: Free: %zu bytes, Total: %zu bytes, Min Free: %zu bytes, MaxAlloc: %zu bytes",
            psram.freeBytes, psram.totalBytes, psram.minFreeBytes, psram.largestBlockBytes);
#endif
    lastMemPrint = millis();
  }

  // Handle incoming serial commands,
  // nb: we use logSerial from logging to avoid deprecation warnings
  if (logSerial.available() > 0) {
    String line = logSerial.readStringUntil('\n');
    if (line.startsWith("CMD:")) {
      String cmd = line.substring(4);
      cmd.trim();
      if (cmd == "SCREENSHOT") {
        const uint32_t bufferSize = display.getBufferSize();
        logSerial.printf("SCREENSHOT_START:%d\n", bufferSize);
        uint8_t* buf = display.getFrameBuffer();
        logSerial.write(buf, bufferSize);
        logSerial.printf("SCREENSHOT_END\n");
#ifdef CROSSPOINT_SERIAL_TEST_HOOKS
      } else if (cmd.startsWith("KEY ")) {
        // CMD:KEY CONFIRM|BACK|HOME|NEXT|PREV: one click, as from a page turner.
        String key = cmd.substring(4);
        key.trim();
        key.toUpperCase();
        const RemoteButton button = key == "CONFIRM" ? RemoteButton::Confirm
                                    : key == "BACK"  ? RemoteButton::Back
                                    : key == "HOME"  ? RemoteButton::Home
                                    : key == "NEXT"  ? RemoteButton::Next
                                    : key == "PREV"  ? RemoteButton::Previous
                                                     : RemoteButton::None;
        const bool accepted = mappedInputManager.injectRemoteClick(button);
        remoteActed |= accepted;
        logSerial.print(accepted ? "KEY_OK\n" : "KEY_ERR\n");
      } else if (cmd == "LIGHT" || cmd.startsWith("LIGHT ")) {
        // CMD:LIGHT percent: frontlight brightness, 0 = off. Not saved.
        long percent;
        if (Frontlight.present() && parseSerialNumber(cmd.c_str() + 5, cmd.c_str() + cmd.length(), percent) &&
            percent <= 100) {
          if (percent > 0) Frontlight.setBrightness(static_cast<uint8_t>(percent));
          Frontlight.setOn(percent > 0);
          logSerial.print("LIGHT_OK\n");
        } else {
          logSerial.print("LIGHT_ERR\n");
        }
      } else if (cmd == "TAP" || cmd.startsWith("TAP ")) {
        // CMD:TAP fx fy [ms]: touch at a fraction (0..1) of the screen as it is shown, from the
        // top left, held ms milliseconds (default: lifted on the next loop pass).
        float fx = -1.0f;
        float fy = -1.0f;
        long holdMs = 0;
        int afterX = 0, afterY = 0;
        const char* args = cmd.c_str() + 3;
        const char* end = cmd.c_str() + cmd.length();
        if (sscanf(args, "%f%n %f%n", &fx, &afterX, &fy, &afterY) == 2 &&
            isspace(static_cast<unsigned char>(args[afterX])) && fx >= 0 && fx <= 1 && fy >= 0 && fy <= 1 &&
            (args + afterY == end ||
             (isspace(static_cast<unsigned char>(args[afterY])) && parseSerialNumber(args + afterY, end, holdMs)))) {
          // Inverse of GfxRenderer::tapToLogical's orientation mapping.
          float nx = fx;
          float ny = fy;
          switch (renderer.getOrientation()) {
            case GfxRenderer::Portrait:
              nx = fy;
              ny = 1.0f - fx;
              break;
            case GfxRenderer::PortraitInverted:
              nx = 1.0f - fy;
              ny = fx;
              break;
            case GfxRenderer::LandscapeClockwise:
              nx = 1.0f - fx;
              ny = 1.0f - fy;
              break;
            default:
              break;
          }
          logSerial.print(gpio.injectTap(nx, ny, holdMs) ? "TAP_OK\n" : "TAP_ERR\n");
        } else {
          logSerial.print("TAP_ERR\n");
        }
#if !CROSSPOINT_TEST_SUITE
      } else if (cmd.startsWith("WIFI:")) {
        const String rest = cmd.substring(5);
        const int sep = rest.indexOf(':');
        if (sep < 0) {
          LOG_ERR("DEBUGHOOK", "Usage: CMD:WIFI:<ssid>:<password>");
        } else if (powerManager.radioStartBlockedByBattery()) {
          LOG_ERR("DEBUGHOOK", "Battery too low to start WiFi");
        } else {
          debugWebServer.reset();
          const String ssid = rest.substring(0, sep);
          const String password = rest.substring(sep + 1);
          LOG_INF("DEBUGHOOK", "Connecting to WiFi SSID '%s'", ssid.c_str());
          powerManager.setPowerSaving(false);  // avoid WiFi init during clock-scaled low-power mode
          WiFi.mode(WIFI_STA);
          WiFi.begin(ssid.c_str(), password.c_str());
          debugWifiConnecting = true;
          debugWifiStartedAt = millis();
        }
#endif
#endif
      }
    }
  }

#if !CROSSPOINT_TEST_SUITE
  // Debug hook: poll WiFi connection state and start the web server once
  // joined, then pump handleClient() every loop tick.
  if (debugWifiConnecting) {
    if (WiFi.status() == WL_CONNECTED) {
      debugWifiConnecting = false;
      LOG_INF("DEBUGHOOK", "WiFi connected, IP=%s", WiFi.localIP().toString().c_str());
      debugWebServer = makeUniqueNoThrow<CrossPointWebServer>();
      if (debugWebServer) {
        debugWebServer->setUploadCancelCheck([] {
#if defined(CROSSPOINT_NO_AUTO_SLEEP) && CROSSPOINT_NO_AUTO_SLEEP
          return powerManager.backgroundNetworkMustStop(0);
#else
          return powerManager.backgroundNetworkMustStop(SETTINGS.getSleepTimeoutMs());
#endif
        });
        debugWebServer->begin(renderer);
        LOG_INF("DEBUGHOOK", "Web server running: %d", debugWebServer->isRunning());
      } else {
        WiFi.mode(WIFI_OFF);
        LOG_ERR("DEBUGHOOK", "Not enough memory for web server (%u bytes)",
                static_cast<unsigned>(sizeof(CrossPointWebServer)));
      }
    } else if (millis() - debugWifiStartedAt > kWifiDebugConnectTimeoutMs) {
      // Invalid credentials must not hold the device awake indefinitely.
      debugWifiConnecting = false;
      WiFi.mode(WIFI_OFF);
      LOG_ERR("DEBUGHOOK", "WiFi connect timed out after %lu ms", kWifiDebugConnectTimeoutMs);
    } else {
      static unsigned long lastWifiLog = 0;
      if (millis() - lastWifiLog > 2000) {
        lastWifiLog = millis();
        LOG_DBG("DEBUGHOOK", "WiFi status: %d", WiFi.status());
      }
    }
  }
  if (debugWebServer && debugWebServer->isRunning()) {
    // Mirror CrossPointWebServerActivity::loop()'s watchdog-safe burst
    // handling so this debug hook doesn't trip the watchdog on its own.
    resetTaskWatchdogIfSubscribed();
    for (int i = 0; i < 500 && debugWebServer->isRunning(); i++) {
      debugWebServer->handleClient();
      if ((i & 0x1F) == 0x1F) resetTaskWatchdogIfSubscribed();
      if ((i & 0x3F) == 0x3F) yield();
    }
  }
#endif

  // Check for any user activity (button press or release) or active background work
  static unsigned long lastActivityTime = millis();
  // The input clock (HalPowerManager::noteInput()) starts with the first pass.
  static bool inputClockStarted = false;
  const bool userInput =
      gpio.wasAnyPressed() || gpio.wasAnyReleased() || gpio.wasTouchActivity() || halTiltSensor.hadActivity();
  if (userInput || !inputClockStarted) {
    powerManager.noteInput();
    inputClockStarted = true;
  }
#if SILKSCREEN_BATLOG
  if (userInput) freeink::batterylog::noteInput();
#endif
  // The release of the press that woke the device is not the user's first input.
  // A Bluetooth remote's press (remoteActed) resets the sleep timeout below, as upstream has it, but
  // is not "input" to the awake ceiling, the input cap or the no-input wake timeout: those keep to
  // keys, touch and tilt (POWER.md AW-01, WK-02). While the sleep timeout has been lifted by remote
  // presses alone, the ceiling governs instead of the timeout, so presses from a remote in a bag
  // end at the ceiling and the cap like a held key does.
  static bool timeoutLiftedByRemote = false;
  if (userInput) {
    timeoutLiftedByRemote = false;
  } else if (remoteActed) {
    timeoutLiftedByRemote = true;
  }
  if (userInput && !wakePowerReleasePending) wakeNoInputArmed = false;
  if (userInput || remoteActed) lastInputTime = millis();
  idleDisplayWhileAwake();
#if CROSSPOINT_TEST_SUITE
  constexpr bool debugWifiActive = false;
#else
  const bool debugWifiActive = debugWifiConnecting || (debugWebServer && debugWebServer->isRunning());
#endif
  if (userInput || remoteActed || activityManager.preventAutoSleep() || debugWifiActive) {
    lastActivityTime = millis();         // Reset inactivity timer
    powerManager.setPowerSaving(false);  // Restore normal CPU frequency on user activity
  }

  if (BoardConfig::powerPolicy().abnormalResetLimit > 0) {
    static bool resetRunEnded = false;
    if (!resetRunEnded && millis() >= HEALTHY_UPTIME_MS) {
      resetRunEnded = true;
      freeink::PowerManager::clearAbnormalResets();
    }
  }

  // Battery awake limits (BoardConfig::powerPolicy(); every value is 0 on boards
  // without one). They run before anything below can return early (the wake
  // release, the screenshot chord, the double-click), so a held key cannot keep
  // the device awake on battery. They count from HalPowerManager's input and
  // client-traffic clocks, not lastActivityTime, which a screen holding
  // auto-sleep off resets on every pass. Each applies on battery only.
#if defined(CROSSPOINT_NO_AUTO_SLEEP) && CROSSPOINT_NO_AUTO_SLEEP
  const unsigned long sleepTimeoutMs = 0;
#else
  const unsigned long sleepTimeoutMs = SETTINGS.getSleepTimeoutMs();
#endif

  // Low-battery cutoff (PowerConfig::lowBatteryCutoffMv), at most one reading a
  // second. The divider reads low under the radio's load, so with Wi-Fi on the
  // reading is allowed PowerConfig::cutoffRadioAllowanceMv below the cutoff.
  // BatteryMonitor needs several consecutive readings at or below it and never
  // fires while external power carries the load. A blocking transfer checks the
  // same latch from its callbacks and aborts, so this pass sleeps.
  if (BoardConfig::powerPolicy().lowBatteryCutoffMv > 0 && powerManager.lowBatteryCutoffTripped()) {
#if SILKSCREEN_BATLOG
    freeink::batterylog::tagPath(freeink::batterylog::Path::Cutoff);
#endif
    enterDeepSleep();
    return;
  }

  // Battery awake ceiling (PowerConfig::awakeCeilingMin). On battery, a screen
  // that holds auto-sleep off (network, keyboard, update), a Never timeout or a
  // held key still ends once nothing has pressed a key or talked to the web
  // server for this long. The ceiling is never shorter than the user's timeout
  // (HalPowerManager::awakeCeilingMs()), so Never gets the profile's minutes.
  // enterDeepSleep() drops Wi-Fi. Where the user's timeout is reached later this
  // pass (one is set, no screen holds auto-sleep off, no key is held and no
  // Bluetooth remote has lifted it), that timeout governs alone.
  if (BoardConfig::powerPolicy().awakeCeilingMin > 0) {
    bool keyHeld = false;
    for (uint8_t button = HalGPIO::BTN_BACK; button <= HalGPIO::BTN_POWER; ++button) {
      if (gpio.isPressed(button)) keyHeld = true;
    }
    const bool governedByTimeout = sleepTimeoutMs > 0 && !activityManager.preventAutoSleep() && !debugWifiActive &&
                                   !keyHeld && !timeoutLiftedByRemote;
    if (!governedByTimeout && powerManager.awakeCeilingPassed(sleepTimeoutMs)) {
      LOG_INF("SLP", "No input or client traffic for %lu min on battery; sleeping",
              HalPowerManager::awakeCeilingMs(sleepTimeoutMs) / 60000UL);
#if SILKSCREEN_BATLOG
      freeink::batterylog::tagPath(freeink::batterylog::Path::Ceiling);
#endif
      enterDeepSleep(true);
      return;
    }
  }

  // Input-only cap on battery (PowerConfig::awakeInputCapMin): client traffic
  // cannot extend it, since a desktop that keeps a WebDAV share mounted polls
  // without anyone at the device.
  if (powerManager.awakeInputCapPassed()) {
    LOG_INF("SLP", "No input for %u min on battery; sleeping", BoardConfig::powerPolicy().awakeInputCapMin);
#if SILKSCREEN_BATLOG
    freeink::batterylog::tagPath(freeink::batterylog::Path::InputCap);
#endif
    enterDeepSleep(true);
    return;
  }

  // A power-button wake that gets no input (a press in a pocket that passed the
  // hold check) sleeps again on battery (PowerConfig::wakeNoInputTimeoutS).
  if (const unsigned long wakeMs = BoardConfig::powerPolicy().wakeNoInputTimeoutS * 1000UL;
      wakeNoInputArmed && wakeMs > 0 && powerManager.msSinceInput() >= wakeMs && !activityManager.preventAutoSleep() &&
      !gpio.isUsbConnected()) {
    LOG_INF("SLP", "No input for %lu s after the wake on battery; sleeping", wakeMs / 1000UL);
    enterDeepSleep(true, /*unattended=*/true);
    return;
  }

  // Nothing can be done on the SD-card error screen (PowerConfig::storageErrorSleepS).
  if (const unsigned long errorMs = BoardConfig::powerPolicy().storageErrorSleepS * 1000UL;
      storageErrorScreen && errorMs > 0 && powerManager.msSinceInput() >= errorMs && !gpio.isUsbConnected()) {
    LOG_INF("SLP", "SD card error screen idle for %lu s on battery; sleeping", errorMs / 1000UL);
#if SILKSCREEN_BATLOG
    freeink::batterylog::tagPath(freeink::batterylog::Path::SdError);
#endif
    enterDeepSleep(true);
    return;
  }

  idleDisplayWhileAwake();

  // Let wake continue as soon as its hold has been verified. The release can
  // arrive after setup, so consume that one input frame rather than making it
  // a page turn, refresh, or other short power-button action.
  if (wakePowerReleasePending && !gpio.isPressed(HalGPIO::BTN_POWER)) {
    wakePowerReleasePending = false;
    mappedInputManager.resetPowerButtonInput();
    return;
  }

  // The chord returns below skip the idle wait at the end of loop(). On boards
  // with a battery policy, pause while the keys stay down so a held chord does
  // not spin the core at full clock (the awake limits above still end it).
  const auto pauseWhileChordHeld = [] {
    if (BoardConfig::powerPolicy().awakeCeilingMin > 0) delay(10);
  };
  static bool screenshotButtonsReleased = true;
  static bool screenshotComboActive = false;
  if (gpio.isPressed(HalGPIO::BTN_POWER) && gpio.isPressed(HalGPIO::BTN_DOWN)) {
    mappedInputManager.resetPowerButtonInput();
    screenshotComboActive = true;
    if (screenshotButtonsReleased) {
      screenshotButtonsReleased = false;
      mappedInputManager.consumePowerGesture();
      {
        RenderLock lock;
        ScreenshotUtil::takeScreenshot(renderer);
      }
    }
    pauseWhileChordHeld();
    return;
  }
  if (screenshotComboActive) {
    mappedInputManager.resetPowerButtonInput();
    if (gpio.isPressed(HalGPIO::BTN_POWER)) {
      pauseWhileChordHeld();
      return;
    }
    if (gpio.wasReleased(HalGPIO::BTN_POWER)) {
      screenshotButtonsReleased = true;
      screenshotComboActive = false;
      return;
    }
    screenshotButtonsReleased = true;
    screenshotComboActive = false;
  }

  if (mappedInputManager.wasPowerReleaseConsumed()) {
    mappedInputManager.resetPowerButtonInput();
    if (!mappedInputManager.powerSleepRequested()) return;
  }

  if (loopStartTime < allowSleepAt && BoardConfig::isPaperMono()) {
    // The PMIC wake click can arrive after setup. Drop it before it can outlast the sleep guard.
    mappedInputManager.resetPowerButtonInput();
  } else if (mappedInputManager.powerSleepClick()) {
    enterDeepSleep();
    return;
  }

  if (sleepTimeoutMs > 0 && millis() - lastActivityTime >= sleepTimeoutMs) {
    LOG_DBG("SLP", "Auto-sleep triggered after %lu ms of inactivity", sleepTimeoutMs);
    enterDeepSleep(true);
    // This should never be hit as `enterDeepSleep` calls esp_deep_sleep_start
    return;
  }

  // With a double-click action and SLEEP, a press still within the click window is a
  // double-click candidate — let it be released and evaluated above instead
  // of sleeping on button-down.
  const bool powerDoubleClickEnabled = SETTINGS.powerDoubleClickEnabled();
  const bool awaitingClickWindow = powerDoubleClickEnabled &&
                                   SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP &&
                                   gpio.getPowerButtonHeldTime() <= PowerButtonClickInput::MAX_CLICK_HOLD_MS;

  if (!awaitingClickWindow && millis() >= allowSleepAt && mappedInputManager.powerSleepRequested()) {
    // If the screenshot combination is potentially being pressed, don't sleep
    if (gpio.isPressed(HalGPIO::BTN_DOWN)) {
      return;
    }
    LOG_DBG("MAIN", "Power button held %lums, sleeping", gpio.getPowerButtonHeldTime());
    enterDeepSleep();
    // This should never be hit as `enterDeepSleep` calls esp_deep_sleep_start
    return;
  }

  // A completed long hold stays consumed even when sleep is temporarily blocked.
  if (mappedInputManager.wasPowerReleaseConsumed()) return;

#if FREEINK_DEVICE_PAPERMONO
  // Paper Mono reports the PMIC power button as a one-tick click, so the held
  // path above cannot fire. With the default Ignore action, retain the normal
  // power-button meaning and shut down; explicit alternate bindings still win.
  if ((SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP ||
       SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::IGNORE) &&
      loopStartTime >= allowSleepAt && mappedInputManager.wasPowerSingleClick()) {
    enterDeepSleep();
    return;
  }
#endif

  // Refresh screen when power button is short-pressed with FORCE_REFRESH setting.
  if (mappedInputManager.homeButtonAction() == HomeButtonAction::ToggleFrontlight ||
      (SETTINGS.shortPwrBtn == CrossPointSettings::PWR_FRONTLIGHT && mappedInputManager.wasPowerSingleClick())) {
    toggleFrontlight();
  }
  if (mappedInputManager.homeButtonAction() == HomeButtonAction::Refresh ||
      (SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::FORCE_REFRESH &&
       mappedInputManager.wasPowerSingleClick())) {
    LOG_DBG("MAIN", "Manual screen refresh triggered");
    if (!activityManager.handleForcedRefresh()) {
      RenderLock lock;
      renderer.displayBuffer(HalDisplay::HALF_REFRESH);
    }
  }

  // Other boards refresh the battery icon when USB is plugged or unplugged.
  // Placed after sleep guards so we never queue a render that won't be processed.
  // Not while reading: there a repaint is a full page re-render (visible
  // flash, the AA pass re-running, and a frontlight dip under the refresh
  // load); the reader's status bar picks the charging state up on the next
  // page turn instead.
  if (!BoardConfig::isSilkscreen() && gpio.wasUsbStateChanged() && !activityManager.isReaderActivity()) {
    activityManager.requestUpdate();
  }

  const unsigned long activityStartTime = millis();
  activityManager.loop();
#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
  switch (activityManager.takeSystemAction()) {
    case ActivityManager::SystemAction::Sleep:
      enterDeepSleep();
      return;
    case ActivityManager::SystemAction::Refresh:
      if (!activityManager.handleForcedRefresh()) {
        RenderLock lock;
        renderer.displayBuffer(HalDisplay::HALF_REFRESH);
      }
      break;
    case ActivityManager::SystemAction::None:
      break;
  }
#endif
  const unsigned long activityDuration = millis() - activityStartTime;
  // Time blocked in the activity (e.g. a synchronous download) is not idle
  // time, so it is not counted toward auto-sleep.
  lastActivityTime += activityDuration;

  const unsigned long loopDuration = millis() - loopStartTime;
  if (loopDuration > maxLoopDuration) {
    maxLoopDuration = loopDuration;
    if (maxLoopDuration > 50) {
      LOG_DBG("LOOP", "New max loop duration: %lu ms (activity: %lu ms)", maxLoopDuration, activityDuration);
    }
  }

  bool skipLoopDelay = false;
#if SILKSCREEN_BATLOG
  // Set once the render task has been seen holding the lock. The first paint of a wake is only queued in the pass
  // that starts it, and the render task cannot run until the loop yields, so a free lock in that pass proves nothing.
  static bool sawRenderBusy = false;
#endif
  {
    RenderLock lock(RenderLock::Mode::Try);
    if (!lock.ownsLock()) {
#if SILKSCREEN_BATLOG
      sawRenderBusy = true;
#endif
      // Let rendering advance without treating lock contention as idle.
      delay(10);
      return;
    }
    skipLoopDelay = activityManager.skipLoopDelay();
  }

#if SILKSCREEN_BATLOG
  // The render task is idle again after a paint: the first such pass writes the wake's row. A wake that never shows
  // the render task busy is left to the flush at sleep entry.
  if (!deepSleepInProgress && sawRenderBusy) BatteryLogWriter::flushIfDue();
#endif

  // Add delay at the end of the loop to prevent tight spinning
  // When an activity requests skip loop delay (e.g., webserver running), use yield() for faster response
  // Otherwise, use longer delay to save power
  if (skipLoopDelay) {
    powerManager.setPowerSaving(false);  // Make sure we're at full performance when skipLoopDelay is requested
    yield();                             // Give FreeRTOS a chance to run tasks, but return immediately
  } else {
    if (millis() - lastActivityTime >= HalPowerManager::IDLE_POWER_SAVING_MS && !pageturner::holdsCpu.load()) {
      // If we've been inactive for a while, increase the delay to save power
      powerManager.setPowerSaving(true);  // Lower CPU frequency after extended inactivity
      // Sleep in short slices and wake the poll as soon as a button contact closes
      // or the touch controller reports a contact.
      // InputManager commits a press only when two consecutive polls agree, so a
      // press shorter than one 50 ms sleep could land in a single sample and be lost.
      const unsigned long idleStart = millis();
      while (millis() - idleStart < 50) {
        delay(10);
        if (gpio.rawInputActive() || gpio.consumeTouchEdge()) break;
      }
    } else {
      // Short delay to prevent tight loop while still being responsive
      delay(10);
    }
  }
}
