#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/rhi/pipeline.hpp"
#include <string>

namespace kt {
  class DebugPass : public RenderPassInterface {
  public:
    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    bool hasDebugUi() const final { return true; }
    void debugUi(RenderGraph&) final;

    void addToGraph(RenderGraph& graph);

  private:
    size_t debugImageIndex = 0;
    size_t debugViewIndex = 0;
    std::string backbufferSource;

    rhi::Pipeline debugPipeline{};
  };
} // namespace kt