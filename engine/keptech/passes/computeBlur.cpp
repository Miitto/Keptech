#include "computeBlur.hpp"

#include "keptech/core/kt-logger.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/pipeline.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "shaders/keptech/computeBlur.hpp"

namespace kt {
  rhi::Pipeline ComputeBlurPass::pipeline{};

  void ComputeBlurPass::setupDependencies(RenderPass& self, RenderGraph&) {

    self.addTextureInput(inputName);
    self.addStorageImageOutput(outputName, attachmentInfo);
  }

  void ComputeBlurPass::setup(RenderGraph&, const rhi::DescriptorLayout&) {
    if (!pipeline) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::computeBlur).setName(passName);

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }
  }

  void ComputeBlurPass::execute(RenderGraph&, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    struct PushConstants {
      glm::vec2 texelSize;
      glm::uvec2 resolution;
    } pushConstants{.texelSize = 1.f / glm::vec2(framebufferSize), .resolution = framebufferSize};

    cmd.bindComputePipeline(pipeline);
    cmd.bindComputeDescriptorSet(set);
    cmd.writeComputePushConstants(pushConstants);
    cmd.dispatch((framebufferSize.x + 7) / 8, (framebufferSize.y + 7) / 8, 1);
  }

  void ComputeBlurPass::shutdown(RenderGraph&) { pipeline.destroy(); }

  void ComputeBlurPass::addToGraph(RenderGraph& graph, std::string pName, std::string input, std::string output,
                                   kt::AttachmentInfo outputInfo, bool asyncCompute) {
    inputName = std::move(input);
    outputName = std::move(output);
    passName = std::move(pName);
    attachmentInfo = outputInfo;
    auto& pass = graph.addPass(passName, asyncCompute ? QueueType::AsyncCompute : QueueType::Compute);
    pass.setInterface(this);
  }
} // namespace kt