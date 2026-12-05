#include "material.hpp"

#include "keptech/buffers.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/rhi.hpp"
#include "keptech/rhi/rhi_impl.hpp"

namespace kt {
  rhi::CopyWaitValue Material::upload() { return upload(std::span<Material>{this, 1}); }

  rhi::CopyWaitValue Material::upload(std::span<Material> materials) {
    auto& buffers = Buffers::get();
    auto& mats = buffers.materials;

    for (auto& material : materials) {
      if (material.id == ~0u) {
        material.id = static_cast<uint32_t>(mats.count());
        mats.registerWrites(1);
      }
    }

    size_t totalSize = sizeof(GpuMaterial) * materials.size();
    auto stagingRes = rhi::Buffer::create({totalSize, rhi::BufferUsage::TransferSrc, rhi::BufferType::Staging, "KT Material Staging"});

    KT_ASSERT(stagingRes, "Failed to create staging buffer for materials: {}", stagingRes.error());
    auto& staging = stagingRes.value();

    auto& rhi = rhi::RHI::get();

    auto copyValue = rhi.oneshotCopy([&](rhi::CommandBuffer& cmd) -> rhi::SubmittedResources {
      GpuMaterial* materialsPtr = staging.mapping<GpuMaterial>(0);
      size_t offset = 0;
      for (const auto& material : materials) {
        GpuMaterial gpu = material.toGpu();

        memcpy(materialsPtr++, &gpu, sizeof(GpuMaterial));

        cmd.copyBufferRegion(mats, staging, material.id * sizeof(GpuMaterial), offset, sizeof(GpuMaterial));
        offset += sizeof(GpuMaterial);
      }

      Vec<rhi::Buffer> buffersToDrop;
      buffersToDrop.push_back(std::move(staging));

      return {std::move(buffersToDrop)};
    });

    return copyValue;
  }

  GpuMaterial Material::toGpu() const {
    return GpuMaterial{
        .albedo = albedo.getTextureHandle(),
        .bump = bump.getTextureHandle(),
        .emissive = emissive.getTextureHandle(),
        .metRough = metRough.getTextureHandle(),
        .ao = ao.getTextureHandle(),
        .albedoFactor = albedoFactor,
        .emissiveFactor = emissiveFactor,
        .metFactor = metFactor,
        .roughFactor = roughFactor,
        .specFactor = specFactor,
        .alphaCutoff = alphaCutoff,
        .alphaMode = static_cast<uint32_t>(alphaMode),
    };
  }
} // namespace kt