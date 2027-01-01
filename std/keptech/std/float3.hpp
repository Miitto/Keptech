#pragma once

#include <glm/vec3.hpp>
#include <spdlog/fmt/bundled/format.h>

namespace kt {
  struct float4;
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
    float3(float scalar);
    float3(float x, float y, float z);
    float3(const glm::vec3& v);
    float3(const float2& v, float z);
    float3(const float4& v);

    float lengthSq() const;
    float length() const;
    float dot(const float3& other) const;
    float3 cross(const float3& other) const;
  };
} // namespace kt

template <> struct fmt::formatter<kt::float3> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const kt::float3& v, fmt::format_context& ctx) const;
};
