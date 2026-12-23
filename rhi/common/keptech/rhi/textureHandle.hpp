#pragma once

#include "keptech/std/uint2.hpp"
namespace kt::rhi {
  class TextureHandle {
  public:
    TextureHandle() = default;
    TextureHandle(u32 textureHandle, u32 samplerHandle = -1u) : handle{textureHandle, samplerHandle} {}
    TextureHandle(const TextureHandle&) = default;
    TextureHandle& operator=(const TextureHandle&) = default;
    TextureHandle(TextureHandle&&) = default;
    TextureHandle& operator=(TextureHandle&&) = default;
    ~TextureHandle() = default;

    TextureHandle& setTextureHandle(u32 h) {
      handle.x = h;
      return *this;
    }

    TextureHandle& setSamplerHandle(u32 h) {
      handle.y = h;
      return *this;
    }

    u32 textureIndex() const { return handle.x; }
    u32 samplerIndex() const { return handle.y; }

    static TextureHandle invalid() { return TextureHandle{-1u, -1u}; }

    operator uint2() const { return handle; }

    explicit operator bool() const { return handle.x != -1u; }

    bool operator==(const TextureHandle& other) const { return handle == other.handle; }

  private:
    uint2 handle{-1u, -1u};
  };
} // namespace kt::rhi