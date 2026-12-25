#pragma once

#include <keptech/components/camera.hpp>
#include <keptech/components/transform.hpp>
#include <keptech/core/base.hpp>
#include <keptech/core/events/event.hpp>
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

    CameraController(Entity entity) { attachTo(entity); }

    [[nodiscard]] bool isValid() const {
      if (!cameraEntity)
        return false;

      return cameraEntity.all_of<components::Transform, components::Camera>();
    }

    bool attachTo(Entity entity) {
      if (!entity)
        return false;
      if (!entity.all_of<components::Transform, components::Camera>())
        return false;
      this->cameraEntity = entity;
      return true;
    }

    virtual bool handleEvent(Event& event, Timestep ts) = 0;
    virtual void update(Timestep) {}

    void onViewportResize(glm::uvec2 newSize, bool syncWindowAspect = true) {
      if (!isValid())
        return;
      auto& cam = cameraEntity.get<components::Camera>();
      cam.sizeToWindowSize(newSize, syncWindowAspect);
    }

  protected:
    Entity cameraEntity{};
  };
} // namespace kt
