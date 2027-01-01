#include "geometry.hpp"

#include "graph/graph.hpp"
#include "keptech/buffers.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/maths/intersection.hpp"
#include "keptech/maths/sizes.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/drawCommands.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "shaders/keptech/geometry.hpp"

namespace kt {

  constexpr rhi::ImageFormat albedoFormat = rhi::ImageFormat::R8G8B8A8_UNORM;
  constexpr rhi::ImageFormat normalFormat = rhi::ImageFormat::R8G8B8A8_UNORM;
  constexpr rhi::ImageFormat materialFormat = rhi::ImageFormat::R8G8B8A8_UNORM;
  constexpr rhi::ImageFormat emissiveFormat = rhi::ImageFormat::R11G11B10_FLOAT;
  constexpr rhi::ImageFormat motionFormat = rhi::ImageFormat::R16G16B16A16_FLOAT;
  constexpr rhi::ImageFormat depthFormat = rhi::ImageFormat::D32_FLOAT;

  void GeometryPass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addColorOutput("kt::albedo", {.format = albedoFormat});
    self.addColorOutput("kt::normal", {.format = normalFormat});
    self.addColorOutput("kt::material", {.format = materialFormat});
    self.addColorOutput("kt::emissive", {.format = emissiveFormat});
    self.addColorOutput("kt::motion", {.format = motionFormat});
    self.setDepthStencilOutput("kt::depth", {.format = depthFormat});

    self.addUniformInput("kt::camera", rhi::PipelineStageFlags::VertexShader | rhi::PipelineStageFlags::FragmentShader);
    self.addStorageReadOnlyInput("kt::objects", sizeof(Object),
                                 rhi::PipelineStageFlags::VertexShader | rhi::PipelineStageFlags::FragmentShader);

    self.addMappedBuffer("kt::geom::drawCommands", sizeof(kt::rhi::DrawIndexedCommand) * 1000);
    self.addIndirectBufferInput("kt::geom::drawCommands");
  }

  bool GeometryPass::validate(const RenderPass&, RenderGraph& graph) const {
    if (!graph.hasBufferResource("kt::camera")) {
      KT_ERROR("Geometry pass requires a buffer resource named 'kt::camera'. Either add kt::DataPass or manage the camera buffer resource "
               "manually.");
      return false;
    }
    if (!graph.hasBufferResource("kt::objects")) {
      KT_ERROR("Geometry pass requires a buffer resource named 'kt::objects'. Either add kt::DataPass or manage the objects buffer "
               "resource manually.");
      return false;
    }

    return true;
  }

  void GeometryPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&) {
    albedoIndex = graph.getImageIndex("kt::albedo");
    normalIndex = graph.getImageIndex("kt::normal");
    materialIndex = graph.getImageIndex("kt::material");
    emissiveIndex = graph.getImageIndex("kt::emissive");

    motionIndex = graph.getImageIndex("kt::motion");
    depthIndex = graph.getImageIndex("kt::depth");
    drawCommandsIndex = graph.getBufferIndex("kt::geom::drawCommands");
    cameraIndex = graph.getBufferIndex("kt::camera");
    objectsIndex = graph.getBufferIndex("kt::objects");

    if (!pipeline) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::geometry)
          .addColorAttachment(albedoFormat)
          .addColorAttachment(normalFormat)
          .addColorAttachment(materialFormat)
          .addColorAttachment(emissiveFormat)
          .addColorAttachment(motionFormat)
          .setDepthAttachment(depthFormat)
          .setName("Geometry");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }

    staticObjects = graph.getUserData<Vec<Object>>(DataPass::STATIC_OBJECTS_KEY);
    dynamicObjects = graph.getUserData<Vec<Object>>(DataPass::DYNAMIC_OBJECTS_KEY);
    cameraData = graph.getUserData<components::Camera::Uniforms>(DataPass::CAMERA_DATA_KEY);
    // jitter = graph.getUserData<glm::vec2>("kt::data::jitter");

    KT_ASSERT(cameraData != nullptr, "Geometry pass requires a pointer to a camera data. Make sure that the DataPass is added "
                                     "to the render graph before the GeometryPass, or that \"kt::data::cameraData\" is set in the "
                                     "render graph user data before the GeometryPass was set up.");
  }

  void GeometryPass::prepare(RenderGraph& graph) {
    KT_PROFILE_FUNCTION

    auto frustum = cameraData->frustum;
    glm::vec3 camPos = cameraData->invViewMatrix[3];

    struct Cmd {
      kt::rhi::DrawIndexedCommand cmd;
      float distance;
    };

    Vec<Cmd> cmds;
    cmds.reserve(staticObjects->size() + dynamicObjects->size());
    for (uint32_t i = 0; i < staticObjects->size(); ++i) {
      auto& obj = (*staticObjects)[i];
      if (frustum.intersects(obj.submesh.boundingSphere) != IntersectionType::eNone) {
        auto diff = glm::vec3(obj.modelMatrix[3]) - camPos;
        float distance = glm::dot(diff, diff);

        cmds.emplace_back(rhi::DrawIndexedCommand{obj.submesh.indexCount, 1, obj.submesh.indexOffset, obj.submesh.vertexOffset, i},
                          distance);
      }
    }

    for (uint32_t i = 0; i < dynamicObjects->size(); ++i) {
      auto& obj = (*dynamicObjects)[i];
      if (frustum.intersects(obj.submesh.boundingSphere) != IntersectionType::eNone) {
        auto diff = glm::vec3(obj.modelMatrix[3]) - camPos;
        float distance = glm::dot(diff, diff);

        cmds.emplace_back(rhi::DrawIndexedCommand{obj.submesh.indexCount, 1, obj.submesh.indexOffset, obj.submesh.vertexOffset,
                                                  static_cast<uint32_t>(staticObjects->size() + i)},
                          distance);
      }
    }

    std::sort(cmds.begin(), cmds.end(), [](const Cmd& a, const Cmd& b) { return a.distance < b.distance; });

    Vec<kt::rhi::DrawIndexedCommand> drawCommands;
    drawCommands.reserve(cmds.size());
    std::transform(cmds.begin(), cmds.end(), std::back_inserter(drawCommands), [](const Cmd& c) { return c.cmd; });

    size_t drawCommandsBufferSize = drawCommands.size() * sizeof(kt::rhi::DrawIndexedCommand);
    {
      auto& drawCommandsBuffer = graph.getFrameBuffer(drawCommandsIndex);
      if (drawCommandsBuffer.size() < drawCommandsBufferSize) {
        graph.reallocateBuffer(drawCommandsIndex, drawCommandsBufferSize, false);
      }
    }
    auto& drawCommandsBuffer = graph.getFrameBuffer(drawCommandsIndex);
    memcpy(drawCommandsBuffer.mapping(), drawCommands.data(), drawCommandsBufferSize);

    drawCommandCount = static_cast<uint32_t>(drawCommands.size());
  }

  void GeometryPass::execute(RenderGraph& graph, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    auto& albedo = graph.getImage(albedoIndex);
    auto& normal = graph.getImage(normalIndex);
    auto& material = graph.getImage(materialIndex);
    auto& emissive = graph.getImage(emissiveIndex);
    auto& motion = graph.getImage(motionIndex);
    auto& depth = graph.getImage(depthIndex);

    if (drawCommandCount == 0) {
      cmd.clearColorImage(albedo, {0, 0, 0, 1});
      cmd.clearColorImage(normal, {0, 0, 0, 1});
      cmd.clearColorImage(material, {0, 0, 0, 1});
      cmd.clearColorImage(emissive, {0, 0, 0, 1});
      cmd.clearColorImage(motion, {0, 0, 0, 1});
      cmd.clearDepthStencilImage(depth, 0.0f, 0);
      return;
    }

    cmd.bindGraphicsPipeline(pipeline);
    cmd.setViewport({static_cast<float>(framebufferSize.x), static_cast<float>(framebufferSize.y)});
    cmd.setScissor({framebufferSize.x, framebufferSize.y});

    auto& buffers = kt::Buffers::get();

    cmd.bindGraphicsDescriptorSet(set);
    cmd.bindGraphicsDescriptorSet(buffers.descriptor, 1);

    std::array<rhi::CommandBuffer::ColorAttachmentDesc, 5> colorAttachments = {
        rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = albedo, .loadOp = rhi::LoadOp::Clear, .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}},
        rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = normal, .loadOp = rhi::LoadOp::Clear, .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}},
        rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = material, .loadOp = rhi::LoadOp::Clear, .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}},
        rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = emissive, .loadOp = rhi::LoadOp::Clear, .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}},
        rhi::CommandBuffer::ColorAttachmentDesc{.imageRef = motion, .loadOp = rhi::LoadOp::Clear, .clearColor = {0.0f, 0.0f, 0.0f, 1.0f}},
    };
    cmd.beginRendering(colorAttachments, rhi::CommandBuffer::DepthStencilAttachmentDesc{
                                             .imageRef = depth, .loadOp = rhi::LoadOp::Clear, .clearDepth = 0.0f, .clearStencil = 0});

    std::array<rhi::CommandBuffer::VertexBufferBinding, 2> vertexBindings = {
        rhi::CommandBuffer::VertexBufferBinding{.buffer = buffers.positions, .stride = sizeof(glm::vec3), .offset = 0},
        rhi::CommandBuffer::VertexBufferBinding{.buffer = buffers.vertexAttribs, .stride = sizeof(kt::VertexAttribs), .offset = 0},
    };
    cmd.bindVertexBuffers(vertexBindings);
    cmd.bindIndexBuffer(buffers.indices);

    cmd.drawIndexedIndirect(graph.getFrameBuffer(drawCommandsIndex), drawCommandCount);

    cmd.endRendering();
  }

  void GeometryPass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::geometry");
    pass.setInterface(this);
  }
} // namespace kt