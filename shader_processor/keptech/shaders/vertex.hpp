#pragma once

#include "keptech/shaders/dataType.hpp"
#include <cstdint>
#include <spdlog/fmt/bundled/format.h>
#include <string>
#include <vector>

namespace kt {
  enum class PrimitiveTopology : uint8_t { TriangleList, TriangleStrip };

  enum class CullMode : uint8_t { None, Front, Back, FrontAndBack };

  enum class InputRate : uint8_t { Vertex, Instance };

  struct VertexLayoutEntry {
    ShaderDataType type;
    std::string semantic{};
    size_t semanticIndex = 0;
    size_t vIndex = 0;
  };

  struct ShaderVertexBufferInfo {
    std::vector<VertexLayoutEntry> layout{};
    InputRate inputRate = InputRate::Vertex;
  };

  struct ShaderVertexInfo {
    PrimitiveTopology topology = PrimitiveTopology::TriangleList;
    CullMode cullMode = CullMode::Back;
    std::vector<ShaderVertexBufferInfo> layout{};
  };
} // namespace kt

template <> struct fmt::formatter<kt::PrimitiveTopology> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const kt::PrimitiveTopology& pt, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<kt::CullMode> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const kt::CullMode& cm, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<kt::InputRate> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const kt::InputRate& ir, fmt::format_context& ctx) const;
};