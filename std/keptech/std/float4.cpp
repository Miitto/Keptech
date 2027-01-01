#include "float4.hpp"

#include "float2.hpp"
#include "float3.hpp"

namespace kt {
  float4::float4(float x, float y, float z, float w) : glm::vec4(x, y, z, w) {}
  float4::float4(const float2& v, float z, float w) : glm::vec4(v.x, v.y, z, w) {}
  float4::float4(const float3& v, float w) : glm::vec4(v.x, v.y, v.z, w) {}
  float4::float4(const glm::vec4& v) : glm::vec4(v) {}
  float4::float4(float scalar) : glm::vec4(scalar, scalar, scalar, scalar) {}
} // namespace kt

fmt::format_context::iterator fmt::formatter<kt::float4>::format(const kt::float4& v, fmt::format_context& ctx) const {
  return fmt::format_to(ctx.out(), "({}, {}, {}, {})", v.x, v.y, v.z, v.w);
}
