#include "shadows.hpp"

#include "components/castsShadows.hpp"
#include "components/pointLight.hpp"
#include "graph/graph.hpp"
#include "keptech/buffers.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/graph/pass.hpp"
#include "keptech/maths/frustum.hpp"
#include "keptech/maths/sizes.hpp"
#include "keptech/mesh.hpp"
#include "keptech/passes/data.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/drawCommands.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "shaders/keptech/shadows.hpp"
#include <glm/ext/matrix_clip_space.hpp>

namespace kt {
  namespace {
    constexpr size_t SHADOW_RESOLUTION = 1024;
    constexpr size_t SHADOW_ATLAS_SIZE = 4096;
    constexpr size_t SHADOWS_PER_ATLAS_ROW = SHADOW_ATLAS_SIZE / SHADOW_RESOLUTION;
    constexpr size_t SHADOWS_PER_ATLAS = SHADOWS_PER_ATLAS_ROW * SHADOWS_PER_ATLAS_ROW;

    static_assert(SHADOW_ATLAS_SIZE % SHADOW_RESOLUTION == 0, "Shadow atlas size must be a multiple of shadow resolution");

    struct ShadowAtlasLocation {
      size_t atlasIndex;
      glm::uvec2 offsetInIndex;
    };

    ShadowAtlasLocation getShadowAtlasLocation(size_t shadowIndex) {
      size_t atlasIndex = shadowIndex / SHADOWS_PER_ATLAS;
      size_t shadowIndexInAtlas = shadowIndex % SHADOWS_PER_ATLAS;
      size_t row = shadowIndexInAtlas / SHADOWS_PER_ATLAS_ROW;
      size_t col = shadowIndexInAtlas % SHADOWS_PER_ATLAS_ROW;
      return {atlasIndex, {col * SHADOW_RESOLUTION, row * SHADOW_RESOLUTION}};
    }
  } // namespace

  void ShadowsPass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.setProxyOutput(true);

    self.addMappedBuffer("kt::shadowMatrices", sizeof(glm::mat4) * initialLightCount);
    self.addStorageReadOnlyInput("kt::shadowMatrices", sizeof(glm::mat4), rhi::PipelineStageFlags::VertexShader);
    self.addStorageReadOnlyInput("kt::objects", sizeof(Object), rhi::PipelineStageFlags::VertexShader);

    self.addMappedBuffer("kt::shadowDrawCommands", sizeof(DrawData) * initialLightCount);
    self.addIndirectBufferInput("kt::shadowDrawCommands");

    self.addMappedBuffer("kt::shadowAtlases", sizeof(rhi::TextureHandle), false);
  }

  void ShadowsPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&) {
    matsIndex = graph.getBufferIndex("kt::shadowMatrices");
    drawCommandIndex = graph.getBufferIndex("kt::shadowDrawCommands");
    atlasesIndex = graph.getBufferIndex("kt::shadowAtlases");

    if (!pipeline) {
      rhi::PipelineBuilder builder{};
      builder.setShader(::shaders::kt::shadows).setDepthAttachment(rhi::ImageFormat::D32_FLOAT).setName("Shadows");
      auto pipeline_res = builder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }

    cameraData = graph.getUserData<components::Camera::Uniforms>(DataPass::CAMERA_DATA_KEY);

    // Need to copy the handles back over after a rebuild.
    if (!shadowAtlases.empty()) {
      auto& shadowAtlasesBuffer = graph.getBuffer(atlasesIndex);

      std::vector<rhi::TextureHandle> atlasHandles;
      atlasHandles.reserve(shadowAtlases.size());
      for (const auto& atlas : shadowAtlases) {
        atlasHandles.push_back(atlas.getTextureHandle());
      }
      memcpy(shadowAtlasesBuffer.mapping(), atlasHandles.data(), atlasHandles.size() * sizeof(rhi::TextureHandle));
    }
  }

  namespace {
    enum class RenderType {
      Static = 0b01,
      Dynamic = 0b10,
    };
  }

  void ShadowsPass::prepare(RenderGraph& graph) {
    staticDrawDataCount = 0;
    drawData.clear();
    shadowMatrices.clear();

    auto& scene = kt::Registry::getActive();
    const Frustum frustum = cameraData->frustum;
    const auto staticObjects = graph.getUserData<Vec<Object>>(DataPass::STATIC_OBJECTS_KEY);
    const auto dynamicObjects = graph.getUserData<Vec<Object>>(DataPass::DYNAMIC_OBJECTS_KEY);
    constexpr float r90 = glm::radians(90.0f);

    bool staticsDirty = kt::components::Transform::wasStaticDirty(scene);

    auto pointLightStaticView = scene.view<kt::components::Transform, kt::components::TransformStaticTag, kt::components::PointLight,
                                           kt::components::CastsShadows>();
    auto pointLightView = scene.view<kt::components::Transform, kt::components::PointLight, kt::components::CastsShadows>(
        entt::exclude<kt::components::TransformStaticTag>);

    std::unordered_set<uint32_t> usedStaticShadowMapIndices;

    auto registerUsedIndices = [&](uint32_t index, uint32_t faces) {
      if (index != -1u) {
        for (int32_t i = 0; i < std::popcount(faces); ++i) {
          usedStaticShadowMapIndices.insert(index + static_cast<uint32_t>(i));
        }
      }
    };

    size_t shadowMatCount = pointLightView.size_hint() * 6;
    shadowMatrices.reserve(shadowMatCount);

    std::vector<kt::rhi::DrawIndexedCommand> drawCommands;

    uint32_t nextAtlasIndex = 0;

    auto getNextAvailableStaticShadowMapIndex = [&](uint32_t faces) -> uint32_t {
      while (true) {
        while (usedStaticShadowMapIndices.contains(nextAtlasIndex)) {
          ++nextAtlasIndex;
        }
        bool conflict = false;
        for (uint32_t i = 1; i < faces; ++i) {
          if (usedStaticShadowMapIndices.contains(nextAtlasIndex + i)) {
            nextAtlasIndex += i + 1;
            conflict = true;
            break;
          }
        }
        if (!conflict) {
          break;
        }
      }
      for (uint32_t i = 0; i < faces; ++i) {
        usedStaticShadowMapIndices.insert(nextAtlasIndex + i);
      }
      auto index = nextAtlasIndex;
      nextAtlasIndex += faces;
      return index;
    };

    auto getShadowTransforms = [&](components::PointLight& pointLight, components::Transform& transform) {
      glm::mat4 lightProjection = glm::perspective(r90, 1.0f, 0.1f, pointLight.radius);
      glm::vec3 lightPos = transform.getGlobalPosition();

      std::array<glm::mat4, 6> shadowTransforms{};
      shadowTransforms[0] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
      shadowTransforms[1] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
      shadowTransforms[2] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
      shadowTransforms[3] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f));
      shadowTransforms[4] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, -1.0f, 0.0f));
      shadowTransforms[5] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, -1.0f, 0.0f));

      return std::make_pair(shadowTransforms, lightPos);
    };

    if (!staticsDirty) {
      Vec<entt::entity> dynamicsToRender;
      Vec<entt::entity> staticLightsToRender;

      for (const auto& [entity, transform, pointLight, castsShadows] : pointLightStaticView.each()) {
        kt::Sphere lightSphere{transform.getGlobalPosition(), pointLight.radius};
        if (frustum.intersects(lightSphere) == IntersectionType::eNone) {
          castsShadows = {};
          continue;
        }

        if (castsShadows.staticShadowMapIndex != -1u) {
          registerUsedIndices(castsShadows.staticShadowMapIndex, (castsShadows.flags >> 6) & 0b111111);
        } else {
          staticLightsToRender.push_back(entity);
        }

        dynamicsToRender.push_back(entity);
      }

      for (const auto& entity : staticLightsToRender) {
        auto [transform, pointLight, castsShadows] = pointLightStaticView.get(entity);
        castsShadows = {};
        uint32_t faces = 0;
        auto [shadowTransforms, lightPos] = getShadowTransforms(pointLight, transform);

        for (const auto& t : shadowTransforms) {
          auto f = Frustum::fromViewProjectionMatrix(t);

          size_t drawStart = drawCommands.size();

          for (const auto& [i, object] : *staticObjects | std::views::enumerate) {
            auto global = object.submesh.boundingSphere.apply(object.modelMatrix);
            if (f.intersects(global) != IntersectionType::eNone) {

              kt::rhi::DrawIndexedCommand cmd{
                  object.submesh.indexCount,
                  1,
                  object.submesh.indexOffset,
                  object.submesh.vertexOffset,
                  static_cast<uint32_t>(i) + static_cast<uint32_t>(staticObjects->size()),
              };
              drawCommands.push_back(cmd);
            }
          }

          size_t drawCount = drawCommands.size() - drawStart;
          bool anyIntersects = drawCount > 0;

          if (anyIntersects) {
            faces |= 1;
            shadowMatrices.push_back(t);

            DrawData data{
                -1ull, shadowMatrices.size() - 1, drawStart, drawCount, lightPos, pointLight.radius, -1ull,
            };
            ++staticDrawDataCount;
            drawData.push_back(data);
          }
          faces <<= 1;
        }

        u32 faceCount = static_cast<u32>(std::popcount(faces));

        u32 index = getNextAvailableStaticShadowMapIndex(faceCount);

        castsShadows.staticShadowMapIndex = index;

        for (u32 i = 0; i < faceCount; ++i) {
          u32 drawIndex = static_cast<u32>(drawData.size()) - faceCount + i;
          drawData[drawIndex].shadowIndex = index + i;
        }

        castsShadows.flags = (faces << 6);
      }

      for (auto entity : dynamicsToRender) {
        auto [transform, pointLight, castsShadows] = pointLightStaticView.get(entity);
        auto [shadowTransforms, lightPos] = getShadowTransforms(pointLight, transform);
        castsShadows.shadowMapIndex = -1u;
        castsShadows.flags &= ~0b111111u;

        u32 faces = 0;

        for (const auto& t : shadowTransforms) {
          auto f = Frustum::fromViewProjectionMatrix(t);

          size_t drawStart = drawCommands.size();

          for (const auto& [i, object] : *dynamicObjects | std::views::enumerate) {
            auto global = object.submesh.boundingSphere.apply(object.modelMatrix);
            if (f.intersects(global) != IntersectionType::eNone) {

              kt::rhi::DrawIndexedCommand cmd{
                  object.submesh.indexCount, 1, object.submesh.indexOffset, object.submesh.vertexOffset, static_cast<uint32_t>(i),
              };
              drawCommands.push_back(cmd);
            }
          }

          size_t drawCount = drawCommands.size() - drawStart;
          bool anyIntersects = drawCount > 0;

          if (anyIntersects) {
            faces |= 1;
            shadowMatrices.push_back(t);

            if (castsShadows.shadowMapIndex == -1u) {
              castsShadows.shadowMapIndex = nextAtlasIndex;
            }

            size_t copyFrom = -1ull;

            if (castsShadows.staticShadowMapIndex != -1u) {
              u32 staticFaces = (castsShadows.flags >> 6) & 0b111111;
              u32 currentFace = static_cast<u32>(std::popcount(faces) - 1);
              u32 beforeFaceMask = (1u << currentFace) - 1;
              u32 staticFaceIndex = static_cast<u32>(std::popcount(staticFaces & beforeFaceMask));
              copyFrom = castsShadows.staticShadowMapIndex + staticFaceIndex;
            }

            DrawData data{
                nextAtlasIndex, shadowMatrices.size() - 1, drawStart, drawCount, lightPos, pointLight.radius, copyFrom,
            };
            drawData.push_back(data);

            ++nextAtlasIndex;
          }

          faces <<= 1;
        }

        castsShadows.flags |= faces;
      }

    } else {
      for (const auto& [entity, transform, pointLight, castsShadows] : pointLightStaticView.each()) {
        auto [shadowTransforms, lightPos] = getShadowTransforms(pointLight, transform);
        castsShadows = {};

        kt::Sphere lightSphere{transform.getGlobalPosition(), pointLight.radius};
        if (frustum.intersects(lightSphere) == IntersectionType::eNone) {
          continue;
        }

        u32 faces = 0;

        for (const auto& t : shadowTransforms) {
          auto f = Frustum::fromViewProjectionMatrix(t);

          size_t drawStart = drawCommands.size();

          for (const auto& [i, object] : *staticObjects | std::views::enumerate) {
            auto global = object.submesh.boundingSphere.apply(object.modelMatrix);
            if (f.intersects(global) != IntersectionType::eNone) {

              kt::rhi::DrawIndexedCommand cmd{
                  object.submesh.indexCount, 1, object.submesh.indexOffset, object.submesh.vertexOffset, static_cast<uint32_t>(i),
              };
              drawCommands.push_back(cmd);
            }
          }

          size_t drawCount = drawCommands.size() - drawStart;
          bool anyIntersects = drawCount > 0;

          if (anyIntersects) {
            faces |= 1;
            shadowMatrices.push_back(t);

            if (castsShadows.staticShadowMapIndex == -1u) {
              castsShadows.staticShadowMapIndex = nextAtlasIndex;
            }

            DrawData data{
                nextAtlasIndex, shadowMatrices.size() - 1, drawStart, drawCount, lightPos, pointLight.radius, -1ull,
            };
            ++staticDrawDataCount;
            drawData.push_back(data);

            ++nextAtlasIndex;
          }

          faces <<= 1;
        }

        castsShadows.flags = (faces << 6);

        faces = 0;

        for (const auto& t : shadowTransforms) {
          auto f = Frustum::fromViewProjectionMatrix(t);

          size_t drawStart = drawCommands.size();

          for (const auto& [i, object] : *dynamicObjects | std::views::enumerate) {
            auto global = object.submesh.boundingSphere.apply(object.modelMatrix);
            if (f.intersects(global) != IntersectionType::eNone) {

              kt::rhi::DrawIndexedCommand cmd{
                  object.submesh.indexCount, 1, object.submesh.indexOffset, object.submesh.vertexOffset, static_cast<uint32_t>(i),
              };
              drawCommands.push_back(cmd);
            }
          }

          size_t drawCount = drawCommands.size() - drawStart;
          bool anyIntersects = drawCount > 0;

          if (anyIntersects) {
            faces |= 1;
            shadowMatrices.push_back(t);

            if (castsShadows.shadowMapIndex == -1u) {
              castsShadows.shadowMapIndex = nextAtlasIndex;
            }

            size_t copyFrom = -1ull;

            if (castsShadows.staticShadowMapIndex != -1u) {
              u32 staticFaces = (castsShadows.flags >> 6) & 0b111111;
              u32 currentFace = static_cast<u32>(std::popcount(faces) - 1);
              u32 beforeFaceMask = (1u << currentFace) - 1;
              u32 staticFaceIndex = static_cast<u32>(std::popcount(staticFaces & beforeFaceMask));
              copyFrom = castsShadows.staticShadowMapIndex + staticFaceIndex;
            }

            DrawData data{
                nextAtlasIndex, shadowMatrices.size() - 1, drawStart, drawCount, lightPos, pointLight.radius, copyFrom,
            };
            drawData.push_back(data);

            ++nextAtlasIndex;
          }

          faces <<= 1;
        }

        castsShadows.flags |= faces;
      }
    }

    for (auto [entity, transform, pointLight, castsShadows] : pointLightView.each()) {
      castsShadows = {};
    }

    auto& shadowMatricesBuffer = graph.getFrameBuffer(matsIndex);
    size_t requiredMatricesSize = shadowMatrices.size() * sizeof(glm::mat4);

    if (shadowMatricesBuffer.size() < requiredMatricesSize) {
      graph.reallocatePerFrameBuffer(matsIndex, requiredMatricesSize, false);
    }

    memcpy(shadowMatricesBuffer.mapping(), shadowMatrices.data(), requiredMatricesSize);

    auto& shadowDrawCommandsBuffer = graph.getFrameBuffer(drawCommandIndex);
    size_t requiredDrawCommandsSize = drawCommands.size() * sizeof(kt::rhi::DrawIndexedCommand);
    if (shadowDrawCommandsBuffer.size() < requiredDrawCommandsSize) {
      graph.reallocatePerFrameBuffer(drawCommandIndex, requiredDrawCommandsSize, false);
    }
    memcpy(shadowDrawCommandsBuffer.mapping(), drawCommands.data(), requiredDrawCommandsSize);

    std::sort(drawData.begin(), drawData.end(), [](const DrawData& a, const DrawData& b) { return a.shadowIndex < b.shadowIndex; });

    auto& shadowAtlasesBuffer = graph.getBuffer(atlasesIndex);

    size_t requiredAtlasCount = (nextAtlasIndex + SHADOWS_PER_ATLAS - 1) / SHADOWS_PER_ATLAS;
    if (shadowAtlases.size() < requiredAtlasCount) {
      shadowAtlases.reserve(requiredAtlasCount);

      graph.reallocateBuffer(atlasesIndex, requiredAtlasCount * sizeof(rhi::TextureHandle), true);

      size_t oldSize = shadowAtlases.size();
      size_t diff = requiredAtlasCount - oldSize;

      std::vector<rhi::TextureHandle> handles;
      handles.reserve(diff);
      for (size_t i = oldSize; i < requiredAtlasCount; ++i) {
        auto name = fmt::format("kt::shadowAtlas[{}]", i);

        auto shadowAtlasRes = rhi::Image::create(rhi::ImageCreateInfo{
            rhi::ImageDim::e2D,
            rhi::ImageFormat::D32_FLOAT,
            {SHADOW_ATLAS_SIZE, SHADOW_ATLAS_SIZE, 1},
            rhi::ImageUsage::DepthStencil | rhi::ImageUsage::Sampled,
            1,
            1,
            name.c_str(),
            {},
        });
        KT_REQUIRE(shadowAtlasRes.isOk(), "Failed to create shadow atlas image: {}", shadowAtlasRes.error());
        auto& shadowAtlas = shadowAtlasRes.value();
        handles.push_back(shadowAtlas.getTextureHandle());

        newAtlases.insert(shadowAtlases.size());

        shadowAtlases.push_back(std::move(shadowAtlas));
      }

      memcpy(shadowAtlasesBuffer.mapping(oldSize * sizeof(rhi::TextureHandle)), handles.data(),
             handles.size() * sizeof(rhi::TextureHandle));
    }
  }

  namespace {
    enum class AtlasState {
      New,
      ShaderRead,
      Copy,
      Write,
    };
  }

  void ShadowsPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2) {
    auto& buffers = kt::Buffers::get();

    cmd.bindGraphicsPipeline(pipeline);
    cmd.bindGraphicsDescriptorSet(set);
    cmd.bindGraphicsDescriptorSet(buffers.descriptor, 1);

    cmd.setScissor({SHADOW_ATLAS_SIZE, SHADOW_ATLAS_SIZE});

    cmd.bindVertexBuffer(buffers.positions, sizeof(glm::vec3));
    cmd.bindIndexBuffer(buffers.indices);

    std::span<const DrawData> staticDrawData(drawData.data(), staticDrawDataCount);
    std::span<const DrawData> dynamicDrawData(drawData.data() + staticDrawDataCount, drawData.size() - staticDrawDataCount);

    std::unordered_map<size_t, AtlasState> atlasStates;
    for (const auto& index : newAtlases) {
      atlasStates[index] = AtlasState::New;
    }
    newAtlases.clear();

    size_t lastAtlasIndex = SIZE_MAX;

    std::unordered_map<size_t, Vec<Rect2D<float, float>>> clearRects;
    clearRects.reserve(drawData.size());

    const auto& shadowDrawCommands = graph.getBuffer(drawCommandIndex);

    auto render = [&](std::span<const DrawData> drawDataSpan) {
      lastAtlasIndex = SIZE_MAX;
      Vec<rhi::CommandBuffer::ImageBarrier> barriers;

      for (const auto& data : drawDataSpan) {
        ShadowAtlasLocation location = getShadowAtlasLocation(data.shadowIndex);

        AtlasState state = AtlasState::ShaderRead;
        auto atlasStateIt = atlasStates.find(location.atlasIndex);
        if (atlasStateIt != atlasStates.end()) {
          state = atlasStateIt->second;
        }

        switch (state) {
        case AtlasState::New: {
          barriers.push_back({
              .image = shadowAtlases[location.atlasIndex],
              .srcStage = rhi::PipelineStageFlags::TopOfPipe,
              .srcAccess = rhi::AccessFlags::None,
              .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
              .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
              .oldLayout = rhi::ImageLayout::Undefined,
              .newLayout = rhi::ImageLayout::DepthStencilTarget,
              .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
          });
        } break;
        case AtlasState::ShaderRead: {
          barriers.push_back({
              .image = shadowAtlases[location.atlasIndex],
              .srcStage = rhi::PipelineStageFlags::FragmentShader,
              .srcAccess = rhi::AccessFlags::ShaderSampledRead,
              .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
              .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
              .oldLayout = rhi::ImageLayout::ShaderReadOnly,
              .newLayout = rhi::ImageLayout::DepthStencilTarget,
              .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
          });

        } break;
        case AtlasState::Copy: {
          barriers.push_back({
              .image = shadowAtlases[location.atlasIndex],
              .srcStage = rhi::PipelineStageFlags::Copy,
              .srcAccess = rhi::AccessFlags::TransferRead | rhi::AccessFlags::TransferWrite,
              .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
              .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
              .oldLayout = rhi::ImageLayout::General,
              .newLayout = rhi::ImageLayout::DepthStencilTarget,
              .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
          });
        } break;
        case AtlasState::Write: {
          // Already in the correct layout, no barrier needed.
        } break;
        }

        atlasStates[location.atlasIndex] = AtlasState::Write;
      }

      cmd.barrier(barriers);

      for (const auto& data : drawDataSpan) {
        ShadowAtlasLocation location = getShadowAtlasLocation(data.shadowIndex);

        clearRects[location.atlasIndex].push_back({
            static_cast<float>(SHADOW_RESOLUTION),
            static_cast<float>(SHADOW_RESOLUTION),
            static_cast<float>(location.offsetInIndex.x),
            static_cast<float>(location.offsetInIndex.y),
        });
      }

      for (const auto& [atlasIndex, rects] : clearRects) {
        const auto& shadowAtlas = shadowAtlases[atlasIndex];

        cmd.clearDepthStencilImage(shadowAtlas, 1.f, 0, rects);
      }

      for (const auto& data : drawDataSpan) {
        ShadowAtlasLocation location = getShadowAtlasLocation(data.shadowIndex);
        cmd.setViewport({SHADOW_RESOLUTION, SHADOW_RESOLUTION, static_cast<float>(location.offsetInIndex.x),
                         static_cast<float>(location.offsetInIndex.y)});

        if (location.atlasIndex != lastAtlasIndex) {
          const auto& shadowAtlas = shadowAtlases[location.atlasIndex];

          if (lastAtlasIndex != SIZE_MAX) {
            cmd.endRendering();
          }

          cmd.beginRendering({}, rhi::CommandBuffer::DepthStencilAttachmentDesc{
                                     .imageRef = shadowAtlas,
                                     .loadOp = rhi::LoadOp::Load,
                                 });
        }

        struct PC {
          glm::vec3 lightPosition;
          float radius;
          uint32_t shadowIndex;
        } pc{.lightPosition = data.lightPosition, .radius = data.radius, .shadowIndex = static_cast<uint32_t>(data.shadowIndex)};

        cmd.writeGraphicsPushConstants(pc);
        cmd.drawIndexedIndirect(shadowDrawCommands, static_cast<uint32_t>(data.drawCount),
                                static_cast<uint32_t>(data.drawStart * sizeof(kt::rhi::DrawIndexedCommand)));

        lastAtlasIndex = location.atlasIndex;
      }

      if (lastAtlasIndex != SIZE_MAX) {
        cmd.endRendering();
      }

      clearRects.clear();
    };

    render(staticDrawData);

    Vec<rhi::CommandBuffer::ImageBarrier> toCopyBarriers;
    Vec<rhi::CommandBuffer::ImageBarrier> toDepthBarriers;
    for (const auto& data : drawData) {
      ShadowAtlasLocation location = getShadowAtlasLocation(data.shadowIndex);

      AtlasState state = AtlasState::ShaderRead;
      auto atlasStateIt = atlasStates.find(location.atlasIndex);
      if (atlasStateIt != atlasStates.end()) {
        state = atlasStateIt->second;
      }

      if (data.copyFrom != -1ull) {
        switch (state) {
        case AtlasState::New:
          toCopyBarriers.push_back({
              .image = shadowAtlases[location.atlasIndex],
              .srcStage = rhi::PipelineStageFlags::TopOfPipe,
              .srcAccess = rhi::AccessFlags::None,
              .dstStage = rhi::PipelineStageFlags::Copy,
              .dstAccess = rhi::AccessFlags::TransferWrite,
              .oldLayout = rhi::ImageLayout::Undefined,
              .newLayout = rhi::ImageLayout::General,
              .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
          });
          break;
        case AtlasState::ShaderRead:
          toCopyBarriers.push_back({
              .image = shadowAtlases[location.atlasIndex],
              .srcStage = rhi::PipelineStageFlags::FragmentShader,
              .srcAccess = rhi::AccessFlags::ShaderSampledRead,
              .dstStage = rhi::PipelineStageFlags::Copy,
              .dstAccess = rhi::AccessFlags::TransferWrite,
              .oldLayout = rhi::ImageLayout::ShaderReadOnly,
              .newLayout = rhi::ImageLayout::General,
              .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
          });
          break;
        case AtlasState::Copy:
          break;
        case AtlasState::Write:
          toCopyBarriers.push_back({
              .image = shadowAtlases[location.atlasIndex],
              .srcStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
              .srcAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
              .dstStage = rhi::PipelineStageFlags::Copy,
              .dstAccess = rhi::AccessFlags::TransferWrite,
              .oldLayout = rhi::ImageLayout::DepthStencilTarget,
              .newLayout = rhi::ImageLayout::General,
              .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
          });
          break;
        }

        atlasStates[location.atlasIndex] = AtlasState::Copy;
        state = AtlasState::Copy;
      }
    }

    for (const auto& data : drawData) {
      ShadowAtlasLocation location = getShadowAtlasLocation(data.shadowIndex);

      AtlasState state = AtlasState::ShaderRead;
      auto atlasStateIt = atlasStates.find(location.atlasIndex);
      if (atlasStateIt != atlasStates.end()) {
        state = atlasStateIt->second;
      }
      switch (state) {
      case AtlasState::New:
        toDepthBarriers.push_back({
            .image = shadowAtlases[location.atlasIndex],
            .srcStage = rhi::PipelineStageFlags::TopOfPipe,
            .srcAccess = rhi::AccessFlags::None,
            .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
            .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
            .oldLayout = rhi::ImageLayout::Undefined,
            .newLayout = rhi::ImageLayout::DepthStencilTarget,
            .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
        });
        break;
      case AtlasState::ShaderRead:
        toDepthBarriers.push_back({
            .image = shadowAtlases[location.atlasIndex],
            .srcStage = rhi::PipelineStageFlags::FragmentShader,
            .srcAccess = rhi::AccessFlags::ShaderSampledRead,
            .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
            .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
            .oldLayout = rhi::ImageLayout::ShaderReadOnly,
            .newLayout = rhi::ImageLayout::DepthStencilTarget,
            .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
        });
        break;
      case AtlasState::Copy:
        toDepthBarriers.push_back({
            .image = shadowAtlases[location.atlasIndex],
            .srcStage = rhi::PipelineStageFlags::Copy,
            .srcAccess = rhi::AccessFlags::TransferRead | rhi::AccessFlags::TransferWrite,
            .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
            .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
            .oldLayout = rhi::ImageLayout::General,
            .newLayout = rhi::ImageLayout::DepthStencilTarget,
            .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
        });
        break;
      case AtlasState::Write:
        // Already in the correct layout, no barrier needed.
        break;
      }

      state = AtlasState::Write;
      atlasStates[location.atlasIndex] = state;
    }

    cmd.barrier(toCopyBarriers);

    for (const auto& data : drawData) {
      if (data.copyFrom != -1ull) {
        ShadowAtlasLocation fromLocation = getShadowAtlasLocation(data.copyFrom);
        ShadowAtlasLocation toLocation = getShadowAtlasLocation(data.shadowIndex);

        auto& fromAtlas = shadowAtlases[fromLocation.atlasIndex];
        auto& toAtlas = shadowAtlases[toLocation.atlasIndex];

        cmd.copyImageRegion(toAtlas, fromAtlas, toLocation.offsetInIndex.x, toLocation.offsetInIndex.y, fromLocation.offsetInIndex.x,
                            fromLocation.offsetInIndex.y, SHADOW_RESOLUTION, SHADOW_RESOLUTION);
      }
    }

    cmd.barrier(toDepthBarriers);

    render(dynamicDrawData);

    Vec<rhi::CommandBuffer::ImageBarrier> barriers;
    barriers.reserve(shadowAtlases.size());

    for (auto [atlasIndex, _] : atlasStates) {
      barriers.push_back(rhi::CommandBuffer::ImageBarrier{
          .image = shadowAtlases[atlasIndex],
          .srcStage = rhi::PipelineStageFlags::LateFragmentTests | rhi::PipelineStageFlags::EarlyFragmentTests,
          .srcAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
          .dstStage = rhi::PipelineStageFlags::FragmentShader,
          .dstAccess = rhi::AccessFlags::ShaderSampledRead,
          .oldLayout = rhi::ImageLayout::DepthStencilTarget,
          .newLayout = rhi::ImageLayout::ShaderReadOnly,
          .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
      });
    }

    cmd.barrier(barriers);
  }

  void ShadowsPass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::shadows");
    pass.setInterface(this);
  }
} // namespace kt