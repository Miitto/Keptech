#include "envMap.hpp"

#include "keptech/core/kt-logger.hpp"
#include "keptech/maths/sizes.hpp"
#include "keptech/rhi/buffer.hpp"
#include "keptech/rhi/bufferCreateInfo.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/descriptorInfo.hpp"
#include "keptech/rhi/descriptorLayout.hpp"
#include "keptech/rhi/descriptorSet.hpp"
#include "keptech/rhi/image.hpp"
#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/rhi.hpp"
#include "keptech/rhi/rhi_impl.hpp"
#include "keptech/stbImageFile.hpp"
#include <array>
#include <glm/ext/vector_uint2.hpp>

namespace kt {
  std::expected<std::tuple<EnvMap, rhi::GraphicsWaitValue, std::array<rhi::Image, 2>, Vec<rhi::DescriptorSet>>, std::string>
  EnvMap::fromEquirectangular(const std::string& name, const std::string& path) {
    auto& rhi = kt::rhi::RHI::get();

    auto envMapEqFileRes = kt::StbImageFile::fromFile(name, path, 4);
    if (!envMapEqFileRes) {
      return std::unexpected(fmt::format("Failed to load environment map: {}", envMapEqFileRes.error()));
    }
    auto& envMapEqFile = envMapEqFileRes.value();

    auto envMapEqImgRes = kt::rhi::Image::create({kt::rhi::ImageDim::e2D, kt::rhi::ImageFormat::R32G32B32A32_FLOAT,
                                                  envMapEqFile.getExtent(), kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::TransferDst,
                                                  1, 1, fmt::format("{}_EquiRectangular", name).c_str()});
    if (!envMapEqImgRes) {
      return std::unexpected(fmt::format("Failed to create environment equirectangular image: {}", envMapEqImgRes.error()));
    }

    auto envMapEqImage = std::move(envMapEqImgRes.value());

    constexpr uint32_t ENV_MAP_CUBE_SIZE = 4096;
    constexpr float ENV_MAP_CUBE_SIZE_F = static_cast<float>(ENV_MAP_CUBE_SIZE);
    constexpr glm::vec2 ENV_MAP_CUBE_TEXEL_SIZE = {1.0f / ENV_MAP_CUBE_SIZE_F, 1.0f / ENV_MAP_CUBE_SIZE_F};
    constexpr uint32_t ENV_MAP_COMPRESSED_BLOCK_SIZE = 4;
    constexpr uint32_t ENV_MAP_MIP_COUNT = 10; // Cut off at 4x4 blocks (4096 -> 4)

    auto envMapImgRes = rhi::Image::create({kt::rhi::ImageDim::eCube,
                                            kt::rhi::ImageFormat::R16G16B16A16_FLOAT,
                                            {ENV_MAP_CUBE_SIZE, ENV_MAP_CUBE_SIZE, 1},
                                            kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::MipGen,
                                            ENV_MAP_MIP_COUNT,
                                            6,
                                            fmt::format("{}_Cube_Uncompressed", name).c_str()});
    if (!envMapImgRes) {
      return std::unexpected(fmt::format("Failed to create environment map image: {}", envMapImgRes.error()));
    }

    auto envMapImgCompressedRes = rhi.createTexture({kt::rhi::ImageDim::eCube,
                                                     kt::rhi::ImageFormat::BC6H_UFLOAT,
                                                     {4096, 4096, 1},
                                                     kt::rhi::ImageUsage::Sampled | rhi::ImageUsage::Storage,
                                                     ENV_MAP_MIP_COUNT,
                                                     6,
                                                     fmt::format("{}_Cube_Compressed", name).c_str()});
    if (!envMapImgCompressedRes) {
      return std::unexpected(fmt::format("Failed to create environment map image: {}", envMapImgCompressedRes.error()));
    }

    auto envMapIrrRes = rhi.createTexture({kt::rhi::ImageDim::eCube,
                                           kt::rhi::ImageFormat::R32G32B32A32_FLOAT,
                                           {32, 32, 1},
                                           kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::RenderTarget,
                                           1,
                                           6,
                                           fmt::format("{}_Irradiance", name).c_str()});
    if (!envMapIrrRes) {
      return std::unexpected(fmt::format("Failed to create environment irradiance map image: {}", envMapIrrRes.error()));
    }

    auto envMapPreFilterRes = rhi.createTexture({kt::rhi::ImageDim::eCube,
                                                 kt::rhi::ImageFormat::R32G32B32A32_FLOAT,
                                                 {128, 128, 1},
                                                 kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::RenderTarget,
                                                 5,
                                                 6,
                                                 fmt::format("{}_PreFilter", name).c_str(),
                                                 rhi::ImageCreateFlags::RenderToMips});
    if (!envMapPreFilterRes) {
      return std::unexpected(fmt::format("Failed to create environment pre-filter map image: {}", envMapPreFilterRes.error()));
    }

    auto copyWaitValue = ([&]() {
      auto stagingBufferRes = kt::rhi::Buffer::create(
          kt::rhi::BufferCreateInfo(envMapEqFile.getTotalByteSize(), kt::rhi::BufferUsage::TransferSrc, kt::rhi::BufferType::Staging));
      if (!stagingBufferRes) {
        KT_ABORT("Failed to create staging buffer for environment map: {}", stagingBufferRes.error());
      }
      auto& stagingBuffer = stagingBufferRes.value();
      uint8_t* dst = stagingBuffer.mapping<uint8_t>();
      for (size_t i = 0; i < envMapEqFile.getLayerCount(); ++i) {
        memcpy(dst, envMapEqFile.getLayerData(static_cast<uint32_t>(i)), envMapEqFile.getLayerSize());
        dst += envMapEqFile.getLayerSize();
      }
      return rhi.oneshotCopy([&](kt::rhi::CommandBuffer& cmd) -> rhi::SubmittedResources {
        uint32_t width = envMapEqFile.getWidth();
        uint32_t height = envMapEqFile.getHeight();
        size_t layerSize = envMapEqFile.getLayerSize();

        for (size_t i = 0; i < envMapEqFile.getLayerCount(); ++i) {
          cmd.copyBufferToImage(stagingBuffer, envMapEqImage, width, height, i, 0, i * layerSize);
        }

        kt::Vec<kt::rhi::Buffer> buffers;
        buffers.push_back(std::move(stagingBuffer));
        return {std::move(buffers)};
      });
    })();

    auto cmd = rhi.allocateGraphicsCommandBuffers(1)[0];

    cmd.beginEvent("Generating Cubemap");

    KT_DEBUG("Generating environment map from equirectangular image: {}", path);

    cmd.beginEvent("Equirectangular to Cubemap");
    std::array<rhi::CommandBuffer::ImageBarrier, 2> eqToCubeBarriers{
        rhi::CommandBuffer::ImageBarrier{
            .image = envMapEqImage,
            .srcStage = rhi::PipelineStageFlags::TopOfPipe,
            .srcAccess = rhi::AccessFlags::None,
            .dstStage = rhi::PipelineStageFlags::ComputeShader,
            .dstAccess = rhi::AccessFlags::ShaderSampledRead,
            .oldLayout = rhi::ImageLayout::Undefined,
            .newLayout = rhi::ImageLayout::ShaderReadOnly,
            .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
        },
        rhi::CommandBuffer::ImageBarrier{
            .image = envMapImgRes.value(),
            .srcStage = rhi::PipelineStageFlags::TopOfPipe,
            .srcAccess = rhi::AccessFlags::None,
            .dstStage = rhi::PipelineStageFlags::ComputeShader,
            .dstAccess = rhi::AccessFlags::ShaderStorageWrite,
            .oldLayout = rhi::ImageLayout::Undefined,
            .newLayout = rhi::ImageLayout::Storage,
            .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
        },
    };
    cmd.barrier(eqToCubeBarriers);

    // Convert equirectangular to cubemap
    cmd.bindComputePipeline(rhi.getCubeFromEquirectangularPipeline());

    glm::vec2 envMapEqExtent = envMapEqImage.getExtent();

    rhi::DescriptorInfo dstDesc{
        .type = rhi::DescriptorType::StorageImage,
        .binding = 0,
        .count = 1,
    };
    auto layout = rhi.createDescriptorLayout({&dstDesc, 1});
    auto set = rhi.allocateDescriptorSet(layout);

    set.write(layout, 0, 0, rhi::DescriptorWriteImageType::Storage, envMapImgRes.value(), 0, 1, 0, 6);

    struct PushConstants {
      rhi::TextureHandle src;
      glm::uvec2 dstSize;
      glm::vec2 texelSize;
    } pushConstants{envMapEqImage.getTextureHandle(), {ENV_MAP_CUBE_SIZE, ENV_MAP_CUBE_SIZE}, ENV_MAP_CUBE_TEXEL_SIZE};

    cmd.writeComputePushConstants(pushConstants);
    cmd.bindComputeDescriptorSet(set);
    cmd.dispatch(((ENV_MAP_CUBE_SIZE + 7) / 8) + 1, ((ENV_MAP_CUBE_SIZE + 7) / 8) + 1, 1);
    cmd.generateMips(envMapImgRes.value(), {.srcStage = rhi::PipelineStageFlags::ComputeShader,
                                            .srcAccess = rhi::AccessFlags::ShaderStorageWrite,
                                            .dstStage = rhi::PipelineStageFlags::FragmentShader,
                                            .dstAccess = rhi::AccessFlags::ShaderSampledRead,
                                            .oldLayout = rhi::ImageLayout::Storage,
                                            .newLayout = rhi::ImageLayout::ShaderReadOnly});
    cmd.endEvent();

    cmd.beginEvent("Generating Irradiance Map");
    KT_DEBUG("Generating irradiance map");

    // Generate irradiance map
    cmd.barrier({
        .image = envMapIrrRes.value(),
        .srcStage = rhi::PipelineStageFlags::TopOfPipe,
        .srcAccess = rhi::AccessFlags::None,
        .dstStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
        .dstAccess = rhi::AccessFlags::ColorAttachmentWrite,
        .oldLayout = rhi::ImageLayout::Undefined,
        .newLayout = rhi::ImageLayout::RenderTarget,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });
    cmd.bindGraphicsPipeline(rhi.getConvoluteIrradiancePipeline());
    cmd.writeGraphicsPushConstants(envMapImgRes.value().getTextureHandle());
    auto extIrr = envMapIrrRes.value().extent();
    auto extIrrF = glm::vec2(extIrr);
    cmd.setViewport({extIrrF.x, extIrrF.y});
    cmd.setScissor({extIrr.x, extIrr.y});
    kt::rhi::CommandBuffer::ColorAttachmentDesc colorAttachmentDescIrr{
        .imageRef = envMapIrrRes.value(), .loadOp = kt::rhi::LoadOp::DontCare, .storeOp = kt::rhi::StoreOp::Store};
    cmd.beginRendering({&colorAttachmentDescIrr, 1});
    cmd.draw(3);
    cmd.endRendering();
    cmd.barrier({
        .image = envMapIrrRes.value(),
        .srcStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
        .srcAccess = rhi::AccessFlags::ColorAttachmentWrite,
        .dstStage = rhi::PipelineStageFlags::FragmentShader,
        .dstAccess = rhi::AccessFlags::ShaderSampledRead,
        .oldLayout = rhi::ImageLayout::RenderTarget,
        .newLayout = rhi::ImageLayout::ShaderReadOnly,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });
    cmd.endEvent();

    cmd.beginEvent("Generating Pre-Filtered Environment Map");
    KT_DEBUG("Generating prefiltered environment map");

    // Generate prefiltered environment map
    cmd.barrier({
        .image = envMapPreFilterRes.value(),
        .srcStage = rhi::PipelineStageFlags::TopOfPipe,
        .srcAccess = rhi::AccessFlags::None,
        .dstStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
        .dstAccess = rhi::AccessFlags::ColorAttachmentWrite,
        .oldLayout = rhi::ImageLayout::Undefined,
        .newLayout = rhi::ImageLayout::RenderTarget,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });
    cmd.bindGraphicsPipeline(rhi.getPreFilterPipeline());
    cmd.writeGraphicsPushConstants(envMapImgRes.value().getTextureHandle());
    for (uint32_t mip = 0; mip < envMapPreFilterRes.value().mips(); ++mip) {
      auto mipWidth = envMapPreFilterRes.value().extent().x >> mip;
      auto mipHeight = envMapPreFilterRes.value().extent().y >> mip;
      auto extPre = glm::uvec2(mipWidth, mipHeight);
      auto extPref = glm::vec2(extPre);
      cmd.setViewport({extPref.x, extPref.y});
      cmd.setScissor({extPre.x, extPre.y});
      kt::rhi::CommandBuffer::ColorAttachmentDesc colorAttachmentDescPre{
          .imageRef = envMapPreFilterRes.value(), .loadOp = kt::rhi::LoadOp::DontCare, .storeOp = kt::rhi::StoreOp::Store, .mipLevel = mip};
      float roughness = static_cast<float>(mip) / static_cast<float>(envMapPreFilterRes.value().mips() - 1);
      cmd.writeGraphicsPushConstants(roughness, sizeof(uint64_t));

      cmd.beginRendering({&colorAttachmentDescPre, 1});
      cmd.draw(3);
      cmd.endRendering();
    }
    cmd.barrier({
        .image = envMapPreFilterRes.value(),
        .srcStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
        .srcAccess = rhi::AccessFlags::ColorAttachmentWrite,
        .dstStage = rhi::PipelineStageFlags::FragmentShader,
        .dstAccess = rhi::AccessFlags::ShaderSampledRead,
        .oldLayout = rhi::ImageLayout::RenderTarget,
        .newLayout = rhi::ImageLayout::ShaderReadOnly,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });
    cmd.endEvent();

    cmd.beginEvent("Compressing Environment Map");
    cmd.barrier({
        .image = envMapImgCompressedRes.value(),
        .srcStage = rhi::PipelineStageFlags::TopOfPipe,
        .srcAccess = rhi::AccessFlags::None,
        .dstStage = rhi::PipelineStageFlags::ComputeShader,
        .dstAccess = rhi::AccessFlags::ShaderStorageWrite,
        .oldLayout = rhi::ImageLayout::Undefined,
        .newLayout = rhi::ImageLayout::Storage,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });

    KT_DEBUG("Compressing environment map to BC6H_UFLOAT");

    auto compressPipeline = rhi.getCompressBC6HUFloatCubePipeline();

    uint32_t compressStorageBinding = compressPipeline.info.resources.getResourceBinding(0, 1);

    std::array<rhi::DescriptorInfo, 2> descs{
        rhi::DescriptorInfo{.type = rhi::DescriptorType::SampledImage, .binding = 0, .count = 1},
        rhi::DescriptorInfo{.type = rhi::DescriptorType::StorageImage, .binding = compressStorageBinding, .count = 6},
    };
    auto compressLayout = rhi.createDescriptorLayout(descs);

    cmd.bindComputePipeline(compressPipeline);
    Vec<rhi::DescriptorSet> sets;
    sets.reserve(ENV_MAP_MIP_COUNT + 1);
    sets.push_back(std::move(set));

    glm::uvec2 topMipSize = {ENV_MAP_CUBE_SIZE, ENV_MAP_CUBE_SIZE};

    for (uint32_t mip = 0; mip < ENV_MAP_MIP_COUNT; ++mip) {
      glm::uvec2 mipSize = {topMipSize.x >> mip, topMipSize.y >> mip};
      KT_DEBUG("Compressing environment map mip {} ({}x{})", mip, mipSize.x, mipSize.y);

      auto mipSet = rhi.allocateDescriptorSet(compressLayout);
      mipSet.write(compressLayout, 0, 0, rhi::DescriptorWriteImageType::Sampled, envMapImgRes.value(), mip, 1, 0, 6, true);

      for (uint32_t face = 0; face < 6; ++face) {
        mipSet.write(compressLayout, compressStorageBinding, face, rhi::DescriptorWriteImageType::Storage, envMapImgCompressedRes.value(),
                     mip, 1, face, 1);
      }

      glm::vec2 mipSizeF = glm::vec2(mipSize);
      glm::vec2 texelSize = {1.0f / mipSizeF.x, 1.0f / mipSizeF.y};
      glm::uvec2 dstSize = {mipSize.x / ENV_MAP_COMPRESSED_BLOCK_SIZE, mipSize.y / ENV_MAP_COMPRESSED_BLOCK_SIZE};

      cmd.bindComputeDescriptorSet(mipSet);

      struct PushConstants {
        glm::uvec2 dstSize;
        glm::vec2 texelSize;
      } mipPc{dstSize, texelSize};
      cmd.writeComputePushConstants(mipPc);
      cmd.dispatch(((dstSize.x + 7) / 8) + 1, ((dstSize.y + 7) / 8) + 1, 6);

      sets.push_back(std::move(mipSet));
    }
    cmd.barrier({
        .image = envMapImgCompressedRes.value(),
        .srcStage = rhi::PipelineStageFlags::ComputeShader,
        .srcAccess = rhi::AccessFlags::ShaderStorageWrite,
        .dstStage = rhi::PipelineStageFlags::FragmentShader,
        .dstAccess = rhi::AccessFlags::ShaderSampledRead,
        .oldLayout = rhi::ImageLayout::Storage,
        .newLayout = rhi::ImageLayout::ShaderReadOnly,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });
    cmd.endEvent();
    cmd.endEvent();

    cmd.end();
    auto graphicsWaitValue = rhi.submitGraphicsCmd(cmd, {}, {}, copyWaitValue);

    std::array<rhi::Image, 2> images{std::move(envMapEqImage), std::move(envMapImgRes.value())};

    return std::make_tuple(
        EnvMap(std::move(envMapImgCompressedRes.value()), std::move(envMapIrrRes.value()), std::move(envMapPreFilterRes.value())),
        graphicsWaitValue, std::move(images), std::move(sets));
  }
} // namespace kt