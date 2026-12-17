#pragma once

#include <cstdint>
#include <spdlog/fmt/bundled/format.h>
#include <unordered_map>
#include <vector>

namespace kt::shaders {
  enum class ShaderResourceType : uint8_t {
    Texture1D,
    RWTexture1D,
    Texture2D,
    RWTexture2D,
    Texture3D,
    RWTexture3D,
    TextureCube,
    RWTextureCube,
    Texture1DArray,
    RWTexture1DArray,
    Texture2DArray,
    RWTexture2DArray,
    Sampler,
    UniformBuffer,
    StorageBuffer,
    RWStorageBuffer
  };

  constexpr size_t INVALID_OFFSET = ~0ull;

  struct FieldInfo {
    /// Offset of the field within the buffer or push constant block.
    size_t offset = INVALID_OFFSET;
    /// Size of the field in bytes.
    size_t size = 0;
    /// Stride of the fields elements in bytes, if the field is an array.
    size_t stride = 0;
  };

  struct BufferInfo {
    size_t sizeOrStride = 0;
    std::unordered_map<std::string, FieldInfo> fieldOffsets{};
  };

  constexpr uint32_t INVALID_BINDING = ~0u;

  struct ResourceBinding {
    std::string name{};
    ShaderResourceType type{};
    uint32_t binding = INVALID_BINDING;
    uint32_t count = 0;
    bool isPush = false;
    BufferInfo bufferInfo{};
  };

  struct ResourceSet {
    std::vector<ResourceBinding> resources{};
  };

  struct PushConstantInfo {
    size_t size = 0;
    size_t space = 0;
    std::unordered_map<std::string, FieldInfo> fieldOffsets{};
  };

  struct Resources {
    std::vector<ResourceSet> sets{};
    PushConstantInfo pushConstants{};

    uint32_t getResourceBinding(uint32_t set, uint32_t resourceIndex) const;
    uint32_t getResourceBinding(uint32_t set, const std::string& name) const;
    FieldInfo getPushConstantInfo(const std::string& name) const;
  };
} // namespace kt::shaders

template <> struct fmt::formatter<kt::shaders::ShaderResourceType> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(kt::shaders::ShaderResourceType type, fmt::format_context& ctx) const;
};