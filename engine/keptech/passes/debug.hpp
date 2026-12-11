#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/rhi/pipeline.hpp"
#include "keptech/std/vec.hpp"
#include <string>

namespace kt {
  class DebugPass : public RenderPassInterface {
  public:
    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph);

  private:
    Vec<size_t> renderTargets;
    size_t debugImageIndex = 0;
    size_t debugView = 0;
    std::string backbufferSource;

    rhi::Pipeline debugPipeline{};
  };
} // namespace kt