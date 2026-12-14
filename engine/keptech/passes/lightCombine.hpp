#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {

  class LightCombinePass : public RenderPassInterface {
  public:
    enum class Mode {
      Basic,
      Ambient,
      IBL,
    };

    LightCombinePass() = default;
    LightCombinePass(Mode m) : mode(m) {}

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    bool validate(const RenderPass& self, RenderGraph& graph) const final;

    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph);

    void setMode(Mode m) { mode = m; }

    bool hasDebugUi() const final { return true; }
    void debugUi(RenderGraph& graph) final;

  private:
    Mode mode = Mode::Basic;

    size_t lightTexIndex = 0;

    rhi::Pipeline basePipeline;
    rhi::Pipeline ambientPipeline;
    rhi::Pipeline iblPipeline;
    rhi::Pipeline integrateBRDFPipeline;
    rhi::ImageRef integratedBrdf;
  };
} // namespace kt