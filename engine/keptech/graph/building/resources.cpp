#include "builder.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/maths/maths.hpp"
#include "keptech/rhi/buffer.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/image.hpp"
#include "keptech/rhi/rhi.hpp"
#include <comdef.h>
#include <ranges>
#include <spdlog/fmt/bundled/base.h>
#include <spdlog/fmt/bundled/format.h>

namespace kt {
  void RenderGraphBuilder::deduplicateResources() {
    PhysResourceId physId{0};

    physicalResourceInfos.clear();

#pragma region Lambda Helpers
    auto hasHistory = [&](PhysResourceId id) {
      if (static_cast<size_t>(id) >= physicalImageHasHistory.size())
        return false;
      bool history = physicalImageHasHistory[id];
      return history;
    };

    auto postBufferId = [&](bool needsDuplicate, bool persistent) {
      if (persistent) {
        physicalResourceInfos.back().lifetime.blocked = true;
      }

      if (needsDuplicate) {
        physicalResourceInfos.back().lifetime.blocked = true;
        for (size_t i = 0; i < (MAX_FRAMES_IN_FLIGHT - 1); ++i) {
          physicalResourceInfos.push_back(physicalResourceInfos.back());
        }
        physId += (MAX_FRAMES_IN_FLIGHT - 1);
      }
    };

    auto updateImage = [&](PhysResourceId id, Bitflag<QueueType> queues, Bitflag<rhi::ImageUsage> usage, bool history) {
      auto& info = physicalResourceInfos[id];
      info.queues |= queues;
      info.imageUsage |= usage;
      if (history) {
        auto& historyInfo = physicalResourceInfos[static_cast<size_t>(id) + 1];
        historyInfo.queues |= queues;
        historyInfo.imageUsage |= usage;

        historyInfo.lifetime.blocked = true;
      }

      info.lifetime.blocked |= history || info.persistent;
    };

    auto updateBuffer = [&](PhysResourceId id, Bitflag<QueueType> queues, Bitflag<rhi::BufferUsage> usage, const BufferInfo& info) {
      bool needsDup = info.needsDuplicateBuffer();
      for (size_t i = 0; i < (needsDup ? MAX_FRAMES_IN_FLIGHT : 1); ++i) {
        physicalResourceInfos[id + i].queues |= queues;
        physicalResourceInfos[id + i].bufferInfo.usage |= usage;

        physicalResourceInfos[id + i].lifetime.blocked |= needsDup || info.persistent;
      }
    };
#pragma endregion

    for (auto& pass : graph->passes) {
      for (auto& input : pass->getGenericBufferInputs()) {
        if (input.buffer->getBufferUsage().has(rhi::BufferUsage::Uniform)) {
          auto info = input.buffer->getBufferInfo();
          if (info.size % 256 != 0) {
#ifdef KT_DX12
            KT_WARN("DX12 requires uniform buffer sizes to be a multiple of 256 bytes. Buffer '{}' has size {}. Padding to 256 bytes.",
                    input.buffer->getName(), info.size);
            info.size = roundToAlignment(info.size, 256);
            input.buffer->setBufferInfo(info);
#else
            KT_WARN("Buffer '{}' has size {} which is not a multiple of 256 bytes. This may cause issues on some platforms.",
                    input.buffer->getName(), info.size);
#endif
          }
        }
      }
    }

    for (const auto& passPtr : graph->activePasses()) {
      auto& pass = *passPtr;
      for (auto& input : pass.getGenericTextureInputs()) {
        if (!input.texture->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*input.texture));
          input.texture->setPhysicalId(physId++);
        } else {
          updateImage(input.texture->getPhysicalId(), input.texture->getUsedQueues(), input.texture->getImageUsage(), false);
        }

        physicalResourceInfos[input.texture->getPhysicalId()].lifetime.readFrom(pass.getIndex());
      }

      for (auto input : pass.getHistoryInputs()) {
        if (!input->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*input));
          physicalResourceInfos.push_back(physicalResourceInfos.back()); // Duplicate for history.
          input->setPhysicalId(physId++);
          ++physId;
        } else {
          // If the image already has info, but is not set as history we need to duplicate it and insert it in place
          bool hasHistoryAlready = hasHistory(input->getPhysicalId());
          if (!hasHistoryAlready) {
            physicalResourceInfos.insert(physicalResourceInfos.begin() +
                                             static_cast<ptrdiff_t>(static_cast<size_t>(input->getPhysicalId())) + 1,
                                         physicalResourceInfos[static_cast<size_t>(input->getPhysicalId())]); // Duplicate for history.
            ++physId;

            // Then correct the affected IDs
            for (auto& resource : graph->virtualResources) {
              if (resource->getPhysicalId().used() &&
                  static_cast<size_t>(resource->getPhysicalId()) > static_cast<size_t>(input->getPhysicalId())) {
                auto id = resource->getPhysicalId();
                ++id;
                resource->setPhysicalId(id);
              }
            }
          }

          updateImage(input->getPhysicalId(), input->getUsedQueues(), input->getImageUsage(), true);
        }

        if (physicalImageHasHistory.size() < static_cast<size_t>(input->getPhysicalId()) + 1)
          physicalImageHasHistory.resize(static_cast<size_t>(input->getPhysicalId()) + 1, false);

        physicalImageHasHistory[static_cast<size_t>(input->getPhysicalId())] = true;

        // History images cannot be combined.
        for (size_t i = 0; i < (MAX_FRAMES_IN_FLIGHT - 1); ++i) {
          physicalResourceInfos[static_cast<size_t>(input->getPhysicalId()) + i].lifetime.blocked = true;
        }
      }

      for (auto& input : pass.getGenericBufferInputs()) {
        bool needsDup = input.buffer->getBufferInfo().needsDuplicateBuffer();
        if (!input.buffer->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*input.buffer));
          input.buffer->setPhysicalId(physId++);
          postBufferId(needsDup, input.buffer->getBufferInfo().persistent);
        } else {
          updateBuffer(input.buffer->getPhysicalId(), input.buffer->getUsedQueues(), input.buffer->getBufferUsage(),
                       input.buffer->getBufferInfo());
        }

        physicalResourceInfos[input.buffer->getPhysicalId()].lifetime.readFrom(pass.getIndex());

        if (input.buffer->getBufferInfo().stride > 0)
          physicalResourceInfos[input.buffer->getPhysicalId()].bufferInfo.stride = input.buffer->getBufferInfo().stride;
      }

      for (const auto& [jdxL, inputPtr] : pass.getColorInputs() | std::views::enumerate) {
        if (!inputPtr)
          continue;
        size_t jdx = static_cast<size_t>(jdxL);
        auto& input = *inputPtr;

        if (!input.getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(input));
          input.setPhysicalId(physId++);
        } else {
          updateImage(input.getPhysicalId(), input.getUsedQueues(), input.getImageUsage(), hasHistory(input.getPhysicalId()));
        }

        auto output = pass.getColorOutputs()[jdx];

        KT_REQUIRE(!output->getPhysicalId().used(), "Pass '{}': Cannot alias color output '{}'. Physical ID already claimed.",
                   pass.getName(), output->getName());
        KT_DEBUG("Pass '{}': Aliasing color output '{}' to input '{}'.", pass.getName(), output->getName(), input.getName());
        output->setPhysicalId(input.getPhysicalId());

        physicalResourceInfos[input.getPhysicalId()].lifetime.readFrom(pass.getIndex());

        combinedPhysicalResourceNames[input.getPhysicalId()].push_back(output->getName());
      }

      for (const auto& [jdxL, inputPtr] : pass.getBlitInputs() | std::views::enumerate) {
        if (!inputPtr)
          continue;
        size_t jdx = static_cast<size_t>(jdxL);
        auto& input = *inputPtr;

        if (!input.getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(input));
          input.setPhysicalId(physId++);
        } else {
          updateImage(input.getPhysicalId(), input.getUsedQueues(), input.getImageUsage(), hasHistory(input.getPhysicalId()));
        }

        auto output = pass.getBlitOutputs()[jdx];

        KT_REQUIRE(!output->getPhysicalId().used(), "Pass '{}': Cannot alias blit output '{}'. Physical ID already claimed.",
                   pass.getName(), output->getName());
        KT_DEBUG("Pass '{}': Aliasing blit output '{}' to input '{}'.", pass.getName(), output->getName(), input.getName());
        output->setPhysicalId(input.getPhysicalId());

        physicalResourceInfos[input.getPhysicalId()].lifetime.readFrom(pass.getIndex());

        combinedPhysicalResourceNames[input.getPhysicalId()].push_back(output->getName());
      }

      for (const auto& [jdxL, inputPtr] : pass.getStorageImageInputs() | std::views::enumerate) {
        if (!inputPtr)
          continue;
        size_t jdx = static_cast<size_t>(jdxL);
        auto& input = *inputPtr;

        if (!input.getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(input));
          input.setPhysicalId(physId++);
        } else {
          updateImage(input.getPhysicalId(), input.getUsedQueues(), input.getImageUsage(), hasHistory(input.getPhysicalId()));
        }

        auto output = pass.getStorageImageOutputs()[jdx];

        KT_REQUIRE(!output->getPhysicalId().used(), "Pass '{}': Cannot alias storage image output '{}'. Physical ID already claimed.",
                   pass.getName(), output->getName());
        KT_DEBUG("Pass '{}': Aliasing storage image output '{}' to input '{}'.", pass.getName(), output->getName(), input.getName());
        output->setPhysicalId(input.getPhysicalId());

        physicalResourceInfos[input.getPhysicalId()].lifetime.readFrom(pass.getIndex());

        combinedPhysicalResourceNames[input.getPhysicalId()].push_back(output->getName());
      }

      for (const auto& [jdxL, inputPtr] : pass.getStorageInputs() | std::views::enumerate) {
        if (!inputPtr)
          continue;
        auto& input = *inputPtr;
        size_t jdx = static_cast<size_t>(jdxL);

        bool needsDup = input.getBufferInfo().needsDuplicateBuffer();

        if (!input.getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(input));
          input.setPhysicalId(physId++);
          postBufferId(needsDup, input.getBufferInfo().persistent);
        } else {
          updateBuffer(input.getPhysicalId(), input.getUsedQueues(), input.getBufferUsage(), input.getBufferInfo());
        }

        if (input.getBufferInfo().stride > 0)
          physicalResourceInfos[input.getPhysicalId()].bufferInfo.stride = input.getBufferInfo().stride;

        auto output = pass.getStorageOutputs()[jdx];

        KT_REQUIRE(!output->getPhysicalId().used(), "Pass '{}': Cannot alias storage output '{}'. Physical ID already claimed.",
                   pass.getName(), output->getName());
        KT_DEBUG("Pass '{}': Aliasing storage output '{}' to input '{}'.", pass.getName(), output->getName(), input.getName());
        output->setPhysicalId(input.getPhysicalId());

        combinedPhysicalResourceNames[input.getPhysicalId()].push_back(output->getName());
      }

      for (auto* output : pass.getColorOutputs()) {
        if (graph->settings.flags.has(RenderGraphSettingsFlags::RenderTargetsBlitable)) {
          output->addImageUsage(rhi::ImageUsage::BlitSrc);
        }
        if (!output->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*output));
          output->setPhysicalId(physId++);
        } else {
          updateImage(output->getPhysicalId(), output->getUsedQueues(), output->getImageUsage(), hasHistory(output->getPhysicalId()));
        }

        physicalResourceInfos[output->getPhysicalId()].lifetime.writtenFrom(pass.getIndex());
      }

      for (auto* output : pass.getBlitOutputs()) {
        if (!output->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*output));
          output->setPhysicalId(physId++);
        } else {
          updateImage(output->getPhysicalId(), output->getUsedQueues(), output->getImageUsage(), hasHistory(output->getPhysicalId()));
        }

        physicalResourceInfos[output->getPhysicalId()].lifetime.writtenFrom(pass.getIndex());
      }

      for (auto* output : pass.getStorageImageOutputs()) {
        if (graph->settings.flags.has(RenderGraphSettingsFlags::StorageImagesBlitable)) {
          output->addImageUsage(rhi::ImageUsage::BlitSrc);
        }
        if (!output->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*output));
          output->setPhysicalId(physId++);
        } else {
          updateImage(output->getPhysicalId(), output->getUsedQueues(), output->getImageUsage(), hasHistory(output->getPhysicalId()));
        }
        physicalResourceInfos[output->getPhysicalId()].lifetime.writtenFrom(pass.getIndex());
      }

      for (auto* output : pass.getStorageOutputs()) {
        bool needsDup = output->getBufferInfo().needsDuplicateBuffer();
        if (!output->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*output));
          output->setPhysicalId(physId++);
          postBufferId(needsDup, output->getBufferInfo().persistent);
        } else {
          updateBuffer(output->getPhysicalId(), output->getUsedQueues(), output->getBufferUsage(), output->getBufferInfo());
        }

        if (output->getBufferInfo().stride > 0)
          physicalResourceInfos[output->getPhysicalId()].bufferInfo.stride = output->getBufferInfo().stride;
      }

      for (auto* mapped : pass.getMappedBuffers()) {
        bool needsDup = mapped->getBufferInfo().needsDuplicateBuffer();
        if (!mapped->getBufferInfo().isHostAccessible()) {
          KT_WARN("Pass '{}': Mapped buffer '{}' is not host accessible. Mapped buffers should be host accessible.", pass.getName(),
                  mapped->getName());
        }
        if (!mapped->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*mapped));
          mapped->setPhysicalId(physId++);
          postBufferId(needsDup, mapped->getBufferInfo().persistent);
        } else {
          updateBuffer(mapped->getPhysicalId(), mapped->getUsedQueues(), mapped->getBufferUsage(), mapped->getBufferInfo());
        }
      }

      for (auto* output : pass.getTransferOutputs()) {
        bool needsDup = output->getBufferInfo().needsDuplicateBuffer();
        if (!output->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*output));
          output->setPhysicalId(physId++);
          postBufferId(needsDup, output->getBufferInfo().persistent);
        } else {
          updateBuffer(output->getPhysicalId(), output->getUsedQueues(), output->getBufferUsage(), output->getBufferInfo());
        }
      }

      auto* dsInput = pass.getDepthStencilInput();
      auto* dsOutput = pass.getDepthStencilOutput();
      if (dsInput) {
        if (!dsInput->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*dsInput));
          dsInput->setPhysicalId(physId++);
        } else {
          updateImage(dsInput->getPhysicalId(), dsInput->getUsedQueues(), dsInput->getImageUsage(), hasHistory(dsInput->getPhysicalId()));
        }
        physicalResourceInfos[dsInput->getPhysicalId()].lifetime.readFrom(pass.getIndex());
        // If both, combine dsOutput and dsInput.
        if (dsOutput) {
          KT_REQUIRE(!dsOutput->getPhysicalId().used(), "Pass '{}': Cannot alias depth-stencil output '{}'. Physical ID already claimed.",
                     pass.getName(), dsOutput->getName());
          KT_DEBUG("Pass '{}': Aliasing depth-stencil output '{}' to input '{}'.", pass.getName(), dsOutput->getName(), dsInput->getName());
          dsOutput->setPhysicalId(dsInput->getPhysicalId());

          updateImage(dsInput->getPhysicalId(), dsOutput->getUsedQueues(), dsOutput->getImageUsage(), hasHistory(dsInput->getPhysicalId()));

          physicalResourceInfos[dsOutput->getPhysicalId()].lifetime.writtenFrom(pass.getIndex());

          combinedPhysicalResourceNames[dsInput->getPhysicalId()].push_back(dsOutput->getName());
        }
      } else if (dsOutput) {
        if (!dsOutput->getPhysicalId().used()) {
          physicalResourceInfos.push_back(getResourceInfo(*dsOutput));
          dsOutput->setPhysicalId(physId++);
        } else {
          updateImage(dsOutput->getPhysicalId(), dsOutput->getUsedQueues(), dsOutput->getImageUsage(),
                      hasHistory(dsOutput->getPhysicalId()));
        }

        physicalResourceInfos[dsOutput->getPhysicalId()].lifetime.writtenFrom(pass.getIndex());
      }
    }

    {
      auto backbufferIt = graph->resourceNameToId.find(graph->backbufferSource);
      KT_REQUIRE(backbufferIt != graph->resourceNameToId.end(), "Backbuffer source '{}' not found in render graph",
                 graph->backbufferSource);
      auto& backbufferVirt = *graph->virtualResources[backbufferIt->second];
      auto& backbufferPhys = physicalResourceInfos[backbufferVirt.getPhysicalId()];

      backbufferPhys.imageUsage |= rhi::ImageUsage::BlitSrc;
      backbufferPhys.lifetime.readFrom(graph->activePassCount);
    }

    physicalImageHasHistory.clear();
    physicalImageHasHistory.resize(physicalResourceInfos.size());

    for (auto& passPtr : graph->passes) {
      auto& pass = *passPtr;

      for (auto& history : pass.getHistoryInputs()) {
        KT_REQUIRE(history->getPhysicalId().used(), "Pass '{}': History input '{}' is used, but is never written to.", pass.getName(),
                   history->getName());
        physicalImageHasHistory[history->getPhysicalId()] = true;
      }
    }
  }

  void RenderGraphBuilder::combineResources() {
    if (graph->settings.flags.has(RenderGraphSettingsFlags::DontReuseResources)) {
      KT_DEBUG("Resource combining is disabled by settings. Skipping resource combining.");
      return;
    }

#if KT_LOG_LEVEL >= KT_LOG_LEVEL_DEBUG
    size_t combinedCount = physicalResourceInfos.size();
    size_t savedBytes = 0;
#endif

    for (size_t i = 0; i < physicalResourceInfos.size(); ++i) {
      auto& resA = physicalResourceInfos[i];
      if (resA.isBufferLike() || resA.lifetime.blocked)
        continue;

      // Attempt to combine with future resources.
      for (size_t j = i + 1; j < physicalResourceInfos.size(); ++j) {
        auto& resB = physicalResourceInfos[j];
        if (resB.isBufferLike() || resB.lifetime.blocked)
          continue;

        bool formatsMatch = resA.format == resB.format;
        bool sizesMatch = resA.size == resB.size && resA.ratioSize == resB.ratioSize && resA.sizeType == resB.sizeType;
        bool lifetimesCompatible = resA.lifetime.canCombineWith(resB.lifetime);

        if (formatsMatch && sizesMatch && lifetimesCompatible) {
          KT_DEBUG("Combining images '{}' and '{}'", resA.name, resB.name);

          for (auto& resource : graph->virtualResources) {
            if (resource->getPhysicalId() == PhysResourceId(j)) {
              resource->setPhysicalId(PhysResourceId(i));
            } else if (resource->getPhysicalId() > PhysResourceId(j)) {
              resource->setPhysicalId(resource->getPhysicalId() - 1ull);
            }
          }

          combinedPhysicalResourceNames[PhysResourceId(i)].push_back(resB.name);

          resA.queues |= resB.queues;
          resA.imageUsage |= resB.imageUsage;
          resA.mipLevels = std::max(resA.mipLevels, resB.mipLevels);
          resA.layers = std::max(resA.layers, resB.layers);
          resA.lifetime.mergeWith(resB.lifetime);

#if KT_LOG_LEVEL >= KT_LOG_LEVEL_DEBUG
          ++combinedCount;
          savedBytes += rhi::RHI::get()
                            .getAllocInfo(rhi::ImageCreateInfo{rhi::ImageDim::e2D, resB.format, resB.ratioSize, resB.imageUsage,
                                                               resB.mipLevels, resB.layers, resB.name.c_str()})
                            .size;
#endif
          combinedPhysicalResourceNames[PhysResourceId(i)].push_back(resB.name);

          physicalResourceInfos.erase(physicalResourceInfos.begin() + static_cast<ptrdiff_t>(j));
          --j;
        }
      }
    }

#if KT_LOG_LEVEL >= KT_LOG_LEVEL_DEBUG
    const char* memSuffix = "B";
    double savedBytesDouble = static_cast<double>(savedBytes);
    if (savedBytes > 1024) {
      savedBytesDouble /= 1024;
      memSuffix = "KB";
    }
    if (savedBytes > 1024) {
      savedBytesDouble /= 1024;
      memSuffix = "MB";
    }

    KT_DEBUG("Combined {} resources, saving {:.2f}{} of memory.", combinedCount - physicalResourceInfos.size(), savedBytesDouble,
             memSuffix);
#endif
  }

  void RenderGraphBuilder::aliasResources() {
    if (graph->settings.flags.has(RenderGraphSettingsFlags::DontAliasResources)) {
      KT_DEBUG("Resource aliasing is disabled by settings. Skipping resource aliasing.");
      return;
    }

    /// Physical Resource Infos that can be aliased, sorted by lifetime length (longest first).
    Vec<std::pair<PhysResourceId, ResourceInfo*>> aliasingInfos;
    /// Resources that have been placed in the allocation, sorted by offset (lowest first). This is used to find free spots in the
    /// allocation for new resources.
    Vec<ResourceInfo*> placedByOffset;
    aliasingInfos.reserve(physicalResourceInfos.size());
    placedByOffset.reserve(physicalResourceInfos.size());

    for (const auto& [id, res] : physicalResourceInfos | std::views::enumerate) {
      if (!res.lifetime.blocked) {
        aliasingInfos.push_back({PhysResourceId(static_cast<size_t>(id)), &res});
      }
    }

    constexpr size_t MB64 = 64ull * 1024ull * 1024ull;

    // We want to place the longest lived resources first, so we can try to alias the shorter lived ones into them.
    std::sort(aliasingInfos.begin(), aliasingInfos.end(),
              [](const std::pair<PhysResourceId, ResourceInfo*>& a, const std::pair<PhysResourceId, ResourceInfo*>& b) {
                auto lifetime = a.second->lifetime.lastUsedPass() - a.second->lifetime.firstUsedPass();
                auto lifetimeB = b.second->lifetime.lastUsedPass() - b.second->lifetime.firstUsedPass();

                return lifetime > lifetimeB;
              });

    for (size_t i = 0; i < aliasingInfos.size(); ++i) {
      auto [id, resP] = aliasingInfos[i];
      auto& res = *resP;

      auto gpuAlloc = res.isBufferLike()
                          ? rhi::RHI::get().getAllocInfo(
                                rhi::BufferCreateInfo{res.bufferInfo.size, res.bufferInfo.usage, res.bufferInfo.type, res.name.c_str()})
                          : rhi::RHI::get().getAllocInfo(rhi::ImageCreateInfo{rhi::ImageDim::e2D, res.format, res.size, res.imageUsage,
                                                                              res.mipLevels, res.layers, res.name.c_str()});

      res.allocInfo.alloc = 0;
      res.allocInfo.offset = 0;
      res.allocInfo.size = gpuAlloc.size;

      for (auto placed : placedByOffset) {
        if (placed->allocInfo.alloc > res.allocInfo.alloc) {
          break; // No more placed resources in the same allocation, we can place this one here.
        }

        // If we can combine, we needn't adjust the offset as they do not collide.
        if (res.lifetime.canCombineWith(placed->lifetime)) {
          continue;
        }

        size_t start = res.allocInfo.offset;
        size_t end = start + res.allocInfo.size;

        size_t endB = placed->allocInfo.offset + placed->allocInfo.size;

        auto overlaps = [](size_t startA, size_t endA, size_t startB, size_t endB) { return (startA < endB) && (startB < endA); };

        if (overlaps(start, end, placed->allocInfo.offset, endB)) {
          res.allocInfo.offset = roundToAlignment(endB, gpuAlloc.alignment);

          // if (res.allocInfo.offset + res.allocInfo.size > MB64) {
          //   ++res.allocInfo.alloc;
          //   res.allocInfo.offset = 0;
          // }
        } else {
          break; // Found a slot of it
        }
      }

      // Find out where to insert this resource in the placedByOffset vector, so that it remains sorted by offset.
      auto it = std::lower_bound(placedByOffset.begin(), placedByOffset.end(), &res, [](const ResourceInfo* a, const ResourceInfo* b) {
        return a->allocInfo.alloc < b->allocInfo.alloc ||
               (a->allocInfo.alloc == b->allocInfo.alloc && a->allocInfo.offset < b->allocInfo.offset);
      });

      placedByOffset.insert(it, &res);
    }

#ifndef NDEBUG
    for (const auto& [id, infoPtr] : aliasingInfos) {
      auto& info = *infoPtr;

      size_t absoluteOffset = info.allocInfo.alloc * MB64 + info.allocInfo.offset;

      std::string combinedName = info.name;
      if (combinedPhysicalResourceNames.contains(id)) {
        auto& combinedNames = combinedPhysicalResourceNames[id];
        if (!combinedNames.empty())
          fmt::format_to(std::back_inserter(combinedName), " + {}", fmt::join(combinedNames, " + "));
      }

      graph->aliasMap.items.push_back({info.name, std::move(combinedName), info.lifetime.firstUsedPass(), info.lifetime.lastUsedPass(),
                                       absoluteOffset, info.allocInfo.size});
      graph->aliasMap.totalSize = std::max(graph->aliasMap.totalSize, absoluteOffset + info.allocInfo.size);
    }
#endif
  }

  void RenderGraphBuilder::buildResources() {
    auto& rhi = rhi::RHI::get();

    auto cmd = rhi.allocateGraphicsCommandBuffers(1)[0];

    auto& resources = graph->resources;

    auto& buffers = resources.buffers;
    auto& images = resources.images;
    auto& nameToBuffer = resources.nameToBuffer;
    auto& nameToImage = resources.nameToImage;
    auto& swapchainRelativeImages = resources.swapchainRelativeImages;
    auto& resolutionRelativeImages = resources.resolutionRelativeImages;
    auto& imageHistory = resources.imageHasHistory;

    Vec<Vec<size_t>> aliasedIndices;
    Vec<Vec<std::variant<rhi::BufferCreateInfo, rhi::ImageCreateInfo>>> aliasedResourceInfos;

    std::vector<std::string> names{};
    names.reserve(physicalResourceInfos.size());

    for (const auto& [idx, res] : physicalResourceInfos | std::views::enumerate) {
      if (res.isBufferLike()) {
        if (res.allocInfo.alloc == ~0ull) {
          auto result = rhi::Buffer::create({res.bufferInfo.size, res.bufferInfo.usage, res.bufferInfo.type, res.name.c_str()});
          KT_REQUIRE(result.isOk(), "Failed to create buffer for resource '{}': {}", res.name, result.error());
          auto& buf = result.value();
          buffers.push_back(std::move(buf));
        } else {
          if (aliasedIndices.size() <= res.allocInfo.alloc) {
            aliasedIndices.resize(res.allocInfo.alloc + 1);
            aliasedResourceInfos.resize(res.allocInfo.alloc + 1);
          }

          aliasedIndices[res.allocInfo.alloc].push_back(buffers.size());
          buffers.push_back(rhi::Buffer{}); // Dummy to be filled in later with the aliased buffer.
          aliasedResourceInfos[res.allocInfo.alloc].push_back(rhi::BufferCreateInfo{
              res.allocInfo.size, res.bufferInfo.usage, res.bufferInfo.type, res.name.c_str(), {}, res.allocInfo.offset});
        }
        if (!nameToBuffer.contains(res.name)) // Mapped buffers share a name, we want the index to point to the first one, not the last
          nameToBuffer[res.name] = buffers.size() - 1;

        resources.bufferStrideMap[buffers.size() - 1] = res.bufferInfo.stride;

        if (combinedPhysicalResourceNames.contains(PhysResourceId(static_cast<size_t>(idx)))) {
          auto& combinedNames = combinedPhysicalResourceNames[PhysResourceId(static_cast<size_t>(idx))];
          for (const auto& combinedName : combinedNames) {
            if (!nameToBuffer.contains(combinedName))
              nameToBuffer[combinedName] = buffers.size() - 1;
          }
        }
        KT_TRACE("Created buffer {} in slot {}", res.name, buffers.size() - 1);
      } else {
        auto name = res.name;
        // Images with history have the first as true and the second as false.
        if (physicalImageHasHistory[static_cast<size_t>(idx)]) {
          name += "[0]";
        } else if (idx > 0 && physicalImageHasHistory[static_cast<size_t>(idx) - 1]) {
          name += "[1]";
        }

        if (res.allocInfo.alloc == ~0ull) {
          auto result = rhi::Image::create({
              rhi::ImageDim::e2D,
              res.format,
              res.size,
              res.imageUsage,
              res.mipLevels,
              res.layers,
              name.c_str(),
          });
          KT_REQUIRE(result.isOk(), "Failed to create image for resource '{}': {}", res.name, result.error());
          auto& img = result.value();
          images.push_back(std::move(img));
        } else {
          if (aliasedIndices.size() <= res.allocInfo.alloc) {
            aliasedIndices.resize(res.allocInfo.alloc + 1);
            aliasedResourceInfos.resize(res.allocInfo.alloc + 1);
          }

          names.push_back(std::move(name));

          aliasedIndices[res.allocInfo.alloc].push_back(images.size());
          images.push_back(rhi::Image{}); // Dummy to be filled in later with the aliased image.
          aliasedResourceInfos[res.allocInfo.alloc].push_back(rhi::ImageCreateInfo{
              rhi::ImageDim::e2D,
              res.format,
              res.size,
              res.imageUsage,
              res.mipLevels,
              res.layers,
              names.back().c_str(),
              {},
              res.allocInfo.offset,
          });
        }

        if (idx > 0 &&
            physicalImageHasHistory[static_cast<size_t>(idx - 1)]) { // History images can't be aliased, so we're safe to directly access.
          imageHistory.push_back(true);

          if (res.imageUsage.has(rhi::ImageUsage::RenderTarget)) {
            cmd.barrier({
                .image = images.back(),
                .srcStage = rhi::PipelineStageFlags::TopOfPipe,
                .srcAccess = rhi::AccessFlags::None,
                .dstStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
                .dstAccess = rhi::AccessFlags::ShaderSampledRead,
                .oldLayout = rhi::ImageLayout::Undefined,
                .newLayout = rhi::ImageLayout::RenderTarget,
                .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
            });
            cmd.clearColorImage(images.back(), {0, 0, 0, 1});
            cmd.barrier({
                .image = images.back(),
                .srcStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
                .srcAccess = rhi::AccessFlags::ColorAttachmentWrite,
                .dstStage = rhi::PipelineStageFlags::FragmentShader | rhi::PipelineStageFlags::ComputeShader,
                .dstAccess = rhi::AccessFlags::ShaderSampledRead,
                .oldLayout = rhi::ImageLayout::RenderTarget,
                .newLayout = rhi::ImageLayout::ShaderReadOnly,
            });
          } else if (res.imageUsage.has(rhi::ImageUsage::DepthStencil)) {
            cmd.barrier({
                .image = images.back(),
                .srcStage = rhi::PipelineStageFlags::TopOfPipe,
                .srcAccess = rhi::AccessFlags::None,
                .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
                .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
                .oldLayout = rhi::ImageLayout::Undefined,
                .newLayout = rhi::ImageLayout::DepthStencilTarget,
                .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
            });
            cmd.clearDepthStencilImage(images.back(), 1.0f, 0);
            cmd.barrier({
                .image = images.back(),
                .srcStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
                .srcAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
                .dstStage = rhi::PipelineStageFlags::FragmentShader | rhi::PipelineStageFlags::ComputeShader,
                .dstAccess = rhi::AccessFlags::ShaderSampledRead,
                .oldLayout = rhi::ImageLayout::DepthStencilTarget,
                .newLayout = rhi::ImageLayout::ShaderReadOnly,
            });
          }
        } else {
          imageHistory.push_back(false);
        }

        if (!nameToImage.contains(res.name))
          nameToImage[res.name] = images.size() - 1;

        if (combinedPhysicalResourceNames.contains(PhysResourceId(static_cast<size_t>(idx)))) {
          const auto& combinedNames = combinedPhysicalResourceNames[PhysResourceId(static_cast<size_t>(idx))];
          for (const auto& combinedName : combinedNames) {
            if (!nameToImage.contains(combinedName))
              nameToImage[combinedName] = images.size() - 1;
          }
        }

        KT_TRACE("Created image {} in slot {}", res.name, images.size() - 1);
        switch (res.sizeType) {
        case AttachmentSize::SwapchainRelative:
          swapchainRelativeImages.push_back({.index = images.size() - 1, .ratio = res.ratioSize});
          break;
        case AttachmentSize::ResolutionRelative:
          resolutionRelativeImages.push_back({.index = images.size() - 1, .ratio = res.ratioSize});
          break;
        case AttachmentSize::Absolute:
          break;
        }
      }
    }

    cmd.end();

    graph->waitFor(rhi.submitGraphicsCmd(cmd));

    for (size_t i = 0; i < aliasedResourceInfos.size(); ++i) {
      if (aliasedResourceInfos[i].empty())
        continue;

      auto result = rhi.createAliasedResources(aliasedResourceInfos[i]);
      if (!result) {
        KT_ABORT("Failed to create aliased resources: {}",
                 std::visit([](const auto& err) { return fmt::format("{}", err); }, result.error()));
      }
      auto& createdResources = result.value();

      for (size_t j = 0; j < createdResources.size(); ++j) {
        if (std::holds_alternative<rhi::Buffer>(createdResources[j])) {
          buffers[aliasedIndices[i][j]] = std::move(std::get<rhi::Buffer>(createdResources[j]));
        } else if (std::holds_alternative<rhi::Image>(createdResources[j])) {
          images[aliasedIndices[i][j]] = std::move(std::get<rhi::Image>(createdResources[j]));
        }
      }
    }
  }
} // namespace kt