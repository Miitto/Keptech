#include "data.hpp"

#include "graph/graph.hpp"
#include "keptech/components/camera.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/mesh.hpp"
#include "keptech/scene.hpp"


namespace kt {

  void DataPass::setupDependencies(RenderPass& self, RenderGraph&) {
    self.addMappedBuffer("kt::camera", sizeof(kt::components::Camera::Uniforms));
    self.addMappedBuffer("kt::objects", 1000 * sizeof(Object));
  }

  void DataPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool) {
    camIndex = graph.getBufferIndex("kt::camera");
    objectsIndex = graph.getBufferIndex("kt::objects");

    graph.setUserData("kt::data::writtenObjects", &objects);
    graph.setUserData("kt::data::cameraFrustum", &cameraFrustum);
    graph.setUserData("kt::data::jitter", &jitter);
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

    auto& scene = Scene::active();
    auto view = scene.view<Mesh, components::Material, components::Transform>();
    objects.clear();
    Vec<GpuObject> gpuObjects;
    gpuObjects.reserve(view.size_hint());
    objects.reserve(view.size_hint());
    for (const auto& [entity, mesh, material, transform] : view.each()) {
      for (auto [idxI, submesh] : mesh.getSubmeshes() | std::views::enumerate) {
        size_t idx = static_cast<size_t>(idxI);
        gpuObjects.push_back({.modelMatrix = transform.getGlobal(),
                              .prevModelMatrix = transform.getPrevGlobal(),
                              .meshIndex = submesh.id,
                              .materialIndex = material.size() > idx ? material[idx].id : submesh.defaultMaterial.id});
        auto s = submesh;
        s.boundingSphere = s.boundingSphere.apply(transform.getGlobal());
        objects.push_back({.modelMatrix = transform.getGlobal(), .submesh = s});
      }
    }
    // std::cout << "Jitter x: " << jitter.x << ", Jitter y: " << jitter.y << std::endl;
    components::Camera::Uniforms camUniforms{};
    auto cam = scene.getActiveCamera();
    auto [camT, camC] = cam.getComponents<components::Transform, components::Camera>();
    camUniforms.invViewMatrix = camT.getGlobal();
    camUniforms.viewMatrix = glm::inverse(camUniforms.invViewMatrix);
    camC.recalculateProjectionMatrix();
    camUniforms.projectionMatrix = camC.getProjectionMatrix();
    // camUniforms.projectionMatrix[2][0] += jitter.x; // Jitter projection matrix for TAA
    // camUniforms.projectionMatrix[2][1] += jitter.y;
    camUniforms.invProjectionMatrix = glm::inverse(camUniforms.projectionMatrix);
    camUniforms.viewProjectionMatrix = camUniforms.projectionMatrix * camUniforms.viewMatrix;
    camUniforms.invViewProjectionMatrix = glm::inverse(camUniforms.viewProjectionMatrix);
    camUniforms.envMapIndex = envMap.getEnvMap().getTextureHandle();
    camUniforms.envMapIrrIndex = envMap.getEnvMapIrr().getTextureHandle();
    camUniforms.envMapPreFilterIndex = envMap.getEnvMapPreFilter().getTextureHandle();
    camUniforms.jitter = jitter;
    camUniforms.frustum = maths::Frustum::fromViewProjectionMatrix(camUniforms.viewProjectionMatrix);

    cameraFrustum = camUniforms.frustum;

    auto& camBuffer = graph.getFrameBuffer(camIndex);
    memcpy(camBuffer.mapping(), &camUniforms, sizeof(components::Camera::Uniforms));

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