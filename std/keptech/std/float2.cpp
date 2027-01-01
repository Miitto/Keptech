#include "float2.hpp"

#include "float3.hpp"
#include "float4.hpp"

namespace kt {

  float2::float2(float x, float y) : glm::vec2(x, y) {}
  float2::float2(const glm::vec2& v) : glm::vec2(v) {}
  float2::float2(float scalar) : glm::vec2(scalar, scalar) {}

} // namespace kt
