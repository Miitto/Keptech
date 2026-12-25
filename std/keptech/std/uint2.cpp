#include "uint2.hpp"

#include "uint3.hpp"

namespace kt {
  uint2::uint2(uint3 v) : glm::uvec2(v.x, v.y) {}
} // namespace kt