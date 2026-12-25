#pragma once

#include "keptech/cameras/orbitCamera.hpp"
#include "keptech/components/camera.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/layers/layer.hpp"
#include "keptech/core/window.hpp"
#include "keptech/ecs/context.hpp"
#include "keptech/rhi/rhi.hpp"
#include "pass.hpp"
#include <keptech/gltf/data.hpp>

class ExampleLayer : public kt::Layer {
public:
  ExampleLayer(kt::Window& window, kt::RenderGraph& builder, kt::rhi::RHI& rhi) : kt::Layer("Example Mesh Shader") {
    auto& scene = kt::Registry::getActive();

    auto monkeyMeshDataRes = kt::gltf::Data::fromFile(ASSET_DIR "meshes/monkey.glb");
    if (!monkeyMeshDataRes) {
      KT_ABORT("Failed to load monkey mesh: {}", monkeyMeshDataRes.error());
    }

    auto monkeyUploadRes = monkeyMeshDataRes.value().upload();
    if (!monkeyUploadRes) {
      KT_ABORT("Failed to upload monkey mesh: {}", monkeyUploadRes.error());
    }
    auto& monkeyUpload = monkeyUploadRes.value();

    rhi.waitCopyIdle();

    auto monkey = scene.create("Monkey");
    monkeyUpload.scene.addToEcsScene(scene, monkey);

    auto camera = scene.create("Camera");
    camera.emplace<kt::components::Transform>()
        .getLocalMut(camera)
        .translate(glm::vec3(12.0f, 4.0f, 4.0f))
        .lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

    auto& camComp =
        camera.emplace<kt::components::Camera>(kt::components::PerspectiveType::Standard, kt::components::Camera::Params::Common{},
                                               kt::components::Camera::Params::Perspective{
                                                   .fovY = glm::radians(60.f),
                                               });
    camComp.sizeToWindowSize(window.getRenderSize());

    using kt::ecs::literals::operator""_hs;

    scene.ctx().emplace_as<kt::Entity>("activeCamera"_hs, camera);

    orbitController = kt::cameras::OrbitCameraController(camera, 3, true);

    dataPass.addToGraph(builder);

    auto& meshPassB = builder.addPass("Mesh Shader");
    meshPassB.setInterface(&meshPass);

    builder.setBackbufferSource("color");
  }

  void onUpdate(kt::Timestep ts) final { orbitController.update(ts); }

  void onEvent(kt::Event& event, kt::Timestep ts) final {
    if (orbitController.handleEvent(event, ts))
      return;
  }

private:
  kt::cameras::OrbitCameraController orbitController{};

  kt::DataPass dataPass{};
  MeshPass meshPass{};
};