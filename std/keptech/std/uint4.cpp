#include "uint4.hpp"

#include "uint2.hpp"
#include "uint3.hpp"

namespace kt {
  uint4::uint4(u32 x, u32 y, u32 z, u32 w) : glm::uvec4(x, y, z, w) {}
  uint4::uint4(const uint2& v, u32 z, u32 w) : glm::uvec4(v.x, v.y, z, w) {}
  uint4::uint4(const uint3& v, u32 w) : glm::uvec4(v.x, v.y, v.z, w) {}
  uint4::uint4(const glm::uvec4& v) : glm::uvec4(v) {}
  uint4::uint4(u32 scalar) : glm::uvec4(scalar, scalar, scalar, scalar) {}
} // namespace kt
fmt::format_context::iterator fmt::formatter<kt::uint4>::format(const kt::uint4& v, fmt::format_context& ctx) const {
  return fmt::format_to(ctx.out(), "({}, {}, {})", v.x, v.y, v.z, v.w);
}
