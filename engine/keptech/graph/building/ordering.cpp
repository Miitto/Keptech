#include "builder.hpp"
#include "keptech/core/kt-logger.hpp"

#include <ranges>

namespace kt {
  Vec<RenderPass*> RenderGraphBuilder::cullPasses() {
    Vec<RenderPass*> passStack;
    passStack.reserve(graph->passes.size());

    passDependencies.clear();
    passDependencies.resize(graph->passes.size());

    auto& backbuffer = *graph->virtualResources[graph->resourceNameToId.find(graph->backbufferSource)->second];

    for (auto& pass : backbuffer.getWritePasses()) {
      passStack.push_back(graph->passes[pass].get());
    }

    auto tmp = passStack;
    for (auto pass : tmp) {
      traverseDependencies(*pass, passStack, 0);
    }

    std::ranges::reverse(passStack);

    std::unordered_set<PassId> seen;
    seen.reserve(passStack.size());

    passStack.retain([&](RenderPass* pass) {
      if (seen.contains(pass->getId())) {
        return false;
      }
      seen.insert(pass->getId());
      return true;
    });

    for (const auto& [idx, pass] : passStack | std::views::enumerate) {
      pass->setIndex(static_cast<size_t>(idx));
    }

    std::sort(graph->passes.begin(), graph->passes.end(),
              [](const std::unique_ptr<RenderPass>& a, const std::unique_ptr<RenderPass>& b) { return a->getIndex() < b->getIndex(); });

    graph->activePassCount = passStack.size();

    return passStack;
  }

  void RenderGraphBuilder::traverseDependencies(const RenderPass& pass, Vec<RenderPass*>& passStack, size_t stackCount) {
    if (pass.getDepthStencilInput()) {
      dependPassesRecursive(pass, passStack, pass.getDepthStencilInput()->getWritePasses(), stackCount, false, true);
    }

    for (auto* input : pass.getColorInputs()) {
      if (input)
        dependPassesRecursive(pass, passStack, input->getWritePasses(), stackCount, false, false);
    }

    for (auto* input : pass.getBlitInputs()) {
      if (input)
        dependPassesRecursive(pass, passStack, input->getWritePasses(), stackCount, false, false);
    }

    for (auto& input : pass.getGenericTextureInputs()) {
      auto gennedIt = std::find(pass.getGeneratedImages().begin(), pass.getGeneratedImages().end(), input.texture);

      dependPassesRecursive(pass, passStack, input.texture->getWritePasses(), stackCount, false,
                            // If we generated this texture, ignore self as it will be written to by the pass itself.
                            gennedIt != pass.getGeneratedImages().end());
    }

    for (auto* input : pass.getStorageImageInputs()) {
      if (input) {
        dependPassesRecursive(pass, passStack, input->getWritePasses(), stackCount, true, false);
        dependPassesRecursive(pass, passStack, input->getReadPasses(), stackCount, true, true);
      }
    }

    for (auto* input : pass.getStorageInputs()) {
      if (input) {
        dependPassesRecursive(pass, passStack, input->getWritePasses(), stackCount, true, false);
        dependPassesRecursive(pass, passStack, input->getReadPasses(), stackCount, true, true);
      }
    }

    for (auto& input : pass.getGenericBufferInputs()) {
      auto mappedIt = std::find(pass.getMappedBuffers().begin(), pass.getMappedBuffers().end(), input.buffer);
      auto gennedIt = std::find(pass.getGeneratedBuffers().begin(), pass.getGeneratedBuffers().end(), input.buffer);
      dependPassesRecursive(
          pass, passStack, input.buffer->getWritePasses(), stackCount, true,
          mappedIt != pass.getMappedBuffers().end() ||
              gennedIt != pass.getGeneratedBuffers()
                              .end()); // Ignore self if this buffer is mapped or generated, as it will be written to by the pass itself.
    }

    dependPassesRecursive(pass, passStack, pass.getProxyPasses(), stackCount, true, false);
  }

  void RenderGraphBuilder::dependPassesRecursive(const RenderPass& self, Vec<RenderPass*>& passStack,
                                                 const std::unordered_set<PassId>& writtenPasses, size_t stackCount, bool noCheck,
                                                 bool ignoreSelf) {
    KT_REQUIRE(noCheck || !writtenPasses.empty(), "Pass '{}': No passes found that write to an input resource", self.getName());

    KT_REQUIRE(stackCount <= graph->passes.size(), "Pass '{}': Circular dependency detected in render graph", self.getName());

    for (auto& pass : writtenPasses)
      if (pass != self.getId())
        passDependencies[self.getId()].insert(pass);

    ++stackCount;

    for (auto& pass : writtenPasses) {
      if (ignoreSelf && pass == self.getId())
        continue;
      else
        KT_REQUIRE(pass != self.getId(), "Pass '{}' depends on itself", self.getName());

      passStack.push_back(graph->passes[pass].get());
      auto& depPass = *graph->passes[pass];
      traverseDependencies(depPass, passStack, stackCount);
    }
  }

  void RenderGraphBuilder::reorderPasses(Vec<RenderPass*> passStack) {
    if (graph->passes.size() <= 2)
      return;

    Vec<RenderPass*> unscheduled;
    unscheduled.reserve(passStack.size());
    std::swap(passStack, unscheduled);

    const auto& schedule = [&](size_t i) {
      passStack.push_back(unscheduled[i]);
      std::move(unscheduled.begin() + static_cast<Vec<RenderPass*>::iterator::difference_type>(i) + 1, unscheduled.end(),
                unscheduled.begin() + static_cast<Vec<RenderPass*>::iterator::difference_type>(i));
      unscheduled.pop_back();
    };

    schedule(PassId(0));

    while (!unscheduled.empty()) {
      size_t best = ~0u;

      struct Score {
        /// Number of scheduled passes between the current pass and the first scheduled pass that depends on it.
        size_t overlap = 0;
        size_t barriersCombined = 0;
        size_t barriersNeeded = ~0u;
        bool isOpTypeSwitch = true;
        bool isQueueSwitch = true;

        bool isBetterThan(const Score& other, const RenderGraphSettings& s) const {
          // Highest priority is not to queue switch, as this would start a new group with a new command buffer.
          if (isQueueSwitch != other.isQueueSwitch) {
            return !isQueueSwitch;
          }
          // If Nvidia, next priority is to not switch op type, as Nvidia has a penalty for switching between graphics and compute.
          if (s.optimizeForVendor == OptimizeForVendor::Nvidia && isOpTypeSwitch != other.isOpTypeSwitch) {
            return !isOpTypeSwitch;
          }

          if (barriersCombined != other.barriersCombined) {
            return barriersCombined > other.barriersCombined;
          }

          if (barriersNeeded != other.barriersNeeded) {
            return barriersNeeded < other.barriersNeeded;
          }

          // If all else checks out, prefer maximum time between the current pass and the first scheduled pass that depends on it.
          return overlap > other.overlap;
        }
      };

      Score bestScore{};

      for (const auto& [idxL, pass] : unscheduled | std::views::enumerate) {
        size_t idx = static_cast<size_t>(idxL);

        bool possible = true;
        for (size_t j = 0; j < idx; ++j)
          if (dependsOnPass(pass->getId(), unscheduled[j]->getId())) {
            possible = false;
            break;
          }

        if (!possible)
          continue;

        Score score{};

        for (auto& candidate : passStack | std::views::reverse) {
          if (dependsOnPass(pass->getId(), candidate->getId()))
            break;

          ++score.overlap;
        }

        auto& lastScheduled = passStack.back();
        score.isOpTypeSwitch = (pass->getQueue() != lastScheduled->getQueue());
        auto combined = (pass->getQueue() | lastScheduled->getQueue());
        score.isQueueSwitch = combined.has(QueueType::AsyncCompute) && combined.intersects(QueueType::Graphics | QueueType::Compute);

        for (auto& invalid : pass->requirements.invalidate) {
          // Walk forward through the scheduled passes to see if any of them would need a barrier for this resource.
          for (auto& scheduled : passStack | std::views::reverse) {
            auto& reqs = scheduled->requirements;
            // If the first time we find it, we write to it - need a barrier.
            for (auto& flush : reqs.flush) {
              if (flush.resourceId == invalid.resourceId) {
                ++score.barriersNeeded;
                break;
              }
            }

            // If the first time we find it, we read from it - no new barrier needed. It will be combined with the previous one.
            for (auto& invalid2 : scheduled->requirements.invalidate) {
              if (invalid2.resourceId == invalid.resourceId) {
                ++score.barriersCombined;
                break;
              }
            }
          }
        }

        score.barriersNeeded += pass->requirements.flush.size();

        if (bestScore.isBetterThan(score, graph->settings))
          continue;

        best = idx;
        bestScore = score;
      }

      KT_REQUIRE(best != ~0u, "Render graph has a circular dependency. Could not find a pass to schedule next.");

      schedule(best);
    }

    for (const auto& [idx, pass] : passStack | std::views::enumerate) {
      pass->setIndex(static_cast<size_t>(idx));
    }

    std::sort(graph->passes.begin(), graph->passes.end(),
              [](const std::unique_ptr<RenderPass>& a, const std::unique_ptr<RenderPass>& b) { return a->getIndex() < b->getIndex(); });

    // We use the ID to index into the pass array. Index will be ~0u for unscheduled passes, so we need to update the IDs to match the new
    // order.
    for (const auto& [idx, pass] : graph->passes | std::views::enumerate) {
      pass->id = PassId(static_cast<size_t>(idx));
    }
  }
} // namespace kt