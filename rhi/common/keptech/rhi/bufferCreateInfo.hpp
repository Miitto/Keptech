#pragma once

#include "keptech/rhi/bufferTypes.hpp"
#include "keptech/rhi/bufferUsage.hpp"

namespace kt::rhi {
  class Buffer;

  enum class BufferCreateFlags : uint8_t {
    /// Internal use only. Indicates that the buffer is managed internally by the engine.
    EngineBuffer = 1 << 7,
  };

  class BufferCreateInfo {
    friend class Buffer;

  public:
    constexpr BufferCreateInfo(size_t size, Bitflag<BufferUsage> usage, BufferType type = BufferType::Default, const char* name = nullptr,
                               Bitflag<BufferCreateFlags> flags = {}, size_t offset = 0) noexcept
        : size(size), usage(usage), type(type), name(name), flags(flags), offset(offset) {}

    [[nodiscard]]
    const char* getName() const noexcept {
      return name;
    }

    [[nodiscard]]
    BufferType getType() const noexcept {
      return type;
    }

    [[nodiscard]]
    size_t getSize() const noexcept {
      return size;
    }

    Bitflag<BufferUsage> getUsage() const noexcept { return usage; }

    Bitflag<BufferCreateFlags> getFlags() const noexcept { return flags; }

    size_t getOffset() const noexcept { return offset; }

  private:
    size_t size{};
    Bitflag<BufferUsage> usage = BufferUsage::None;
    BufferType type = BufferType::Default;
    const char* name = nullptr;
    Bitflag<BufferCreateFlags> flags{};
    size_t offset = 0;
  };
} // namespace kt::rhi

DEFINE_BITFLAG_ENUM_OPERATORS(kt::rhi::BufferCreateFlags)