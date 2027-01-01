#include "builder.hpp"

#include "../graph.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/rhi/buffer.hpp"
#include "keptech/rhi/bufferCreateInfo.hpp"
#include "keptech/rhi/bufferUsage.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/descriptorInfo.hpp"
#include "keptech/rhi/descriptorSet.hpp"
#include "keptech/rhi/descriptorTypes.hpp"
#ifdef KT_VULKAN
#include "keptech/rhi/helpers/formatting.hpp"
#endif
#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/rhi.hpp"
#include <ranges>
#include <spdlog/fmt/bundled/ranges.h>
#include <vector>

namespace kt {
  using namespace rhi;

  namespace {
    QueueType getRawQueue(QueueType queue) {
      if (queue == QueueType::Compute)
        return QueueType::Graphics; // Normal compute queue is merged into graphics queue.
      return queue;
    }

    Vec<PassGroup> buildPassGroups(std::span<std::unique_ptr<RenderPass>> passes) {
      QueueType queue = getRawQueue(passes.front()->getQueue());
      Vec<PassGroup> passGroups;
      PassGroup currentGroup{.queue = queue};
      for (const auto& pass : passes) {
        // If we changed queue, or pass in a different queue depends on a resource from this pass, or we depend on a resource from a pass
        // in a different queue, we need to start a new group.
        if (currentGroup.count > 0 && (getRawQueue(pass->getQueue()) != currentGroup.queue || !pass->getBarriers().post.image.empty() ||
                                       !pass->getBarriers().post.buffer.empty() || pass->getBarriers().needsWaitFor != ~0u)) {
          passGroups.push_back(currentGroup);
          currentGroup = {.queue = getRawQueue(pass->getQueue())};

          if (pass->getBarriers().needsWaitFor != ~0u) {
            size_t maxGroup = 0;
            for (const auto& [i, p] : passGroups | std::views::enumerate) {
              maxGroup += p.count;
              if (pass->getBarriers().needsWaitFor < maxGroup) {
                currentGroup.waitFor = static_cast<size_t>(i);
                break;
              }
            }
          }
        }
        ++currentGroup.count;
      }
      passGroups.push_back(currentGroup); // Should always be none 0?

      return passGroups;
    }
  } // namespace

  void RenderGraphBuilder::clearBuildState() {
    for (auto& resource : graph->virtualResources) {
      resource->reset();
    }

    graph->graphicsQueuePassCount = 0;
    graph->computeQueuePassCount = 0;
    graph->historyFrame = 0;

    graph->passDescriptors.clear();
    graph->resources = {};
    graph->passGroups.clear();
    graph->activePassCount = 0;

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
      graph->buffersToDrop[i].clear();
      graph->buffersToUpdate[i].clear();
    }

    for (auto& pass : graph->passes) {
      pass->setIndex(~0u);

      pass->barriers.pre.image.clear();
      pass->barriers.pre.buffer.clear();
      pass->barriers.post.image.clear();
      pass->barriers.post.buffer.clear();

      pass->requirements.invalidate.clear();
      pass->requirements.flush.clear();

      pass->colorAttachments.clear();
      pass->depthStencilAttachment = {};
      pass->extentSourceId = {};
      pass->depthStencilAttachmentLayout = rhi::ImageLayout::Undefined;
      pass->depthStencilLayout = rhi::ImageLayout::Undefined;
    }

#ifndef NDEBUG
    graph->aliasMap.items.clear();
    graph->aliasMap.totalSize = 0;
#endif
  }

  void RenderGraphBuilder::build() {
    graph->historyFrame = 0;

    auto swapchainSize = graph->getSwapchainSize();
    auto renderResolution = graph->getRenderResolution();
    auto swapchainFormat = graph->getSwapchainFormat();
    auto& passes = graph->passes;
    KT_REQUIRE(swapchainSize.x > 0 && swapchainSize.y > 0, "Swapchain size must be set before baking the render graph.");
    KT_REQUIRE(renderResolution.x > 0 && renderResolution.y > 0, "Render resolution must be set before baking the render graph.");
    KT_REQUIRE(swapchainFormat != rhi::ImageFormat::Undefined, "Swapchain format must be set before baking the render graph.");
    KT_REQUIRE(!passes.empty(), "No passes have been added to the render graph. At least one pass must be added before baking.");

    auto& rhi = RHI::get();
    rhi.waitIdle();

    clearBuildState();

    auto& settings = graph->getSettings();

    if (settings.optimizeForVendor == OptimizeForVendor::Auto) {
      switch (rhi.getGPUInfo().vendor) {
      case GpuVendor::Intel:
        KT_DEBUG("Optimizing render graph for Intel GPUs.");
        settings.optimizeForVendor = OptimizeForVendor::Intel;
        break;
      case GpuVendor::Amd:
        KT_DEBUG("Optimizing render graph for AMD GPUs.");
        settings.optimizeForVendor = OptimizeForVendor::Amd;
        break;
      case GpuVendor::Nvidia:
        KT_DEBUG("Optimizing render graph for Nvidia GPUs.");
        settings.optimizeForVendor = OptimizeForVendor::Nvidia;
        break;
        KT_DEBUG("GPU vendor is unknown. No vendor specific optimizations will be applied.");
      case GpuVendor::Unknown:
        settings.optimizeForVendor = OptimizeForVendor::None;
        break;
      }
    }

    for (auto& pass : graph->passes) {
      pass->setupDependencies();
    }

    validatePasses();

    {
      auto passStack = cullPasses();

      deduplicateResources();
      combineResources();

      for (auto& [id, names] : combinedPhysicalResourceNames) {
        auto it = std::unique(names.begin(), names.end());
        names.erase(it, names.end());
      }

      buildRequirements();

      reorderPasses(passStack);
    }

    aliasResources();

    buildBarriers();

    buildResources();

    buildDescriptors();

    bakePasses();
    graph->passGroups = buildPassGroups(graph->activePasses());

    KT_DEBUG("Render graph built successfully with {} passes, {} images, and {} buffers", graph->activePassCount,
             graph->resources.images.size(), graph->resources.buffers.size());

    graph->backbufferSourceIndex = graph->resources.nameToImage[graph->backbufferSource];

    for (const auto& [idx, pass] : graph->activePasses() | std::views::enumerate) {
      pass->setup(graph->passDescriptors[static_cast<size_t>(idx)].layout);
    }

    graph->graphicsQueuePassCount = 0;
    graph->computeQueuePassCount = 0;

    for (const auto& group : graph->passGroups) {
      if (group.queue == QueueType::Graphics) {
        ++graph->graphicsQueuePassCount;
      } else if (group.queue == QueueType::AsyncCompute) {
        ++graph->computeQueuePassCount;
      } // Shouldn't be any normal compute queue groups as they have been compacted into the graphics queue groups.
    }
    rhi.waitGraphicsIdle();
  }

  void RenderGraphBuilder::buildDescriptors() {
    auto& rhi = rhi::RHI::get();

    auto& passDescriptors = graph->passDescriptors;
    passDescriptors.reserve(graph->activePassCount);
    auto& builtResources = graph->resources;

    builtResources.imageUsedInPass.resize(builtResources.images.size());
    builtResources.bufferUsedInPass.resize(builtResources.buffers.size());

    for (const auto& [idxL, pass] : graph->activePasses() | std::views::enumerate) {
      size_t idx = static_cast<size_t>(idxL);

      struct PerFrameWrite {
        size_t writeIndex;
        PhysResourceId bufferId;
        bool useOther = false;
      };

      Vec<rhi::DescriptorInfo> infos;
      Vec<rhi::DescriptorWriteInfo> writes;
      Vec<PerFrameWrite> perFrameWrites;
      Vec<PerFrameWrite> historyImageWrites;

      size_t imgMaxCount = pass->getGenericTextureInputs().size() + pass->getStorageImageOutputs().size();
      size_t bufMaxCount = (pass->getGenericBufferInputs().size() + pass->getStorageOutputs().size()) *
                           MAX_FRAMES_IN_FLIGHT; // Reserve max bound of every buffer being CPU mapped (and hence duplicated).
      size_t writeMaxCount = imgMaxCount + bufMaxCount;

      writes.reserve(writeMaxCount);

      auto getImageIndex = [&](const std::string& name) -> size_t { return builtResources.nameToImage[name]; };
      auto getBufferIndex = [&](const std::string& name) -> size_t { return builtResources.nameToBuffer[name]; };
      auto getImage = [&](const std::string& name, size_t offset = 0) -> Image& {
        return builtResources.images[getImageIndex(name) + offset];
      };
      auto getBuffer = [&](const std::string& name, size_t offset = 0) -> Buffer& {
        return builtResources.buffers[getBufferIndex(name) + offset];
      };

      uint32_t binding = 0;

      auto addBufferWrites = [&](rhi::BufferUsage usage, rhi::DescriptorType descriptorType) {
        for (const auto& buffer : pass->getGenericBufferInputs()) {
          if (buffer.buffer && buffer.buffer->getPhysicalId().used() && buffer.buffer->getBufferUsage().has(usage)) {
            KT_TRACE("Pass '{}' has {} buffer input '{}' at binding {}", pass->getName(),
                     buffer.buffer->getBufferUsage().has(rhi::BufferUsage::Uniform) ? "uniform" : "storage", buffer.buffer->getName(),
                     binding);

            KT_ASSERT(buffer.buffer->getBufferInfo().size > 0, "Pass {}: Buffer '{}' has size 0. Buffers must have a non-zero size.",
                      pass->getName(), buffer.buffer->getName());

            KT_ASSERT((!buffer.buffer->getBufferUsage().has(rhi::BufferUsage::Storage)) || buffer.stride > 0,
                      "Pass {}: Buffer '{}' has stride 0. Storage buffers must have a non-zero stride.", pass->getName(),
                      buffer.buffer->getName());

            writes.push_back(rhi::DescriptorWriteInfo{
                .binding = binding,
                .arrayIndex = 0,
                .type = descriptorType,
                .buffer = getBuffer(buffer.buffer->getName()),
                .bufferInfo =
                    {
                        .offset = 0,
                        .range = buffer.buffer->getBufferInfo().size,
                        .stride = buffer.stride,
                    },
            });

            if (buffer.buffer->getBufferInfo().needsDuplicateBuffer()) {
              perFrameWrites.push_back(
                  PerFrameWrite{.writeIndex = writes.size() - 1, .bufferId = getBufferIndex(buffer.buffer->getName())});
            }
            builtResources.bufferUsedInPass[getBufferIndex(buffer.buffer->getName())].push_back(
                UsedInPass{.passIndex = idx, .binding = binding, .descriptorType = descriptorType});

            infos.push_back(rhi::DescriptorInfo{
                .type = descriptorType,
                .binding = binding,
                .count = 1,
            });

            ++binding;
          }
        }
      };

      addBufferWrites(rhi::BufferUsage::Uniform, rhi::DescriptorType::UniformBuffer);
      addBufferWrites(rhi::BufferUsage::Storage, rhi::DescriptorType::StorageBuffer);

      for (const auto& texture : pass->getGenericTextureInputs()) {
        if (texture.texture && texture.texture->getPhysicalId().used()) {
          KT_TRACE("Pass '{}' has texture input '{}' at binding {}", pass->getName(), texture.texture->getName(), binding);
          writes.push_back(rhi::DescriptorWriteInfo{
              .binding = binding,
              .arrayIndex = 0,
              .type = rhi::DescriptorType::SampledImage,
              .image = getImage(texture.texture->getName()),
              .imageInfo =
                  {
                      .mipLevel = 0,
                      .mipCount = texture.texture->getAttachmentInfo().mipLevels,
                      .layer = 0,
                      .layerCount = texture.texture->getAttachmentInfo().layers,
                      .cubeToArray = false,
                  },
          });

          if (physicalImageHasHistory[static_cast<size_t>(texture.texture->getPhysicalId())]) {
            historyImageWrites.push_back(
                PerFrameWrite{.writeIndex = writes.size() - 1, .bufferId = getImageIndex(texture.texture->getName())});
          }

          builtResources.imageUsedInPass[getImageIndex(texture.texture->getName())].push_back(UsedInPass{
              .passIndex = idx,
              .binding = binding,
              .descriptorType = rhi::DescriptorType::SampledImage,
              .layout = rhi::ImageLayout::ShaderReadOnly,
          });
          infos.push_back(rhi::DescriptorInfo{
              .type = rhi::DescriptorType::SampledImage,
              .binding = binding,
              .count = 1,
          });

          ++binding;
        }
      }

      for (const auto texture : pass->getHistoryInputs()) {
        if (texture && texture->getPhysicalId().used()) {
          KT_TRACE("Pass '{}' has history texture input '{}' at binding {}", pass->getName(), texture->getName(), binding);
          writes.push_back(rhi::DescriptorWriteInfo{
              .binding = binding,
              .arrayIndex = 0,
              .type = rhi::DescriptorType::SampledImage,
              .image = getImage(texture->getName(), 1),
              .imageInfo =
                  {
                      .mipLevel = 0,
                      .mipCount = texture->getAttachmentInfo().mipLevels,
                      .layer = 0,
                      .layerCount = texture->getAttachmentInfo().layers,
                      .cubeToArray = false,
                  },
          });

          historyImageWrites.push_back(
              PerFrameWrite{.writeIndex = writes.size() - 1, .bufferId = getImageIndex(texture->getName()), .useOther = true});

          builtResources.imageUsedInPass[getImageIndex(texture->getName())].push_back(UsedInPass{
              .passIndex = idx,
              .binding = binding,
              .descriptorType = rhi::DescriptorType::SampledImage,
              .layout = rhi::ImageLayout::ShaderReadOnly,
              .history = true,
          });

          infos.push_back(rhi::DescriptorInfo{
              .type = rhi::DescriptorType::SampledImage,
              .binding = binding,
              .count = 1,
          });
          ++binding;
        }
      }

      for (const auto& buffer : pass->getStorageOutputs()) {
        if (buffer && buffer->getPhysicalId().used()) {
          KT_TRACE("Pass '{}' has storage buffer output '{}' at binding {}", pass->getName(), buffer->getName(), binding);
          writes.push_back(rhi::DescriptorWriteInfo{
              .binding = binding,
              .arrayIndex = 0,
              .type = rhi::DescriptorType::RWStorageBuffer,
              .buffer = getBuffer(buffer->getName()),
              .bufferInfo =
                  {
                      .offset = 0,
                      .range = buffer->getBufferInfo().size,
                      .stride = buffer->getBufferInfo().stride,
                  },
          });

          if (buffer->getBufferInfo().needsDuplicateBuffer()) {
            perFrameWrites.push_back(PerFrameWrite{.writeIndex = writes.size() - 1, .bufferId = getBufferIndex(buffer->getName())});
          }
          builtResources.bufferUsedInPass[getBufferIndex(buffer->getName())].push_back(
              UsedInPass{.passIndex = idx, .binding = binding, .descriptorType = rhi::DescriptorType::RWStorageBuffer});

          infos.push_back(rhi::DescriptorInfo{
              .type = rhi::DescriptorType::RWStorageBuffer,
              .binding = binding,
              .count = 1,
          });

          ++binding;
        }
      }

      for (const auto& image : pass->getStorageImageOutputs()) {
        if (image && image->getPhysicalId().used()) {
          KT_TRACE("Pass '{}' has storage image output '{}' at binding {}", pass->getName(), image->getName(), binding);

          for (u32 mip = 0; mip < image->getAttachmentInfo().mipLevels; ++mip) {
            writes.push_back(rhi::DescriptorWriteInfo{
                .binding = binding,
                .arrayIndex = mip,
                .type = rhi::DescriptorType::StorageImage,
                .image = getImage(image->getName()),
                .imageInfo =
                    {
                        .mipLevel = mip,
                        .mipCount = 1u,
                        .layer = 0,
                        .layerCount = image->getAttachmentInfo().layers,
                        .cubeToArray = true,
                    },
            });
          }

          if (physicalImageHasHistory[static_cast<size_t>(image->getPhysicalId())]) {
            historyImageWrites.push_back(PerFrameWrite{.writeIndex = writes.size() - 1, .bufferId = getImageIndex(image->getName())});
          }

          builtResources.imageUsedInPass[getImageIndex(image->getName())].push_back(
              UsedInPass{.passIndex = idx, .binding = binding, .descriptorType = rhi::DescriptorType::StorageImage});

          infos.push_back(rhi::DescriptorInfo{
              .type = rhi::DescriptorType::StorageImage,
              .binding = binding,
              .count = image->getAttachmentInfo().mipLevels,
          });

          ++binding;
        }
      }

      if (infos.empty()) {
        passDescriptors.push_back({});
        continue;
      }

      auto layout = rhi.createDescriptorLayout(infos);

      std::array<rhi::DescriptorSet, MAX_FRAMES_IN_FLIGHT> sets{};
      for (auto& set : sets) {
        set = rhi.allocateDescriptorSet(layout);
      }

      sets[0].write(layout, writes);

      for (size_t frame = 1; frame < MAX_FRAMES_IN_FLIGHT; ++frame) {
        for (const auto& perFrameWrite : perFrameWrites) {
          auto& write = writes[perFrameWrite.writeIndex];
          write.buffer = builtResources.buffers[perFrameWrite.bufferId + frame];
        }

        for (const auto& historyWrite : historyImageWrites) {
          auto& write = writes[historyWrite.writeIndex];
          write.image = builtResources.images[historyWrite.bufferId + ((frame + historyWrite.useOther) & 1)];
        }

        sets[frame].write(layout, writes);
      }

      passDescriptors.push_back({.layout = layout, .sets = std::move(sets)});
    }
  }

  void RenderGraphBuilder::bakePasses() {
    auto& createdResources = graph->resources;
    for (const auto& [idx, passPtr] : graph->activePasses() | std::views::enumerate) {
      auto& pass = *passPtr;
      auto& barriers = pass.barriers;

      for (auto& barrier : barriers.pre.image) {
        barrier.resourceId = createdResources.nameToImage.at(physicalResourceInfos[barrier.resourceId].name);
      }

      for (auto& barrier : barriers.post.image) {
        barrier.resourceId = createdResources.nameToImage.at(physicalResourceInfos[barrier.resourceId].name);
      }

      for (auto& barrier : barriers.pre.buffer) {
        barrier.resourceId = createdResources.nameToBuffer.at(physicalResourceInfos[barrier.resourceId].name);
      }

      for (auto& barrier : barriers.post.buffer) {
        barrier.resourceId = createdResources.nameToBuffer.at(physicalResourceInfos[barrier.resourceId].name);
      }

      PhysResourceId extentSourceId{};

      auto getResId = [&](const PhysResourceId id) {
        if (id.unused()) {
          return PhysResourceId{};
        }
        return PhysResourceId{createdResources.nameToImage.at(physicalResourceInfos[id].name)};
      };

      pass.colorAttachments.clear();
      pass.colorAttachments.reserve(pass.getColorOutputs().size());
      for (uint32_t i = 0; i < pass.getColorOutputs().size(); ++i) {
        auto* output = pass.getColorOutputs()[i];
        auto* input = pass.getColorInputs()[i];

        if (extentSourceId.unused() && output != nullptr) {
          KT_TRACE("Pass '{}': Color output '{}' is the extent source", pass.getName(), output->getName());
          extentSourceId = getResId(output->getPhysicalId());
        } else if (extentSourceId.unused() && input != nullptr) {
          KT_TRACE("Pass '{}': Color input '{}' is the extent source", pass.getName(), input->getName());
          extentSourceId = getResId(input->getPhysicalId());
        }

        // TODO: Check transient to set StoreOp to DontCare
        LoadOp loadOp = LoadOp::DontCare;
        StoreOp storeOp = StoreOp::Store;
        if (input) {
          loadOp = LoadOp::Load;
        } else if (pass.getClearColor(i, nullptr)) {
          loadOp = LoadOp::Clear;
        }

        pass.colorAttachments.push_back({
            .resourceId = getResId(output->getPhysicalId()),
            .loadOp = loadOp,
            .storeOp = storeOp,
        });
      }

      if (extentSourceId.unused()) {
        for (uint32_t i = 0; i < pass.getStorageImageOutputs().size(); ++i) {
          auto* output = pass.getStorageImageOutputs()[i];
          auto* input = pass.getStorageImageInputs()[i];

          if (output) {
            KT_TRACE("Pass '{}': Storage output '{}' is the extent source", pass.getName(), output->getName());
            extentSourceId = getResId(output->getPhysicalId());
            break;
          }
          if (input) {
            KT_TRACE("Pass '{}': Storage input '{}' is the extent source", pass.getName(), input->getName());
            extentSourceId = getResId(input->getPhysicalId());
            break;
          }
        }
      }

      pass.depthStencilAttachment = {
          .resourceId = {},
          .loadOp = LoadOp::DontCare,
          .storeOp = StoreOp::Store,
      };
      {
        auto* dsInput = pass.getDepthStencilInput();
        auto* dsOutput = pass.getDepthStencilOutput();

        if (extentSourceId.unused() && dsOutput != nullptr) {
          KT_TRACE("Pass '{}': Depth-stencil output '{}' is the extent source", pass.getName(), dsOutput->getName());
          extentSourceId = getResId(dsOutput->getPhysicalId());
        } else if (extentSourceId.unused() && dsInput != nullptr) {
          KT_TRACE("Pass '{}': Depth-stencil input '{}' is the extent source", pass.getName(), dsInput->getName());
          extentSourceId = getResId(dsInput->getPhysicalId());
        }

        pass.depthStencilAttachment.resourceId =
            getResId(dsOutput ? dsOutput->getPhysicalId() : (dsInput ? dsInput->getPhysicalId() : PhysResourceId{}));
        if (dsInput) {
          pass.depthStencilAttachment.loadOp = LoadOp::Load;
        } else if (pass.getClearDepthStencil(nullptr)) {
          pass.depthStencilAttachment.loadOp = LoadOp::Clear;
        }
      }

      pass.extentSourceId = extentSourceId;
    }
  }

} // namespace kt
