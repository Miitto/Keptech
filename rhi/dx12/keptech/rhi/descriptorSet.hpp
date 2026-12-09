#pragma once

#include "d3dx12.h"
#include "keptech/rhi/bufferRef.hpp"
#include "keptech/rhi/descriptorTypes.hpp"
#include "keptech/rhi/imageRef.hpp"
#include <d3d12.h>
#include <span>

namespace kt::rhi {
  class DescriptorLayout;
  using RawDescriptorSet = D3D12_GPU_DESCRIPTOR_HANDLE;

  enum class DescriptorWriteBufferType : uint8_t { Uniform, Storage, RWStorage };

  enum class DescriptorWriteImageType : uint8_t { Sampled, Storage };

  struct DescriptorWriteInfo {
    uint32_t binding;
    uint32_t arrayIndex;
    DescriptorType type;
    union {
      BufferRef buffer;
      ImageRef image;
    };

    struct BufferInfo {
      size_t offset;
      size_t range;
      size_t stride;
    };

    struct ImageInfo {
      uint32_t mipLevel;
      uint32_t mipCount;
      uint32_t layer;
      uint32_t layerCount;
      bool cubeToArray;
    };

    union {
      BufferInfo bufferInfo;
      ImageInfo imageInfo;
    };
  };

  class DescriptorSet {
  public:
    DescriptorSet() = default;
    DescriptorSet(CD3DX12_CPU_DESCRIPTOR_HANDLE cpuHandle, CD3DX12_GPU_DESCRIPTOR_HANDLE gpuHandle, uint32_t numDescriptors,
                  uint32_t offsetInHeap)
        : cpuHandle(cpuHandle), gpuHandle(gpuHandle), numDescriptors(numDescriptors), offsetInHeap(offsetInHeap) {}
    DescriptorSet(const DescriptorSet&) = delete;
    DescriptorSet(DescriptorSet&& other) noexcept;
    DescriptorSet& operator=(const DescriptorSet&) = delete;
    DescriptorSet& operator=(DescriptorSet&& other) noexcept;
    ~DescriptorSet();

    constexpr operator bool() const { return cpuHandle.ptr != 0; }

    void write(const DescriptorLayout& layout, uint32_t binding, uint32_t arrayIndex, DescriptorWriteBufferType bufferType,
               BufferRef buffer, size_t offset, size_t range, size_t stride);
    void write(const DescriptorLayout& layout, uint32_t binding, uint32_t arrayIndex, DescriptorWriteImageType imageType, ImageRef image,
               uint32_t mipLevel = 0, uint32_t mipCount = 0, uint32_t layer = 0, uint32_t layerCount = 0, bool cubeToArray = false);
    void write(const DescriptorLayout& layout, std::span<const DescriptorWriteInfo> writeInfos);

    [[nodiscard]] CD3DX12_CPU_DESCRIPTOR_HANDLE dxGetCpuHandle() const { return cpuHandle; }
    [[nodiscard]] CD3DX12_GPU_DESCRIPTOR_HANDLE dxGetGpuHandle() const { return gpuHandle; }

    void destroy();

    uint32_t dxGetCount() const { return numDescriptors; }
    uint32_t dxGetHeapOffset() const { return offsetInHeap; }

  private:
    CD3DX12_CPU_DESCRIPTOR_HANDLE cpuHandle{};
    CD3DX12_GPU_DESCRIPTOR_HANDLE gpuHandle{};

    uint32_t numDescriptors = 0;
    uint32_t offsetInHeap = 0;
  };
} // namespace kt::rhi