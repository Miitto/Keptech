#pragma once

#include <glm/vec2.hpp>

namespace kt {
  struct float2 : public glm::vec2 {
    float2() = default;
    float2(float x, float y);
    float2(const glm::vec2& v);
    float2(float scalar);
  };
} // namespace kt