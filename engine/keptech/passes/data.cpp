#include "data.hpp"

#include "graph/graph.hpp"
#include "keptech/components/camera.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/ecs/context.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/mesh.hpp"

#ifdef near
#undef near
#endif

#ifdef far
#undef far
#endif

namespace kt {

  void DataPass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addMappedBuffer("kt::camera", sizeof(kt::components::Camera::Uniforms));
    self.addMappedBuffer("kt::objects", 1000 * sizeof(Object));
  }

  void DataPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&) {
    camIndex = graph.getBufferIndex("kt::camera");
    objectsIndex = graph.getBufferIndex("kt::objects");

    graph.setUserData(STATIC_OBJECTS_KEY, &staticObjects);
    graph.setUserData(DYNAMIC_OBJECTS_KEY, &dynamicObjects);
    graph.setUserData(CAMERA_DATA_KEY, &cameraData);
    graph.setUserData(JITTER_KEY, &jitter);
    screenSize = graph.getSwapchainSize();
  }

  float DataPass::haltonSequence(int index, int base) {
    float result = 0.0f;
    float f = 1.0f;
    int i = index;
    while (i > 0) {
      f /= base;
      result += f * (i % base);
      i /= base;
    }
    return result;
  }

  void DataPass::calcJitter() {
    jitter[0] = (haltonSequence(jitterIndex, 2) - 0.5f) * 2.0f / screenSize.x;
    jitter[1] = (haltonSequence(jitterIndex, 3) - 0.5f) * 2.0f / screenSize.y;
    jitterIndex = (jitterIndex + 1) % jitterSequenceLength; // Cycle through the first 8 values of the Halton sequence
  }

  void DataPass::prepare(RenderGraph& graph) {
    KT_PROFILE_FUNCTION

    calcJitter();

    auto& scene = Registry::getActive();
    auto staticObjectsView = scene.view<Mesh, components::Material, components::Transform, components::TransformStaticTag>();
    auto dynamicObjectsView = scene.view<Mesh, components::Material, components::Transform>(entt::exclude<components::TransformStaticTag>);
    staticObjects.clear();
    dynamicObjects.clear();
    Vec<GpuObject> gpuObjects;
    gpuObjects.reserve(staticObjectsView.size_hint() + dynamicObjectsView.size_hint());
    staticObjects.reserve(staticObjectsView.size_hint());
    dynamicObjects.reserve(dynamicObjectsView.size_hint());
    for (const auto& [entity, mesh, material, transform] : staticObjectsView.each()) {
      for (auto [idxI, submesh] : mesh.getSubmeshes() | std::views::enumerate) {
        size_t idx = static_cast<size_t>(idxI);
        gpuObjects.push_back({.modelMatrix = transform.getGlobal(),
                              .prevModelMatrix = transform.getPrevGlobal(),
                              .meshIndex = submesh.id,
                              .materialIndex = material.size() > idx ? material[idx].id : submesh.defaultMaterial.id});
        auto s = submesh;
        s.boundingSphere = s.boundingSphere.apply(transform.getGlobal());
        staticObjects.push_back({.modelMatrix = transform.getGlobal(), .submesh = s});
      }
    }

    for (const auto& [entity, mesh, material, transform] : dynamicObjectsView.each()) {
      for (auto [idxI, submesh] : mesh.getSubmeshes() | std::views::enumerate) {
        size_t idx = static_cast<size_t>(idxI);
        gpuObjects.push_back({.modelMatrix = transform.getGlobal(),
                              .prevModelMatrix = transform.getPrevGlobal(),
                              .meshIndex = submesh.id,
                              .materialIndex = material.size() > idx ? material[idx].id : submesh.defaultMaterial.id});
        auto s = submesh;
        s.boundingSphere = s.boundingSphere.apply(transform.getGlobal());
        dynamicObjects.push_back({.modelMatrix = transform.getGlobal(), .submesh = s});
      }
    }

    using kt::ecs::literals::operator""_hs;
    auto cam = scene.ctx().get_or_emplace_as<Entity>("activeCamera"_hs, {});

    auto& camT = cam.get_or_emplace<components::Transform>();
    auto& camC = cam.get_or_emplace<components::Camera>(kt::components::PerspectiveType::Standard, kt::components::Camera::Params::Common{},
                                                        kt::components::Camera::Params::Perspective{}, graph.getRenderResolution());

    cameraData.invViewMatrix = camT.getGlobal();
    cameraData.viewMatrix = glm::inverse(cameraData.invViewMatrix);
    camC.recalculateProjectionMatrix();
    cameraData.projectionMatrix = camC.getProjectionMatrix();
    // cameraData.projectionMatrix[2][0] += jitter.x; // Jitter projection matrix for TAA
    // cameraData.projectionMatrix[2][1] += jitter.y;
    cameraData.invProjectionMatrix = glm::inverse(cameraData.projectionMatrix);
    cameraData.viewProjectionMatrix = cameraData.projectionMatrix * cameraData.viewMatrix;
    cameraData.invViewProjectionMatrix = glm::inverse(cameraData.viewProjectionMatrix);
    cameraData.envMapIndex = envMap.getEnvMap().getTextureHandle().textureIndex();
    cameraData.envMapIrrIndex = envMap.getEnvMapIrr().getTextureHandle().textureIndex();
    cameraData.envMapPreFilterIndex = envMap.getEnvMapPreFilter().getTextureHandle().textureIndex();
    cameraData.nearPlane = camC.getParams().common.planes.near;
    cameraData.farPlane = camC.getParams().common.planes.far;
    cameraData.jitter = jitter;
    cameraData.frustum = Frustum::fromViewProjectionMatrix(cameraData.viewProjectionMatrix);

    auto& camBuffer = graph.getFrameBuffer(camIndex);
    memcpy(camBuffer.mapping(), &cameraData, sizeof(components::Camera::Uniforms));

    size_t objectBufferSize = gpuObjects.size() * sizeof(GpuObject);
    {
      auto& objectBuffer = graph.getFrameBuffer(objectsIndex);
      if (objectBuffer.size() < objectBufferSize) {
        graph.reallocateBuffer(objectsIndex, objectBufferSize, false);
      }
    }
    auto& objectBuffer = graph.getFrameBuffer(objectsIndex);
    memcpy(objectBuffer.mapping(), gpuObjects.data(), objectBufferSize);
  }

  void DataPass::addToGraph(RenderGraph& graph) {
    auto& pass = graph.addPass("kt::data", QueueType::Cpu);
    pass.setInterface(this);
  }
} // namespace kt