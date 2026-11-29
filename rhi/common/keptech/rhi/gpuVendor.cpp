#include "gpuVendor.hpp"

using namespace kt::rhi;
fmt::format_context::iterator fmt::formatter<kt::rhi::GpuVendor>::format(kt::rhi::GpuVendor vendor, fmt::format_context& ctx) const {
  std::string_view name;
  switch (vendor) {
  case kt::rhi::GpuVendor::Unknown:
    name = "Unknown";
    break;
  case kt::rhi::GpuVendor::Intel:
    name = "Intel";
    break;
  case kt::rhi::GpuVendor::Amd:
    name = "AMD";
    break;
  case kt::rhi::GpuVendor::Nvidia:
    name = "NVIDIA";
    break;
  }
  return fmt::formatter<std::string_view>::format(name, ctx);
}
