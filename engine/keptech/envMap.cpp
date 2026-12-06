#include "envMap.hpp"

#include "keptech/maths/sizes.hpp"
#include "keptech/rhi/buffer.hpp"
#include "keptech/rhi/bufferCreateInfo.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/image.hpp"
#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/rhi.hpp"
#include "keptech/rhi/rhi_impl.hpp"
#include "keptech/stbImageFile.hpp"

namespace kt {
  std::expected<std::tuple<EnvMap, rhi::GraphicsWaitValue, rhi::Image>, std::string> EnvMap::fromEquirectangular(const std::string& name,
                                                                                                                 const std::string& path) {
    auto& rhi = kt::rhi::RHI::get();

    auto envMapEqFileRes = kt::StbImageFile::fromFile(name, path, 4);
    if (!envMapEqFileRes) {
      return std::unexpected(fmt::format("Failed to load environment map: {}", envMapEqFileRes.error()));
    }
    auto& envMapEqFile = envMapEqFileRes.value();

    auto envMapEqImgRes =
        kt::rhi::Image::create({kt::rhi::ImageDim::e2D, kt::rhi::ImageFormat::R32G32B32A32_FLOAT, envMapEqFile.getExtent(),
                                kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::TransferDst, 1, 1, "Driveway_EquiRectangular"});
    if (!envMapEqImgRes) {
      return std::unexpected(fmt::format("Failed to create environment equirectangular image: {}", envMapEqImgRes.error()));
    }

    auto envMapEqImage = std::move(envMapEqImgRes.value());

    auto envMapImgRes = rhi.createTexture({kt::rhi::ImageDim::eCube,
                                           kt::rhi::ImageFormat::R32G32B32A32_FLOAT,
                                           {4096, 4096, 1},
                                           kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::RenderTarget | kt::rhi::ImageUsage::MipGen,
                                           kt::rhi::MIP_LEVELS_AUTO,
                                           6,
                                           "Driveway_Cube"});
    if (!envMapImgRes) {
      return std::unexpected(fmt::format("Failed to create environment map image: {}", envMapImgRes.error()));
    }

    auto envMapIrrRes = rhi.createTexture({kt::rhi::ImageDim::eCube,
                                           kt::rhi::ImageFormat::R32G32B32A32_FLOAT,
                                           {32, 32, 1},
                                           kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::RenderTarget,
                                           1,
                                           6,
                                           "Driveway_Irradiance"});
    if (!envMapIrrRes) {
      return std::unexpected(fmt::format("Failed to create environment irradiance map image: {}", envMapIrrRes.error()));
    }

    auto envMapPreFilterRes = rhi.createTexture({kt::rhi::ImageDim::eCube,
                                                 kt::rhi::ImageFormat::R32G32B32A32_FLOAT,
                                                 {128, 128, 1},
                                                 kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::RenderTarget,
                                                 5,
                                                 6,
                                                 "Driveway_PreFilter"});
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

    cmd.transitionImage(envMapEqImage, kt::rhi::ImageLayout::Undefined, kt::rhi::ImageLayout::ShaderReadOnly);

    // Convert equirectangular to cubemap
    cmd.bindGraphicsPipeline(rhi.getCubeFromEquirectangularPipeline());
    cmd.writeGraphicsPushConstants(envMapEqImage.getTextureHandle());
    auto ext = envMapImgRes.value().extent();
    auto extF = glm::vec2(ext);
    cmd.setViewport({extF.x, extF.y});
    cmd.setScissor({ext.x, ext.y});
    cmd.transitionImage(envMapImgRes.value(), kt::rhi::ImageLayout::Undefined, kt::rhi::ImageLayout::RenderTarget);
    kt::rhi::CommandBuffer::ColorAttachmentDesc colorAttachmentDesc{
        .imageRef = envMapImgRes.value(), .loadOp = kt::rhi::LoadOp::DontCare, .storeOp = kt::rhi::StoreOp::Store};
    cmd.beginRendering({&colorAttachmentDesc, 1});
    cmd.draw(3);
    cmd.endRendering();
    cmd.generateMips(envMapImgRes.value(), kt::rhi::ImageLayout::RenderTarget, kt::rhi::ImageLayout::ShaderReadOnly);

    // Generate irradiance map
    cmd.transitionImage(envMapIrrRes.value(), kt::rhi::ImageLayout::Undefined, kt::rhi::ImageLayout::RenderTarget);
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
    cmd.transitionImage(envMapIrrRes.value(), kt::rhi::ImageLayout::RenderTarget, kt::rhi::ImageLayout::ShaderReadOnly);

    // Generate prefiltered environment map
    cmd.transitionImage(envMapPreFilterRes.value(), kt::rhi::ImageLayout::Undefined, kt::rhi::ImageLayout::RenderTarget);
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
    cmd.transitionImage(envMapPreFilterRes.value(), kt::rhi::ImageLayout::RenderTarget, kt::rhi::ImageLayout::ShaderReadOnly);

    cmd.end();
    auto graphicsWaitValue = rhi.submitGraphicsCmd(cmd, {}, {}, copyWaitValue);

    return std::make_tuple(EnvMap(std::move(envMapImgRes.value()), std::move(envMapIrrRes.value()), std::move(envMapPreFilterRes.value())),
                           graphicsWaitValue, std::move(envMapEqImage));
  }
} // namespace kt