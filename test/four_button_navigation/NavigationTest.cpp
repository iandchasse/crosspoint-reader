#undef NDEBUG
#include <components/keyboard/keyboard.h>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

#include "ButtonNavigator.h"

namespace BoardConfig {
constexpr bool hasHorizontalKeys() { return true; }  // Both fixture profiles have Left/Right.
}  // namespace BoardConfig

namespace fui = freeink::ui;
unsigned long clockMs = 1000;
unsigned long millis() { return clockMs; }
namespace haptic_feedback {
void touchAction(bool = false) {}
}  // namespace haptic_feedback
class RenderLock {
 public:
  template <typename T>
  explicit RenderLock(T&) {}
  ~RenderLock() {}
};

struct HalGPIO {
  static constexpr uint8_t BTN_BACK = 0, BTN_CONFIRM = 1, BTN_LEFT = 2, BTN_RIGHT = 3;
  uint32_t held = 0;
  unsigned long heldMs = 0;
  bool isPressed(uint8_t button) const { return (held & (1u << button)) != 0; }
  unsigned long getHeldTime() const { return heldMs; }
  bool wasAnyPressed() const { return held != 0; }
  bool wasAnyReleased() const { return false; }
} gpio;
class ContactTiming {
 public:
  HalGPIO gpio;
  HomeButtonAction homeAction = HomeButtonAction::Ignore;
  mutable bool touchHeldOverrideValid = false;
  unsigned long touchHeldOverrideAt = 0, touchHeldOverrideMs = 0;
  static constexpr unsigned long TOUCH_HELD_OVERRIDE_WINDOW_MS = 100;
  bool hasRemoteClick() const { return false; }
  unsigned long getHeldTime() const;
#include "front_contact_fields.inc"
};
#include "front_contact_methods.inc"
struct CrossPointSettings {
  static constexpr uint8_t FRONT_HW_BACK = 0, FRONT_HW_CONFIRM = 1, FRONT_HW_LEFT = 2, FRONT_HW_RIGHT = 3;
  static constexpr int SLIDE_SWITCH_NIGHT_MODE = 0;
  uint8_t frontButtonBack = 0, frontButtonConfirm = 1, frontButtonLeft = 2, frontButtonRight = 3;
  struct {
    char peerAddr[18]{};
  } ble;
  char dictionaryName[8]{};
  int saves = 0;
  void saveToFile() { ++saves; }
} SETTINGS;
constexpr uint8_t kRoleCount = 4;

class ButtonRemapActivity {
 public:
  MappedInputManager mappedInput;
  enum class ExitAction : uint8_t { None, Save, Reset, Cancel };
  ExitAction exitAction = ExitAction::None;
  uint8_t currentStep = 0, tempMapping[4] = {255, 255, 255, 255};
  unsigned long errorUntil = 0;
  std::string errorMessage;
  bool finished = false;
  void loop();
#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
  bool handleHomeGesture();
#endif
  void applyTempMapping();
  bool validateUnassigned(uint8_t button) {
    for (int i = 0; i < 4; ++i)
      if (tempMapping[i] == button) return false;
    return true;
  }
  void requestUpdate() {}
  void finish() { finished = true; }
};

#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
class ActivityManager {
 public:
  enum class SystemAction : uint8_t { None, Sleep, Refresh };
#include "system_action_methods.inc"
 private:
  SystemAction systemAction = SystemAction::None;
};
#endif

struct TouchRouter {
  void reset() {}
  template <typename... Args>
  fui::TouchHoldRouter::Result update(Args...) {
    return {};
  }
};

enum class InputType { Text, Password, Url };
class KeyboardEntryActivity {
 public:
  MappedInputManager mappedInput;
  ButtonNavigator buttonNavigator;
  std::string text;
  InputType inputType = InputType::Text;
  int selRow = 0, selCol = 0;
#include "keyboard_focus_fields.inc"
  bool cursorMode = false, togglePos = false, passwordVisible = false;
  bool upHeld = false, upLongHandled = false, downHeld = false, downLongHandled = false;
  bool rightHeld = false, rightLongHandled = false, confirmHeld = false, confirmLongHandled = false;
  bool hintVisible = false, interactionsReady = false, cancelled = false, completed = false;
  unsigned long hintShowTime = 0;
  size_t cursorPos = 0, savedCursorPos = 0, rightStartCursorPos = 0;
  int interactions = 0, repaints = 0, alternatives = 0, activations = 0;
  TouchRouter touchRouter;
  static constexpr unsigned long LONG_PRESS_MS = 500, DEL_LONG_PRESS_MS = 1500;
  std::vector<fui::KeyboardRow> rows;
  fui::KeyboardLayout layout;
  static constexpr fui::KeyboardKey KEYS[] = {
      {"a", "a", fui::KeyKind::Normal, fui::StateNormal, 'a', 1, true, "A"},
      {"b", "b", fui::KeyKind::Normal, fui::StateNormal, 'b', 1, true, "B"},
      {nullptr, nullptr, fui::KeyKind::Delete, fui::StateNormal, fui::QWERTY_KEY_BACKSPACE},
      {nullptr, nullptr, fui::KeyKind::Ok, fui::StateNormal, fui::QWERTY_KEY_ENTER},
  };
  explicit KeyboardEntryActivity(int count = 5) : rows(count, fui::KeyboardRow{KEYS, 4, 0}) {
    layout = {rows.data(), static_cast<uint8_t>(rows.size())};
  }
  const fui::KeyboardLayout& currentLayout() const { return layout; }
  const fui::KeyboardKey* selectedKey() const;
  void clampSelection();
  void moveSelectionRow(int);
  void moveSelectionCol(int);
  void moveSelectionLinear(int);
  bool syncSelectionToValue(int16_t) { return false; }
  bool cursorPositionFromPoint(int, int, size_t&) const { return false; }
  void requestUpdate() { ++repaints; }
  void onCancel() { cancelled = true; }
  bool clearAllOrAltOnSelected() {
    ++alternatives;
    return true;
  }
  bool activateValue(int16_t value, bool) {
    ++activations;
    if (value == fui::QWERTY_KEY_ENTER)
      completed = true;
    else
      text.push_back(static_cast<char>(value));
    return true;
  }
  static size_t utf8Prev(const std::string&, size_t);
  static size_t utf8Next(const std::string&, size_t);
  void loop();
};

enum class HomeMenuItem { NONE, FILE_BROWSER, LIBRARY, PLUGINS, OPDS_BROWSER, FILE_TRANSFER, SETTINGS_MENU, SLEEP };
class HomeActivity {
 public:
  MappedInputManager mappedInput;
  ButtonNavigator buttonNavigator;
  struct Grid {
    int selectedAction(const MappedInputManager&) { return -1; }
  } grid;
  Grid* coverGridUi = &grid;
  std::vector<int> recentBooks;
  HomeMenuItem slot = HomeMenuItem::NONE;
  int selectorIndex = 0, activated = -1;
  HomeMenuItem slotItem() const { return slot; }
  int getMenuItemCount() const;
  void requestUpdate() {}
  void loop();
#include "home_index_methods.inc"
};

#include "navigation_under_test.inc"

using B = MappedInputManager::Button;
template <typename Screen>
void frame(Screen& screen, B button, bool down, bool up, unsigned long duration = 0) {
  ButtonNavigator::setMappedInputManager(screen.mappedInput);
  clockMs += 600;
  screen.mappedInput.frame(down ? MappedInputManager::bit(button) : 0, up ? MappedInputManager::bit(button) : 0,
                           up ? 0 : MappedInputManager::bit(button), duration);
  gpio.held = up ? 0 : MappedInputManager::bit(button);
  gpio.heldMs = duration;
  screen.loop();
}
template <typename Screen>
void tap(Screen& screen, B button) {
  frame(screen, button, true, false);
  frame(screen, button, false, true);
}

int main() {
  ContactTiming contact;
  contact.gpio.heldMs = 4000;  // The SDK's aggregate clock is deliberately old.
#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
  contact.gpio.held = 1u << HalGPIO::BTN_RIGHT;
  contact.updateFrontContact();
  clockMs += 1200;
  assert(contact.getHeldTime() == 1200);
  contact.gpio.held = 1u << HalGPIO::BTN_BACK;
  contact.updateFrontContact();
  assert(contact.getHeldTime() == 0);
  MappedInputManager rollover;
  rollover.frame(0, 0, MappedInputManager::bit(B::Back), contact.getHeldTime());
  assert(!rollover.wasHomeGesture());
  clockMs += 999;
  contact.updateFrontContact();
  rollover.frame(0, 0, MappedInputManager::bit(B::Back), contact.getHeldTime());
  assert(!rollover.wasHomeGesture());
  ++clockMs;
  rollover.frame(0, 0, MappedInputManager::bit(B::Back), contact.getHeldTime());
  assert(rollover.wasHomeGesture());
  contact.gpio.held = 1u << HalGPIO::BTN_CONFIRM;
  contact.updateFrontContact();
  assert(contact.getHeldTime() == 0);  // No instant cursor edit or remap reset.
  clockMs += 499;
  assert(contact.getHeldTime() == 499);
  contact.gpio.held = 0;
  contact.updateFrontContact();
  clockMs += 100;
  assert(contact.getHeldTime() == 499);  // Release keeps only this contact's duration.
#else
  assert(contact.getHeldTime() == 4000);  // Other profiles retain SDK timing.
#endif
  clockMs = 1000;
  for (int books = 0; books <= 7; ++books) {
    for (auto slot : {HomeMenuItem::NONE, HomeMenuItem::PLUGINS, HomeMenuItem::OPDS_BROWSER}) {
      HomeActivity home;
      home.recentBooks.resize(books);
      home.slot = slot;
      const int count = home.getMenuItemCount();
      assert(count == books + 4 + (slot != HomeMenuItem::NONE) + FREEINK_SILKSCREEN_FRONT_KEYS_ONLY);
      for (int index = 1; index <= count; ++index) {
        tap(home, B::Right);
        assert(home.selectorIndex == index % count);
      }
      for (int index = 1; index <= count; ++index) {
        tap(home, B::Left);
        assert(home.selectorIndex == (count - index) % count);
      }
      frame(home, B::Right, true, false);
      frame(home, B::Right, false, false, 501);
      assert(home.selectorIndex == 2);
      frame(home, B::Right, false, true, 501);
      assert(home.selectorIndex == 2);
      for (int index = 0; index < count - books; ++index) {
        const auto item = HomeActivity::indexToMenuItem(index, slot);
        assert(item != HomeMenuItem::NONE);
        assert(HomeActivity::menuItemToIndex(item, slot) == index);
      }
#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
      assert(HomeActivity::indexToMenuItem(count - books - 1, slot) == HomeMenuItem::SLEEP);
#else
      assert(HomeActivity::indexToMenuItem(count - books, slot) == HomeMenuItem::NONE);
      if (books > 0) {
        home.selectorIndex = count - 1;
        tap(home, B::Down);
        assert(home.selectorIndex == 0);
        home.selectorIndex = count - 1;
        tap(home, B::Up);
        assert(home.selectorIndex == books - 1);
      }
#endif
      tap(home, B::Confirm);
      assert(home.activated == home.selectorIndex);
    }
  }

  for (int count : {3, 4, 5, 6}) {
    KeyboardEntryActivity keyboard(count);
#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
    for (int step = 1; step <= count; ++step) {
      tap(keyboard, B::Right);
      assert(keyboard.selRow == step % count && keyboard.selCol == 0);
    }
    tap(keyboard, B::Confirm);
    assert(keyboard.buttonFocus == KeyboardEntryActivity::ButtonFocus::Keys);
    assert(keyboard.activations == 0);
    tap(keyboard, B::Right);
    tap(keyboard, B::Confirm);
    assert(keyboard.text == "b" && keyboard.activations == 1);
    frame(keyboard, B::Confirm, true, false);
    frame(keyboard, B::Confirm, false, false, 501);
    frame(keyboard, B::Confirm, false, true, 501);
    assert(keyboard.alternatives == 1 && keyboard.activations == 1);
    tap(keyboard, B::Back);
    assert(!keyboard.cancelled && keyboard.buttonFocus == KeyboardEntryActivity::ButtonFocus::Rows);
    tap(keyboard, B::Back);
    assert(keyboard.cancelled);
#else
    tap(keyboard, B::Down);
    assert(keyboard.selRow == 1);
    tap(keyboard, B::Right);
    assert(keyboard.selCol == 1);
    tap(keyboard, B::Confirm);
    assert(keyboard.text == "b");
    tap(keyboard, B::Back);
    assert(keyboard.cancelled);
#endif
  }

#if FREEINK_SILKSCREEN_FRONT_KEYS_ONLY
  for (bool lastRole : {false, true}) {
    ButtonRemapActivity remap;
    SETTINGS.saves = 0;
    if (lastRole) {
      remap.currentStep = 3;
      remap.tempMapping[0] = 1;
      remap.tempMapping[1] = 2;
      remap.tempMapping[2] = 3;
    }
    frame(remap, B::Back, true, false);
    frame(remap, B::Back, false, false, 1001);
    assert(!remap.finished && remap.exitAction == ButtonRemapActivity::ExitAction::Cancel);
    frame(remap, B::Back, false, true, 1001);
    assert(remap.finished && SETTINGS.saves == 0);
  }
  ButtonRemapActivity resetRemap;
  SETTINGS.frontButtonBack = 3;
  SETTINGS.frontButtonConfirm = 2;
  SETTINGS.saves = 0;
  frame(resetRemap, B::Confirm, true, false);
  frame(resetRemap, B::Confirm, false, false, 1001);
  frame(resetRemap, B::Confirm, false, true, 1001);
  assert(resetRemap.finished && SETTINGS.saves == 1);
  assert(SETTINGS.frontButtonBack == 0 && SETTINGS.frontButtonConfirm == 1);
  ButtonRemapActivity homeCancel;
  gpio.held = 0;
  assert(homeCancel.handleHomeGesture());
  homeCancel.loop();
  assert(homeCancel.finished);
  ButtonRemapActivity remappedReset;
  SETTINGS.saves = 0;
  // A physical Select mapped to logical Back reaches the shared Home handler first.
  gpio.held = 1u << HalGPIO::BTN_CONFIRM;
  assert(remappedReset.handleHomeGesture());
  assert(remappedReset.exitAction == ButtonRemapActivity::ExitAction::Reset);
  gpio.held = 0;
  remappedReset.loop();
  assert(remappedReset.finished && SETTINGS.saves == 1);

  ActivityManager manager;
  manager.requestSystemAction(ActivityManager::SystemAction::Refresh);
  assert(manager.takeSystemAction() == ActivityManager::SystemAction::Refresh);
  assert(manager.takeSystemAction() == ActivityManager::SystemAction::None);
  manager.requestSystemAction(ActivityManager::SystemAction::Sleep);
  manager.requestSystemAction(ActivityManager::SystemAction::Refresh);
  assert(manager.takeSystemAction() == ActivityManager::SystemAction::Sleep);

  KeyboardEntryActivity editing;
  editing.text = "\xc3\xa9z";
  editing.cursorPos = editing.text.size();
  frame(editing, B::Confirm, true, false);
  frame(editing, B::Confirm, false, false, 501);
  frame(editing, B::Confirm, false, true, 501);
  assert(editing.cursorMode && editing.activations == 0 && editing.alternatives == 0);
  tap(editing, B::Left);
  assert(editing.cursorPos == 2);
  tap(editing, B::Left);
  assert(editing.cursorPos == 0);
  tap(editing, B::Right);
  assert(editing.cursorPos == 2);
  tap(editing, B::Confirm);
  assert(!editing.cursorMode && editing.text.size() == 3 && !editing.cancelled);
  editing.cursorMode = true;
  editing.inputType = InputType::Password;
  frame(editing, B::Right, true, false);
  frame(editing, B::Right, false, false, 501);
  frame(editing, B::Right, false, true, 501);
  assert(editing.togglePos);
  tap(editing, B::Confirm);
  assert(editing.passwordVisible && editing.cursorMode);
  tap(editing, B::Back);
  assert(!editing.passwordVisible && !editing.cursorMode && !editing.cancelled);

  KeyboardEntryActivity done;
  tap(done, B::Confirm);
  for (int i = 0; i < 3; ++i) tap(done, B::Right);
  tap(done, B::Confirm);
  assert(done.completed);
#endif

  MappedInputManager input;
  input.frame(0, 0, MappedInputManager::bit(B::Back), 1001);
  assert(input.wasHomeGesture() == bool(FREEINK_SILKSCREEN_FRONT_KEYS_ONLY));
  assert(!input.wasHomeGesture());
  input.frame(0, 0, 0);
  input.touchHome = true;
  assert(input.wasHomeGesture());
}
