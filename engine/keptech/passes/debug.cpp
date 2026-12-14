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

    self.addTextureInput(backbufferSource, rhi::PipelineStageFlags::Blit);

    b.getSettings().flags |= RenderGraphSettingsFlags::DontCombineResources | RenderGraphSettingsFlags::RenderTargetsBlitable |
                             RenderGraphSettingsFlags::StorageImagesBlitable;
  }

  void DebugPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) {
    debugImageIndex = graph.getImageIndex("kt::debug");
    auto& images = graph.getImages();
    auto& histories = graph.getImageHasHistory();

    renderTargets.clear();

    for (size_t i = 0; i < images.size(); ++i) {
      // Get render targets, but only take the index of first image if it has history (the render graph will give the correct image from the
      // first index).
      if (images[i].getUsage().intersects(rhi::ImageUsage::RenderTarget | rhi::ImageUsage::Storage) && (i == 0 || !histories[i - 1])) {
        renderTargets.push_back(i);
      }
    }

    debugView = graph.getImageIndex(backbufferSource);

    if (isFirstBuild) {
      rhi::PipelineBuilder builder{};
      builder.setShader(::shaders::kt::debug).setName("KT Debug");
      auto result = builder.build();
      KT_REQUIRE(result, "Failed to build debug pipeline: {}", result.error());
      debugPipeline = result.value();
    }
  }

  void DebugPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    auto& debugImage = graph.getImage(debugImageIndex);

    {
      auto& srcImage = graph.getImage(debugView);
      if (ImGui::Begin("Debug View")) {

        ImGui::Text("Select Render Target");
        if (ImGui::BeginCombo("Render Target", srcImage.getName().c_str())) {
          for (size_t i = 0; i < renderTargets.size(); ++i) {
            auto& image = graph.getImage(renderTargets[i]);

            if (image == debugImage) {
              continue;
            }

            bool isSelected = (debugView == renderTargets[i]);
            if (ImGui::Selectable(image.getName().c_str(), isSelected)) {
              debugView = renderTargets[i];
            }
            if (isSelected) {
              ImGui::SetItemDefaultFocus();
            }
          }
          ImGui::EndCombo();
        }
      }
      ImGui::End();
    }

    auto& srcImage = graph.getImage(debugView);

    // We've combined the debug source image with the debug image output, can skip the blit.
    if (srcImage == debugImage) {
      return;
    }

    auto srcLayout = graph.getFinalLayout(debugView);
    cmdBuf.transitionImageMaybeSame(srcImage, srcLayout, rhi::ImageLayout::BlitSrc);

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
      rhi::TextureHandle src;
      uint32_t mode;
    } pushConstants{.src = srcImage.getTextureHandle(), .mode = static_cast<uint32_t>(mode)};

    cmdBuf.bindComputePipeline(debugPipeline);
    cmdBuf.bindComputeDescriptorSet(set);

    cmdBuf.writeComputePushConstants(pushConstants);

    cmdBuf.dispatch((framebufferSize.x + 7) / 8, (framebufferSize.y + 7) / 8, 1);

    cmdBuf.transitionImageMaybeSame(srcImage, rhi::ImageLayout::BlitSrc, srcLayout);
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