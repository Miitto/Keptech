#include "descriptorSet.hpp"
#include "descriptorLayout.hpp"
#include "dx/dx-logger.hpp"
#include "rhi.hpp"

namespace kt::rhi {
  DescriptorSet::DescriptorSet(DescriptorSet&& other) noexcept
      : cpuHandle(other.cpuHandle), gpuHandle(other.gpuHandle), numDescriptors(other.numDescriptors), offsetInHeap(other.offsetInHeap) {
    other.cpuHandle.ptr = 0;
    other.gpuHandle.ptr = 0;
    other.numDescriptors = 0;
    other.offsetInHeap = 0;
  }
  DescriptorSet& DescriptorSet::operator=(DescriptorSet&& other) noexcept {
    if (this != &other) {
      cpuHandle = other.cpuHandle;
      gpuHandle = other.gpuHandle;
      numDescriptors = other.numDescriptors;
      offsetInHeap = other.offsetInHeap;

      other.cpuHandle.ptr = 0;
      other.gpuHandle.ptr = 0;
      other.numDescriptors = 0;
      other.offsetInHeap = 0;
    }
    return *this;
  }

  DescriptorSet::~DescriptorSet() { destroy(); }

  void DescriptorSet::destroy() {
    if (gpuHandle.ptr != 0) {
      gpuHandle.ptr = 0;
      RHI::get().freeDescriptorSet(std::move(*this));
      cpuHandle.ptr = 0;
      numDescriptors = 0;
      offsetInHeap = 0;
    }
  }

  void DescriptorSet::write(const DescriptorLayout& layout, uint32_t binding, uint32_t arrayIndex, DescriptorWriteBufferType bufferType,
                            BufferRef buffer, size_t offset, size_t r, size_t stride) {
    const auto& ranges = layout.dxGetRanges();
    auto device = RHI::get().dxGetDevice();

#ifndef NDEBUG
    if (ranges.size() == 0) {
      DX_WARN("Descriptor layout used for write has no ranges.");
    }
#endif

    uint32_t descriptorIndex = 0;
    for (const auto& range : ranges) {
      KT_ASSERT(descriptorIndex + arrayIndex < numDescriptors, "Descriptor index {} is out of range for descriptor set", descriptorIndex);
      if (range.BaseShaderRegister == binding) {
        auto handle = CD3DX12_CPU_DESCRIPTOR_HANDLE(cpuHandle, static_cast<INT>(descriptorIndex + arrayIndex),
                                                    static_cast<UINT>(CBV_SRV_UAV_DESCRIPTOR_SIZE));
        switch (bufferType) {
        case DescriptorWriteBufferType::Uniform: {

          DX_ASSERT(r > 0, "Range must be greater than 0 for uniform buffer descriptor write");
          DX_ASSERT(r % 256 == 0, "Range must be a multiple of 256 for uniform buffer descriptor write");
          D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc{
              .BufferLocation = buffer.dxGetResource()->GetGPUVirtualAddress() + offset,
              .SizeInBytes = static_cast<UINT>(r),
          };
          device->CreateConstantBufferView(&cbvDesc, handle);
        } break;
        case DescriptorWriteBufferType::Storage: {
          DX_ASSERT(stride > 0, "Stride must be greater than 0 for storage buffer descriptor write");
          D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{
              .Format = DXGI_FORMAT_UNKNOWN,
              .ViewDimension = D3D12_SRV_DIMENSION_BUFFER,
              .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
              .Buffer =
                  {
                      .FirstElement = 0,
                      .NumElements = static_cast<UINT>(r / stride),
                      .StructureByteStride = static_cast<UINT>(stride),
                      .Flags = D3D12_BUFFER_SRV_FLAG_NONE,
                  },
          };
          device->CreateShaderResourceView(buffer.dxGetResource(), &srvDesc, handle);
        } break;
        case DescriptorWriteBufferType::RWStorage: {
          DX_ASSERT(stride > 0, "Stride must be greater than 0 for RW storage buffer descriptor write");
          D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{
              .ViewDimension = D3D12_UAV_DIMENSION_BUFFER,
              .Buffer =
                  {
                      .FirstElement = 0,
                      .NumElements = static_cast<UINT>(r / stride),
                      .StructureByteStride = static_cast<UINT>(stride),
                      .CounterOffsetInBytes = 0,
                      .Flags = D3D12_BUFFER_UAV_FLAG_NONE,
                  },
          };
          device->CreateUnorderedAccessView(buffer.dxGetResource(), nullptr, &uavDesc, handle);
        } break;
        default: {
          DX_ABORT("Unknown buffer type for descriptor write");
        } break;
        }
        return;
      }
      descriptorIndex += range.NumDescriptors;
    }
  }

  void DescriptorSet::write(const DescriptorLayout& layout, uint32_t binding, uint32_t arrayIndex, DescriptorWriteImageType imageType,
                            ImageRef image) {
    const auto& ranges = layout.dxGetRanges();
    auto device = RHI::get().dxGetDevice();

    uint32_t descriptorIndex = 0;
    for (const auto& range : ranges) {
      if (range.BaseShaderRegister == binding) {
        switch (imageType) {
        case DescriptorWriteImageType::Sampled: {
          auto handle =
              CD3DX12_CPU_DESCRIPTOR_HANDLE(this->cpuHandle, static_cast<INT>(descriptorIndex + arrayIndex), CBV_SRV_UAV_DESCRIPTOR_SIZE);

          auto srvDesc = image.dxGetSrvDesc();
          device->CreateShaderResourceView(image.dxGetResource(), &srvDesc, handle);
        } break;
        case DescriptorWriteImageType::Storage: {
          auto handle =
              CD3DX12_CPU_DESCRIPTOR_HANDLE(this->cpuHandle, static_cast<INT>(descriptorIndex + arrayIndex), CBV_SRV_UAV_DESCRIPTOR_SIZE);
          auto uavDesc = image.dxGetUavDesc();
          device->CreateUnorderedAccessView(image.dxGetResource(), nullptr, &uavDesc, handle);
        } break;
        }
      }
      descriptorIndex += range.NumDescriptors;
    }
  }

  void DescriptorSet::write(const DescriptorLayout& layout, std::span<const DescriptorWriteInfo> writeInfos) {
    for (const auto& info : writeInfos) {
      switch (info.type) {
      case DescriptorType::UniformBuffer:
        write(layout, info.binding, info.arrayIndex, DescriptorWriteBufferType::Uniform, info.buffer, info.offset, info.range, info.stride);
        break;
      case DescriptorType::StorageBuffer:
        write(layout, info.binding, info.arrayIndex, DescriptorWriteBufferType::Storage, info.buffer, info.offset, info.range, info.stride);
        break;
      case DescriptorType::RWStorageBuffer:
        write(layout, info.binding, info.arrayIndex, DescriptorWriteBufferType::RWStorage, info.buffer, info.offset, info.range,
              info.stride);
        break;
      case DescriptorType::SampledImage:
        write(layout, info.binding, info.arrayIndex, DescriptorWriteImageType::Sampled, info.image);
        break;
      case DescriptorType::StorageImage:
        write(layout, info.binding, info.arrayIndex, DescriptorWriteImageType::Storage, info.image);
        break;
      case DescriptorType::Sampler:
      case DescriptorType::CombinedImageSampler:
        DX_ABORT("Sampler and CombinedImageSampler descriptor types are not supported in this implementation.");
        break;
      }
    }
  }

} // namespace kt::rhi