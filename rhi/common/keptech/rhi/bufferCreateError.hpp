#pragma once

#include <spdlog/fmt/bundled/format.h>

namespace kt::rhi {
  enum class BufferCreateError {
    OutOfMemory,
    AllocationFailed,
    InvalidSize,
    InvalidAlignment,
    ResourceCreationFailed,
    Unknown,
  };
}

template <> struct fmt::formatter<kt::rhi::BufferCreateError> : formatter<string_view> {
  fmt::format_context::iterator format(kt::rhi::BufferCreateError e, fmt::format_context& ctx) const;
};