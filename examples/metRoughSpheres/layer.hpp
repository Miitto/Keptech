#pragma once

#include "keptech/cameras/freeCamera.hpp"
#include "keptech/components/camera.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/events/event.hpp"
#include "keptech/core/events/window.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/core/layers/layer.hpp"
#include "keptech/core/window.hpp"
#include "keptech/ecs/context.hpp"
#include "keptech/envMap.hpp"
#include "keptech/gltf/data.hpp"
#include "keptech/gltf/scene.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/passes/colorGrade.hpp"
#include "keptech/passes/debug.hpp"
#include "keptech/passes/defaultDeferred.hpp"
#include "keptech/passes/fxaa.hpp"
#include "keptech/passes/skybox.hpp"
#include "keptech/rhi/rhi.hpp"

class SpheresLayer : public kt::Layer {
public:
  SpheresLayer(kt::Window& window, kt::RenderGraph& builder, kt::rhi::RHI& rhi) : kt::Layer("Example Spheres") {
    auto& scene = kt::Registry::getActive();

    auto spheresDataRes = kt::gltf::Data::fromFile(ASSET_DIR "meshes/MetalRoughSpheres.glb");
    KT_REQUIRE(spheresDataRes, "Failed to load spheres mesh: {}", spheresDataRes.error());
    auto& spheresData = spheresDataRes.value();

    auto spheresUploadRes = spheresData.upload();
    KT_REQUIRE(spheresUploadRes, "Failed to upload spheres mesh: {}", spheresUploadRes.error());
    auto& spheresUpload = spheresUploadRes.value();

    auto envMapRes = kt::EnvMap::fromEquirectangular("Driveway", ASSET_DIR "textures/tree_lined_driveway_4k.hdr");

    KT_REQUIRE(envMapRes, "Failed to create environment map: {}", envMapRes.error());

    auto& [envMap, graphicsWaitValue, images, descriptors] = envMapRes.value();

    rhi.waitCopyIdle();
    rhi.waitGraphicsIdle();

    auto spheresEntity = scene.create("Spheres");
    spheresUpload.scene.addToEcsScene(scene, spheresEntity);

    spheresEntity.get<kt::components::Transform>().getLocalMut(spheresEntity).resize(glm::vec3(5.f));

    defaultDeferredPasses.data.setEnvironmentMap(envMap);

    auto camera = scene.create("Camera");
    camera.emplace<kt::components::Transform>().getLocalMut(camera).translate(glm::vec3(0.f, 1.8f, 28.f)).lookAt(glm::vec3(0.f, 1.8f, 0.f));

    auto& camComp =
        camera.emplace<kt::components::Camera>(kt::components::PerspectiveType::Standard, kt::components::Camera::Params::Common{},
                                               kt::components::Camera::Params::Perspective{
                                                   .fovY = glm::radians(60.f),
                                               });
    camComp.sizeToWindowSize(window.getRenderSize());

    using kt::ecs::literals::operator""_hs;
    scene.ctx().emplace_as<kt::Entity>("activeCamera"_hs, camera);
    freeController = kt::cameras::FreeCameraController(camera, 3, true);

    defaultDeferredPasses.addToGraph(builder);
    skyboxPass.addToGraph(builder, "kt::lit");
    colorGradePass.addToGraph(builder, "kt::skybox");
    fxaaPass.getOptions().lumaInAlpha = true;
    fxaaPass.addToGraph(builder, "kt::colorGraded");

    const char* backBufferSourceEnv = std::getenv("KT_SURFACE");

    builder.setBackbufferSource(backBufferSourceEnv ? backBufferSourceEnv : "kt::antialiased");

    builder.setRenderResolution(rhi.getSwapchainSize());

    debugPass.addToGraph(builder);
  }

  void onUpdate(kt::Timestep ts) final { freeController.update(ts); }

  void onEvent(kt::Event& event, kt::Timestep ts) final {
    if (freeController.handleEvent(event, ts))
      return;

    kt::EventDispatcher dispatcher(event);
    dispatcher.dispatch<kt::WindowResizeEvent>([&](kt::WindowResizeEvent& e) {
      kt::RenderGraph::getActiveGraph().onResolutionChanged(e.size);

      return kt::Propagation::Bubble;
    });
  }

private:
  kt::cameras::FreeCameraController freeController{};
  kt::DefaultDeferredPasses defaultDeferredPasses{};
  kt::SkyboxPass skyboxPass{};
  kt::ColorGradePass colorGradePass{};
  kt::FxaaPass fxaaPass{};
  kt::DebugPass debugPass{};
};