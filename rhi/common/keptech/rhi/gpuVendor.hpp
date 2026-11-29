#pragma once

namespace kt::rhi {
  enum class GpuVendor {
    Unknown,
    Intel,
    Amd,
    Nvidia,
  };
}

template <> struct fmt::formatter<kt::rhi::GpuVendor> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(kt::rhi::GpuVendor vendor, fmt::format_context& ctx) const;
};