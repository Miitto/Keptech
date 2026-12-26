#pragma once

#include "keptech/std/slotmap.hpp"
#include <entt/entity/registry.hpp>
#include <entt/meta/factory.hpp>
#include <string>

namespace kt {
  namespace ecs {
    /// Defined in keptech/ecs/context.hpp
    class Ctx;

    template <typename T> using MetaFactory = entt::meta_factory<T>;
  } // namespace ecs

  class Entity;

  class Registry : public entt::registry {
  public:
    Registry();

    Entity create(); // NOLINT. Intended shadowing of entt::registry::create() to return kt::Entity instead of entt::entity.
    Entity create(const std::string& name);
    Entity create(std::string&& name);

    void setActive();
    [[nodiscard]] static Registry& getActive();
    bool hasActive() const;
    bool isActive() const;

    ecs::Ctx& ctx(); // NOLINT. Intended shadowing of entt::registry::ctx() to return kt::ecs::Ctx instead of entt::registry::context.
    [[nodiscard]] const ecs::Ctx& ctx() const; // NOLINT. Intended shadowing

    static SlotmapHandle registerOnNewRegistryCallback(std::function<void(Registry&)> callback);

    static void unregisterOnNewRegistryCallback(SlotmapHandle handle);

    void runOnNewRegistryCallbacks();

  private:
    static Registry* activeRegistry;
    static Slotmap<std::function<void(Registry&)>> onNewRegistryCallbacks;
  };
} // namespace kt