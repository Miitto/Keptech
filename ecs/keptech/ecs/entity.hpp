#pragma once

#include "keptech/ecs/registry.hpp"
#include <entt/entity/handle.hpp>

namespace kt {
  using EntityHandle = entt::entity;
  inline constexpr EntityHandle INVALID_ENTITY_HANDLE = entt::null;

  class Entity : public entt::handle {
  public:
    Entity() = default;
    Entity(Registry& registry, EntityHandle handle) : entt::handle(registry, handle) {}
    Entity(entt::registry& registry, EntityHandle handle) : entt::handle(registry, handle) {}
  };
} // namespace kt
