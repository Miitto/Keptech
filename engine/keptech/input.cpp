#include "keptech/input.hpp"
#include "keptech/core/kt-logger.hpp"

namespace kt {
  Input Input::singleton{};

  void Input::endFrame() {
    for (auto& [key, state] : keyStates) {
      if (state == KeyState::Release) {
        state = KeyState::Up;
      } else if (state == KeyState::Press) {
        state = KeyState::Down;
      }
    }

    for (u32 i = 0; i < 32; i += 2) {
      u32 shiftedMask = (mouseButtonMask >> i) & 0b11;
      if (shiftedMask == (u32)KeyState::Release) {
        mouseButtonMask &= ~(0b11u << i);
      } else if (shiftedMask == (u32)KeyState::Press) {
        mouseButtonMask &= ~(0b11u << i);
        mouseButtonMask |= (u32)KeyState::Down << i;
      }
    }
  }

  [[nodiscard]] KeyState Input::getKeyState(Key key) const { return keyStates.contains(key) ? keyStates.at(key).as_enum() : KeyState::Up; }
  [[nodiscard]] bool Input::isKeyDown(Key key) const {
    auto state = keyStates.contains(key) ? keyStates.at(key) : Bitflag(KeyState::Up);
    return state.has(KeyState::Down);
  }
  [[nodiscard]] bool Input::isKeyUp(Key key) const {
    auto state = keyStates.contains(key) ? keyStates.at(key) : Bitflag(KeyState::Up);
    return state == KeyState::Up || state == KeyState::Release;
  }
  [[nodiscard]] bool Input::hasKeyChanged(Key key) const {
    auto state = keyStates.contains(key) ? keyStates.at(key) : Bitflag(KeyState::Up);
    return state == KeyState::Press || state == KeyState::Release;
  }
  void Input::registerKeyPress(Key key) {
    keyStates[key] = KeyState::Press;
    KT_TRACE("Registered key press: key={}, state={:02b}", key, keyStates[key].as_underlying());
  }
  void Input::registerKeyRelease(Key key) {
    keyStates[key] = KeyState::Release;
    KT_TRACE("Registered key release: key={}, state={:02b}", key, keyStates[key].as_underlying());
  }
  void Input::registerMouseButtonPress(u8 button) {
    mouseButtonMask |= (u32)KeyState::Press << (button * 2);
    // Two extra spaces to align with release
    KT_TRACE("Registered mouse button press:   button={}, mask={:020b}", button, mouseButtonMask);
  }
  void Input::registerMouseButtonRelease(u8 button) {
    u32 wipeMask = ~(0b11u << (static_cast<u32>(button) * 2));
    mouseButtonMask &= wipeMask;
    mouseButtonMask |= (u32)KeyState::Release << (button * 2);
    KT_TRACE("Registered mouse button release: button={}, mask={:020b}", button, mouseButtonMask);
  }
  [[nodiscard]] bool Input::isMouseButtonDown(u8 button) const {
    u32 buttonState = (mouseButtonMask >> (static_cast<u32>(button) * 2)) & 0b11;
    return (buttonState & (u32)KeyState::Down) != 0;
  }
} // namespace kt
