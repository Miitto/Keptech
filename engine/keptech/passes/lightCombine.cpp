#include "lightCombine.hpp"

#include "graph/graph.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/maths/sizes.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "shaders/keptech/lightCombine.h"

namespace kt {

  void LightCombinePass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addColorOutput("kt::lit", {.format = rhi::ImageFormat::R11G11B10_FLOAT});

    self.addUniformInput("kt::camera");
    self.addTextureInput("kt::albedo");
    self.addTextureInput("kt::normal");
    self.addTextureInput("kt::emissive");
    self.addTextureInput("kt::material");
    self.addTextureInput("kt::depth");
    self.addTextureInput("kt::lighting");
  }

  void LightCombinePass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) {
    lightTexIndex = graph.getImageIndex("kt::lit");

    if (isFirstBuild) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::lightCombine)
          .addColorAttachment(kt::rhi::ImageFormat::R11G11B10_FLOAT)
          .setName("Light Combine");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }
  }

  void LightCombinePass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    auto& lightTex = graph.getImage(lightTexIndex);

    cmd.bindGraphicsPipeline(pipeline);
    cmd.setViewport({static_cast<float>(framebufferSize.x), static_cast<float>(framebufferSize.y)});
    cmd.setScissor({framebufferSize.x, framebufferSize.y});

    glm::vec2 invViewportSize = glm::vec2(1.0f) / glm::vec2(framebufferSize);
    cmd.writeGraphicsPushConstants(invViewportSize);

    std::array<rhi::CommandBuffer::ColorAttachmentDesc, 1> colorAttachments = {
        rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = lightTex, .loadOp = rhi::LoadOp::DontCare},
    };
    cmd.beginRendering(colorAttachments);

    cmd.bindGraphicsDescriptorSet(set);

    cmd.draw(3);

    cmd.endRendering();
  }

  void LightCombinePass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::lightCombine");
    pass.setInterface(this);
  }
} // namespace kt