#include "bufferCreateError.hpp"
fmt::format_context::iterator fmt::formatter<kt::rhi::BufferCreateError>::format(kt::rhi::BufferCreateError e,
                                                                                 fmt::format_context& ctx) const {
  switch (e) {
  case kt::rhi::BufferCreateError::AllocationFailed:
    return fmt::format_to(ctx.out(), "AllocationFailed");
  case kt::rhi::BufferCreateError::InvalidSize:
    return fmt::format_to(ctx.out(), "InvalidSize");
  case kt::rhi::BufferCreateError::InvalidAlignment:
    return fmt::format_to(ctx.out(), "InvalidAlignment");
  case kt::rhi::BufferCreateError::ResourceCreationFailed:
    return fmt::format_to(ctx.out(), "ResourceCreationFailed");
  }
}