#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/passes/data.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {
  class LightPass : public RenderPassInterface {
  public:
    LightPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    bool validate(const RenderPass& self, RenderGraph& graph) const final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&) final;

    void prepare(RenderGraph& graph) final;
    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph);

    struct GpuPointLight {
      glm::vec3 position;
      float radius;
      glm::vec3 color;
      uint32_t shadowMapIndex;
      uint32_t usedFaceMask;
    };

  private:
    size_t lightingIndex = 0;
    size_t lightBufferIndex = 0;

    size_t lightCount = 0;

    const components::Camera::Uniforms* cameraData = nullptr;
    rhi::Pipeline pipeline;
  };
} // namespace kt