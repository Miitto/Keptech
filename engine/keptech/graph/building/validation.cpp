#include "builder.hpp"
#include "keptech/core/kt-logger.hpp"

#include <ranges>

template <> struct fmt::formatter<kt::QueueHandoff> : fmt::formatter<std::string_view> {
  template <typename FormatContext> auto format(const kt::QueueHandoff& handoff, FormatContext& ctx) const {
    switch (handoff) {
    case kt::QueueHandoff::No:
      return fmt::formatter<std::string_view>::format("No", ctx);
    case kt::QueueHandoff::ToCompute:
      return fmt::formatter<std::string_view>::format("ToCompute", ctx);
    case kt::QueueHandoff::FromCompute:
      return fmt::formatter<std::string_view>::format("FromCompute", ctx);
    }
  }
};

namespace kt {

  void RenderGraphBuilder::validatePasses() const {
    KT_REQUIRE(!graph->backbufferSource.empty(), "Backbuffer source must be set before baking the render graph.");
    auto it = graph->resourceNameToId.find(graph->backbufferSource);
    KT_REQUIRE(it != graph->resourceNameToId.end(), "Backbuffer source '{}' not found in render graph", graph->backbufferSource);

    auto& backbuffer = *graph->virtualResources[it->second];

    KT_REQUIRE(!backbuffer.getWritePasses().empty(), "Backbuffer source '{}' must be written by at least one pass",
               graph->backbufferSource);

    for (const auto& passPtr : graph->passes) {
      const auto& pass = *passPtr;

      KT_REQUIRE(pass.validate(), "Pass '{}' failed validation. Check that all required resources are present.", pass.getName());

      KT_REQUIRE(pass.getColorOutputs().size() == pass.getColorInputs().size(), "Pass '{}': Size of color inputs and outputs must match",
                 pass.getName());

      KT_REQUIRE(pass.getBlitOutputs().size() == pass.getBlitInputs().size(), "Pass '{}': Size of blit inputs and outputs must match",
                 pass.getName());

      KT_REQUIRE(pass.getStorageImageOutputs().size() == pass.getStorageImageInputs().size(),
                 "Pass '{}': Size of storage image inputs and outputs must match", pass.getName());

      KT_REQUIRE(pass.getStorageInputs().size() == pass.getStorageOutputs().size(),
                 "Pass '{}': Size of storage inputs and outputs must match", pass.getName());

      if (!pass.hasProxyOutput() && pass.getQueue() == QueueType::Graphics && pass.getColorOutputs().empty() &&
          pass.getBlitOutputs().empty() && pass.getDepthStencilOutput() == nullptr) {
        KT_WARN("Graphics Pass {} does not output any color or depth/stencil attachments. Call `setProxyOutput(true)` to silence this "
                "warning if this is intentional.",
                pass.getName());
      }

      for (const auto& [idx, output] : pass.getColorOutputs() | std::views::enumerate) {
        auto* input = pass.getColorInputs()[static_cast<size_t>(idx)];
        if (!input)
          continue;

        KT_REQUIRE(
            input->getAttachmentInfo().format != rhi::ImageFormat::Undefined,
            "Pass '{}': Color input '{}' must have a defined format. You may have forgotten to add this image as an output elsewhere.",
            pass.getName(), input->getName());

        KT_REQUIRE(output->getAttachmentInfo().format == input->getAttachmentInfo().format,
                   "Pass '{}': Color output '{}' and input '{}' must have the same format. {} vs {}", pass.getName(), output->getName(),
                   input->getName(), output->getAttachmentInfo().format, input->getAttachmentInfo().format);
        KT_REQUIRE(output->getAttachmentInfo().samples == input->getAttachmentInfo().samples,
                   "Pass '{}': Color output '{}' and input '{}' must have the same sample count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().layers == input->getAttachmentInfo().layers,
                   "Pass '{}': Color output '{}' and input '{}' must have the same layer count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().mipLevels == input->getAttachmentInfo().mipLevels,
                   "Pass '{}': Color output '{}' and input '{}' must have the same mip level count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().sizeType == input->getAttachmentInfo().sizeType,
                   "Pass '{}': Color output '{}' and input '{}' must have the same size type", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().size == input->getAttachmentInfo().size,
                   "Pass '{}': Color output '{}' and input '{}' must have the same size", pass.getName(), output->getName(),
                   input->getName());
      }

      for (const auto& [idx, output] : pass.getBlitOutputs() | std::views::enumerate) {
        auto* input = pass.getBlitInputs()[static_cast<size_t>(idx)];
        if (!input)
          continue;

        KT_REQUIRE(
            input->getAttachmentInfo().format != rhi::ImageFormat::Undefined,
            "Pass '{}': Blit input '{}' must have a defined format. You may have forgotten to add this image as an output elsewhere.",
            pass.getName(), input->getName());

        KT_REQUIRE(output->getAttachmentInfo().format == input->getAttachmentInfo().format,
                   "Pass '{}': Blit output '{}' and input '{}' must have the same format. {} vs {}", pass.getName(), output->getName(),
                   input->getName(), output->getAttachmentInfo().format, input->getAttachmentInfo().format);
        KT_REQUIRE(output->getAttachmentInfo().samples == input->getAttachmentInfo().samples,
                   "Pass '{}': Blit output '{}' and input '{}' must have the same sample count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().layers == input->getAttachmentInfo().layers,
                   "Pass '{}': Blit output '{}' and input '{}' must have the same layer count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().mipLevels == input->getAttachmentInfo().mipLevels,
                   "Pass '{}': Blit output '{}' and input '{}' must have the same mip level count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().sizeType == input->getAttachmentInfo().sizeType,
                   "Pass '{}': Blit output '{}' and input '{}' must have the same size type", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().size == input->getAttachmentInfo().size,
                   "Pass '{}': Blit output '{}' and input '{}' must have the same size", pass.getName(), output->getName(),
                   input->getName());
      }

      for (const auto& [idx, output] : pass.getStorageImageOutputs() | std::views::enumerate) {
        auto* input = pass.getStorageImageInputs()[static_cast<size_t>(idx)];
        if (!input)
          continue;

        KT_REQUIRE(output->getAttachmentInfo().format == input->getAttachmentInfo().format,
                   "Pass '{}': Storage image output '{}' and input '{}' must have the same format", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().samples == input->getAttachmentInfo().samples,
                   "Pass '{}': Storage image output '{}' and input '{}' must have the same sample count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().layers == input->getAttachmentInfo().layers,
                   "Pass '{}': Storage image output '{}' and input '{}' must have the same layer count", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().mipLevels == input->getAttachmentInfo().mipLevels,
                   "Pass '{}': Storage image output '{}' and input '{}' must have the same mip level count", pass.getName(),
                   output->getName(), input->getName());
        KT_REQUIRE(output->getAttachmentInfo().sizeType == input->getAttachmentInfo().sizeType,
                   "Pass '{}': Storage image output '{}' and input '{}' must have the same size type", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getAttachmentInfo().size == input->getAttachmentInfo().size,
                   "Pass '{}': Storage image output '{}' and input '{}' must have the same size", pass.getName(), output->getName(),
                   input->getName());
      }

      for (const auto& [idx, output] : pass.getStorageOutputs() | std::views::enumerate) {
        auto* input = pass.getStorageInputs()[static_cast<size_t>(idx)];
        if (!input)
          continue;

        KT_REQUIRE(output->getBufferInfo().size == input->getBufferInfo().size,
                   "Pass '{}': Storage output '{}' and input '{}' must have the same size", pass.getName(), output->getName(),
                   input->getName());
        KT_REQUIRE(output->getBufferInfo().usage == input->getBufferInfo().usage,
                   "Pass '{}': Storage output '{}' and input '{}' must have the same usage flags", pass.getName(), output->getName(),
                   input->getName());
      }

      if (pass.getDepthStencilInput() && pass.getDepthStencilOutput()) {
        auto* input = pass.getDepthStencilInput();
        auto* output = pass.getDepthStencilOutput();

        KT_REQUIRE(input->getAttachmentInfo().format == output->getAttachmentInfo().format,
                   "Pass '{}': Depth-stencil input '{}' and output '{}' must have the same format", pass.getName(), input->getName(),
                   output->getName());
        KT_REQUIRE(input->getAttachmentInfo().samples == output->getAttachmentInfo().samples,
                   "Pass '{}': Depth-stencil input '{}' and output '{}' must have the same sample count", pass.getName(), input->getName(),
                   output->getName());
        KT_REQUIRE(input->getAttachmentInfo().layers == output->getAttachmentInfo().layers,
                   "Pass '{}': Depth-stencil input '{}' and output '{}' must have the same layer count", pass.getName(), input->getName(),
                   output->getName());
        KT_REQUIRE(input->getAttachmentInfo().mipLevels == output->getAttachmentInfo().mipLevels,
                   "Pass '{}': Depth-stencil input '{}' and output '{}' must have the same mip level count", pass.getName(),
                   input->getName(), output->getName());
        KT_REQUIRE(input->getAttachmentInfo().sizeType == output->getAttachmentInfo().sizeType,
                   "Pass '{}': Depth-stencil input '{}' and output '{}' must have the same size type", pass.getName(), input->getName(),
                   output->getName());
        KT_REQUIRE(input->getAttachmentInfo().size == output->getAttachmentInfo().size,
                   "Pass '{}': Depth-stencil input '{}' and output '{}' must have the same size", pass.getName(), input->getName(),
                   output->getName());
      }
    }
  }
} // namespace kt