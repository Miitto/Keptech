#include "ssr.hpp"

#include "graph/graph.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "keptech/rhi/rhi.hpp"
#include "shaders/keptech/ssrCombine.hpp"
#include "shaders/keptech/ssrReflect.hpp"
#include "shaders/keptech/ssrUvs.hpp"

namespace kt {

  void SsrUvPass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addUniformInput("kt::camera", rhi::PipelineStageFlags::ComputeShader);
    self.addTextureInput("kt::normal");
    self.addTextureInput("kt::depth");
    self.addStorageImageOutput("kt::ssrUvs", {.format = rhi::ImageFormat::R8G8B8A8_UNORM});
  }

  void SsrUvPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) {
    if (isFirstBuild) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::ssrUvs).setName("SSR UVs");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }

    depthIndex = graph.getImageIndex("kt::depth");
  }

  void SsrUvPass::debugUi(RenderGraph&) {}

  void SsrUvPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    auto& depthImage = graph.getImage(depthIndex);

    cmd.bindComputePipeline(pipeline);
    cmd.bindComputeDescriptorSet(set);

    glm::vec2 texelSize = 1.f / glm::vec2(depthImage.getExtent());

    struct PushConstants {
      glm::vec2 texelSize;
    } pushConstants{texelSize};

    cmd.writeComputePushConstants(pushConstants);
    cmd.dispatch((framebufferSize.x + 7) / 8, (framebufferSize.y + 7) / 8, 1);
  }

  void SsrUvPass::addToGraph(RenderGraph& graph, bool asyncCompute) {
    auto& pass = graph.addPass("kt::ssrUvs", asyncCompute ? QueueType::AsyncCompute : QueueType::Compute);
    pass.setInterface(this);
  }

  void SsrReflectPass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addUniformInput("kt::camera", rhi::PipelineStageFlags::ComputeShader);
    self.addTextureInput("kt::albedo");
    self.addTextureInput("kt::normal");
    self.addTextureInput("kt::material");
    self.addTextureInput("kt::depth");
    self.addTextureInput("kt::ssao");

    self.addTextureInput("kt::ssrUvs");
    self.addHistoryInput(colorInputName);
    self.addStorageImageOutput("kt::ssrReflected", {.format = rhi::ImageFormat::R8G8B8A8_UNORM});
  }

  void SsrReflectPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) {
    if (isFirstBuild) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::ssrReflect).setName("SSR Reflect");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }

    depthIndex = graph.getImageIndex("kt::depth");
    integratedBrdf = graph.getUserData<rhi::ImageRef>("kt::integratedBrdf");
  }

  void SsrReflectPass::debugUi(RenderGraph&) {}

  void SsrReflectPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    auto& depthImage = graph.getImage(depthIndex);

    cmd.bindComputePipeline(pipeline);
    cmd.bindComputeDescriptorSet(set);
    glm::vec2 texelSize = 1.f / glm::vec2(depthImage.getExtent());

    struct PushConstants {
      glm::vec2 texelSize;
      rhi::TextureHandle integratedBrdfIndex;
    } pushConstants{texelSize, integratedBrdf->getTextureHandle()};

    cmd.writeComputePushConstants(pushConstants);
    cmd.dispatch((framebufferSize.x + 7) / 8, (framebufferSize.y + 7) / 8, 1);
  }

  void SsrReflectPass::addToGraph(RenderGraph& graph, std::string colorInput, bool asyncCompute) {
    colorInputName = std::move(colorInput);
    auto& pass = graph.addPass("kt::ssrReflect", asyncCompute ? QueueType::AsyncCompute : QueueType::Compute);
    pass.setInterface(this);
  }

  void SsrCombinePass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addTextureInput(colorInputName);
    self.addTextureInput("kt::ssrReflected");
    self.addTextureInput("kt::material");
    self.addStorageImageOutput("kt::ssr", {.format = rhi::ImageFormat::R8G8B8A8_UNORM});
  }

  void SsrCombinePass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) {
    if (isFirstBuild) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::ssrCombine).setName("SSR Combine");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }

    depthIndex = graph.getImageIndex("kt::depth");
  }

  void SsrCombinePass::debugUi(RenderGraph&) {}

  void SsrCombinePass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    auto& depthImage = graph.getImage(depthIndex);

    cmd.bindComputePipeline(pipeline);
    cmd.bindComputeDescriptorSet(set);

    glm::vec2 texelSize = 1.f / glm::vec2(depthImage.getExtent());

    struct PushConstants {
      glm::vec2 texelSize;
    } pushConstants{texelSize};

    cmd.writeComputePushConstants(pushConstants);
    cmd.dispatch((framebufferSize.x + 7) / 8, (framebufferSize.y + 7) / 8, 1);
  }

  void SsrCombinePass::addToGraph(RenderGraph& graph, std::string colorInput, bool asyncCompute) {
    colorInputName = std::move(colorInput);
    auto& pass = graph.addPass("kt::ssrCombine", asyncCompute ? QueueType::AsyncCompute : QueueType::Compute);
    pass.setInterface(this);
  }
} // namespace kt