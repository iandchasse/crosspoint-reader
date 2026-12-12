#!/usr/bin/env python3
"""Compile production large-panel mapping and orientation transition blocks."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
# Reuse the mapping fixture without executing its normal-board test.
fixture = (ROOT / "test/test_side_button_orientation.py").read_text()
scope = {"__file__": str(ROOT / "test/test_side_button_orientation.py")}
exec(compile(fixture[:fixture.index("with tempfile.TemporaryDirectory()")],
             "test_side_button_orientation.py", "exec"), scope)
harness = scope["harness"].split("int main() {")[0]
harness = harness.replace("  Orientation getOrientation() const { return orientation; }",
                          "  Orientation getOrientation() const { return orientation; }\n"
                          "  void setOrientation(Orientation value) { orientation = value; }")
harness = harness.replace("  enum { OFF };", "  enum { OFF };\n"
                          "  enum { RIGHT_HANDED, LEFT_HANDED };\n"
                          "  uint8_t menuHandedness = RIGHT_HANDED;")
menu = (ROOT / "src/util/MenuOrientation.h").read_text()
harness += menu[menu.index("inline GfxRenderer::Orientation menuOrientation()"):] + "\n"

epub_source = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
assert epub_source.count("MenuOrientationScope menuFrame(renderer);") == 3
sync_source = (ROOT / "src/activities/reader/KOReaderSyncActivity.cpp").read_text()
assert "#if !FREEINK_SILKSCREEN_LARGE_PANEL\n  ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);\n#endif" in sync_source
manager = (ROOT / "src/activities/ActivityManager.cpp").read_text()
save = manager[manager.index("        currentActivity->orientationBeforePush ="):
               manager.index("#endif", manager.index("        currentActivity->orientationBeforePush ="))]
restore = manager[manager.index("        renderer.setOrientation(currentActivity->usesReaderOrientation()"):
                  manager.index("#endif", manager.index("        renderer.setOrientation(currentActivity->usesReaderOrientation()"))]
enter = manager[manager.index("      if (!currentActivity->usesReaderOrientation())"):
                manager.index("#endif", manager.index("      if (!currentActivity->usesReaderOrientation())"))]
assert manager.index(restore) < manager.index("handler(pendingResult)")
for name in ("DictionaryWordSelectActivity", "EpubReaderFootnoteSelectActivity"):
    assert "usesReaderOrientation() const override { return true; }" in (
        ROOT / f"src/activities/reader/{name}.h").read_text()
assert "bool isReaderActivity() const override { return true; }" in (
    ROOT / "src/activities/reader/ClipSelectionActivity.h").read_text()


def method(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 3] + "\n"

remap = (ROOT / "src/activities/settings/ButtonRemapActivity.cpp").read_text()
extra = r"""
bool MappedInputManager::isPressed(Button b) const { return mapButton(b, &HalGPIO::isPressed); }
""" + method((ROOT / "src/MappedInputManager.cpp").read_text(), "int MappedInputManager::getPressedFrontButton() const") + r"""
constexpr int kRoleCount = 4;
unsigned long millis() { return 1000; }
struct RenderLock { explicit RenderLock(...) {} };
struct ButtonRemapActivity {
  HalGPIO& gpio;
  MappedInputManager& mappedInput;
  enum class ExitAction { None, Save, Reset, Cancel };
  ExitAction exitAction = ExitAction::None;
  int currentStep = 0;
  uint8_t tempMapping[4] = {255, 255, 255, 255};
  unsigned long errorUntil = 0;
  std::string errorMessage;
  bool finished = false;
  void loop();
  void applyTempMapping();
  void requestUpdate() {}
  void finish() { finished = true; }
  bool validateUnassigned(uint8_t key) const {
    for (auto assigned : tempMapping) if (assigned == key) return false;
    return true;
  }
};
""" + method(remap, "void ButtonRemapActivity::loop()") + method(remap, "void ButtonRemapActivity::applyTempMapping()")
harness = harness.replace("  uint8_t menuHandedness = RIGHT_HANDED;", "  uint8_t menuHandedness = RIGHT_HANDED;\n"
    "  enum { FRONT_HW_BACK, FRONT_HW_CONFIRM, FRONT_HW_LEFT, FRONT_HW_RIGHT };\n"
    "  int saves = 0; void saveToFile() { ++saves; }")
harness += "#include <vector>\n" + extra

# Run the actual safe-area method against every menu/book frame.
theme = (ROOT / "src/components/UITheme.cpp").read_text()
harness = harness.replace("  Orientation getOrientation() const", "  int getScreenWidth() const { return orientation % 2 ? 800 : 480; }\n"
    "  int getScreenHeight() const { return orientation % 2 ? 480 : 800; }\n"
    "  Orientation getOrientation() const")
harness += r"""
struct Rect { int x, y, width, height; };
struct ThemeMetrics { int buttonHintsHeight = 40; };
struct UITheme {
  ThemeMetrics getMetrics() const { return {}; }
  static Rect getContentArea(const GfxRenderer& r) { return {0, 0, r.getScreenWidth(), r.getScreenHeight()}; }
  Rect getScreenSafeArea(const GfxRenderer&, bool, bool);
};
""" + method(theme, "Rect UITheme::getScreenSafeArea(")


# Exercise the existing numeric settings loader with the new enum field.
settings = (ROOT / "src/CrossPointSettings.cpp").read_text()
a = settings.index("      const uint8_t fieldDefault =")
b = settings.index("      s.*(info.valuePtr) = v;", a) + len("      s.*(info.valuePtr) = v;")
harness += r"""
enum class SettingType { ENUM, TOGGLE, VALUE };
struct SettingInfo {
  const char* key = "menuHandedness";
  uint8_t CrossPointSettings::*valuePtr = &CrossPointSettings::menuHandedness;
  SettingType type = SettingType::ENUM;
  struct { uint8_t min = 0, max = 1; } valueRange;
  std::vector<int> enumLabels() const { return {0, 1}; }
};
struct Saved {
  int value;
  uint8_t operator|(uint8_t fallback) const { return value < 0 ? fallback : value; }
};
struct Json {
  int value;
  Saved operator[](const char*) const { return {value}; }
};
void checkSettings() {
  for (int saved : {-1, 0, 1, 2, 255}) {
    CrossPointSettings s;
    SettingInfo info;
    Json doc{saved};
    const auto clamp = [](uint8_t value, uint8_t count, uint8_t fallback) { return value < count ? value : fallback; };
""" + settings[a:b] + r"""
    assert(s.menuHandedness == (saved == 1 ? 1 : 0));
    assert(s.orientation == CrossPointSettings::PORTRAIT);
  }
}
"""

harness += r"""
struct Screen {
  bool page;
  GfxRenderer::Orientation orientationBeforePush = GfxRenderer::Portrait;
  bool usesReaderOrientation() const { return page; }
};
void saveOrientation(GfxRenderer& renderer, Screen* currentActivity) {
""" + save + "}\nvoid restoreOrientation(GfxRenderer& renderer, Screen* currentActivity) {\n" + restore + "}\n" + r"""
void enterOrientation(GfxRenderer& renderer, Screen* currentActivity) {
""" + enter + "}\n" + r"""
int main() {
  checkSettings();
  HalGPIO gpio;
  GfxRenderer renderer;
  MappedInputManager input(gpio, renderer);
  using B = MappedInputManager::Button;
  constexpr B buttons[] = {B::Back, B::Confirm, B::Left, B::Right, B::Up, B::Down, B::Power};
  constexpr B screenButtons[] = {B::ScreenLeft, B::ScreenRight, B::ScreenUp, B::ScreenDown};
  int checks = 0;
  for (int hand = 0; hand < 2; ++hand) {
    SETTINGS.menuHandedness = hand;
    gpio.splitEdges = true;
    SETTINGS.frontButtonBack = 0; SETTINGS.frontButtonConfirm = 1;
    SETTINGS.frontButtonLeft = 2; SETTINGS.frontButtonRight = 3;
    SETTINGS.saves = 0;
    ButtonRemapActivity remap{gpio, input};
    for (int raw = 0; raw < 4; ++raw) {
      gpio.pressed = gpio.held = raw; gpio.released = -1;
      remap.loop();
      assert(remap.currentStep == raw + 1 && !remap.finished);
      gpio.pressed = gpio.held = -1; gpio.released = raw;
      remap.loop();
      assert(remap.finished == (raw == 3));
    }
    assert(SETTINGS.saves == 1 && SETTINGS.frontButtonLeft == 2 && SETTINGS.frontButtonRight == 3);
    ButtonRemapActivity cancel{gpio, input};
    gpio.released = HalGPIO::BTN_DOWN;
    cancel.loop();
    assert(cancel.finished && SETTINGS.saves == 1);
    gpio.splitEdges = false;
    assert(menuOrientation() == (hand ? GfxRenderer::Portrait : GfxRenderer::PortraitInverted));
    for (int orientation = 0; orientation < 4; ++orientation) {
      renderer.orientation = static_cast<GfxRenderer::Orientation>(orientation);
      for (int follows = 0; follows < 4; ++follows) {
        SETTINGS.frontButtonFollowOrientation = follows & 1;
        SETTINGS.sideButtonFollowOrientation = follows >> 1;
        assert(!input.isNavDirectionSwapped());
        assert(!input.areSidePageButtonsSwapped());
        for (int remap = 0; remap < 4; ++remap) {
          SETTINGS.frontButtonBack = remap;
          SETTINGS.frontButtonConfirm = (remap + 1) % 4;
          SETTINGS.frontButtonLeft = (remap + 2) % 4;
          SETTINGS.frontButtonRight = (remap + 3) % 4;
          const int expected[] = {remap, (remap + 1) % 4, hand ? 5 : 4, hand ? 4 : 5,
                                  hand ? (remap + 2) % 4 : (remap + 3) % 4,
                                  hand ? (remap + 3) % 4 : (remap + 2) % 4, 6};
          for (int layout = 0; layout < 5; ++layout) {
            SETTINGS.sideButtonLayout = layout;
            for (int physical = 0; physical < 7; ++physical) {
              gpio.pressed = physical;
              for (auto query : {&HalGPIO::wasPressed, &HalGPIO::wasReleased, &HalGPIO::isPressed}) {
                for (int role = 0; role < 7; ++role)
                  assert(input.mapButton(buttons[role], query) == (physical == expected[role]));
                for (int role = 0; role < 4; ++role)
                  assert(input.mapButton(screenButtons[role], query) == (physical == expected[role + 2]));
                assert(input.mapButton(B::NavPrevious, query) ==
                       (physical == expected[2] || physical == expected[4]));
                assert(input.mapButton(B::NavNext, query) ==
                       (physical == expected[3] || physical == expected[5]));
                bool previous = false, next = false;
                if (layout == CrossPointSettings::PREV_NEXT) {
                  previous = physical == expected[4]; next = physical == expected[5];
                } else if (layout == CrossPointSettings::NEXT_PREV) {
                  previous = physical == expected[5]; next = physical == expected[4];
                } else if (layout == CrossPointSettings::PREV_PREV) {
                  previous = physical == expected[4] || physical == expected[5];
                } else if (layout == CrossPointSettings::NEXT_NEXT) {
                  next = physical == expected[4] || physical == expected[5];
                }
                assert(input.mapButton(B::PageBack, query) == previous);
                assert(input.mapButton(B::PageForward, query) == next);
                const auto turn = detectPageTurn(input);
                assert(turn.prev == (previous || physical == expected[2]));
                assert(turn.next == (next || physical == expected[3]));
                ++checks;
              }
            }
          }
          for (int layout = 0; layout < 5; ++layout) {
            SETTINGS.sideButtonLayout = layout;
            const auto pageLabels = input.mapPageLabels("back", "select", "previous", "next");
            const char* captions[] = {pageLabels.btn1, pageLabels.btn2, pageLabels.btn3, pageLabels.btn4};
            constexpr const char* sideCaptions[5][2] = {
              {"previous", "next"}, {"next", "previous"}, {"", ""}, {"next", "next"}, {"previous", "previous"}
            };
            const auto order = input.frontButtonsInPhysicalOrder();
            for (int i = 0; i < 4; ++i) {
              const auto raw = order[i];
              const char* expectedLabel = raw == expected[0] ? "back" : raw == expected[1] ? "select" :
                                          sideCaptions[layout][raw == expected[4] ? 0 : 1];
              assert(std::string(captions[i]) == expectedLabel);
            }
          }
          const auto labels = input.mapLabels("back", "select", "previous", "next");
          const auto dirs = input.mapDirectionalLabels("back", "select", "left", "right", "up", "down");
          const auto order = input.frontButtonsInPhysicalOrder();
          const char* flat[] = {labels.btn1, labels.btn2, labels.btn3, labels.btn4};
          const char* direction[] = {dirs.btn1, dirs.btn2, dirs.btn3, dirs.btn4};
          for (int i = 0; i < 4; ++i) {
            const int raw = order[i];
            assert(std::string(flat[i]) == (raw == expected[0] ? "back" : raw == expected[1] ? "select" :
                                           raw == expected[4] ? "previous" : "next"));
            assert(std::string(direction[i]) == (raw == expected[0] ? "back" : raw == expected[1] ? "select" :
                                                raw == expected[4] ? "up" : "down"));
          }
        }
      }
      const auto beforeChrome = renderer.orientation;
      for (int kind = 0; kind < 3; ++kind) {
        const auto paintChrome = [&] {
          MenuOrientationScope menuFrame(renderer);
          assert(renderer.orientation == menuOrientation());
          if (kind == 0) return;
          MenuOrientationScope nestedPopup(renderer);
          assert(renderer.orientation == menuOrientation());
        };
        paintChrome();
        assert(renderer.orientation == beforeChrome);
      }
      UITheme theme;
      const auto safe = theme.getScreenSafeArea(renderer, true, false);
      const int relative = orientation ^ (hand ? 0 : 2);
      assert(safe.x == (relative == 1 ? 40 : 0));
      assert(safe.y == (relative == 2 ? 40 : 0));
      assert(safe.width == renderer.getScreenWidth() - (relative % 2 ? 40 : 0));
      assert(safe.height == renderer.getScreenHeight() - (relative % 2 ? 0 : 40));
      Screen book{true}, menuScreen{false}, overlay{true};
      const auto bookOrientation = static_cast<GfxRenderer::Orientation>(orientation);
      renderer.orientation = bookOrientation;
      saveOrientation(renderer, &book);
      enterOrientation(renderer, &menuScreen);
      assert(renderer.orientation == menuOrientation());
      saveOrientation(renderer, &menuScreen);
      SETTINGS.menuHandedness = 1 - hand;
      restoreOrientation(renderer, &menuScreen);
      assert(renderer.orientation == menuOrientation());
      restoreOrientation(renderer, &book);
      assert(renderer.orientation == bookOrientation);
      enterOrientation(renderer, &overlay);
      assert(renderer.orientation == bookOrientation);
      SETTINGS.menuHandedness = hand;
    }
  }
  assert(checks == 13440);
}
"""
with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    gpio_stub = scope["stub"].replace("  int pressed = -1;", "  int pressed = -1, released = -1, held = -1;\n  bool splitEdges = false;")
    gpio_stub = gpio_stub.replace("bool wasReleased(uint8_t b) const { return pressed == b; }", "bool wasReleased(uint8_t b) const { return (splitEdges ? released : pressed) == b; }")
    gpio_stub = gpio_stub.replace("bool isPressed(uint8_t b) const { return pressed == b; }", "bool isPressed(uint8_t b) const { return (splitEdges ? held : pressed) == b; }")
    (tmp / "HalGPIO.h").write_text(gpio_stub)
    (tmp / "controls.cpp").write_text(harness)
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter", "-Wno-missing-field-initializers",
                    "-DFREEINK_SILKSCREEN_LARGE_PANEL=1", "-I" + directory,
                    "-I" + str(ROOT / "src"),
                    "-I" + str(ROOT / "freeink-sdk/libs/ui/FreeInkUI/include"),
                    str(tmp / "controls.cpp"), "-o", str(tmp / "controls")], check=True)
    subprocess.run([str(tmp / "controls")], check=True)
print("Passed: 13,440 large-panel mapping frames, remapping/hints, remapping gestures, hint geometry, and reader/menu transitions")
