#pragma once

namespace kt {
  struct float3;
}

namespace glm {
  float length(const kt::float3& v);
  float dot(const kt::float3& a, const kt::float3& b);
} // namespace glm

namespace kt {
  struct float3 : public glm::vec3 {
    float3() = default;
    float3(float x, float y, float z) : glm::vec3(x, y, z) {}
    float3(const glm::vec2& v, float z) : glm::vec3(v.x, v.y, z) {}
    float3(const glm::vec3& v) : glm::vec3(v) {}
    float3(const glm::vec4& v) : glm::vec3(v.x, v.y, v.z) {}
    float3(float scalar) : glm::vec3(scalar, scalar, scalar) {}

    float lengthSq() const { return this->dot(*this); }
    float length() const { return glm::length(*this); }
    float dot(const float3& other) const { return glm::dot(*this, other); }
    float3 cross(const float3& other) const { return glm::cross(*this, other); }
  };
} // namespace kt
