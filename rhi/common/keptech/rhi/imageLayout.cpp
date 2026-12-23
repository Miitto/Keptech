#include "imageLayout.hpp"

namespace kt::rhi {
  namespace {
    constexpr uint32_t RAW_MASK =
#ifdef KT_DX12
        D3D12_RESOURCE_STATE_COMMON | D3D12_RESOURCE_STATE_GENERIC_READ | D3D12_RESOURCE_STATE_RENDER_TARGET |
        D3D12_RESOURCE_STATE_DEPTH_WRITE | D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_UNORDERED_ACCESS |
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PRESENT;
#else
#error "Unsupported RHI backend"
#endif
  } // namespace

  RawImageLayout raw(ImageLayout layout) {
    return layout == ImageLayout::Undefined ? D3D12_BARRIER_LAYOUT_UNDEFINED
                                            : static_cast<RawImageLayout>(static_cast<uint32_t>(layout) & RAW_MASK);
  }
} // namespace kt::rhi

fmt::format_context::iterator fmt::formatter<kt::rhi::ImageLayout>::format(const kt::rhi::ImageLayout& layout,
                                                                           fmt::format_context& ctx) const {
  std::string_view name;
  switch (layout) {
  case kt::rhi::ImageLayout::Undefined:
    name = "Undefined";
    break;
  case kt::rhi::ImageLayout::General:
    name = "General";
    break;
  case kt::rhi::ImageLayout::RenderTarget:
    name = "RenderTarget";
    break;
  case kt::rhi::ImageLayout::DepthStencilTarget:
    name = "DepthStencilTarget";
    break;
  case kt::rhi::ImageLayout::DepthStencilReadOnly:
    name = "DepthStencilReadOnly";
    break;
  case kt::rhi::ImageLayout::ShaderReadOnly:
    name = "ShaderReadOnly";
    break;
  case kt::rhi::ImageLayout::TransferSrc:
    name = "TransferSrc";
    break;
  case kt::rhi::ImageLayout::TransferDst:
    name = "TransferDst";
    break;
  case kt::rhi::ImageLayout::GenericRead:
    name = "GenericRead";
    break;
  case kt::rhi::ImageLayout::Storage:
    name = "Storage";
    break;
  case kt::rhi::ImageLayout::Present:
    name = "Present";
    break;
  case kt::rhi::ImageLayout::BlitSrc:
    name = "BlitSrc";
    break;
  case kt::rhi::ImageLayout::BlitDst:
    name = "BlitDst";
    break;
  }
  return fmt::formatter<std::string_view>::format(name, ctx);
}