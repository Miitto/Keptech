#pragma once

namespace kt::rhi {
  enum class ImageCreateError {
    Unknown,
    OutOfMemory,
    AllocationFailed,
    InvalidFormat,
    InvalidDimensions,
    InvalidMipLevels,
    InvalidArrayLayers,
    InvalidUsageFlags,
  };
}

template <> struct fmt::formatter<kt::rhi::ImageCreateError> : formatter<string_view> {
  fmt::format_context::iterator format(kt::rhi::ImageCreateError e, fmt::format_context& ctx) const;
};