#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/passes/data.hpp"
#include "keptech/rhi/image.hpp"
#include "keptech/rhi/pipeline.hpp"
#include <unordered_set>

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
      size_t copyFrom = -1ull;
    };

    Vec<DrawData> drawData;
    size_t staticDrawDataCount = 0;
    Vec<glm::mat4> shadowMatrices;
    size_t initialLightCount = 6;
    const components::Camera::Uniforms* cameraData = nullptr;
    Vec<rhi::Image> shadowAtlases;
    rhi::Pipeline pipeline;

    std::unordered_set<size_t> newAtlases;

    size_t matsIndex = 0;
    size_t drawCommandIndex = 0;
    size_t atlasesIndex = 0;
  };
} // namespace kt