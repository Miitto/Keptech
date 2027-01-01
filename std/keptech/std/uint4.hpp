#pragma once

#include "keptech/std/intdef.hpp"
#include <glm/vec4.hpp>
#include <spdlog/fmt/bundled/format.h>
#include <string_view>

namespace kt {
  struct uint2;
  struct uint3;
} // namespace kt

namespace kt {
  struct uint4 : public glm::uvec4 {
    uint4() = default;
    uint4(u32 x, u32 y, u32 z, u32 w);
    uint4(const uint2& v, u32 z, u32 w);
    uint4(const uint3& v, u32 w);
    uint4(const glm::uvec4& v);
    uint4(u32 scalar);
  };
} // namespace kt

template <> struct fmt::formatter<kt::uint4> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const kt::uint4& v, fmt::format_context& ctx) const;
};
