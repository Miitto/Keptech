#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {
  class SkyboxPass : public RenderPassInterface {
  public:
    SkyboxPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph, std::string srcTexName);

  private:
    size_t resultIndex = 0;
    std::string srcTexName;

    rhi::Pipeline pipeline;
  };
} // namespace kt