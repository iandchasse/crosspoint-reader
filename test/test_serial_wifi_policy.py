"""Exercise the serial server's real loop, upload cancellation and sleep blocks."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def closing_brace(source, opening):
    depth = 0
    for position in range(opening, len(source)):
        depth += (source[position] == "{") - (source[position] == "}")
        if depth == 0:
            return position
    raise AssertionError("Unclosed production block")


def blocks(source):
    start = source.index("  idleDisplayWhileAwake();", source.index("static bool timeoutLiftedByRemote"))
    end = source.index("\n\n  if (BoardConfig::powerPolicy().abnormalResetLimit", start)
    activity = source[start:end]
    governed = re.search(r"const bool governedByTimeout\s*=.*?;", source, re.S).group()
    start = source.index("debugWebServer = makeUniqueNoThrow<CrossPointWebServer>();")
    opening = source.index("{", source.index("if (debugWebServer)", start))
    first_end = closing_brace(source, opening)
    assert source[first_end + 1:].lstrip().startswith("else {")
    end = closing_brace(source, source.index("{", first_end + 1)) + 1
    startup = source[start:end]
    start = source.index("  Frontlight.setOn(false);", source.index("void enterDeepSleep("))
    start += len("  Frontlight.setOn(false);")
    end = source.index("#if CROSSPOINT_TEST_SUITE  // no plugins", start)
    assert end < source.index("  APP_STATE.saveToFile();", start)
    assert end < source.index("  Storage.prepareForDeepSleep();", start)
    return activity, governed, startup, source[start:end]


HARNESS = r"""
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#define LOG_INF(...) ((void)0)
#define LOG_ERR(...) ((void)0)
constexpr unsigned long minute = 60000;
unsigned long now = 16 * minute;
unsigned long millis() { return now; }
void idleDisplayWhileAwake() {}
struct Settings {
  unsigned long timeout = 5 * minute;
  unsigned long getSleepTimeoutMs() const { return timeout; }
} SETTINGS;
struct Power {
  bool cutoff = false, ceiling = false, cap = false;
  unsigned long lastTimeout = 0;
  void setPowerSaving(bool) {}
  bool backgroundNetworkMustStop(unsigned long timeout) {
    lastTimeout = timeout;
    return cutoff || ceiling || cap;
  }
} powerManager;
struct ActivityManager {
  bool hold = false;
  bool preventAutoSleep() const { return hold; }
} activityManager;
bool uploadOpen = false, partialExists = false, storageMounted = true, allocationFails = false;
unsigned stops = 0;
struct CrossPointWebServer {
  bool running = true;
  std::function<bool()> cancel;
  ~CrossPointWebServer() {
    assert(storageMounted);  // Cleanup must precede SD shutdown.
    uploadOpen = false;
    partialExists = false;
    ++stops;
  }
  bool isRunning() const { return running; }
  void setUploadCancelCheck(std::function<bool()> check) { cancel = std::move(check); }
  void begin(int) {}
};
std::unique_ptr<CrossPointWebServer> debugWebServer;
bool debugWifiConnecting = false;
template<class T> std::unique_ptr<T> makeUniqueNoThrow() {
  return allocationFails ? nullptr : std::make_unique<T>();
}
constexpr int WIFI_OFF = 0;
struct Wifi { int modeValue = 1; void mode(int value) { modeValue = value; } } WiFi;
int renderer = 0;
struct Decision { bool timeoutGoverns, activityReset; };
Decision decide(unsigned long sleepTimeoutMs, bool keyHeld = false,
                bool userInput = false, bool remoteActed = false, bool timeoutLiftedByRemote = false) {
  unsigned long lastActivityTime = 0;
__ACTIVITY__
__GOVERNED__
  return {governedByTimeout, lastActivityTime == now};
}
void start() {
__STARTUP__
}
void beginSleep() {
__SLEEP__
}
void checkCeiling() {
  // Ordinary Home/reader with a finite timeout still uses its ordinary timer.
  auto decision = decide(5 * minute);
  assert(decision.timeoutGoverns && !decision.activityReset);
  // At 16 minutes a silent serial join/server resets that timer, so the
  // independent 15-minute battery ceiling must be eligible to end the session.
  debugWifiConnecting = true;
  decision = decide(5 * minute);
  assert(!decision.timeoutGoverns && decision.activityReset);
  debugWifiConnecting = false;
  debugWebServer = std::make_unique<CrossPointWebServer>();
  decision = decide(5 * minute);
  assert(!decision.timeoutGoverns && decision.activityReset);
  debugWebServer->running = false;
  decision = decide(5 * minute);
  assert(decision.timeoutGoverns && !decision.activityReset);
  debugWebServer.reset();
  activityManager.hold = true;
  assert(!decide(5 * minute).timeoutGoverns);
  activityManager.hold = false;
  assert(!decide(0).timeoutGoverns);
  assert(!decide(5 * minute, true).timeoutGoverns);
  assert(!decide(5 * minute, false, false, true, true).timeoutGoverns);
}
void checkSleep() {
  debugWebServer = std::make_unique<CrossPointWebServer>();
  debugWifiConnecting = true;
  uploadOpen = partialExists = true;
  beginSleep();
  assert(!debugWifiConnecting && !debugWebServer);
  assert(stops == 1 && !uploadOpen && !partialExists);
  storageMounted = false;
}
void checkUpload() {
  start();
  assert(debugWebServer && debugWebServer->cancel);
  assert(!debugWebServer->cancel());
  assert(powerManager.lastTimeout == (CROSSPOINT_NO_AUTO_SLEEP ? 0 : SETTINGS.timeout));
  SETTINGS.timeout = 30 * minute;
  assert(!debugWebServer->cancel());
  assert(powerManager.lastTimeout == (CROSSPOINT_NO_AUTO_SLEEP ? 0 : SETTINGS.timeout));
  powerManager.cutoff = true;
  assert(debugWebServer->cancel());
  powerManager.cutoff = false;
  powerManager.ceiling = true;
  assert(debugWebServer->cancel());
  powerManager.ceiling = false;
  powerManager.cap = true;
  assert(debugWebServer->cancel());
  debugWebServer.reset();
  allocationFails = true;
  start();
  assert(!debugWebServer && WiFi.modeValue == WIFI_OFF);
}
int main(int argc, char** argv) {
  assert(argc == 2);
  if (!std::strcmp(argv[1], "ceiling")) checkCeiling();
  else if (!std::strcmp(argv[1], "sleep")) checkSleep();
  else if (!std::strcmp(argv[1], "upload")) checkUpload();
  else assert(false);
}
"""


def main():
    source = Path(os.environ.get("CROSSPOINT_POLICY_SOURCE", ROOT / "src/main.cpp")).read_text()
    harness = HARNESS
    for marker, block in zip(("__ACTIVITY__", "__GOVERNED__", "__STARTUP__", "__SLEEP__"), blocks(source)):
        harness = harness.replace(marker, block)
    failures = 0
    with tempfile.TemporaryDirectory(prefix="serial-wifi-policy-") as directory:
        cpp = Path(directory) / "policy.cpp"
        cpp.write_text(harness)
        for no_auto_sleep in (0, 1):
            binary = Path(directory) / f"policy-{no_auto_sleep}.exe"
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            f"-DCROSSPOINT_NO_AUTO_SLEEP={no_auto_sleep}", str(cpp), "-o", str(binary)], check=True)
            for case in ("ceiling", "sleep", "upload"):
                result = subprocess.run([str(binary), case])
                failures += result.returncode != 0
                print(f"no-auto-sleep={no_auto_sleep} {case}: exit={result.returncode}", flush=True)
    return failures


if __name__ == "__main__":
    raise SystemExit(main())
