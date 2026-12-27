#include "keptech/passes/TAA.hpp"

#include "graph/graph.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/maths/sizes.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "shaders/keptech/TAA.h"

namespace kt {
	void TAAPass::setupDependencies(RenderPass& self, RenderGraph&) {
  //self.addTextureInput(srcTexName);
  //self.addTextureInput("kt::depth");
  self.addTextureInput("kt::historyImage");
  self.addTextureInput(srcTexName);
  self.addTextureInput("kt::motionVectors");
}

void TAAPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) {
  resultIndex = graph.getImageIndex("kt::taa");
  if (isFirstBuild) {
	kt::rhi::PipelineBuilder pipelineBuilder{};
	pipelineBuilder.setShader(::shaders::kt::TAA).addColorAttachment(kt::rhi::ImageFormat::R8G8B8A8_UNORM).setName("TAA");
	auto pipeline_res = pipelineBuilder.build();
	if (!pipeline_res.has_value()) {
	  KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
	}
	pipeline = pipeline_res.value();
  }
}

void TAAPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
  KT_PROFILE_FUNCTION
  auto& renderTex = graph.getImage(resultIndex);
  cmd.bindGraphicsPipeline(pipeline);
  cmd.setViewport({static_cast<float>(framebufferSize.x), static_cast<float>(framebufferSize.y)});
  cmd.setScissor({framebufferSize.x, framebufferSize.y});
  std::array<rhi::CommandBuffer::ColorAttachmentDesc, 1> colorAttachments = {
	  rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = renderTex, .loadOp = rhi::LoadOp::DontCare},
  };
  cmd.beginRendering(colorAttachments);
  cmd.bindGraphicsDescriptorSet(set);
  cmd.draw(3);
  cmd.endRendering();
}

void TAAPass::addToGraph(RenderGraph& graph, std::string src) {
  auto& pass = graph.addPass("kt::taa");
  pass.setInterface(this);
  srcTexName = std::move(src);
}
} // namespace kt