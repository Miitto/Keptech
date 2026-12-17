#pragma once

#include <d3d12.h>
#include <dxgi1_6.h>
#include <queue>
#include <wrl.h>

#include "d3dx12.h"
#include "keptech/rhi/dx/constants.hpp"
#include "keptech/rhi/dx/fence.hpp"
#include "keptech/rhi/helpers/descriptorHeap.hpp"
#include "keptech/rhi/helpers/imGuiDescriptorAlloc.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/interface/rhi_base.hpp"
#include "keptech/rhi/pipeline.hpp"
#include "keptech/std/vec.hpp"
#include <D3D12MemAlloc.h>
#include <array>
#include <expected>

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

namespace kt {
  class Window;
}

namespace kt::rhi {
  template <typename T> using ComPtr = Microsoft::WRL::ComPtr<T>;

  class Image;
  class Buffer;
  class DescriptorLayout;
  struct DescriptorInfo;
  struct DescriptorPoolInfo;
  struct DescriptorWriteInfo;

  struct DxImGui {
    ComPtr<ID3D12DescriptorHeap> srvHeap;
    ImGuiDescriptorHeapAllocator descriptorAlloc;
  };

  struct Swapchain {
    ComPtr<IDXGISwapChain4> swapchain;
    std::array<ComPtr<ID3D12Resource>, SWAPCHAIN_IMAGE_COUNT> backbuffers;
    ComPtr<ID3D12DescriptorHeap> rtvHeap;
    bool tearingSupport = false;
    bool vSync = true;
    glm::uvec2 size{0, 0};

    void destroy();
  };

  struct Frame {
    uint64_t fenceValue = 0;
    Vec<Buffer> buffersToDrop;
    Vec<Image> imagesToDrop;
    Vec<DescriptorHeap> descriptorHeapsToDrop;
  };

  struct Queues {
    ComPtr<ID3D12CommandQueue> graphics;
    ComPtr<ID3D12CommandQueue> compute;
    ComPtr<ID3D12CommandQueue> copy;
  };

  struct Members {
    const Window* window = nullptr;

    ComPtr<IDXGIAdapter4> adapter{};
    ComPtr<ID3D12Device12> device{};
    D3D12MA::Allocator* allocator = nullptr;

    Queues queues{};

    Swapchain swapchain{};

    std::array<Frame, MAX_FRAMES_IN_FLIGHT> frames;

    Fence fence{};
    Fence computeFence{};
    Fence copyFence{};

    ComPtr<ID3D12GraphicsCommandList10> copyCmdList{};

    DxImGui imGui{};

    DescriptorHeap rtvHeap{};
    DescriptorHeap dsvHeap{};
    DescriptorHeap cbvSrvUavHeap{};
    DescriptorHeap samplerHeap{};

    ComPtr<ID3D12CommandSignature> drawIndirectSignature{};
    ComPtr<ID3D12CommandSignature> drawIndexedIndirectSignature{};

    Vec<rhi::Image> loadedTextures{};

    struct SubmittedCmd {
      ComPtr<ID3D12CommandAllocator> alloc{};
      ComPtr<ID3D12GraphicsCommandList10> cmd{};
      uint64_t fenceValue = 0;
    };
    std::queue<SubmittedCmd> submittedGraphicsCmds{};
    std::queue<SubmittedCmd> submittedComputeCmds{};

    struct OngoingCopy {
      SubmittedCmd cmd{};
      SubmittedResources resources{};
    };
    Vec<OngoingCopy> ongoingCopies{};

    uint8_t frameIndex = 0;
    uint8_t imageIndex = 0;

    std::unordered_map<ImageFormat, Pipeline> blitPipelines{};
    Pipeline cubeFromEquirectangularPipeline{};
    Pipeline convoluteIrradiancePipeline{};
    Pipeline preFilterPipeline{};
    Pipeline genMipsPipelines{};
    Pipeline compressBC6HUFloatPipeline{};
    Pipeline compressBC6HUFloatCubePipeline{};
  };

  using VertexBufferView = D3D12_VERTEX_BUFFER_VIEW;
  class ImageCreateInfo;

  class RHI : public RhiBase {
    template <typename T> using ComPtr = Microsoft::WRL::ComPtr<T>;

  public:
    friend class RhiBase;

    CD3DX12_CPU_DESCRIPTOR_HANDLE dxGetRtvHandle(uint16_t index) const;
    CD3DX12_CPU_DESCRIPTOR_HANDLE dxGetDsvHandle(uint16_t index) const;

    const Members& dxGetMembers() const { return m; }
    ComPtr<ID3D12Device2> dxGetDevice() const { return m.device; }
    D3D12MA::Allocator* dxGetAllocator() const { return m.allocator; }
    Members& dxGetMembers() { return m; }
    void dxRegisterRenderTargetImage(rhi::Image& image);
    void dxRegisterDepthStencilImage(rhi::Image& image);
    void dxRegisterSampledImage(rhi::Image& image);
    void dxUpdateRenderTargetImage(rhi::Image& image);
    void dxUpdateDepthStencilImage(rhi::Image& image);
    void dxUpdateSampledImage(rhi::Image& image);
    void dxFreeRenderTargetImage(rhi::Image& index);
    void dxFreeDepthStencilImage(rhi::Image& index);
    void dxFreeSampledImage(rhi::Image& index);
    void dxRegisterBuffer(rhi::Buffer& buffer);
    void dxUpdateBuffer(rhi::Buffer& buffer);

    Pipeline& dxGetBlitPipeline(ImageFormat format);
    Pipeline& dxGetGenMipsPipeline();

    Pipeline& getCompressBC6HUFloatPipeline() { return m.compressBC6HUFloatPipeline; }
    Pipeline& getCompressBC6HUFloatCubePipeline() { return m.compressBC6HUFloatCubePipeline; }
    Pipeline& getCubeFromEquirectangularPipeline() { return m.cubeFromEquirectangularPipeline; }
    Pipeline& getConvoluteIrradiancePipeline() { return m.convoluteIrradiancePipeline; }
    Pipeline& getPreFilterPipeline() { return m.preFilterPipeline; }

    void dxSubmitDescriptorHeap(DescriptorHeap&& heap);

    RHI() = default;
    RHI(const RHI&) = delete;
    RHI& operator=(const RHI&) = delete;
    RHI(RHI&&) = delete;
    RHI& operator=(RHI&&) = delete;
    ~RHI() = default;

  private:
    std::expected<void, std::string> initInternal(const RendererCreateInfo& createInfo, const Window& window);
    std::expected<void, std::string> getAdapter(const RendererCreateInfo& createInfo, const ComPtr<IDXGIFactory4>& dxgiFactory);
    std::expected<void, std::string> initDevice(const RendererCreateInfo& createInfo);
    std::expected<void, std::string> initSwapchain(const RendererCreateInfo& createInfo, const Window& window,
                                                   const ComPtr<IDXGIFactory4>& dxgiFactory);
    std::expected<void, std::string> initCommandLists();
    std::expected<void, std::string> updateBackbufferDescriptors();
    std::expected<void, std::string> initImGui();
    std::expected<void, std::string> initDescriptorHeaps();
    std::expected<void, std::string> initSamplers();
    std::expected<void, std::string> initPipelines();
    void populateGpuInfo();

    Members m;
  };
} // namespace kt::rhi