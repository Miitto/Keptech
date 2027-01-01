#pragma once

#include <cstdint>

namespace kt {
  enum class BlendFactor : uint8_t {
    Zero,
    One,
    SrcColor,
    OneMinusSrcColor,
    DstColor,
    OneMinusDstColor,
    SrcAlpha,
    OneMinusSrcAlpha,
    DstAlpha,
    OneMinusDstAlpha,
  };

  enum class DepthFunc : uint8_t {
    Never,
    Less,
    Equal,
    LessEqual,
    Greater,
    NotEqual,
    GreaterEqual,
    Always,
  };

  struct ShaderFragmentInfo {
    bool enableBlending = false;
    BlendFactor srcColorBlendFactor = BlendFactor::One;
    BlendFactor dstColorBlendFactor = BlendFactor::Zero;
    bool depthWrite = true;
    DepthFunc depthFunc = DepthFunc::LessEqual;
  };
} // namespace kt