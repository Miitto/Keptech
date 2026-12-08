#include "debug.hpp"

#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include <imgui/imgui.h>

namespace kt {
  void DebugPass::setupDependencies(RenderPass& self, RenderGraph& b) {
    self.addBlitOutput("kt::debug", {.format = rhi::ImageFormat::R8G8B8A8_UNORM});

    self.addTextureInput(backbufferSource, rhi::PipelineStageFlags::Blit);

    b.getSettings().flags |= RenderGraphSettingsFlags::DontCombineResources | RenderGraphSettingsFlags::RenderTargetsBlitable |
                             RenderGraphSettingsFlags::StorageImagesBlitable;
  }

  void DebugPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool) {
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
  }

  void DebugPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmdBuf, const rhi::DescriptorSet&, glm::uvec2) {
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

    cmdBuf.blitImage(srcImage, debugImage);
  }

  void DebugPass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::debug");
    pass.setInterface(this);

    backbufferSource = graph.getBackbufferSource();
    graph.setBackbufferSource("kt::debug");

    if (backbufferSource.empty()) {
      KT_ERROR("Debug pass added to render graph, but no backbuffer source is set. This will error during graph bake.");
    }
  }
} // namespace kt