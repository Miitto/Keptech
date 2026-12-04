#pragma once

namespace kt::rhi {
  class TextureHandle {
  public:
    TextureHandle() = default;
    TextureHandle(uint32_t textureHandle, uint32_t samplerHandle = -1u) : handle{textureHandle, samplerHandle} {}
    TextureHandle(const TextureHandle&) = default;
    TextureHandle& operator=(const TextureHandle&) = default;
    TextureHandle(TextureHandle&&) = default;
    TextureHandle& operator=(TextureHandle&&) = default;
    ~TextureHandle() = default;

    TextureHandle& setTextureHandle(uint32_t h) {
      handle.x = h;
      return *this;
    }

    TextureHandle& setSamplerHandle(uint32_t h) {
      handle.y = h;
      return *this;
    }

    uint32_t textureIndex() const { return handle.x; }
    uint32_t samplerIndex() const { return handle.y; }

    static TextureHandle invalid() { return TextureHandle{-1u, -1u}; }

    operator glm::uvec2() const { return handle; }

    explicit operator bool() const { return handle.x != -1u; }

    bool operator==(const TextureHandle& other) const { return handle == other.handle; }

  private:
    glm::uvec2 handle{-1u, -1u};
  };
} // namespace kt::rhi