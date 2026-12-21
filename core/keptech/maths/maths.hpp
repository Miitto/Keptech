#pragma once

#include <type_traits>

namespace kt {
  template <typename S, typename A>
    requires std::is_integral_v<S> && std::is_integral_v<A>
  S roundToAlignment(S size, A alignment) {
    S a = static_cast<S>(alignment);
    return (size + a - 1) & ~(a - 1);
  }

  uint32_t calcMipLevels(glm::uvec2 size);
  uint32_t calcMipLevels(glm::uvec3 size);

  template <typename T, typename U> float dot(const T& a, const U& b) { return glm::dot(a, b); }
  template <typename T> float length(const T& v) { return glm::length(v); }
} // namespace kt
