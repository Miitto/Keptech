#include "allocation.hpp"

namespace kt::rhi {
  Allocation Allocation::unique(D3D12MA::Allocation* alloc) { return Allocation(alloc); }
  Allocation Allocation::shared(D3D12MA::Allocation* alloc) { return Allocation(alloc); }

  void Allocation::release() {
    if (allocation) {
      allocation->Release();
    }
  }
  void Allocation::reset() {
    release();
    allocation = nullptr;
  }

  D3D12MA::Allocation* Allocation::get() const { return allocation; }
  D3D12MA::Allocation* Allocation::operator->() const { return allocation; }
  bool Allocation::operator==(const Allocation& other) const { return allocation == other.allocation; }
  bool Allocation::operator!=(const Allocation& other) const { return allocation != other.allocation; }

  Allocation::operator bool() const { return allocation != nullptr; }

  Allocation::Allocation(const Allocation& other) : allocation(other.allocation) { allocation->AddRef(); }

  Allocation& Allocation::operator=(const Allocation& other) {
    if (this != &other) {
      allocation = other.allocation;
      allocation->AddRef();
    }
    return *this;
  }

  Allocation::Allocation(Allocation&& other) noexcept : allocation(other.allocation) { other.allocation = nullptr; }

  Allocation& Allocation::operator=(Allocation&& other) noexcept {
    if (this != &other) {
      allocation = other.allocation;
      other.allocation = nullptr;
    }
    return *this;
  }

  Allocation::~Allocation() { release(); }
  Allocation::Allocation(D3D12MA::Allocation* alloc) : allocation(alloc) {}

} // namespace kt::rhi