#include "pipelineStageFlags.hpp"

namespace kt::rhi {
  static constexpr uint32_t RAW_MASK =
#ifdef KT_DX12
      D3D12_BARRIER_SYNC_EXECUTE_INDIRECT | D3D12_BARRIER_SYNC_VERTEX_SHADING | D3D12_BARRIER_SYNC_PIXEL_SHADING |
      D3D12_BARRIER_SYNC_DEPTH_STENCIL | D3D12_BARRIER_SYNC_RENDER_TARGET | D3D12_BARRIER_SYNC_COMPUTE_SHADING | D3D12_BARRIER_SYNC_COPY |
      D3D12_BARRIER_SYNC_INDEX_INPUT | D3D12_BARRIER_SYNC_ALL;
#else
#error "Unsupported RHI backend"
#endif

  RawPipelineStageFlags raw(PipelineStageFlags flags) {
    return static_cast<RawPipelineStageFlags>(static_cast<uint32_t>(flags) & RAW_MASK);
  }
} // namespace kt::rhi