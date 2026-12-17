#pragma once

#include "keptech/cameras/orbitCamera.hpp"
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
#include "keptech/passes/ssr.hpp"
#include "keptech/rhi/rhi.hpp"

class ExampleLayer : public kt::Layer {
public:
  ExampleLayer(kt::Window& window, kt::RenderGraph& builder, kt::rhi::RHI& rhi) : kt::Layer("Example Mesh Shader") {
    // Get a quick reference to the active scene.
    auto& scene = kt::Scene::active();

    // Load the sphere mesh onto the GPU.
    auto sphereDataRes = kt::gltf::Data::fromFile(ASSET_DIR "meshes/Sphere.glb");
    if (!sphereDataRes) {
      KT_ABORT("Failed to load sphere mesh: {}", sphereDataRes.error());
    }
    auto& sphereData = sphereDataRes.value();

    auto sphereUploadRes = sphereData.upload();
    if (!sphereUploadRes) {
      KT_ABORT("Failed to upload sphere mesh: {}", sphereUploadRes.error());
    }
    auto& sphereUpload = sphereUploadRes.value();
    KT_DEBUG("Uploading sphere mesh to GPU with fence value {}", sphereUpload.waitValue);

    auto envMapRes = kt::EnvMap::fromEquirectangular("Driveway", ASSET_DIR "textures/tree_lined_driveway_4k.hdr");

    if (!envMapRes) {
      KT_ABORT("Failed to create environment map: {}", envMapRes.error());
    }

    auto& [envMap, graphicsWaitValue, images, descriptors] = envMapRes.value();

    rhi.waitGraphicsIdle();

    dataPass.setEnvironmentMap(envMap);

    auto sphereMesh = sphereUpload.scene.meshes[0];

    auto createSphere = [&](std::string name, glm::vec3 position, const kt::Material& material) {
      auto entity = scene.createEntity(name);
      entity.addComponent<kt::components::Transform>().getLocalMut().setPosition(position);
      entity.addComponent<kt::Mesh>(sphereMesh);
      kt::Vec<kt::Material> materialVec{material};
      entity.addComponent<kt::components::Material>(materialVec);
    };

    auto createMaterial = [&](glm::vec4 albedo, float metallic, float roughness) {
      kt::Material material{};
      material.albedoFactor = albedo;
      material.metFactor = metallic;
      material.roughFactor = roughness;
      return material;
    };

    std::array<kt::Material, 4> materials = {
        createMaterial(glm::vec4{1.f, 0.f, 0.f, 1.f}, 0.0f, 0.5f),
        createMaterial(glm::vec4{0.f, 1.f, 0.f, 1.f}, 0.5f, 0.5f),
        createMaterial(glm::vec4{0.f, 0.f, 1.f, 1.f}, 1.0f, 0.5f),
        createMaterial(glm::vec4{1.f, 1.f, 0.f, 1.f}, 0.5f, 0.1f),
    };

    kt::Material::upload(materials);

    createSphere("Red Sphere", glm::vec3{-1.f, -1.f, 0.f}, materials[0]);
    createSphere("Green Sphere", glm::vec3{1.f, -1.f, 0.f}, materials[1]);
    createSphere("Blue Sphere", glm::vec3{-1.f, 1.f, 0.f}, materials[2]);
    createSphere("Yellow Sphere", glm::vec3{1.f, 1.f, 0.f}, materials[3]);

    // Create an entity for a point light.
    lightEntity = scene.createEntity("Point Light");
    // Add a transform to the light and move it up 4 units.
    lightEntity.addComponent<kt::components::Transform>().getLocalMut().translate(glm::vec3(0.0f, 4.0f, 0.0f));
    // Add the point light component to the light entity. This is a simple point light with a blueish color, intensity of 1, and radius
    // of 10.
    lightEntity.addComponent<kt::components::PointLight>(glm::vec3{.5f, .5f, .7f}, 1.f, 10.f);

    // Create an entity for a camera.
    auto camera = scene.createEntity("Camera");
    // Add a transform to the camera.
    camera.addComponent<kt::components::Transform>()
        .getLocalMut()
        .translate(glm::vec3(12.0f, 4.0f, 4.0f))
        .lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

    // Add the camera component to the camera entity. This is a perspective camera with a 90 degree field of view.
    // All camera types are contained within the same `Camera` component.
    auto& camComp =
        camera.addComponent<kt::components::Camera>(kt::components::PerspectiveType::Standard, kt::components::Camera::Params::Common{},
                                                    kt::components::Camera::Params::Perspective{
                                                        .fovY = glm::radians(60.f),
                                                    });
    // Size the camera to the window size so that the aspect ratio is correct.
    // The camera uniforms also contain this viewport size for convinience.
    camComp.sizeToWindowSize(window.getRenderSize());

    // Make this camera the active camera. The active camera is the one that the renderer will use for its inbuilt render passes, and will
    // always write out the active camera's uniforms.
    scene.useCamera(camera);

    // There are two inbuilt camera controllers in Keptech: `OrbitCameraController` and `FreeCameraController`. They take user input (as
    // seen in the `onEvent` function below) and update the camera's transform accordingly. Here we use an orbit camera controller, which
    // orbits around a target point.
    orbitController = kt::cameras::OrbitCameraController(camera, 3, true);

    dataPass.addToGraph(builder);
    geomPass.addToGraph(builder);
    lightPass.addToGraph(builder);
    ssaoPass.addToGraph(builder);
    lightCombinePass.addToGraph(builder);
    skyboxPass.addToGraph(builder, "kt::lit");
    colorGradePass.addToGraph(builder, "kt::skybox");
    ssrPass.addToGraph(builder, "kt::colorGraded");

    auto& fxaaOptions = fxaaPass.getOptions();
    fxaaOptions.lumaInAlpha = true;
    fxaaPass.addToGraph(builder, "kt::ssr");
    // Here we set the backbuffer source for the render graph. This determines which render pass output will be used as the final image to
    // present to the screen. The geometry pass outputs to multiple G-buffers, and we can choose which one to use as the final output.
    //
    // We also read the environment variable `KT_SURFACE` to allow the user to override this default. Try setting `KT_SURFACE=kt::normal`
    // before running this example to see the normal buffer instead.
    const char* backBufferSourceEnv = std::getenv("KT_SURFACE");

    builder.setBackbufferSource(backBufferSourceEnv ? backBufferSourceEnv : "kt::antialiased");

    /// Set the render resolution to the swapchain size. Less efficient but means we can directly copy the backbuffer source to the
    /// swapchain without adding a resize pass. In a more complete example, there would be more than one pass, and the last pass would
    /// output to a swapchain relative image. In normal usage, having a seperate variable for the render resolution means that every
    /// render target does not need to be recreated when the window is resized.
    builder.setRenderResolution(rhi.getSwapchainSize());

    // Debug pass should always be added last so it can read from all the other passes. It uses the backbuffer source at the time it was
    // added to the graph as the dependency tree root.
    debugPass.addToGraph(builder);
  }

  // The `onUpdate` function is called every frame, and is where we update the camera controller. The camera controller will update the
  // camera's transform based on user input, which is handled in the `onEvent` function below.
  void onUpdate(kt::Timestep ts) final {
    orbitController.update(ts);

    auto& lightComp = lightEntity.getComponents<kt::components::PointLight>();
    if (ImGui::Begin("Light Controls")) {
      ImGui::ColorEdit3("Light Color", &lightComp.color[0]);
      ImGui::SliderFloat("Light Intensity", &lightComp.intensity, 0.0f, 10.0f);
      ImGui::SliderFloat("Light Radius", &lightComp.radius, 0.1f, 100.0f);
    }
    ImGui::End();
  }

  // The `onEvent` function is called every time an event occurs, such as a key press or mouse movement. We pass the event to the camera
  // controller, which will handle it if it is relevant to the camera. If the camera controller handles the event, we return early to
  // prevent further processing of the event (although this is not strictly necessary in this case, as we don't do anything else
  // regardless).
  void onEvent(kt::Event& event, kt::Timestep ts) final {
    if (orbitController.handleEvent(event, ts))
      return;

    kt::EventDispatcher dispatcher(event);
    dispatcher.dispatch<kt::WindowResizeEvent>([&](kt::WindowResizeEvent& e) {
      kt::RenderGraph::getActiveGraph().onResolutionChanged(e.size);

      return kt::Propagation::Bubble;
    });
  }

private:
  kt::cameras::OrbitCameraController orbitController{};
  kt::DataPass dataPass{};
  kt::GeometryPass geomPass{};
  kt::LightPass lightPass{};
  kt::SsaoPass ssaoPass{};
  kt::LightCombinePass lightCombinePass{kt::LightCombinePass::Mode::Basic};
  kt::SkyboxPass skyboxPass{};
  kt::ColorGradePass colorGradePass{};
  kt::SsrPass ssrPass{};
  kt::FxaaPass fxaaPass{};
  kt::DebugPass debugPass{};
  kt::ecs::Entity lightEntity;
};