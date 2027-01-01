#include "builder.hpp"

#include "../graph.hpp"
#include "keptech/core/kt-logger.hpp"
#ifdef KT_VULKAN
#include "keptech/rhi/helpers/formatting.hpp"
#endif
#include "../renderResources.hpp"
#include <spdlog/fmt/bundled/ranges.h>
#include <vector>

namespace kt {
  bool RenderGraph::hasBufferResource(const std::string& name) const {
    return resourceNameToId.contains(name) && virtualResources[resourceNameToId.at(name)]->getType() == RenderResource::Type::Buffer;
  }

  bool RenderGraph::hasTextureResource(const std::string& name) const {
    return resourceNameToId.contains(name) && virtualResources[resourceNameToId.at(name)]->getType() == RenderResource::Type::Texture;
  }

  RenderTextureResource& RenderGraph::getTextureResource(const std::string& name) {
    auto it = resourceNameToId.find(name);
    if (it != resourceNameToId.end()) {
      KT_ASSERT(virtualResources[it->second]->getType() == RenderResource::Type::Texture, "Resource with name '{}' is not a texture", name);
      return static_cast<RenderTextureResource&>(*virtualResources[it->second]); // NOLINT
    }

    ResourceId id{virtualResources.size()};
    auto res = std::make_unique<RenderTextureResource>(id);
    res->setName(name);
    virtualResources.push_back(std::move(res));
    resourceNameToId[name] = id;

    return static_cast<RenderTextureResource&>(*virtualResources.back()); // NOLINT
  }

  RenderBufferResource& RenderGraph::getBufferResource(const std::string& name) {
    auto it = resourceNameToId.find(name);
    if (it != resourceNameToId.end()) {
      KT_ASSERT(virtualResources[it->second]->getType() == RenderResource::Type::Buffer, "Resource with name '{}' is not a buffer", name);
      return static_cast<RenderBufferResource&>(*virtualResources[it->second]); // NOLINT
    }

    ResourceId id{virtualResources.size()};
    auto res = std::make_unique<RenderBufferResource>(id);
    res->setName(name);
    virtualResources.push_back(std::move(res));
    resourceNameToId[name] = id;

    return static_cast<RenderBufferResource&>(*virtualResources.back()); // NOLINT
  }

  RenderPass& RenderGraph::addPass(const std::string& name, QueueType queueType) {
    KT_TRACE("Adding pass '{}'", name);
    KT_ASSERT(!name.empty(), "Pass name cannot be empty");
    auto it = passNameToId.find(name);
    if (it != passNameToId.end()) {
      auto& pass = *passes[it->second];
      KT_REQUIRE(pass.getQueue() == queueType, "Pass '{}' already exists with a different queue type. Existing: {}, New: {}", name,
                 pass.getQueue(), queueType);
      return pass;
    }

    PassId id{passes.size()};
    auto pass = std::make_unique<RenderPass>(*this, id, queueType);
    pass->setName(name);
    passes.push_back(std::move(pass));
    passNameToId[name] = id;

    return *passes.back();
  }

  RenderPass* RenderGraph::findPass(const std::string& name) {
    auto it = passNameToId.find(name);
    if (it != passNameToId.end()) {
      return passes[it->second].get();
    }
    return nullptr;
  }

  bool RenderGraphBuilder::dependsOnPass(PassId dst, PassId src) {
    if (dst == src)
      return true;

    if (passDependencies[dst].contains(src)) {
      return true;
    }

    for (auto& dep : passDependencies[dst]) {
      if (dependsOnPass(dep, src)) {
        passDependencies[dst].emplace(src); // Cache the result for future queries
        return true;
      }
    }

    return false;
  }

  ResourceInfo RenderGraphBuilder::getResourceInfo(RenderTextureResource& resource) const {
    auto& info = resource.getAttachmentInfo();
    ResourceInfo resInfo{
        .name = resource.getName(),
        .format = info.format,
        .sizeType = info.sizeType,
        .ratioSize = info.size,
        .size = {static_cast<u32>(info.size.x), static_cast<u32>(info.size.y), 1},
        .layers = info.layers,
        .mipLevels = info.mipLevels,
        .samples = info.samples,
        .persistent = info.persistent,
        .queues = resource.getUsedQueues(),
        .imageUsage = resource.getImageUsage(),
        .lifetime = {},
    };

    if (resInfo.persistent) {
      resInfo.lifetime.blocked = true; // Persistent images should not get combined.
    }

    switch (info.sizeType) {
    case AttachmentSize::Absolute:
      resInfo.size.x = std::max(1u, static_cast<uint32_t>(info.size.x));
      resInfo.size.y = std::max(1u, static_cast<uint32_t>(info.size.y));
      resInfo.size.z = std::max(1u, static_cast<uint32_t>(info.size.z));
      break;
    case AttachmentSize::SwapchainRelative:
      resInfo.size.x = std::max(1u, static_cast<uint32_t>(std::ceil(info.size.x * static_cast<float>(graph->swapchainSize.x))));
      resInfo.size.y = std::max(1u, static_cast<uint32_t>(std::ceil(info.size.y * static_cast<float>(graph->swapchainSize.y))));
      resInfo.size.z = std::max(1u, static_cast<uint32_t>(info.size.z));
      break;
    case AttachmentSize::ResolutionRelative:
      resInfo.size.x = std::max(1u, static_cast<uint32_t>(std::ceil(info.size.x * static_cast<float>(graph->renderResolution.x))));
      resInfo.size.y = std::max(1u, static_cast<uint32_t>(std::ceil(info.size.y * static_cast<float>(graph->renderResolution.y))));
      resInfo.size.z = std::max(1u, static_cast<uint32_t>(info.size.z));
      break;
    };

    if (resInfo.format == rhi::ImageFormat::Undefined)
      resInfo.format = graph->swapchainFormat;

    const auto numLevels = [](uint32_t width, uint32_t height, uint32_t depth) {
      return static_cast<uint32_t>(std::floor(std::log2(std::max({width, height, depth})))) + 1;
    };

    resInfo.mipLevels =
        std::min(numLevels(resInfo.size.x, resInfo.size.y, resInfo.size.z), resInfo.mipLevels == 0 ? ~0u : resInfo.mipLevels);

    return resInfo;
  }

  ResourceInfo RenderGraphBuilder::getResourceInfo(RenderBufferResource& resource) const {
    auto& info = resource.getBufferInfo();
    ResourceInfo resInfo{
        .name = resource.getName(),
        .bufferInfo = info,
        .persistent = true, // TODO: Support transient buffers.
    };

    resInfo.lifetime.blocked = info.isHostAccessible() || resInfo.persistent; // Mapped and persistent buffers should not get combined.

    resInfo.bufferInfo.usage |= resource.getBufferUsage();

    return resInfo;
  }
} // namespace kt