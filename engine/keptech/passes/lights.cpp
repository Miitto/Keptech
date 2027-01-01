#include "lights.hpp"

#include "components/castsShadows.hpp"
#include "graph/graph.hpp"
#include "keptech/components/pointLight.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/maths/intersection.hpp"
#include "keptech/maths/sizes.hpp"
#include "keptech/maths/sphere.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "shaders/keptech/pointLight.hpp"

namespace kt {

  void LightPass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addColorOutput("kt::lighting", {.format = rhi::ImageFormat::R11G11B10_FLOAT}, "kt::emissive");

    self.addUniformInput("kt::camera", rhi::PipelineStageFlags::VertexShader | rhi::PipelineStageFlags::FragmentShader);

    self.addMappedBuffer("kt::lights", sizeof(GpuPointLight) * 100);
    self.addStorageReadOnlyInput("kt::lights", sizeof(GpuPointLight),
                                 rhi::PipelineStageFlags::VertexShader | rhi::PipelineStageFlags::FragmentShader);

    self.addTextureInput("kt::albedo");
    self.addTextureInput("kt::normal");
    self.addTextureInput("kt::material");
    self.addTextureInput("kt::depth");

    self.addStorageReadOnlyInput("kt::shadowAtlases", sizeof(rhi::TextureHandle), rhi::PipelineStageFlags::FragmentShader);
  }

  bool LightPass::validate(const RenderPass&, RenderGraph& graph) const {
    if (!graph.hasBufferResource("kt::camera")) {
      KT_ERROR("Deferred lighting pass requires a uniform buffer resource named 'kt::camera'. Either add kt::DataPass or manage the camera "
               "buffer resource "
               "manually.");
      return false;
    }

    if (!graph.hasTextureResource("kt::albedo")) {
      KT_ERROR("Deferred lighting pass requires a texture resource named 'kt::albedo'. Either add kt::GeometryPass or manage the albedo "
               "texture resource "
               "manually.");
      return false;
    }
    if (!graph.hasTextureResource("kt::normal")) {
      KT_ERROR("Deferred lighting pass requires a texture resource named 'kt::normal'. Either add kt::GeometryPass or manage the normal "
               "texture resource "
               "manually.");
      return false;
    }
    if (!graph.hasTextureResource("kt::material")) {
      KT_ERROR("Deferred lighting pass requires a texture resource named 'kt::material'. Either add kt::GeometryPass or manage the "
               "material texture resource "
               "manually.");
      return false;
    }
    if (!graph.hasTextureResource("kt::emissive")) {
      KT_ERROR("Deferred lighting pass requires a texture resource named 'kt::emissive'. Either add kt::GeometryPass or manage the "
               "emissive texture resource "
               "manually.");
      return false;
    }
    if (!graph.hasTextureResource("kt::depth")) {
      KT_ERROR("Deferred lighting pass requires a texture resource named 'kt::depth'. Either add kt::GeometryPass or manage the depth "
               "texture resource "
               "manually.");
      return false;
    }

    return true;
  }

  void LightPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&) {
    lightingIndex = graph.getImageIndex("kt::lighting");
    lightBufferIndex = graph.getBufferIndex("kt::lights");

    if (!pipeline) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::pointLight)
          .addColorAttachment(kt::rhi::ImageFormat::R11G11B10_FLOAT)
          .setDepthCompareOp(rhi::DepthCompareOp::Greater)
          .setName("Point Lights");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }

    cameraData = graph.getUserData<components::Camera::Uniforms>(DataPass::CAMERA_DATA_KEY);

    KT_ASSERT(cameraData != nullptr, "Deferred lighting pass requires a pointer to camera data. Make sure that the DataPass is added "
                                     "to the render graph before the LightPass, or that \"kt::data::cameraData\" is set in the "
                                     "render graph user data before the LightPass was set up.");
  }

  void LightPass::prepare(RenderGraph& graph) {
    KT_PROFILE_FUNCTION

    auto frustum = cameraData->frustum;

    Vec<GpuPointLight> lights;

    auto view = Registry::getActive().view<components::PointLight, components::Transform>();

    for (const auto& [entity, pointLight, transform] : view.each()) {
      glm::vec3 position = transform.getGlobal()[3];
      if (frustum.intersects(Sphere{.center = position, .radius = pointLight.radius}) != IntersectionType::eNone) {
        const auto e = kt::Entity{Registry::getActive(), entity};
        const auto castsShadows = e.try_get<kt::components::CastsShadows>();

        u32 shadowMapIndex = -1u;
        u32 flags = 0;
        if (castsShadows) {
          if (castsShadows->shadowMapIndex != -1u) {
            shadowMapIndex = castsShadows->shadowMapIndex;
            flags = castsShadows->flags & 0b111111;
          } else if (castsShadows->staticShadowMapIndex != -1u) {
            shadowMapIndex = castsShadows->staticShadowMapIndex;
            flags = (castsShadows->flags >> 6) & 0b111111;
          }
        }

        lights.push_back({.position = position,
                          .radius = pointLight.radius,
                          .color = pointLight.color * pointLight.intensity,
                          .shadowMapIndex = shadowMapIndex,
                          .usedFaceMask = flags});
      }
    }

    size_t lightBufferSize = lights.size() * sizeof(GpuPointLight);
    {
      auto& lightBuffer = graph.getFrameBuffer(lightBufferIndex);
      if (lightBuffer.size() < lightBufferSize) {
        graph.reallocateBuffer(lightBufferIndex, lightBufferSize, false);
      }
    }
    auto& lightBuffer = graph.getFrameBuffer(lightBufferIndex);
    memcpy(lightBuffer.mapping(), lights.data(), lightBufferSize);

    lightCount = lights.size();
  }

  void LightPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    auto& texture = graph.getImage(lightingIndex);
    if (lightCount == 0) {
      return;
    }

    cmd.bindGraphicsPipeline(pipeline);
    cmd.setViewport({static_cast<float>(framebufferSize.x), static_cast<float>(framebufferSize.y)});
    cmd.setScissor({framebufferSize.x, framebufferSize.y});

    rhi::CommandBuffer::ColorAttachmentDesc colorAttachment = {.imageRef = texture, .loadOp = rhi::LoadOp::Load};
    cmd.beginRendering({&colorAttachment, 1});

    cmd.bindGraphicsDescriptorSet(set);

    glm::vec2 invViewportSize = glm::vec2(1.0f) / glm::vec2(framebufferSize);
    cmd.writeGraphicsPushConstants(invViewportSize);

    for (uint32_t i = 0; i < lightCount; ++i) {
      cmd.draw(36, 1, 0, i);
    }

    cmd.endRendering();
  }

  void LightPass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::pointLights");
    pass.setInterface(this);
  }
} // namespace kt