#pragma once

#include "keptech/rhi/descriptorHeapCreateError.hpp"
#include "keptech/std/result.hpp"
#include "keptech/std/vec.hpp"
#include <d3d12.h>
#include <d3dx12.h>

namespace kt::rhi {
  enum class DescriptorHeapType {
    CbvSrvUav = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
    Sampler = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER,
    Rtv = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
    Dsv = D3D12_DESCRIPTOR_HEAP_TYPE_DSV
  };

  class DescriptorHeap {
    struct Range {
      uint32_t startIndex = 0;
      uint32_t count = 0;
    };

  public:
    DescriptorHeap() : heap(nullptr), count(0), capacity(0) {}
    DescriptorHeap(ID3D12DescriptorHeap* heap, uint32_t count, uint32_t capacity) : heap(heap), count(count), capacity(capacity) {}

    static kt::Result<DescriptorHeap, DescriptorHeapCreateError> create(uint32_t capacity, DescriptorHeapType type,
                                                                        bool shaderVisible = true);

    ID3D12DescriptorHeap* const& getHeap() const { return heap; }
    uint32_t getCount() const { return count; }
    uint32_t getCapacity() const { return capacity; }

    uint32_t allocate(uint32_t count = 1);

    void freeRange(uint32_t startIndex, uint32_t count);

    void free(uint32_t index) { freeRange(index, 1); }

    CD3DX12_CPU_DESCRIPTOR_HANDLE getCpuHandle(uint32_t index, uint32_t descriptorSize) const;

    CD3DX12_GPU_DESCRIPTOR_HANDLE getGpuHandle(uint32_t index, uint32_t descriptorSize) const;

    void destroy() {
      if (heap == nullptr)
        return;
      heap->Release();
      heap = nullptr;
      count = 0;
      capacity = 0;
      freeRanges.clear();
    }

    DescriptorHeap(const DescriptorHeap&) = delete;
    DescriptorHeap& operator=(const DescriptorHeap&) = delete;
    DescriptorHeap(DescriptorHeap&& other) noexcept
        : heap(other.heap), count(other.count), capacity(other.capacity), freeRanges(std::move(other.freeRanges)) {
      other.heap = nullptr;
      other.count = 0;
      other.capacity = 0;
    }
    DescriptorHeap& operator=(DescriptorHeap&& other) noexcept {
      if (this != &other) {
        heap = other.heap;
        count = other.count;
        capacity = other.capacity;
        freeRanges = std::move(other.freeRanges);
        other.heap = nullptr;
        other.count = 0;
        other.capacity = 0;
      }
      return *this;
    }
    ~DescriptorHeap() { destroy(); }

    void setName(const char* name) {
      std::wstring wName(name, name + strlen(name));
      setName(wName.c_str());
    }

    void setName(const wchar_t* name) {
      if (heap) {
        heap->SetName(name);
      }
    }

  private:
    ID3D12DescriptorHeap* heap;
    uint32_t count;
    uint32_t capacity;
    Vec<Range> freeRanges;
  };
} // namespace kt::rhi