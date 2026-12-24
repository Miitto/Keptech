#include "imageCreateError.hpp"

fmt::format_context::iterator fmt::formatter<kt::rhi::ImageCreateError>::format(kt::rhi::ImageCreateError e,
                                                                                fmt::format_context& ctx) const {
  switch (e) {
  case kt::rhi::ImageCreateError::Unknown:
    return fmt::format_to(ctx.out(), "Unknown");
  case kt::rhi::ImageCreateError::OutOfMemory:
    return fmt::format_to(ctx.out(), "OutOfMemory");
  case kt::rhi::ImageCreateError::AllocationFailed:
    return fmt::format_to(ctx.out(), "AllocationFailed");
  case kt::rhi::ImageCreateError::InvalidFormat:
    return fmt::format_to(ctx.out(), "InvalidFormat");
  case kt::rhi::ImageCreateError::InvalidDimensions:
    return fmt::format_to(ctx.out(), "InvalidDimensions");
  case kt::rhi::ImageCreateError::InvalidMipLevels:
    return fmt::format_to(ctx.out(), "InvalidMipLevels");
  case kt::rhi::ImageCreateError::InvalidArrayLayers:
    return fmt::format_to(ctx.out(), "InvalidArrayLayers");
  case kt::rhi::ImageCreateError::InvalidUsageFlags:
    return fmt::format_to(ctx.out(), "InvalidUsageFlags");
  }
}