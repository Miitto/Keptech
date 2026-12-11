#pragma once

#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/sync.hpp"
#include "keptech/rhi/textureHandle.hpp"
#include "keptech/std/vec.hpp"
#include <glm/ext/vector_float3.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <span>

namespace kt::rhi {
  class Image;
  class ImageRef;
} // namespace kt::rhi

namespace kt {
  enum class MaterialFlags : uint32_t {
    Opaque = 0,
    Mask = 1,
    Blend = 2,
    DoubleSided = 0b0100,
  };

  struct GpuMaterial;

  struct Material {
    rhi::ImageRef albedo{};
    rhi::ImageRef bump{};
    rhi::ImageRef emissive{};
    rhi::ImageRef metRough{};
    rhi::ImageRef ao{};
    glm::vec4 albedoFactor{1.f, 1.f, 1.f, 1.f};
    glm::vec3 emissiveFactor{0.f, 0.f, 0.f};
    float metFactor = 0.f;
    float roughFactor = 1.f;
    float alphaCutoff = 0.f;
    Bitflag<MaterialFlags> flags = MaterialFlags::Opaque;
    bool doubleSided = false;
    uint32_t id = ~0u;

    rhi::CopyWaitValue upload();
    static rhi::CopyWaitValue upload(std::span<Material> materials);

    GpuMaterial toGpu() const;
  };

  namespace components {
    using Material = Vec<Material>;
  }

  struct GpuMaterial {
    rhi::TextureHandle albedo = rhi::TextureHandle::invalid();
    rhi::TextureHandle bump = rhi::TextureHandle::invalid();
    rhi::TextureHandle emissive = rhi::TextureHandle::invalid();
    rhi::TextureHandle metRough = rhi::TextureHandle::invalid();
    rhi::TextureHandle ao = rhi::TextureHandle::invalid();
    glm::vec4 albedoFactor{1.f, 1.f, 1.f, 1.f};
    glm::vec3 emissiveFactor{};
    float metFactor = 1.f;
    float roughFactor = 1.f;
    float alphaCutoff = 0.f;
    uint32_t flags = 0;
  };
} // namespace kt
