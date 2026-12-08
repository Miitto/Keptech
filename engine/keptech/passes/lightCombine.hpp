#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {
  class LightCombinePass : public RenderPassInterface {
  public:
    LightCombinePass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    bool validate(const RenderPass& self, RenderGraph& graph) const final;

    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph);

  private:
    size_t lightTexIndex = 0;

    rhi::Pipeline pipeline;
    rhi::Pipeline integrateBRDFPipeline;
    rhi::ImageRef integratedBrdf;
  };
} // namespace kt