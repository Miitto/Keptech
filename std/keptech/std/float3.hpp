#pragma once

#include "float2.hpp"
#include <glm/vec3.hpp>

namespace kt {
  struct float3;
  struct float2;
} // namespace kt

namespace glm {
  float length(const kt::float3& v);
  float dot(const kt::float3& a, const kt::float3& b);
  kt::float3 cross(const kt::float3& a, const kt::float3& b);
} // namespace glm

namespace kt {
  struct float3 : public glm::vec3 {
    float3() = default;
    float3(float x, float y, float z) : glm::vec3(x, y, z) {}
    float3(const float2& v, float z) : glm::vec3(v.x, v.y, z) {}
    float3(const glm::vec3& v) : glm::vec3(v) {}
    float3(float scalar) : glm::vec3(scalar, scalar, scalar) {}

    float lengthSq() const { return this->dot(*this); }
    float length() const { return glm::length(*this); }
    float dot(const float3& other) const { return glm::dot(*this, other); }
    float3 cross(const float3& other) const;
  };
} // namespace kt
