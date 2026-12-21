#pragma once

#include "intersection.hpp"
#include "keptech/std/float3.hpp"
#include "keptech/std/intdef.hpp"
#include "plane.hpp"
#include <array>

namespace kt {
  struct Frustum {
    std::array<Plane, 6> planes; // Left, Right, Bottom, Top, Near, Far

    template <PlaneIntersectable T> [[nodiscard]] IntersectionType intersects(const T& obj) const {
      IntersectionType finalResult = IntersectionType::eWhole;
      for (const auto& plane : planes) {
        IntersectionType result = obj.intersects(plane);
        if (result == IntersectionType::eNone) {
          return IntersectionType::eNone;
        } else if (result == IntersectionType::ePartial) {
          finalResult = IntersectionType::ePartial;
        }
      }
      return finalResult;
    }

    static Frustum fromViewProjectionMatrix(const glm::mat4& vpMatrix);

    float3 getCorner(u32 index) const;

    IntersectionType intersects(const Frustum& other) const;
  };
} // namespace kt
