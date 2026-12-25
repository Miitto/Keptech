#include "registry.hpp"

#include "context.hpp"
#include "ecs-logger.hpp"
#include "entity.hpp"
#include "keptech/components/name.hpp"

namespace kt {
  Registry* Registry::activeRegistry = nullptr;
  Slotmap<std::function<void(Registry&)>> Registry::onNewRegistryCallbacks{};

  Registry::Registry() { runOnNewRegistryCallbacks(); }

  Entity Registry::create() {
    auto handle = entt::registry::create();
    return Entity(*this, handle);
  }

  Entity Registry::create(const std::string& name) {
    auto handle = entt::registry::create();
    emplace<components::Name>(handle, name);
    return Entity(*this, handle);
  }

  Entity Registry::create(std::string&& name) {
    auto handle = entt::registry::create();
    emplace<components::Name>(handle, std::move(name));
    return Entity(*this, handle);
  }
  void Registry::setActive() { activeRegistry = &*this; }

  [[nodiscard]] Registry& Registry::getActive() {
    ECS_ASSERT(activeRegistry, "No active registry");
    return *activeRegistry;
  }

  bool Registry::hasActive() const { return activeRegistry != nullptr; }
  bool Registry::isActive() const { return activeRegistry == this; }
  ecs::Ctx& Registry::ctx() { return static_cast<ecs::Ctx&>(entt::registry::ctx()); }
  [[nodiscard]] const ecs::Ctx& Registry::ctx() const { return static_cast<const ecs::Ctx&>(entt::registry::ctx()); }

  SlotmapHandle Registry::registerOnNewRegistryCallback(std::function<void(Registry&)> callback) {
    return onNewRegistryCallbacks.emplace(std::move(callback));
  }
  void Registry::unregisterOnNewRegistryCallback(SlotmapHandle handle) { onNewRegistryCallbacks.erase(handle); }

  void Registry::runOnNewRegistryCallbacks() {
    for (auto [handle, callback] : onNewRegistryCallbacks) {
      callback(*this);
    }
  }

} // namespace kt