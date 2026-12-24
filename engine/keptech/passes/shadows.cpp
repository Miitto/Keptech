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
#include "keptech/scene.hpp"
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

    cameraFrustum = graph.getUserData<Frustum>(DataPass::CAMERA_FRUSTUM_KEY);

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

  void ShadowsPass::prepare(RenderGraph& graph) {
    drawData.clear();
    shadowMatrices.clear();

    auto& scene = kt::Scene::active();

    auto pointLightView = scene.view<kt::components::Transform, kt::components::PointLight, kt::components::CastsShadows>();

    size_t shadowMatCount = pointLightView.size_hint() * 6;
    shadowMatrices.reserve(shadowMatCount);

    std::vector<kt::rhi::DrawIndexedCommand> drawCommands;

    const Frustum frustum = *cameraFrustum;

    const auto objects = graph.getUserData<Vec<Object>>(DataPass::OBJECTS_KEY);

    for (auto [entity, transform, pointLight, castsShadows] : pointLightView.each()) {
      bool addedShadow = false;
      castsShadows.shadowMapIndex = -1u;
      castsShadows.flags = 0;
      kt::Sphere lightSphere{transform.getGlobalPosition(), pointLight.radius};
      if (frustum.intersects(lightSphere) == IntersectionType::eNone) {
        continue;
      }

      constexpr float r90 = glm::radians(90.0f);
      glm::mat4 lightProjection = glm::perspective(r90, 1.0f, 0.1f, pointLight.radius);
      glm::vec3 lightPos = transform.getGlobalPosition();

      std::array<glm::mat4, 6> shadowTransforms{};
      shadowTransforms[0] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
      shadowTransforms[1] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
      shadowTransforms[2] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
      shadowTransforms[3] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f));
      shadowTransforms[4] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, -1.0f, 0.0f));
      shadowTransforms[5] = lightProjection * glm::lookAt(lightPos, lightPos + glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, -1.0f, 0.0f));

      uint32_t face = 1;
      for (const auto& t : shadowTransforms) {
        auto f = Frustum::fromViewProjectionMatrix(t);
        if (f.intersects(frustum) == IntersectionType::eNone) {
          face <<= 1;
          continue;
        }

        size_t drawStart = drawCommands.size();
        for (uint32_t i = 0; i < objects->size(); ++i) {
          const auto& object = (*objects)[i];
          auto global = object.submesh.boundingSphere.apply(object.modelMatrix);
          if (f.intersects(global) != IntersectionType::eNone) {
            kt::rhi::DrawIndexedCommand cmd{
                object.submesh.indexCount, 1, object.submesh.indexOffset, object.submesh.vertexOffset, i,
            };
            drawCommands.push_back(cmd);
          }
        }
        size_t drawCount = drawCommands.size() - drawStart;

        if (drawCount > 0) {
          shadowMatrices.push_back(t);

          DrawData data{
              drawData.size(), shadowMatrices.size() - 1, drawStart, drawCount, lightPos, pointLight.radius,
          };

          if (!addedShadow) {
            castsShadows.shadowMapIndex = static_cast<uint32_t>(data.shadowIndex);
          }
          castsShadows.flags |= face;
          addedShadow = true;
          drawData.push_back(data);
        }
        face <<= 1;
      }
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

    size_t requiredAtlasCount = (drawData.size() + SHADOWS_PER_ATLAS - 1) / SHADOWS_PER_ATLAS;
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
        shadowAtlases.push_back(std::move(shadowAtlas));
      }

      memcpy(shadowAtlasesBuffer.mapping(oldSize * sizeof(rhi::TextureHandle)), handles.data(),
             handles.size() * sizeof(rhi::TextureHandle));
    }
  }

  void ShadowsPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2) {
    auto& buffers = kt::Buffers::get();
    cmd.bindGraphicsPipeline(pipeline);
    cmd.bindGraphicsDescriptorSet(set);
    cmd.bindGraphicsDescriptorSet(buffers.descriptor, 1);

    cmd.setScissor({SHADOW_ATLAS_SIZE, SHADOW_ATLAS_SIZE});

    const auto& shadowDrawCommands = graph.getBuffer(drawCommandIndex);

    cmd.bindVertexBuffer(buffers.positions, sizeof(glm::vec3));
    cmd.bindIndexBuffer(buffers.indices);

    size_t lastAtlasIndex = SIZE_MAX;
    for (const auto& data : drawData) {
      ShadowAtlasLocation location = getShadowAtlasLocation(data.shadowIndex);
      cmd.setViewport({SHADOW_RESOLUTION, SHADOW_RESOLUTION, static_cast<float>(location.offsetInIndex.x),
                       static_cast<float>(location.offsetInIndex.y)});

      if (location.atlasIndex != lastAtlasIndex) {
        const auto& shadowAtlas = shadowAtlases[location.atlasIndex];

        if (lastAtlasIndex != SIZE_MAX) {
          cmd.endRendering();

          cmd.barrier({
              .image = shadowAtlases[lastAtlasIndex],
              .srcStage = rhi::PipelineStageFlags::LateFragmentTests | rhi::PipelineStageFlags::EarlyFragmentTests,
              .srcAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
              .dstStage = rhi::PipelineStageFlags::FragmentShader,
              .dstAccess = rhi::AccessFlags::ShaderSampledRead,
              .oldLayout = rhi::ImageLayout::DepthStencilTarget,
              .newLayout = rhi::ImageLayout::ShaderReadOnly,
              .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
          });
        }

        cmd.barrier({
            .image = shadowAtlas,
            .srcStage = rhi::PipelineStageFlags::TopOfPipe,
            .srcAccess = rhi::AccessFlags::None,
            .dstStage = rhi::PipelineStageFlags::EarlyFragmentTests | rhi::PipelineStageFlags::LateFragmentTests,
            .dstAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
            .oldLayout = rhi::ImageLayout::Undefined,
            .newLayout = rhi::ImageLayout::DepthStencilTarget,
            .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
        });

        cmd.beginRendering({}, rhi::CommandBuffer::DepthStencilAttachmentDesc{
                                   .imageRef = shadowAtlas,
                                   .loadOp = rhi::LoadOp::Clear,
                                   .clearDepth = 1.0f,
                                   .clearStencil = 0,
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

      cmd.barrier({
          .image = shadowAtlases[lastAtlasIndex],
          .srcStage = rhi::PipelineStageFlags::LateFragmentTests | rhi::PipelineStageFlags::EarlyFragmentTests,
          .srcAccess = rhi::AccessFlags::DepthStencilAttachmentWrite,
          .dstStage = rhi::PipelineStageFlags::FragmentShader,
          .dstAccess = rhi::AccessFlags::ShaderSampledRead,
          .oldLayout = rhi::ImageLayout::DepthStencilTarget,
          .newLayout = rhi::ImageLayout::ShaderReadOnly,
          .subresourceRange = rhi::CommandBuffer::SubresourceRange::all(),
      });
    }
  }

  void ShadowsPass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::shadows");
    pass.setInterface(this);
  }
} // namespace kt