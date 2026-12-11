#pragma once

#include "keptech/graph/passInterface.hpp"
#include "keptech/graph/types.hpp"
#include "keptech/rhi/pipeline.hpp"

namespace kt {
  class ComputeBlurPass : public RenderPassInterface {
  public:
    ComputeBlurPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) final;

    void execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2 framebufferSize) final;

    void shutdown(RenderGraph& graph) final;

    void addToGraph(RenderGraph& graph, std::string passName, std::string inputName, std::string outputName, kt::AttachmentInfo outputInfo,
                    bool asyncCompute = false);

  private:
    std::string inputName;
    std::string outputName;
    std::string passName;
    kt::AttachmentInfo attachmentInfo;
    // Pipeline is the same for all instances of this pass, so we can make it static to avoid creating multiple pipelines.
    static rhi::Pipeline pipeline;
  };
} // namespace kt