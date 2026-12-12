#!/usr/bin/env python3
"""Run custom hint producers against their production button-action blocks."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
fixture = (ROOT / "test/test_large_panel_controls.py").read_text()
scope = {"__file__": str(ROOT / "test/test_large_panel_controls.py")}
exec(compile(fixture[:fixture.index("\nwith tempfile.TemporaryDirectory()")], "large_controls_fixture", "exec"), scope)
harness = scope["harness"].split("int main() {")[0]


def labels(source, marker):
    pos = source.index(marker)
    start = source.rfind("#if FREEINK_SILKSCREEN_LARGE_PANEL", 0, pos)
    return source[start:source.index("#endif", pos) + len("#endif")] + "\nreturn labels;\n"


percent = (ROOT / "src/activities/reader/EpubReaderPercentSelectionActivity.cpp").read_text()
interval = (ROOT / "src/activities/util/IntervalSelectionActivity.cpp").read_text()
wifi = (ROOT / "src/activities/network/WifiSelectionActivity.cpp").read_text()


def nav(source, adjust):
    start = source.index("  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this] { " + adjust)
    return source[start:source.index("\n}", start)]


wifi_start = wifi.index("    if (mappedInput.wasPressed(MappedInputManager::Button::Right))")
wifi_end = wifi.index("    // Touch goes through", wifi_start)
harness += r"""
#define tr(key) key
constexpr const char *STR_BACK="back", *STR_SELECT="select", *STR_CONNECT="connect",
  *STR_RETRY="retry", *STR_DIR_UP="up", *STR_DIR_DOWN="down";
struct Navigator {
  MappedInputManager& input;
  template<class F> void onPressAndContinuous(std::initializer_list<MappedInputManager::Button> keys, F fn) {
    for (auto key : keys) if (input.wasPressed(key)) { fn(); return; }
  }
};
struct Percent {
  MappedInputManager& mappedInput;
  HalGPIO& gpio;
  Navigator buttonNavigator;
  static constexpr int kSmallStep=1, kLargeStep=10;
  int value=50;
  void adjustPercent(int delta) { value+=delta; }
  void loop() {
""" + nav(percent, "adjustPercent") + r"""
  }
  MappedInputManager::Labels hints(bool keypadActive=false) {
""" + labels(percent, "  const auto labels = keypadActive ?") + r"""
  }
};
struct Interval {
  MappedInputManager& mappedInput;
  HalGPIO& gpio;
  Navigator buttonNavigator;
  int smallStep=1, largeStep=5, value=50;
  void adjustValue(int delta) { value+=delta; }
  void loop() {
""" + nav(interval, "adjustValue") + r"""
  }
  MappedInputManager::Labels hints() {
""" + labels(interval, '  const auto labels = mappedInput.mapDirectionalLabels(tr(STR_BACK), tr(STR_SELECT), "-"') + r"""
  }
};
enum class WifiSelectionState { NETWORK_LIST, FORGET_PROMPT };
struct Wifi {
  MappedInputManager& mappedInput;
  struct Network { bool hasSavedPassword=true; std::string ssid="saved"; };
  std::vector<Network> networks{Network{}};
  int selectedNetworkIndex=0, forgetPromptSelection=-1;
  std::string selectedSSID;
  WifiSelectionState state=WifiSelectionState::NETWORK_LIST;
  bool scanned=false;
  void startWifiScan() { scanned=true; }
  void requestUpdate() {}
  void loop() {
""" + wifi[wifi_start:wifi_end] + r"""
  }
  MappedInputManager::Labels hints() {
    const char* forgetLabel="forget";
""" + labels(wifi, "  const auto labels = mappedInput.mapDirectionalLabels(tr(STR_BACK), tr(STR_CONNECT)") + r"""
  }
};
int main() {
  HalGPIO gpio;
  GfxRenderer renderer;
  MappedInputManager input(gpio,renderer);
  SETTINGS.frontButtonBack=0; SETTINGS.frontButtonConfirm=1;
  SETTINGS.frontButtonLeft=2; SETTINGS.frontButtonRight=3;
  for (int hand=0;hand<2;++hand) {
    SETTINGS.menuHandedness=hand;
    for (int orientation=0;orientation<4;++orientation) {
      renderer.orientation=static_cast<GfxRenderer::Orientation>(orientation);
      for (int raw=0;raw<7;++raw) {
        gpio.pressed=raw;
        Percent percent{input,gpio,{input}};
        Interval interval{input,gpio,{input}};
        Wifi wifi{input};
        percent.loop(); interval.loop(); wifi.loop();
        const int direction = hand ? -1 : 1;
        const int frontDelta=(raw==2 ? -direction : raw==3 ? direction : 0);
        const int sideDelta=(raw==4 ? -direction : raw==5 ? direction : 0);
        assert(percent.value==50+frontDelta*10+sideDelta);
        assert(interval.value==50+frontDelta*5+sideDelta);
        assert(wifi.scanned==(raw==(hand ? 4 : 5)));
        assert((wifi.state==WifiSelectionState::FORGET_PROMPT)==(raw==(hand ? 5 : 4)));
        const auto p=percent.hints(), i=interval.hints(), w=wifi.hints();
        const char* percentText[]={p.btn1,p.btn2,p.btn3,p.btn4};
        const char* intervalText[]={i.btn1,i.btn2,i.btn3,i.btn4};
        const char* wifiText[]={w.btn1,w.btn2,w.btn3,w.btn4};
        const auto order=input.frontButtonsInPhysicalOrder();
        for (int n=0;n<4;++n) {
          const int key=order[n];
          const bool increases=key==(hand ? 2 : 3);
          const char* delta=key==0 ? "back" : key==1 ? "select" : increases ? "+" : "-";
          assert(std::string(percentText[n])==delta);
          assert(std::string(intervalText[n])==delta);
          const char* network=key==0 ? "back" : key==1 ? "connect" : increases ? "up" : "down";
          assert(std::string(wifiText[n])==network);
        }
      }
    }
  }
}
"""
with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    (tmp / "HalGPIO.h").write_text(scope["scope"]["stub"].replace(
        "  bool touch = false;", "  bool touch = false;\n  bool hasEdgeSideButtons() const { return false; }"))
    (tmp / "hints.cpp").write_text(harness)
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
                    "-Wno-missing-field-initializers", "-DFREEINK_SILKSCREEN_LARGE_PANEL=1",
                    "-I" + directory, "-I" + str(ROOT / "src"),
                    "-I" + str(ROOT / "freeink-sdk/libs/ui/FreeInkUI/include"),
                    str(tmp / "hints.cpp"), "-o", str(tmp / "hints")], check=True)
    subprocess.run([str(tmp / "hints")], check=True)
print("Passed: percent/timeout step signs and WiFi hint/action correspondence, both hands and all four frames")
