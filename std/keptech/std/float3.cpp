#include "float3.hpp"

#include <glm/glm.hpp>

float glm::length(const kt::float3& v) { return glm::length(reinterpret_cast<const glm::vec3&>(v)); }

float glm::dot(const kt::float3& a, const kt::float3& b) {
  return glm::dot(reinterpret_cast<const glm::vec3&>(a), reinterpret_cast<const glm::vec3&>(b));
}

kt::float3 glm::cross(const kt::float3& a, const kt::float3& b) {
  return glm::cross(reinterpret_cast<const glm::vec3&>(a), reinterpret_cast<const glm::vec3&>(b));
}

kt::float3 kt::float3::cross(const float3& other) const { return glm::cross(*this, other); }
