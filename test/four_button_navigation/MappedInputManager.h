#pragma once
#include <cstdint>

unsigned long millis();
enum class HomeButtonAction { Ignore, Home };

class MappedInputManager {
 public:
  enum class Button {
    Back,
    Confirm,
    Left,
    Right,
    Up,
    Down,
    Power,
    PageBack,
    PageForward,
    NavNext,
    NavPrevious,
    ScreenLeft,
    ScreenRight,
    ScreenUp,
    ScreenDown
  };
  enum class SwipeDir { None, Up, Down };
  static constexpr unsigned long HOME_HOLD_MS = 1000;
  uint32_t pressed = 0, released = 0, held = 0;
  unsigned long heldMs = 0;
  int pressedFront = -1;
  mutable bool homeConsumed = false;
  bool touchHome = false;
  struct Gpio {
    bool hasHomeKey() const { return false; }
  } gpio;
  HomeButtonAction homeAction = HomeButtonAction::Ignore;
  void frame(uint32_t down, uint32_t up, uint32_t level, unsigned long duration = 0) {
    pressed = down;
    released = up;
    held = level;
    heldMs = duration;
    pressedFront = -1;
    for (int i = 0; i < 4; ++i)
      if (down & (1u << i)) {
        pressedFront = i;
        break;
      }
    if (!(held & bit(Button::Back))) homeConsumed = false;
  }
  static uint32_t bit(Button button) { return 1u << static_cast<unsigned>(button); }
  bool wasPressed(Button button) const { return (pressed & bit(button)) != 0; }
  bool wasReleased(Button button) const { return (released & bit(button)) != 0; }
  bool isPressed(Button button) const { return (held & bit(button)) != 0; }
  unsigned long getHeldTime() const { return heldMs; }
  bool wasLongPressed(Button button, unsigned long threshold) const {
    if (!isPressed(button) || heldMs < threshold || homeConsumed) return false;
    homeConsumed = true;
    return true;
  }
  bool wasBottomEdgeUpSwipe() const { return touchHome; }
  bool wasHomeGesture() const;
  bool wasScreenTapped(int&, int&) const { return false; }
  bool wasScreenTouchDown(int&, int&) const { return false; }
  bool isScreenTouchHeld(int&, int&) const { return false; }
  bool hasTouch() const { return false; }
  bool hasFrontButtons() const { return true; }
  int getPressedFrontButton() const { return pressedFront; }
#include "mapped_capability.inc"
};
