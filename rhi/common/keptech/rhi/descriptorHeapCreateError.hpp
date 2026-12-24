#pragma once

namespace kt::rhi {
  enum class DescriptorHeapCreateError {
    Unknown,
    OutOfMemory,
  };
}

template <> struct fmt::formatter<kt::rhi::DescriptorHeapCreateError> : formatter<string_view> {
  fmt::format_context::iterator format(kt::rhi::DescriptorHeapCreateError e, fmt::format_context& ctx) const;
};