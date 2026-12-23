#pragma once

#include "keptech/std/intdef.hpp"
#include <glm/ext/vector_uint2.hpp>

namespace kt {
  struct uint2 : public glm::uvec2 {
    uint2() = default;
    uint2(u32 x, u32 y) : glm::uvec2(x, y) {}
    uint2(const glm::uvec2& v) : glm::uvec2(v) {}
    uint2(const glm::uvec3& v) : glm::uvec2(v.x, v.y) {}
    uint2(const glm::uvec4& v) : glm::uvec2(v.x, v.y) {}
    uint2(u32 scalar) : glm::uvec2(scalar, scalar) {}
  };
} // namespace kt