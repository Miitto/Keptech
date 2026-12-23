#include "graph.hpp"
#include "building/builder.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/version.h"
#include "keptech/rhi/bufferCreateInfo.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/imageLayout.hpp"
#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/profile.hpp"
#include "keptech/rhi/rhi.hpp"
#include "keptech/scene.hpp"
#include "passInterface.hpp"
#include <imgui/imgui.h>
#include <vector>

#ifndef NDEBUG
#include <imgui/imgui_internal.h>
#endif

namespace kt {
  using namespace rhi;

  RenderGraph* RenderGraph::activeGraph = nullptr;

  void RenderGraph::execute(kt::Timestep dt) {
    KT_PROFILE_FUNCTION

    if (shouldRebuild) {
      build();
    }

    updateDescriptors();

    auto& rhi = RHI::get();

    uint8_t frameIndex = rhi.getFrameIndex();

    buffersToDrop[frameIndex].clear();

    components::Transform::recalcAllTransforms(Scene::active().getEcs());

    debugUi(dt);

    rhi.startFrame();

    {
      KT_PROFILE_SCOPE("RenderGraph::prepare");
      for (auto& pass : activePasses()) {
        pass->prepare();
      }
    }

    auto graphicsCmds = rhi.allocateGraphicsCommandBuffers(static_cast<uint32_t>(graphicsQueuePassCount) + 1);
    auto computeCmds = rhi.allocateComputeCommandBuffers(static_cast<uint32_t>(computeQueuePassCount));

    uint32_t graphicsCmdIndex = 0;
    uint32_t computeCmdIndex = 0;

    uint32_t passIdx = 0;

    Vec<GraphicsWaitValue> graphicsWaitValues{};
    Vec<ComputeWaitValue> computeWaitValues{};
    graphicsWaitValues.resize(passGroups.size());
    computeWaitValues.resize(passGroups.size());

    struct WaitValues {
      rhi::GraphicsWaitValue graphicsWaitValue;
      rhi::ComputeWaitValue computeWaitValue;
      rhi::CopyWaitValue copyWaitValue;
    } waitValues{.graphicsWaitValue = graphicsWaitValue, .computeWaitValue = computeWaitValue, .copyWaitValue = copyWaitValue};

    auto updateWaitValues = [&](const PassGroup& group) {
      if (group.waitFor == UINT64_MAX) {
        waitValues.graphicsWaitValue = graphicsWaitValue;
        waitValues.computeWaitValue = computeWaitValue;
      } else {
        waitValues.graphicsWaitValue = std::max(graphicsWaitValues[group.waitFor], graphicsWaitValue);
        waitValues.computeWaitValue = std::max(computeWaitValues[group.waitFor], computeWaitValue);
      }
      waitValues.copyWaitValue = std::max(copyWaitValue, copyWaitValue);

      graphicsWaitValue = 0;
      computeWaitValue = 0;
      copyWaitValue = 0;
    };

    for (const auto& [idxT, group] : passGroups | std::views::enumerate) {
      uint64_t idx = static_cast<uint64_t>(idxT);
      switch (group.queue) {
      case QueueType::Compute: // Compute has been compacted into the graphics queue, so this should never happen, but just to be safe.
      case QueueType::Graphics: {
        KT_PROFILE_SCOPE("RenderGraph::execute graphics pass group");
        auto& cmd = graphicsCmds[graphicsCmdIndex];
        cmd.label(fmt::format("RenderGraph Graphics Pass Group {}", idx));
        for (uint32_t i = 0; i < group.count; ++i) {
          KT_PROFILE_SCOPE("RenderGraph::execute graphics pass");
          auto& descriptorSet = passDescriptors[passIdx].sets[frameIndex];
          auto& pass = passes[passIdx++];
          auto evt = cmd.scopedEvent(fmt::format("RenderGraph Pass {}", pass->getName()), glm::u8vec3(255, 255, 255));
          runPassBarriers(cmd, pass->getBarriers().pre);
          uint2 framebufferSize = pass->getExtentSourceId() ? resources.images[pass->getExtentSourceId()].getExtent() : uint2{0, 0};
          pass->execute(cmd, descriptorSet, framebufferSize);
          runPassBarriers(cmd, pass->getBarriers().post);
        }

        cmd.end();

        updateWaitValues(group);
        graphicsWaitValues[idx] =
            group.waitFor == UINT64_MAX
                ? rhi.submitGraphicsCmd(cmd)
                : rhi.submitGraphicsCmd(cmd, waitValues.graphicsWaitValue, waitValues.computeWaitValue, waitValues.copyWaitValue);
        graphicsCmdIndex++;
      } break;
      case QueueType::AsyncCompute: {
        KT_PROFILE_SCOPE("RenderGraph::execute async compute pass group");
        auto& cmd = computeCmds[computeCmdIndex];
        cmd.label(fmt::format("RenderGraph Async Compute Pass Group {}", idx));
        for (uint32_t i = 0; i < group.count; ++i) {
          KT_PROFILE_SCOPE("RenderGraph::execute async compute pass");
          auto& descriptorSet = passDescriptors[passIdx].sets[frameIndex];
          auto& pass = passes[passIdx++];
          auto evt = cmd.scopedEvent(fmt::format("RenderGraph Pass {}", pass->getName()), glm::u8vec3(255, 255, 255));
          runPassBarriers(cmd, pass->getBarriers().pre);
          uint2 framebufferSize = pass->getExtentSourceId() ? resources.images[pass->getExtentSourceId()].getExtent() : uint2{0, 0};
          pass->execute(cmd, descriptorSet, framebufferSize);
          runPassBarriers(cmd, pass->getBarriers().post);
        }
        cmd.end();
        updateWaitValues(group);
        computeWaitValues[idx] = group.waitFor == ~0u ? rhi.submitComputeCmd(cmd)
                                                      : rhi.submitComputeCmd(cmd, waitValues.graphicsWaitValue, waitValues.computeWaitValue,
                                                                             waitValues.copyWaitValue);
        computeCmdIndex++;

      } break;
      case QueueType::Cpu: {
        passIdx += group.count; // CPU passes don't have any execute work, so just skip them.
      } break;
      }
    }

    auto& cmd = graphicsCmds.back();
    auto& backSource = getBackbufferImage();
    auto swp = rhi.getSwapchainImage();

    cmd.barrier(rhi::CommandBuffer::ImageBarrier{
        .image = swp,
        .srcStage = rhi::PipelineStageFlags::TopOfPipe,
        .srcAccess = rhi::AccessFlags::None,
        .dstStage = rhi::PipelineStageFlags::BlitWrite,
        .dstAccess = rhi::AccessFlags::BlitDstWrite,
        .oldLayout = rhi::ImageLayout::Undefined,
        .newLayout = rhi::ImageLayout::BlitDst,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });

    cmd.blitImage(backSource, swp);

    cmd.barrier(rhi::CommandBuffer::ImageBarrier{
        .image = swp,
        .srcStage = rhi::PipelineStageFlags::BlitWrite,
        .srcAccess = rhi::AccessFlags::BlitDstWrite,
        .dstStage = rhi::PipelineStageFlags::ColorAttachmentOutput,
        .dstAccess = rhi::AccessFlags::ColorAttachmentWrite,
        .oldLayout = rhi::ImageLayout::BlitDst,
        .newLayout = rhi::ImageLayout::RenderTarget,
        .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
    });

    rhi.endFrame(cmd);

    historyFrame ^= 1;
  }

  void RenderGraph::debugUi(kt::Timestep dt) {
    KT_PROFILE_FUNCTION

    auto& rhi = RHI::get();

    auto camera = Scene::active().getActiveCamera();
    static bool showAliasGraph = false;

    if (ImGui::Begin("Debug View")) {
#ifndef NDEBUG
      if (settings.flags.has(kt::RenderGraphSettingsFlags::DontAliasResources))
        ImGui::BeginDisabled();

      if (ImGui::Button("Alias Graph")) {
        showAliasGraph = !showAliasGraph;
      }

      if (settings.flags.has(kt::RenderGraphSettingsFlags::DontAliasResources)) {
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
          ImGui::SetTooltip("Resource aliasing is disabled in the render graph settings, so the alias graph is not available.");
        }
        ImGui::EndDisabled();
      }
#endif

      ImGui::BeginTabBar("#DebugViewTabs");

      if (ImGui::BeginTabItem("Stats")) {
        if (camera.isValid()) {

          auto& camT = camera.getComponents<components::Transform>();
          auto camPos = camT.getGlobal()[3];

          ImGui::Text("Camera Position: %.2f, %.2f, %.2f", static_cast<double>(camPos.x), static_cast<double>(camPos.y),
                      static_cast<double>(camPos.z));
        }

        static uint32_t framesPer = 0;
        static float timeAcc = 0.f;

        ++framesPer;
        timeAcc += dt;

        static float fps = 0.f;
        static float avgDt = 0.f;

        if (timeAcc > 500.f) {
          avgDt = timeAcc / static_cast<float>(framesPer);
          fps = static_cast<float>(framesPer) * (1000.f / timeAcc);
          framesPer = 0;
          timeAcc = 0.f;
        }

#ifndef KT_DISABLE_STATS
        auto& stats = RHI::get().getStats();
        ImGui::SeparatorText("Stats");
        ImGui::Text("%.2fms %.0ffps (%.2fms this frame)", static_cast<double>(avgDt), static_cast<double>(fps), static_cast<double>(dt));
        ImGui::Text("Pipeline Switches: %llu", stats.pipelineSwitches);
        ImGui::Text("Draw Calls: %llu", stats.drawCalls);
        ImGui::Text("Dispatch Calls: %llu", stats.dispatchCalls);
        ImGui::Text("Render Passes: %llu", stats.renderPasses);
        ImGui::NewLine();

#define KB(x) (static_cast<double>(x) / 1024.0)
#define MB(x) (static_cast<double>(x) / (1024.0 * 1024.0))
#define GB(x) (static_cast<double>(x) / (1024.0 * 1024.0 * 1024.0))

#define FORMAT_MEM(_TEXT, _NUM, _MEM)                                                                                                      \
  if ((_MEM) > 1024ull * 1024ull * 1024ull) {                                                                                              \
    ImGui::Text(_TEXT ": %llu (%.2f GB)", _NUM, static_cast<double>(_MEM) / (1024.0 * 1024.0 * 1024.0));                                   \
  } else if ((_MEM) > 1024ull * 1024ull) {                                                                                                 \
    ImGui::Text(_TEXT ": %llu (%.2f MB)", _NUM, static_cast<double>(_MEM) / (1024.0 * 1024.0));                                            \
  } else {                                                                                                                                 \
    ImGui::Text(_TEXT ": %llu (%.2f KB)", _NUM, static_cast<double>(_MEM) / (1024.0));                                                     \
  }

        FORMAT_MEM("User Buffers", stats.userBufferCount, stats.userBufferMemUsage);
        FORMAT_MEM("User Images", stats.userImageCount, stats.userImageMemUsage);
        FORMAT_MEM("Engine Buffers", stats.engineBufferCount, stats.engineBufferMemUsage);
        FORMAT_MEM("Engine Images", stats.engineImageCount, stats.engineImageMemUsage);

        static bool showTextures = false;
        ImGui::Checkbox("Show Textures", &showTextures);

        if (showTextures) {
          ImGui::SeparatorText("Loaded Textures");
          size_t total = 0;
          for (const auto& img : rhi.getTextures()) {
            size_t size = img.getSizeInBytes();
            total += size;
            if (size > 1024ull * 1024ull * 1024ull) {
              ImGui::Text("%s: %.2f GB", img.getName().c_str(), static_cast<double>(size) / (1024.0 * 1024.0 * 1024.0));
            } else if ((size) > 1024ull * 1024ull) {
              ImGui::Text("%s: %.2f MB", img.getName().c_str(), static_cast<double>(size) / (1024.0 * 1024.0));
            } else {
              ImGui::Text("%s: %.2f KB", img.getName().c_str(), static_cast<double>(size) / (1024.0));
            }
          }

          ImGui::SeparatorText("Total Texture Memory");
          if (total > 1024ull * 1024ull * 1024ull) {
            ImGui::Text("Total Texture Memory: %.2f GB", static_cast<double>(total) / (1024.0 * 1024.0 * 1024.0));
          } else if ((total) > 1024ull * 1024ull) {
            ImGui::Text("Total Texture Memory: %.2f MB", static_cast<double>(total) / (1024.0 * 1024.0));
          } else {
            ImGui::Text("Total Texture Memory: %.2f KB", static_cast<double>(total) / (1024.0));
          }
        }
#endif
        ImGui::EndTabItem();
      }

      if (ImGui::BeginTabItem("Passes")) {
        for (const auto& pass : passes) {
          if (pass->hasDebugUi()) {
            ImGui::SeparatorText(pass->getName().c_str());
            pass->debugUi();
          }
        }
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    ImGui::End();

    constexpr const char* ktInfo = "KepTech v" KT_VERSION_STRING " (" KT_RHI_STRING ")";

    auto viewportSize = ImGui::GetMainViewport()->Size;
    // Needs to be always because of window resize
    ImGui::SetNextWindowPos({viewportSize.x, .0f}, ImGuiCond_None, {1.0f, 0.f});
    ImGui::SetNextWindowBgAlpha(0.f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {2.f, 2.f});

    ImGui::Begin("KepTech Info", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav);
    ImGui::TextUnformatted(ktInfo);
    ImGui::End();
    ImGui::PopStyleVar(2);

#ifndef NDEBUG
    if (showAliasGraph) {
      auto getResourceColor = [](const std::string& name) -> ImU32 {
        std::hash<std::string> hasher;
        size_t hash = hasher(name);
        uint8_t r = static_cast<uint8_t>((hash & 0xFF0000) >> 16);
        uint8_t g = static_cast<uint8_t>((hash & 0x00FF00) >> 8);
        uint8_t b = static_cast<uint8_t>(hash & 0x0000FF);
        return IM_COL32(r, g, b, 255);
      };

      ImVec2 aliasGraphSize = ImVec2(viewportSize.x * 0.8f, viewportSize.y * 0.8f);
      ImGui::SetNextWindowSize(aliasGraphSize, ImGuiCond_Always);

      if (ImGui::Begin("Alias Graph", &showAliasGraph,
                       ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav)) {
        float textHeight = ImGui::GetTextLineHeight();
        float axisLabelHeight = textHeight + 10.f;

        // Get the available size of the window
        ImVec2 availableSize = ImGui::GetContentRegionAvail();

        availableSize.y -= axisLabelHeight; // Reserve space for axis labels

        ImVec2 windowPos = ImGui::GetWindowPos();
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        ImGui::SetItemKeyOwner(ImGuiKey_MouseRight);

        auto& drawList = *ImGui::GetWindowDrawList();

        static float zoom = 1.f;
        static ImVec2 pan{};

        if (ImGui::IsWindowHovered()) {
          float wheel = ImGui::GetIO().MouseWheel;
          if (wheel != 0.f) {
            zoom += wheel * 0.1f;
            zoom = std::clamp(zoom, 0.1f, 5.f);
          }

          if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
            ImVec2 dragDelta = ImGui::GetIO().MouseDelta;
            pan.x += dragDelta.x;
            pan.y += dragDelta.y;
          }
        }

        float xScaleFactor = availableSize.x / static_cast<float>(activePassCount + 1) * zoom;
        float yScaleFactor = static_cast<float>(availableSize.y) / static_cast<float>(aliasMap.totalSize) * zoom;

        ImVec2 halfAvailableSize = ImVec2(availableSize.x * 0.5f, availableSize.y * 0.5f);

        pan.x = std::clamp(pan.x, -halfAvailableSize.x, halfAvailableSize.x);
        pan.y = std::clamp(pan.y, -halfAvailableSize.y, halfAvailableSize.y);

        // Adjust the pan so that we zoom into the center of the window, not the top left corner of the graph.
        ImVec2 panOffset = ImVec2((availableSize.x - availableSize.x * zoom) * 0.5f, (availableSize.y - availableSize.y * zoom) * 0.5f);

        ImVec2 graphTopLeft{
            windowPos.x + pan.x,
            windowPos.y + pan.y + axisLabelHeight * 2.f,
        };

        ImVec2 offset = ImVec2(graphTopLeft.x + panOffset.x, graphTopLeft.y + panOffset.y);

        static Vec<float> passSizes;
        passSizes.resize(activePassCount + 1);

        for (size_t passIndex = 0; passIndex < activePassCount; ++passIndex) {
          passSizes[passIndex] = std::max(ImGui::CalcTextSize(passes[passIndex]->getName().c_str()).x + 10.f, xScaleFactor * zoom);
        }

        passSizes[activePassCount] = std::max(ImGui::CalcTextSize("Present").x + 10.f, xScaleFactor * zoom); // For the present pass

        for (const auto& item : aliasMap.items) {
          auto textWidth = ImGui::CalcTextSize(item.name.c_str()).x + 10.f;

          float currentSize = 0;
          for (size_t passIndex = item.lifetimeStart; passIndex <= item.lifetimeEnd; ++passIndex) {
            currentSize += passSizes[passIndex];
          }

          if (currentSize < textWidth) {
            float extraSize = textWidth - currentSize;
            float extraPerPass = extraSize / static_cast<float>(item.lifetimeEnd - item.lifetimeStart + 1);
            for (size_t passIndex = item.lifetimeStart; passIndex <= item.lifetimeEnd; ++passIndex) {
              passSizes[passIndex] += extraPerPass;
            }
          }
        }

        struct PassCoords {
          float start;
          float end;
        };

        static Vec<PassCoords> passCoords;
        passCoords.resize(activePassCount + 1);

        for (size_t passIndex = 0; passIndex < activePassCount + 1; ++passIndex) {
          passCoords[passIndex].start = (passIndex == 0 ? offset.x : passCoords[passIndex - 1].end);
          passCoords[passIndex].end = passCoords[passIndex].start + passSizes[passIndex];
        }

        for (const auto& item : aliasMap.items) {
          float yPos = static_cast<float>(item.offset) * yScaleFactor + offset.y;
          float yPosEnd = static_cast<float>(item.offset + item.size) * yScaleFactor + offset.y;

          ImVec2 rectMin(passCoords[item.lifetimeStart].start, yPos);
          ImVec2 rectMax(passCoords[item.lifetimeEnd].end, yPosEnd);

          drawList.AddRectFilled(rectMin, rectMax, getResourceColor(item.name));
        }

        for (size_t passIndex = 0; passIndex < activePassCount; ++passIndex) {
          float xPos = passCoords[passIndex].start;

          drawList.AddLine(ImVec2(xPos, offset.y), ImVec2(xPos, static_cast<float>(aliasMap.totalSize) * yScaleFactor + offset.y),
                           IM_COL32(100, 100, 100, 255));
          drawList.AddText(ImVec2(xPos + 5.f, offset.y - (textHeight + 10.f)), IM_COL32(255, 255, 255, 255),
                           passes[passIndex]->getName().c_str());
        }

        float xPos = passCoords[activePassCount].start;
        drawList.AddLine(ImVec2(xPos, offset.y), ImVec2(xPos, static_cast<float>(aliasMap.totalSize) * yScaleFactor + offset.y),
                         IM_COL32(100, 100, 100, 255));
        drawList.AddText(ImVec2(xPos + 5.f, offset.y - (textHeight + 10.f)), IM_COL32(255, 255, 255, 255), "Present");

        for (const auto& item : aliasMap.items) {
          float yPos = static_cast<float>(item.offset) * yScaleFactor + offset.y;
          float yPosEnd = static_cast<float>(item.offset + item.size) * yScaleFactor + offset.y;

          ImVec2 rectMin(passCoords[item.lifetimeStart].start, yPos);
          ImVec2 rectMax(passCoords[item.lifetimeEnd].end, yPosEnd);

          drawList.AddRect(rectMin, rectMax,
                           IM_COL32(0, 0, 0, 255)); // In case that even with the hashed fill color, neighboring rectangles are too similar,
                                                    // we add a black border to make it more clear.
          drawList.AddText(ImVec2(rectMin.x + 5.f, rectMin.y + textHeight), IM_COL32(255, 255, 255, 255), item.name.c_str());
        }
      }
      ImGui::End();
    }
#endif
  }

  void RenderGraph::destroy() {
    KT_DEBUG("Destroying RenderGraph");
    auto& renderer = RHI::get();

    renderer.waitIdle();

    for (auto& pass : passes) {
      pass->shutdown();
    }

    // Just incase the passes have enqueued work on the device that needs to be completed before destroying resources.
    renderer.waitIdle();

#ifdef KT_VULKAN
    for (auto& d : passDescriptors) {
      vkDestroyDescriptorSetLayout(m.vkcore.device, d.layout, nullptr);
    }
    vkDestroyDescriptorPool(m.vkcore.device, descriptorPool, nullptr);
#endif

    for (auto& img : resources.images)
      img.destroy();
    for (auto& buf : resources.buffers)
      buf.destroy();
  }

  void RenderGraph::build() {
    KT_PROFILE_FUNCTION

    RenderGraphBuilder builder{*this};

    builder.build();

#ifndef NDEBUG
    log();
#endif

    shouldRebuild = false;
  }

  void RenderGraph::log() const {
    KT_DEBUG("Render Graph Log:");
    KT_DEBUG("  Passes (Used/Total): {}/{}", activePassCount, passes.size());
    KT_DEBUG("  Resources (Phys/Virtual): {}/{}", resources.images.size() + resources.buffers.size(), virtualResources.size());
    KT_DEBUG("  Backbuffer Source: {}", backbufferSource);
    KT_DEBUG("");
    KT_DEBUG("  Pass Execution Order:");
    KT_DEBUG("    Idx: Name (Id)");
    for (const auto& [idx, passPtr] : activePasses() | std::views::enumerate) {
      const auto& pass = *passPtr;
      KT_DEBUG("    {}: {}", idx, pass.getName());
    }
    KT_DEBUG("");
  }

  [[nodiscard]] const Image& RenderGraph::getBackbufferImage() const {
    KT_REQUIRE(backbufferSourceIndex < resources.images.size(), "Backbuffer source index {} is out of bounds (size: {})",
               backbufferSourceIndex, resources.images.size());
    return resources.images[backbufferSourceIndex];
  }

  void RenderGraph::runPassBarriers(rhi::CommandBuffer& cmd, const Barriers& barriers) {
    Vec<CommandBuffer::ImageBarrier> imageBarriers;
    Vec<CommandBuffer::BufferBarrier> bufferBarriers;
    imageBarriers.reserve(barriers.image.size());
    bufferBarriers.reserve(barriers.buffer.size());

    for (const auto& barrier : barriers.image) {
      bool hasHistory = resources.imageHasHistory[barrier.resourceId];
      size_t hisIdxOffset = historyFrame;
      hisIdxOffset ^= barrier.history;
      hisIdxOffset *= static_cast<size_t>(hasHistory);
      auto& img = resources.images[barrier.resourceId + hisIdxOffset];
      auto b = barrier.barrier;
      b.image = img;
      imageBarriers.push_back(b);
    }

    // TODO: Buffer barriers

    cmd.barrier(imageBarriers, bufferBarriers);
  }

  void RenderGraph::updateDescriptors() {
    auto& rhi = RHI::get();
    auto frameIndex = rhi.getFrameIndex();

    Vec<Vec<rhi::DescriptorWriteInfo>> writes;
    writes.resize(passes.size());

    for (auto bufIdx : buffersToUpdate[frameIndex]) {
      auto& buf = resources.buffers[bufIdx];
      auto& usedInPass = resources.bufferUsedInPass[bufIdx];
      for (auto& used : usedInPass) {
        writes[used.passIndex].push_back(rhi::DescriptorWriteInfo{.binding = used.binding,
                                                                  .arrayIndex = 0,
                                                                  .type = used.descriptorType,
                                                                  .buffer = buf,
                                                                  .bufferInfo = {
                                                                      .offset = 0,
                                                                      .range = buf.size(),
                                                                      .stride = resources.bufferStrideMap[bufIdx],
                                                                  }});
      }
    }

    for (size_t passIdx = 0; passIdx < passes.size(); ++passIdx) {
      if (!writes[passIdx].empty()) {
        for (size_t frame = 0; frame < MAX_FRAMES_IN_FLIGHT; ++frame) {
          passDescriptors[passIdx].sets[frame].write(passDescriptors[passIdx].layout, writes[passIdx]);
        }
      }
    }

    buffersToUpdate[frameIndex].clear();
  }

  [[nodiscard]] const Vec<bool>& RenderGraph::getImageHasHistory() const { return resources.imageHasHistory; }
  [[nodiscard]] size_t RenderGraph::getImageIndex(const std::string& name) const {
    auto it = resources.nameToImage.find(name);
    KT_ASSERT(it != resources.nameToImage.end(), "Image resource with name '{}' not found in render graph", name);
    return it->second;
  }
  [[nodiscard]] size_t RenderGraph::getBufferIndex(const std::string& name) const {
    auto it = resources.nameToBuffer.find(name);
    KT_ASSERT(it != resources.nameToBuffer.end(), "Buffer resource with name '{}' not found in render graph", name);
    return it->second;
  }
  [[nodiscard]] const Image& RenderGraph::getImage(size_t index) const {
    KT_ASSERT(index < resources.images.size(), "Image index {} is out of bounds (size: {})", index, resources.images.size());
    bool hasHistory = resources.imageHasHistory[index];
    return resources.images[index + (historyFrame * static_cast<size_t>(hasHistory))];
  }
  [[nodiscard]] const Image& RenderGraph::getHistoryImage(size_t index) const {
    KT_ASSERT(index < resources.images.size(), "Image index {} is out of bounds (size: {})", index, resources.images.size());
    return resources.images[index + (1 - historyFrame)];
  }
  [[nodiscard]] const Buffer& RenderGraph::getBuffer(size_t index) const {
    KT_ASSERT(index < resources.buffers.size(), "Buffer index {} is out of bounds (size: {})", index, resources.buffers.size());
    return resources.buffers[index];
  }
  const Buffer& RenderGraph::getFrameBuffer(size_t index) const {
    KT_ASSERT(index < resources.buffers.size(), "Buffer index {} is out of bounds (size: {})", index, resources.buffers.size());
    KT_ASSERT(resources.buffers[index].isMapped(), "Called getFrameBuffer on a buffer that is not per-frame.");
    auto& buf = resources.buffers[index + RHI::get().getFrameIndex()];
    return buf;
  }

  const Buffer& RenderGraph::reallocateBuffer(size_t index, size_t newSize, bool copyOldData) {
    KT_ASSERT(index < resources.buffers.size(), "Buffer index {} is out of bounds (size: {})", index, resources.buffers.size());
    auto& buf = resources.buffers[index];
    auto newBufRes = Buffer::create({
        newSize,
        buf.getUsage(),
        buf.getType(),
        buf.getName().c_str(),
    });
    if (!newBufRes) {
      KT_ABORT("Failed to reallocate buffer '{}': {}", buf.getName(), newBufRes.error());
    }

    if (copyOldData) {
      KT_ASSERT(buf.isMapped(),
                "Cannot copy old data from buffer '{}' because it is not mapped. You will need to explicitly manage the data transfer.",
                buf.getName());
      std::memcpy(newBufRes.value().mapping(), buf.mapping(), std::min(buf.size(), newSize));
    }

    buffersToDrop[RHI::get().getLastFrameIndex()].push_back(std::move(buf));
    resources.buffers[index] = std::move(newBufRes.value());
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
      buffersToUpdate[i].push_back(index);
    }
    updateDescriptors();

    return buffersToDrop[RHI::get().getLastFrameIndex()].back();
  }

  const Buffer& RenderGraph::reallocatePerFrameBuffer(size_t gindex, size_t newSize, bool copyOldData) {
    KT_ASSERT(gindex < resources.buffers.size(), "Buffer index {} is out of bounds (size: {})", gindex, resources.buffers.size());
    KT_REQUIRE(resources.buffers[gindex].isMapped(), "Buffer at index {} is not a per-frame buffer.", gindex);

    size_t index = gindex + RHI::get().getFrameIndex();

    auto& buf = resources.buffers[index];

    auto newBufRes = Buffer::create({
        newSize,
        buf.getUsage(),
        buf.getType(),
        buf.getName().c_str(),
    });
    if (!newBufRes) {
      KT_ABORT("Failed to reallocate per-frame buffer '{}': {}", buf.getName(), newBufRes.error());
    }

    if (copyOldData) {
      std::memcpy(newBufRes.value().mapping(), buf.mapping(), std::min(buf.size(), newSize));
    }

    buffersToDrop[RHI::get().getLastFrameIndex()].push_back(std::move(buf));
    resources.buffers[index] = std::move(newBufRes.value());
    buffersToUpdate[RHI::get().getFrameIndex()].push_back(index);

    updateDescriptors();

    return buffersToDrop[RHI::get().getLastFrameIndex()].back();
  }

  void RenderGraph::setUserData(const std::string& key, void* data) { userData[key] = data; }

  void* RenderGraph::getUserData(const std::string& key) const {
    auto it = userData.find(key);
    if (it != userData.end()) {
      return it->second;
    }
    return nullptr;
  }

  const Vec<rhi::Image>& RenderGraph::getImages() const { return resources.images; }

  void RenderGraph::onResolutionChanged(const uint2& newResolution) {
    KT_PROFILE_FUNCTION

    KT_DEBUG("RenderGraph::onResolutionChanged() - New Resolution: {}x{}", newResolution.x, newResolution.y);

    renderResolution = newResolution;

    auto& rhi = RHI::get();

    for (auto& buffer : resources.buffers) {
      rhi.submitBufferToDrop(std::move(buffer));
    }

    for (auto& image : resources.images) {
      rhi.submitImageToDrop(std::move(image));
    }

    build();
  }

  void RenderGraph::onSwapchainSizeChanged(const uint2& newSize) {
    KT_PROFILE_FUNCTION

    KT_DEBUG("RenderGraph::onSwapchainSizeChanged() - New Size: {}x{}", newSize.x, newSize.y);

    swapchainSize = newSize;

    auto& rhi = RHI::get();

    for (auto& buffer : resources.buffers) {
      rhi.submitBufferToDrop(std::move(buffer));
    }

    for (auto& image : resources.images) {
      rhi.submitImageToDrop(std::move(image));
    }

    build();
  }

  RenderGraph& RenderGraph::getActiveGraph() {
    KT_ASSERT(activeGraph, "No active render graph");
    return *activeGraph;
  }

} // namespace kt