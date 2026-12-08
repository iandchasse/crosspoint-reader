"""Exercise production goToSleep/loop/teardown while the chord owns its release frame."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "freeink-sdk/libs/hardware/PowerManager/test/host"))
from run_sleep_panel import matching_brace


def function(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    return source[start:matching_brace(source, brace) + 1] + "\n"


def main():
    manager = (ROOT / "src/activities/ActivityManager.cpp").read_text()
    mapped = (ROOT / "src/MappedInputManager.h").read_text()
    methods = "".join(function(manager, signature) for signature in (
        "void ActivityManager::loop()", "void ActivityManager::exitActivity(",
        "void ActivityManager::replaceActivity(", "void ActivityManager::goToSleep(",
    ))
    harness = r'''
#undef NDEBUG
#include <atomic>
#include <cassert>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#define LOG_DBG(...) ((void)0)
#define LOG_ERR(...) ((void)0)
struct RenderLock {
  inline static bool held=false;
  bool owns=true;
  RenderLock() { assert(!held); held=true; }
  void unlock() { assert(owns && held); owns=false; held=false; }
  ~RenderLock() { if(owns) held=false; }
};
struct GfxRenderer {};
struct MappedInputManager {
  struct Gpio { bool chord=true; bool isFrontChordActive() const { return chord; } } gpio;
  bool consumeSuppressedRelease() const { return false; }
  bool wasHomeGesture() const { return false; }
  void resetHomeButtonInput() {}
''' + function(mapped, "bool isFrontChordActive() const") + r'''
};
struct { int exits=0, destroyed=0, sleepEntries=0, ordinaryLoops=0, radioChecks=0; } trace;
namespace bleturner {
bool beforeScreenChange(int,bool) { ++trace.radioChecks; return false; }
}
namespace HeaderBackTapTarget { void clear() {} }
constexpr int eIncrement=0;
void xTaskNotify(void*,int,int) {}
using ActivityResult=int;
struct Activity {
  bool exclusive=false, sleeping=false;
  ActivityResult result=0;
  std::function<void(const ActivityResult&)> resultHandler;
  virtual ~Activity() { ++trace.destroyed; }
  virtual void onEnter() {}
  virtual void onExit() { assert(RenderLock::held); ++trace.exits; }
  virtual void loop() { ++trace.ordinaryLoops; }
  bool requiresExclusiveStorageLoop() const { return exclusive; }
  bool isHomeActivity() const { return false; }
  bool isReaderActivity() const { return false; }
  bool handleHomeGesture() { return false; }
};
struct SleepActivity : Activity {
  SleepActivity(GfxRenderer&,MappedInputManager&,bool) { sleeping=true; }
  void onEnter() override { assert(!RenderLock::held); ++trace.sleepEntries; }
};
struct ActivityManager {
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;
  std::unique_ptr<Activity> currentActivity,pendingActivity;
  std::vector<std::unique_ptr<Activity>> stackActivities;
  enum class PendingAction { None,Push,Pop,Replace,ReplaceForSleep };
  PendingAction pendingAction=PendingAction::None;
  uint32_t screenVisit=0;
  std::atomic<bool> requestedUpdate{false};
  void* renderTaskHandle=nullptr;
  ActivityManager(GfxRenderer& r,MappedInputManager& m):renderer(r),mappedInput(m) {}
  void loop();
  void exitActivity(const RenderLock&);
  void replaceActivity(std::unique_ptr<Activity>&&);
  void goToSleep(bool);
  void goHome() {}
  void requestUpdate() { requestedUpdate=true; }
};
''' + methods + r'''
int main() {
  GfxRenderer renderer;
  MappedInputManager input;
  {
    ActivityManager manager(renderer,input);
    manager.currentActivity=std::make_unique<Activity>();
    manager.loop();
    assert(trace.ordinaryLoops == (FREEINK_SILKSCREEN_FRONT_KEYS_ONLY ? 0 : 1));
    manager.currentActivity->exclusive=true;
    manager.loop();
    assert(trace.ordinaryLoops == (FREEINK_SILKSCREEN_FRONT_KEYS_ONLY ? 1 : 2));
  }
  trace={};
  {
    ActivityManager manager(renderer,input);
    manager.currentActivity=std::make_unique<Activity>();
    manager.stackActivities.push_back(std::make_unique<Activity>());
    manager.goToSleep(false);
    assert(input.isFrontChordActive() == bool(FREEINK_SILKSCREEN_FRONT_KEYS_ONLY));
    assert(trace.exits==2 && trace.destroyed==2 && trace.sleepEntries==1);
    assert(trace.ordinaryLoops==0 && trace.radioChecks==0);
    assert(manager.currentActivity && manager.currentActivity->sleeping);
    assert(manager.stackActivities.empty());
    assert(manager.pendingAction==ActivityManager::PendingAction::None);
  }
  trace={};
  {
    ActivityManager manager(renderer,input);
    manager.goToSleep(false);  // Also valid before the first activity is present.
    assert(trace.sleepEntries==1 && trace.exits==0);
    assert(manager.currentActivity && manager.currentActivity->sleeping);
  }
}
'''
    with tempfile.TemporaryDirectory(prefix="sleep-transition-") as directory:
        source = Path(directory) / "transition.cpp"
        source.write_text(harness)
        for front in (0, 1):
            executable = Path(directory) / f"transition-{front}.exe"
            subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
                            "-DCROSSPOINT_TEST_SUITE=1", f"-DFREEINK_SILKSCREEN_FRONT_KEYS_ONLY={front}",
                            str(source), "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)
            print(f"front-only={front}: sleep transition, teardown and entry passed", flush=True)


if __name__ == "__main__":
    main()
