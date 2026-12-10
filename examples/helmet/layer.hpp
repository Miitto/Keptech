#pragma once

#include "keptech/cameras/freeCamera.hpp"
#include "keptech/components/camera.hpp"
#include "keptech/components/pointLight.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/events/event.hpp"
#include "keptech/core/events/window.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/core/layers/layer.hpp"
#include "keptech/core/scene.hpp"
#include "keptech/core/window.hpp"
#include "keptech/envMap.hpp"
#include "keptech/gltf/data.hpp"
#include "keptech/gltf/scene.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/passes/colorGrade.hpp"
#include "keptech/passes/debug.hpp"
#include "keptech/passes/fxaa.hpp"
#include "keptech/passes/geometry.hpp"
#include "keptech/passes/lightCombine.hpp"
#include "keptech/passes/lights.hpp"
#include "keptech/passes/skybox.hpp"
#include "keptech/passes/ssao.hpp"
#include "keptech/rhi/rhi.hpp"

class HelmetLayer : public kt::Layer {
public:
  HelmetLayer(kt::Window& window, kt::RenderGraph& builder, kt::rhi::RHI& rhi) : kt::Layer("Example helmet") {
    auto& scene = kt::Scene::active();

    auto helmetDataRes = kt::gltf::Data::fromFile(ASSET_DIR "meshes/Helmet.glb");
    KT_REQUIRE(helmetDataRes, "Failed to load helmet mesh: {}", helmetDataRes.error());
    auto& helmetData = helmetDataRes.value();

    auto helmetUploadRes = helmetData.upload();
    KT_REQUIRE(helmetUploadRes, "Failed to upload helmet mesh: {}", helmetUploadRes.error());
    auto& helmetUpload = helmetUploadRes.value();

    auto envMapRes = kt::EnvMap::fromEquirectangular("Driveway", ASSET_DIR "textures/tree_lined_driveway_4k.hdr");

    KT_REQUIRE(envMapRes, "Failed to create environment map: {}", envMapRes.error());

    auto& [envMap, graphicsWaitValue, images, descriptors] = envMapRes.value();

    rhi.waitCopyIdle();
    rhi.waitGraphicsIdle();

    auto helmetEntity = scene.createEntity("Helmet");
    helmetUpload.scene.addToEcsScene(scene, helmetEntity);

    helmetEntity.getComponents<kt::components::Transform>().getLocalMut().resize(glm::vec3(25.f));

    dataPass.setEnvironmentMap(envMap);

    auto camera = scene.createEntity("Camera");
    camera.addComponent<kt::components::Transform>().getLocalMut().translate(glm::vec3(11.5f, 55.f, -5.f));

    auto& camComp =
        camera.addComponent<kt::components::Camera>(kt::components::PerspectiveType::Standard, kt::components::Camera::Params::Common{},
                                                    kt::components::Camera::Params::Perspective{
                                                        .fovY = glm::radians(90.f),
                                                    });
    camComp.sizeToWindowSize(window.getRenderSize());

    scene.useCamera(camera);
    freeController = kt::cameras::FreeCameraController(camera, 3, true);

    dataPass.addToGraph(builder);
    geomPass.addToGraph(builder);
    lightPass.addToGraph(builder);
    ssaoPass.addToGraph(builder);
    lightCombinePass.addToGraph(builder);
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
  kt::DataPass dataPass{};
  kt::GeometryPass geomPass{};
  kt::LightPass lightPass{};
  kt::SsaoPass ssaoPass{};
  kt::LightCombinePass lightCombinePass{};
  kt::SkyboxPass skyboxPass{};
  kt::ColorGradePass colorGradePass{};
  kt::FxaaPass fxaaPass{};
  kt::DebugPass debugPass{};
};