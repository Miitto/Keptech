#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/passes/computeBlur.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {
  class SsaoNoisyPass : public RenderPassInterface {
  public:
    SsaoNoisyPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph, bool asyncCompute = false);

    void setPower(float p) { power = p; }
    float& getPower() { return power; }

    void setRadius(float r) { radius = r; }
    float& getRadius() { return radius; }

    bool hasDebugUi() const final { return true; }
    void debugUi(RenderGraph& graph) final;

  private:
    float power = 2.f;
    float radius = 0.5f;
    rhi::Pipeline pipeline;
  };

  class SsaoBlurPass : public RenderPassInterface {
  public:
    SsaoBlurPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph, bool asyncCompute = false);

  private:
    rhi::Pipeline pipeline;
  };

  class SsaoPass {
  public:
    SsaoPass() = default;

    float& getPower() { return noisyPass.getPower(); }
    void setPower(float p) { noisyPass.setPower(p); }

    float& getRadius() { return noisyPass.getRadius(); }
    void setRadius(float r) { noisyPass.setRadius(r); }

    void addToGraph(RenderGraph& graph, bool asyncCompute = false);

  private:
    SsaoNoisyPass noisyPass;
    ComputeBlurPass blurPass;
  };
} // namespace kt