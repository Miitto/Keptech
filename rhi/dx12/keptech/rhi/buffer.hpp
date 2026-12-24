#pragma once

#include "keptech/rhi/allocation.hpp"
#include "keptech/rhi/bufferTypes.hpp"
#include "keptech/rhi/bufferUsage.hpp"
#include "keptech/rhi/interface/buffer_base.hpp"

namespace D3D12MA {
  struct Allocation; // NOLINT
}

namespace kt::rhi {
  class BufferCreateInfo;
  class BufferRef;
  using RawBuffer = ID3D12Resource*;

  class Buffer : public BufferBase {
  public:
    friend class BufferBase;

    operator ID3D12Resource*() const;
    ID3D12Resource* operator->() const;
    Allocation&& dxTakeAllocation();

    Buffer() = default;
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;
    Buffer(Buffer&&) noexcept;
    Buffer& operator=(Buffer&&) noexcept;
    ~Buffer();

    Buffer(const BufferCreateInfo& info, Allocation allocation, ID3D12Resource* resource)
        : BufferBase(info), allocation(std::move(allocation)), resource(resource) {}

    static BufferCreateError dxGetError(HRESULT hr);

  private:
    Buffer(std::string name, size_t size, Bitflag<BufferUsage> usage, BufferType type, Allocation allocation);

    void* mapPtr = nullptr;
    Allocation allocation{};
    ID3D12Resource* resource = nullptr;
  };
} // namespace kt::rhi