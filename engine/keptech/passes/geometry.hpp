#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/passes/data.hpp"
#include "keptech/rhi/pipeline.hpp"
#include "keptech/std/vec.hpp"

namespace kt {
  class GeometryPass : public RenderPassInterface {
  public:
    GeometryPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    bool validate(const RenderPass& self, RenderGraph& graph) const final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&) final;

    void prepare(RenderGraph& graph) final;
    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph);

  private:
    size_t albedoIndex = 0;
    size_t normalIndex = 0;
    size_t materialIndex = 0;
    size_t emissiveIndex = 0;
    size_t motionIndex = 0;
    size_t depthIndex = 0;
    size_t drawCommandsIndex = 0;

    size_t objectsIndex = 0;
    size_t cameraIndex = 0;

    const Vec<Object>* staticObjects = nullptr;
    const Vec<Object>* dynamicObjects = nullptr;
    const components::Camera::Uniforms* cameraData = nullptr;
    // const glm::vec2* jitter = nullptr;
    uint32_t drawCommandCount = 0;

    rhi::Pipeline pipeline;
  };
} // namespace kt