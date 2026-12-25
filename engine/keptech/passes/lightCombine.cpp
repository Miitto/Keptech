#include "lightCombine.hpp"

#include "graph/graph.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/ecs/context.hpp"
#include "keptech/ecs/registry.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/maths/sizes.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "keptech/rhi/rhi.hpp"
#include "shaders/keptech/integrateBrdf.hpp"
#include "shaders/keptech/lightCombine.hpp"
#include "shaders/keptech/lightCombineAmbient.hpp"
#include "shaders/keptech/lightCombineIbl.hpp"

namespace kt {

  void LightCombinePass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addColorOutput("kt::lit", {.format = rhi::ImageFormat::R11G11B10_FLOAT});

    self.addUniformInput("kt::camera", rhi::PipelineStageFlags::VertexShader | rhi::PipelineStageFlags::FragmentShader);
    self.addTextureInput("kt::albedo");
    self.addTextureInput("kt::normal");
    self.addTextureInput("kt::material");
    self.addTextureInput("kt::depth");
    self.addTextureInput("kt::ssao");
    self.addTextureInput("kt::lighting");
  }

  bool LightCombinePass::validate(const RenderPass&, RenderGraph& graph) const {
    bool errored = false;
    if (!graph.hasBufferResource("kt::camera")) {
      KT_ERROR(
          "Light Combine pass requires a buffer resource named 'kt::camera'. Either add kt::DataPass or manage the camera buffer resource "
          "manually.");
      errored = true;
    }
    if (!graph.hasTextureResource("kt::albedo")) {
      KT_ERROR("Light Combine pass requires an image resource named 'kt::albedo'. Either add kt::GeometryPass or manage the albedo image "
               "resource "
               "manually.");
      errored = true;
    }
    if (!graph.hasTextureResource("kt::normal")) {
      KT_ERROR("Light Combine pass requires an image resource named 'kt::normal'. Either add kt::GeometryPass or manage the normal image "
               "resource "
               "manually.");
      errored = true;
    }

    if (!graph.hasTextureResource("kt::material")) {
      KT_ERROR(
          "Light Combine pass requires an image resource named 'kt::material'. Either add kt::GeometryPass or manage the material image "
          "resource manually.");
      errored = true;
    }

    if (!graph.hasTextureResource("kt::depth")) {
      KT_ERROR("Light Combine pass requires an image resource named 'kt::depth'. Either add kt::GeometryPass or manage the depth image "
               "resource manually.");
      errored = true;
    }

    if (!graph.hasTextureResource("kt::ssao")) {
      KT_ERROR("Light Combine pass requires an image resource named 'kt::ssao'. Either add an SSAO pass (such as the kt::SsaoPass combo) "
               "or manage the ssao image "
               "resource manually.");
      errored = true;
    }

    if (!graph.hasTextureResource("kt::lighting")) {
      KT_ERROR(
          "Light Combine pass requires an image resource named 'kt::lighting'. Either add kt::LightingPass or manage the lighting image "
          "resource manually.");
      errored = true;
    }

    return !errored;
  }

  void LightCombinePass::setup(RenderGraph& graph, const rhi::DescriptorLayout&) {
    lightTexIndex = graph.getImageIndex("kt::lit");

    if (!basePipeline) {
      {
        kt::rhi::PipelineBuilder pipelineBuilder{};
        pipelineBuilder.setShader(::shaders::kt::lightCombine)
            .addColorAttachment(kt::rhi::ImageFormat::R11G11B10_FLOAT)
            .setName("Basic Light Combine");

        auto pipeline_res = pipelineBuilder.build();
        if (!pipeline_res.has_value()) {
          KT_ERROR("Failed to create graphics pipeline: {}", pipeline_res.error());
        }
        basePipeline = pipeline_res.value();
      }

      {
        kt::rhi::PipelineBuilder pipelineBuilder{};
        pipelineBuilder.setShader(::shaders::kt::lightCombineAmbient)
            .addColorAttachment(kt::rhi::ImageFormat::R11G11B10_FLOAT)
            .setName("Ambient Light Combine");

        auto pipeline_res = pipelineBuilder.build();
        if (!pipeline_res.has_value()) {
          KT_ERROR("Failed to create graphics pipeline: {}", pipeline_res.error());
        }
        ambientPipeline = pipeline_res.value();
      }

      {
        kt::rhi::PipelineBuilder pipelineBuilder{};
        pipelineBuilder.setShader(::shaders::kt::lightCombineIbl)
            .addColorAttachment(kt::rhi::ImageFormat::R11G11B10_FLOAT)
            .setName("IBL Light Combine");

        auto pipeline_res = pipelineBuilder.build();
        if (!pipeline_res.has_value()) {
          KT_ERROR("Failed to create graphics pipeline: {}", pipeline_res.error());
        }
        iblPipeline = pipeline_res.value();
      }

      kt::rhi::PipelineBuilder builder{};

      builder.setShader(::shaders::kt::integrateBrdf).addColorAttachment(rhi::ImageFormat::R16G16_FLOAT).setName("Integrate BRDF");
      auto pipelineRes = builder.build();
      KT_REQUIRE(pipelineRes, "Failed to create integrate BRDF pipeline: {}", pipelineRes.error());

      integrateBRDFPipeline = std::move(pipelineRes.value());

      auto& rhi = rhi::RHI::get();
      auto integratedBrdfRes = rhi.createTexture({kt::rhi::ImageDim::e2D,
                                                  kt::rhi::ImageFormat::R16G16_FLOAT,
                                                  {512, 512, 1},
                                                  kt::rhi::ImageUsage::Sampled | kt::rhi::ImageUsage::RenderTarget,
                                                  1,
                                                  1,
                                                  "IntegratedBRDF"});
      KT_REQUIRE(integratedBrdfRes, "Failed to create integrated BRDF image: {}", integratedBrdfRes.error());
      integratedBrdf = std::move(integratedBrdfRes.value());

      auto cmd = rhi.allocateGraphicsCommandBuffers(1)[0];

      cmd.barrier({
          .image = integratedBrdfRes.value(),
          .srcStage = rhi::PipelineStageFlags::TopOfPipe,
          .srcAccess = rhi::AccessFlags::None,
          .dstStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
          .dstAccess = rhi::AccessFlags::ColorAttachmentWrite,
          .oldLayout = kt::rhi::ImageLayout::Undefined,
          .newLayout = kt::rhi::ImageLayout::RenderTarget,
          .subresourceRange = kt::rhi::CommandBufferBase::SubresourceRange::all(),
      });
      cmd.bindGraphicsPipeline(integrateBRDFPipeline);
      auto extBrdf = integratedBrdfRes.value().extent();
      auto extBrdfF = glm::vec2(extBrdf);
      cmd.setViewport({extBrdfF.x, extBrdfF.y});
      cmd.setScissor({extBrdf.x, extBrdf.y});
      kt::rhi::CommandBuffer::ColorAttachmentDesc colorAttachmentDescBrdf{
          .imageRef = integratedBrdfRes.value(), .loadOp = kt::rhi::LoadOp::DontCare, .storeOp = kt::rhi::StoreOp::Store};
      cmd.beginRendering({&colorAttachmentDescBrdf, 1});
      cmd.draw(3);
      cmd.endRendering();
      cmd.barrier({
          .image = integratedBrdfRes.value(),
          .srcStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
          .srcAccess = rhi::AccessFlags::ColorAttachmentWrite,
          .dstStage = rhi::PipelineStageFlags::FragmentShader,
          .dstAccess = rhi::AccessFlags::ShaderSampledRead,
          .oldLayout = kt::rhi::ImageLayout::RenderTarget,
          .newLayout = kt::rhi::ImageLayout::ShaderReadOnly,
          .subresourceRange = kt::rhi::CommandBufferBase::SubresourceRange::all(),
      });

      cmd.end();

      graph.waitFor(rhi.submitGraphicsCmd(cmd));
    }

    graph.setUserData("kt::integratedBrdf", &integratedBrdf);
  }

  void LightCombinePass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION
    auto& lightTex = graph.getImage(lightTexIndex);

    using kt::ecs::literals::operator""_hs;

    auto& registry = Registry::getActive();
    auto mode = registry.ctx().get_or_emplace<AmbientMode>(AmbientMode::None);
    float ambientIntensity = registry.ctx().get_or_emplace_as<float>("ambientIntensity"_hs, 1.0f);

    switch (mode) {
    case AmbientMode::None:
      cmd.bindGraphicsPipeline(basePipeline);
      break;
    case AmbientMode::Basic:
      cmd.bindGraphicsPipeline(ambientPipeline);
      break;
    case AmbientMode::IBL:
      cmd.bindGraphicsPipeline(iblPipeline);
      break;
    }
    cmd.setViewport({static_cast<float>(framebufferSize.x), static_cast<float>(framebufferSize.y)});
    cmd.setScissor({framebufferSize.x, framebufferSize.y});

    struct PushConstants {
      glm::vec2 invViewportSize;
      rhi::TextureHandle integratedBrdf;
      float ambientIntensity;
    } pushConstants{
        .invViewportSize = glm::vec2(1.0f) / glm::vec2(framebufferSize),
        .integratedBrdf = integratedBrdf.getTextureHandle(),
        .ambientIntensity = ambientIntensity,
    };
    cmd.writeGraphicsPushConstants(pushConstants);

    std::array<rhi::CommandBuffer::ColorAttachmentDesc, 1> colorAttachments = {
        rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = lightTex, .loadOp = rhi::LoadOp::DontCare},
    };
    cmd.beginRendering(colorAttachments);

    cmd.bindGraphicsDescriptorSet(set);

    cmd.draw(3);

    cmd.endRendering();
  }

  void LightCombinePass::debugUi(RenderGraph&) {
    using kt::ecs::literals::operator""_hs;

    std::array<const char*, 3> modeNames = {"None", "Basic", "IBL"};
    auto& registry = Registry::getActive();
    auto& currentMode = registry.ctx().get_or_emplace<AmbientMode>(AmbientMode::None);
    float& ambientIntensity = registry.ctx().get_or_emplace_as<float>("ambientIntensity"_hs, 1.0f);
    auto mode = static_cast<int>(currentMode);
    if (ImGui::Combo("Ambient Mode", &mode, modeNames.data(), modeNames.size())) {
      currentMode = static_cast<AmbientMode>(mode);
    }
    if (ImGui::SliderFloat("Ambient Intensity", &ambientIntensity, 0.0f, 10.0f)) {
    }
  }

  void LightCombinePass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::lightCombine");
    pass.setInterface(this);
  }
} // namespace kt