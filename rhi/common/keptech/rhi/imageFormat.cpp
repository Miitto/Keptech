#include "imageFormat.hpp"

namespace kt::rhi {
  RawImageFormat raw(ImageFormat format) { return static_cast<RawImageFormat>(format); }

  size_t size(ImageFormat format) {
    switch (format) {
    case ImageFormat::R8_UNORM:
    case ImageFormat::BC6H_UFLOAT:
    case ImageFormat::BC6H_SFLOAT:
      return 1;
    case ImageFormat::R8G8_UNORM:
    case ImageFormat::D16_UNORM:
    case ImageFormat::R16_FLOAT:
      return 2;
    case ImageFormat::R8G8B8_UNORM:
      return 3;
    case ImageFormat::R8G8B8A8_UNORM:
    case ImageFormat::R32_FLOAT:
    case ImageFormat::R16G16_FLOAT:
    case ImageFormat::R11G11B10_FLOAT:
    case ImageFormat::RGB9E5_UFLOAT:
    case ImageFormat::D32_FLOAT:
      return 4;
    case ImageFormat::R16G16B16A16_FLOAT:
    case ImageFormat::R32G32_FLOAT:
    case ImageFormat::BC4_UNORM:
      return 8;
    case ImageFormat::R32G32B32_FLOAT:
      return 12;
    case ImageFormat::BC3_UNORM:
    case ImageFormat::BC5_UNORM:
    case ImageFormat::R32G32B32A32_FLOAT:
    case ImageFormat::BC7_UNORM:
      return 16;
    }
  }
} // namespace kt::rhi

fmt::format_context::iterator fmt::formatter<kt::rhi::ImageFormat>::format(const kt::rhi::ImageFormat& format,
                                                                           fmt::format_context& ctx) const {
#define FMT(x)                                                                                                                             \
  case kt::rhi::ImageFormat::x:                                                                                                            \
    return fmt::formatter<std::string_view>::format(#x, ctx);
  switch (format) {
    FMT(R8_UNORM)
    FMT(R8G8_UNORM)
    FMT(R8G8B8_UNORM)
    FMT(R8G8B8A8_UNORM)
    FMT(R16G16B16A16_FLOAT)
    FMT(R11G11B10_FLOAT)
    FMT(D16_UNORM)
    FMT(D32_FLOAT)
    FMT(BC3_UNORM)
    FMT(BC4_UNORM)
    FMT(BC5_UNORM)
    FMT(BC7_UNORM)
    FMT(R32_FLOAT)
    FMT(R32G32_FLOAT)
    FMT(R32G32B32_FLOAT)
    FMT(R32G32B32A32_FLOAT)
    FMT(R16_FLOAT)
    FMT(R16G16_FLOAT)
    FMT(BC6H_UFLOAT)
    FMT(BC6H_SFLOAT)
    FMT(RGB9E5_UFLOAT)
    break;
  }
}
