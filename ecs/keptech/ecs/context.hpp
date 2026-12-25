#pragma once

#include <entt/entity/helper.hpp>
#include <entt/entity/registry.hpp>

namespace kt::ecs {
  namespace literals {
    using namespace entt::literals;
  }

  class Ctx : public entt::registry::context {
  public:
    template <typename T> T& get_or_emplace(const T& value) {
      if (!contains<T>()) {
        emplace<T>(value);
      }
      return get<T>();
    }

    template <typename T> T& get_or_emplace(T&& value) {
      if (!contains<T>()) {
        emplace<T>(std::forward<T>(value));
      }
      return get<T>();
    }

    template <typename T> T& get_or_emplace_as(const entt::id_type& key, const T& value) {
      if (!contains<T>(key)) {
        emplace_as<T>(key, value);
      }
      return get<T>(key);
    }
  };
} // namespace kt::ecs