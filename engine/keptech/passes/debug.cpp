#include "debug.hpp"

#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "keptech/rhi/rhi.hpp"
#include "shaders/keptech/debug.hpp"
#include <imgui/imgui.h>

namespace kt {
  void DebugPass::setupDependencies(RenderPass& self, RenderGraph& b) {
    self.addStorageImageOutput("kt::debug", {.format = rhi::ImageFormat::R8G8B8A8_UNORM});

    self.addTextureInput(backbufferSource, rhi::PipelineStageFlags::ComputeShader);

    b.getSettings().flags |= RenderGraphSettingsFlags::DontCombineResources | RenderGraphSettingsFlags::RenderTargetsBlitable |
                             RenderGraphSettingsFlags::StorageImagesBlitable;
  }

  void DebugPass::debugUi(RenderGraph& graph) {
    auto textures = graph.getTextureResources();

    ImGui::Text("Select Render Target");
    if (ImGui::BeginCombo("Render Target", backbufferSource.c_str())) {
      for (const auto& t : textures) {

        if (t.getName() == "kt::debug") {
          continue;
        }

        bool isSelected = (t.getName() == backbufferSource);
        if (ImGui::Selectable(t.getName().c_str(), isSelected)) {
          backbufferSource = t.getName();
          graph.queueBuild();
        }
        if (isSelected) {
          ImGui::SetItemDefaultFocus();
        }
      }
      ImGui::EndCombo();
    }
  }

  void DebugPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&) {
    debugImageIndex = graph.getImageIndex("kt::debug");
    debugViewIndex = graph.getImageIndex(backbufferSource);

    if (!debugPipeline) {
      rhi::PipelineBuilder builder{};
      builder.setShader(::shaders::kt::debug).setName("KT Debug");
      auto result = builder.build();
      KT_REQUIRE(result, "Failed to build debug pipeline: {}", result.error());
      debugPipeline = result.value();
    }
  }

  void DebugPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    auto& srcImage = graph.getImage(debugViewIndex);

    enum class Mode {
      Default,
      GreyScale,
      Normal,
      Depth,
    };

    Mode mode = Mode::Default;
    switch (srcImage.format()) {
    case rhi::ImageFormat::R8_UNORM:
    case rhi::ImageFormat::R16_FLOAT:
    case rhi::ImageFormat::R32_FLOAT:
      mode = Mode::GreyScale;
      break;
    default:
      break;
    }

    if (srcImage.getName() == "kt::normal") {
      mode = Mode::Normal;
    } else if (srcImage.getName() == "kt::depth") {
      mode = Mode::Depth;
    }

    struct PushConstants {
      uint32_t mode;
    } pushConstants{.mode = static_cast<uint32_t>(mode)};

    cmdBuf.bindComputePipeline(debugPipeline);
    cmdBuf.bindComputeDescriptorSet(set);

    cmdBuf.writeComputePushConstants(pushConstants);

    cmdBuf.dispatch((framebufferSize.x + 7) / 8, (framebufferSize.y + 7) / 8, 1);
  }

  void DebugPass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::debug", QueueType::Compute);
    pass.setInterface(this);

    backbufferSource = graph.getBackbufferSource();
    graph.setBackbufferSource("kt::debug");

    if (backbufferSource.empty()) {
      KT_ERROR("Debug pass added to render graph, but no backbuffer source is set. This will error during graph bake.");
    }
  }
} // namespace kt