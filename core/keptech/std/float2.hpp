#pragma once

namespace kt {
  struct float2 : public glm::vec2 {
    float2() = default;
    float2(float x, float y) : glm::vec2(x, y) {}
    float2(const glm::vec2& v) : glm::vec2(v) {}
    float2(const glm::vec3& v) : glm::vec2(v.x, v.y) {}
    float2(const glm::vec4& v) : glm::vec2(v.x, v.y) {}
    float2(float scalar) : glm::vec2(scalar, scalar) {}
  };
} // namespace kt