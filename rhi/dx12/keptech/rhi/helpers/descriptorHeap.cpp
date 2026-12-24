#include "descriptorHeap.hpp"

#include "dx/dx-logger.hpp"
#include "keptech/rhi/rhi.hpp"
#include <comdef.h>

namespace kt::rhi {

  kt::Result<rhi::DescriptorHeap, DescriptorHeapCreateError> rhi::DescriptorHeap::create(uint32_t capacity, DescriptorHeapType type,
                                                                                         bool shaderVisible) {
    DX_ASSERT(capacity > 0, "Descriptor heap capacity must be greater than 0");
    switch (type) {
    case DescriptorHeapType::Dsv:
    case DescriptorHeapType::Rtv:
      shaderVisible = false;
      break;
    default:
      break;
    }

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc{
        .Type = static_cast<D3D12_DESCRIPTOR_HEAP_TYPE>(type),
        .NumDescriptors = capacity,
        .Flags = shaderVisible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
    };

    ID3D12DescriptorHeap* heap = nullptr;
    auto hr = RHI::get().dxGetMembers().device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heap));
    if (FAILED(hr)) {
      _com_error err(hr);
      DX_ERROR("Failed to create descriptor heap: {}", err.ErrorMessage());
      switch (hr) {
      case E_OUTOFMEMORY:
        return kt::Err(DescriptorHeapCreateError::OutOfMemory);
      default:
        return kt::Err(DescriptorHeapCreateError::Unknown);
      }
    }

    return DescriptorHeap(heap, 0, capacity);
  }

  uint32_t rhi::DescriptorHeap::allocate(uint32_t c) {
    for (auto& range : freeRanges) {
      if (range.count >= c) {
        uint32_t index = range.startIndex;

        range.count -= c;
        if (range.count == 0) {
          range = freeRanges.back();
          freeRanges.pop_back();
        } else {
          range.startIndex += c;
        };

        return index;
      }
    }

    DX_ASSERT(count + c <= capacity, "Descriptor heap overflow: allocated {} descriptors, but capacity is {}", count, capacity);

    uint32_t index = count;
    count += c;

    return index;
  }
  void rhi::DescriptorHeap::freeRange(uint32_t startIndex, uint32_t c) {
    DX_ASSERT(startIndex + c <= count, "Invalid free range: startIndex {} + count {} exceeds allocated count {}", startIndex, c, count);
    if (c == 0) {
      return;
    }

    if (startIndex + c == count) {
      count -= c;
      return;
    }

    freeRanges.push_back({startIndex, c});

    std::sort(freeRanges.begin(), freeRanges.end(), [](const Range& a, const Range& b) { return a.startIndex < b.startIndex; });

    for (size_t i = 0; i + 1 < freeRanges.size(); ++i) {
      auto& current = freeRanges[i];
      auto& next = freeRanges[i + 1];

      if (current.startIndex + current.count == next.startIndex) {
        current.count += next.count;
        freeRanges.erase(freeRanges.begin() + static_cast<uint32_t>(i) + 1);
        --i;
      }
    }
  }
  CD3DX12_CPU_DESCRIPTOR_HANDLE rhi::DescriptorHeap::getCpuHandle(uint32_t index, uint32_t descriptorSize) const {
    DX_ASSERT(index < count, "Descriptor index {} is out of bounds (count: {}). Cannot get CPU handle.", index, count);
    return CD3DX12_CPU_DESCRIPTOR_HANDLE(heap->GetCPUDescriptorHandleForHeapStart(), static_cast<INT>(index), descriptorSize);
  }
  CD3DX12_GPU_DESCRIPTOR_HANDLE rhi::DescriptorHeap::getGpuHandle(uint32_t index, uint32_t descriptorSize) const {
    DX_ASSERT(index < count, "Descriptor index {} is out of bounds (count: {}). Cannot get GPU handle.", index, count);
    return CD3DX12_GPU_DESCRIPTOR_HANDLE(heap->GetGPUDescriptorHandleForHeapStart(), static_cast<INT>(index), descriptorSize);
  }

} // namespace kt::rhi