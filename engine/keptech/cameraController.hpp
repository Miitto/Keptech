#pragma once

#include <keptech/components/camera.hpp>
#include <keptech/components/transform.hpp>
#include <keptech/core/base.hpp>
#include <keptech/core/events/event.hpp>
#include <keptech/core/scene.hpp>
#include <keptech/ecs/entity.hpp>

namespace kt {
  class CameraController {
  public:
    CameraController() = default;
    CameraController(const CameraController&) = default;
    CameraController(CameraController&&) = delete;
    CameraController& operator=(const CameraController&) = default;
    CameraController& operator=(CameraController&&) = delete;
    virtual ~CameraController() = default;

    CameraController(ecs::Entity entity) { attachTo(entity); }

    [[nodiscard]] bool isValid() const {
      if (!cameraEntity.isValid())
        return false;

      return cameraEntity.hasAllComponents<components::Transform, components::Camera>();
    }

    bool attachTo(ecs::Entity entity) {
      if (!entity.isValid())
        return false;
      if (!entity.hasAllComponents<components::Transform, components::Camera>())
        return false;
      this->cameraEntity = entity;
      return true;
    }

    virtual bool handleEvent(Event& event, Timestep ts) = 0;
    virtual void update(Timestep) {}

    void onViewportResize(glm::uvec2 newSize, bool syncWindowAspect = true) {
      if (!isValid())
        return;
      auto& cam = cameraEntity.getComponents<components::Camera>();
      cam.sizeToWindowSize(newSize, syncWindowAspect);
    }

  protected:
    ecs::Entity cameraEntity{};
  };
} // namespace kt
