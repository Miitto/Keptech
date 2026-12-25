#pragma once

#include "keptech/std/intdef.hpp"
#include <glm/ext/vector_uint3.hpp>

namespace kt {
  struct uint3 : public glm::uvec3 {
    uint3() = default;
    uint3(u32 x, u32 y, u32 z) : glm::uvec3(x, y, z) {}
    uint3(const glm::uvec3& v) : glm::uvec3(v) {}
    uint3(u32 scalar) : glm::uvec3(scalar, scalar, scalar) {}
  };
} // namespace kt