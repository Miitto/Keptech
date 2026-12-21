#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/rhi/image.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {
  struct Frustum;

  class ShadowsPass : public RenderPassInterface {
  public:
    ShadowsPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) override;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout& layout) override;

    void prepare(RenderGraph& graph) override;
    void execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) override;

    void addToGraph(RenderGraph& graph);

  private:
    struct DrawData {
      size_t shadowIndex;
      size_t shadowMatrix;
      size_t drawStart;
      size_t drawCount;
      glm::vec3 lightPosition;
      float radius;
    };

    std::vector<DrawData> drawData;
    std::vector<glm::mat4> shadowMatrices;
    size_t initialLightCount = 6;
    const Frustum* cameraFrustum = nullptr;
    std::vector<rhi::Image> shadowAtlases;
    rhi::Pipeline pipeline;

    size_t matsIndex = 0;
    size_t drawCommandIndex = 0;
    size_t atlasesIndex = 0;
  };
} // namespace kt