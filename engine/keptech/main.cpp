#include "components/castsShadows.hpp"
#include "components/pointLight.hpp"
#include "keptech/app.hpp"

#include "keptech/buffers.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/gui.h"
#include "keptech/core/layers/layerStack.hpp"
#include "keptech/ecs/literals.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/input.hpp"
#include "keptech/physics/system.hpp"
#include "keptech/rhi/rhi.hpp"
#include <expected>
#include <imgui/backends/imgui_impl_sdl3.h>
#include <imgui/imgui.h>
#include <keptech/core/kt-logger.hpp>
#include <keptech/core/profile.hpp>

using namespace kt;

int main() {
  if (!Window::init()) {
    KT_CRITICAL("Failed to initialize windowing system");
    return -1;
  }
  auto info = configureApp();

  Window window(info.window);

  bool exitCleanly = false;
  {
    KT_DEBUG("Initializing physics system");
    kt::phys::PhysicsSystem::initialize();

    KT_DEBUG("Creating renderer");
    kt::Result<void, rhi::RhiInitError> rhiRes = rhi::RHI::init(info.renderer, window);
    if (!rhiRes) {
      KT_CRITICAL("Failed to create RHI: {}", rhiRes.error());
      return -1;
    }
    KT_DEBUG("RHI created successfully");

    kt::Buffers::get().init();

    RenderGraph rg{};

    auto& rhi = rhi::RHI::get();

    rg.setRenderResolution(window.getDisplaySize());
    rg.setSwapchainSize(rhi.getSwapchainSize());
    rg.setSwapchainFormat(rhi.getSwapchainFormat());

    LayerStack layerStack{};

    Registry mainRegistry{};
    mainRegistry.setActive();

    auto setupRes = setupAppLayers(layerStack, window, rg, rhi);
    if (!setupRes) {
      KT_CRITICAL("Failed to set up application layers: {}", setupRes.error());
      return -1;
    }

    auto renderGroupCallback = [](Registry& registry) { registry.group<components::Transform, components::TransformDirtyTag>(); };
    mainRegistry.registerOnNewRegistryCallback(renderGroupCallback);

    mainRegistry.runOnNewRegistryCallbacks();

    rg.build();

    rg.setActiveGraph(&rg);

    auto& io = ImGui::GetIO();

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | // Enable Keyboard Controls
                      ImGuiConfigFlags_DockingEnable;      // Enable Docking

    // Any UP event is not included, as it's preferable to handle them
    // regardless of if ImGui wants input.
    auto isKeyboardEvent = [](WindowEvent event) {
      switch (event.type) {
      case SDL_EVENT_KEY_DOWN:
      case SDL_EVENT_TEXT_INPUT:
        return true;
      default:
        return false;
      }
    };

    auto isMouseEvent = [](WindowEvent event) {
      switch (event.type) {
      case SDL_EVENT_MOUSE_MOTION:
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
      case SDL_EVENT_MOUSE_WHEEL:
      case SDL_EVENT_FINGER_DOWN:
      case SDL_EVENT_FINGER_MOTION:
        return true;
      default:
        return false;
      }
    };

    auto& input = Input::get();
    auto inputProcessEvent = [&](SDL_Event& event) {
      switch (event.type) {
      case SDL_EVENT_KEY_DOWN: {
        if (event.key.repeat)
          break;
        uint32_t key = event.key.key;
        input.registerKeyPress(static_cast<Key>(key));
      } break;
      case SDL_EVENT_KEY_UP: {
        if (event.key.repeat)
          break;
        uint32_t key = event.key.key;
        input.registerKeyRelease(static_cast<Key>(key));
      } break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        uint8_t button = event.button.button;
        input.registerMouseButtonPress(button);
      } break;
      case SDL_EVENT_MOUSE_BUTTON_UP: {
        uint8_t button = event.button.button;
        input.registerMouseButtonRelease(button);
      } break;
      default: {
      } break;
      }
    };

    auto now = std::chrono::high_resolution_clock::now();

    kt::WindowEvent event;
    while (true) {
      KT_PROFILE_SCOPE("Main Loop");
      KT_TRACE("Starting frame");
      auto newTime = std::chrono::high_resolution_clock::now();

      float dt = std::chrono::duration<float, std::chrono::milliseconds::period>(newTime - now).count();

      now = newTime;
      while (window.pollEvent(event)) {
        KT_PROFILE_SCOPE("Event Processing");
        ImGui_ImplSDL3_ProcessEvent(&event);
        if ((io.WantCaptureKeyboard && isKeyboardEvent(event)) || (io.WantCaptureMouse && isMouseEvent(event))) {
          KT_TRACE("Event sent to ImGui");
          continue;
        }
        inputProcessEvent(event);

        if (event.type == SDL_EVENT_WINDOW_RESIZED) {
          KT_DEBUG("Window resized to {}x{}", event.window.data1, event.window.data2);
          auto newSize = glm::uvec2{static_cast<uint32_t>(event.window.data1), static_cast<uint32_t>(event.window.data2)};
          rhi.onResize();
          rg.onSwapchainSizeChanged(rhi.getSwapchainSize());
        }

        auto eventPtr = Event::fromSdl(event);
        if (eventPtr.get() == nullptr) {
          continue;
        }
        KT_TRACE("Polled event: {}", eventPtr->getType());
        layerStack.onEvent(*eventPtr, dt);
      }

      if (window.shouldClose()) {
        exitCleanly = true;
        break;
      }

      rhi.newFrame();

      layerStack.onUpdate(dt);

      kt::gui::Frame::processInputPassthrough();

      rg.execute(dt);

      input.endFrame();

      KT_TRACE("Frame complete");
    }

    KT_INFO("Starting shutdown");
    rg.destroy();
    kt::Buffers::get().~Buffers();
  }
  kt::rhi::RHI::get().shutdown();
  Window::shutdown();

  KT_INFO("Shutdown complete");

  return exitCleanly;
}
