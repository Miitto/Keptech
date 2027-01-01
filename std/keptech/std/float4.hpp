#pragma once

#include <glm/vec4.hpp>
#include <spdlog/fmt/bundled/format.h>
#include <string_view>


namespace kt {
  struct float4;
  struct float2;
  struct float3;
} // namespace kt

namespace kt {
  struct float4 : public glm::vec4 {
    float4() = default;
    float4(float x, float y, float z, float w);
    float4(const float2& v, float z, float w);
    float4(const float3& v, float w);
    float4(const glm::vec4& v);
    float4(float scalar);
  };
} // namespace kt

template <> struct fmt::formatter<kt::float4> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const kt::float4& v, fmt::format_context& ctx) const;
};
