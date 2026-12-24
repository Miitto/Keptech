#include "descriptorHeapCreateError.hpp"

fmt::format_context::iterator fmt::formatter<kt::rhi::DescriptorHeapCreateError>::format(kt::rhi::DescriptorHeapCreateError e,
                                                                                         fmt::format_context& ctx) const {
  string_view name = "Unknown";
  switch (e) {
  case kt::rhi::DescriptorHeapCreateError::Unknown:
    break;
  case kt::rhi::DescriptorHeapCreateError::OutOfMemory:
    name = "OutOfMemory";
    break;
  }
  return formatter<string_view>::format(name, ctx);
}