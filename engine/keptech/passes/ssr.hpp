#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {
  class SsrUvPass : public RenderPassInterface {
  public:
    SsrUvPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph, bool asyncCompute = false);

    bool hasDebugUi() const final { return true; }
    void debugUi(RenderGraph& graph) final;

  private:
    rhi::Pipeline pipeline;
    size_t depthIndex = 0;
  };

  class SsrReflectPass : public RenderPassInterface {
  public:
    SsrReflectPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph, std::string colorInputName, bool asyncCompute = false);

    bool hasDebugUi() const final { return true; }
    void debugUi(RenderGraph& graph) final;

  private:
    std::string colorInputName;
    rhi::Pipeline pipeline;
    size_t depthIndex = 0;
    rhi::ImageRef* integratedBrdf = nullptr;
  };

  class SsrCombinePass : public RenderPassInterface {
  public:
    SsrCombinePass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void addToGraph(RenderGraph& graph, std::string colorInputName, bool asyncCompute = false);

    bool hasDebugUi() const final { return true; }
    void debugUi(RenderGraph& graph) final;

  private:
    std::string colorInputName;
    rhi::Pipeline pipeline;
    size_t depthIndex = 0;
  };

  struct SsrPass {
    SsrUvPass uvPass;
    SsrReflectPass reflectPass;
    SsrCombinePass combinePass;

    void addToGraph(RenderGraph& graph, std::string colorInputName, std::string finalOutputName = "kt::ssr", bool asyncCompute = false) {
      uvPass.addToGraph(graph, asyncCompute);
      reflectPass.addToGraph(graph, finalOutputName, asyncCompute);
      combinePass.addToGraph(graph, colorInputName, asyncCompute);
    }
  };
} // namespace kt