#include "float3.hpp"

#include "float2.hpp"
#include "float4.hpp"
#include <glm/glm.hpp>

float glm::length(const kt::float3& v) { return glm::length(reinterpret_cast<const glm::vec3&>(v)); }

float glm::dot(const kt::float3& a, const kt::float3& b) {
  return glm::dot(reinterpret_cast<const glm::vec3&>(a), reinterpret_cast<const glm::vec3&>(b));
}

kt::float3 glm::cross(const kt::float3& a, const kt::float3& b) {
  return glm::cross(reinterpret_cast<const glm::vec3&>(a), reinterpret_cast<const glm::vec3&>(b));
}

namespace kt {
  float3::float3(float x, float y, float z) : glm::vec3(x, y, z) {}
  float3::float3(const float2& v, float z) : glm::vec3(v.x, v.y, z) {}
  float3::float3(const glm::vec3& v) : glm::vec3(v) {}
  float3::float3(float scalar) : glm::vec3(scalar, scalar, scalar) {}
  float float3::lengthSq() const { return this->dot(*this); }
  float float3::length() const { return glm::length(*this); }
  float float3::dot(const float3& other) const { return glm::dot(*this, other); }

  float3 float3::cross(const float3& other) const { return glm::cross(*this, other); }
} // namespace kt

fmt::format_context::iterator fmt::formatter<kt::float3>::format(const kt::float3& v, fmt::format_context& ctx) const {
  return fmt::format_to(ctx.out(), "({}, {}, {})", v.x, v.y, v.z);
}
