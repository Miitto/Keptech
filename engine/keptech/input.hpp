#pragma once

#include "keptech/std/intdef.hpp"
#include <keptech/core/bitflag.hpp>
#include <keptech/core/macros.hpp>
#include <unordered_map>

namespace kt {

  enum class KeyState : uint8_t {
    /// Key is not pressed
    Up = 0,
    /// Key was released this frame
    Release = BIT(0),
    /// Key is being held down
    Down = BIT(1),
    /// Key was pressed this frame
    Press = BIT(0) | BIT(1),
  };

  class Input {
  public:
    static inline Input& get() { return singleton; }

    [[nodiscard]] KeyState getKeyState(int key) const;
    [[nodiscard]] bool isKeyDown(int key) const;

    [[nodiscard]] bool isKeyUp(int key) const;

    [[nodiscard]] bool hasKeyChanged(int key) const;

    void registerKeyPress(i32 key);
    void registerKeyRelease(i32 key);
    void registerMouseButtonPress(i32 button);
    void registerMouseButtonRelease(i32 button);
    [[nodiscard]] bool isMouseButtonDown(i32 button) const;

    void endFrame();

  private:
    static Input singleton;
    std::unordered_map<i32, Bitflag<KeyState>> keyStates;
    u32 mouseButtonMask = 0;
    glm::vec3 mousePosition{0.f};
    glm::vec3 mouseDelta{0.f};
  };
} // namespace kt

DEFINE_BITFLAG_ENUM_OPERATORS(kt::KeyState)
