#pragma once

#include "intersection.hpp"
#include "keptech/std/float3.hpp"
#include <glm/glm.hpp>

namespace kt {
  struct Plane;

  template <class T>
  concept PlaneIntersectable = requires(const T& obj, float dist, const Plane& plane) {
    { obj.intersects(plane) } -> std::same_as<IntersectionType>;
  };

  struct Plane {
    float3 normal;
    float distance;

    Plane() = default;
    Plane(float3 normal, float distance) : normal(normal), distance(distance) {
      float length = normal.length();
      this->normal /= length;
      this->distance /= length;
    }

    [[nodiscard]] float getSignedDistance(float3 point) const { return normal.dot(point) + distance; }

    IntersectionType intersects(const Plane& other) const {
      float dot = normal.dot(other.normal);
      if (dot > 0.999f) {
        return IntersectionType::eWhole;
      } else if (dot < -0.999f) {
        return IntersectionType::eNone;
      } else {
        return IntersectionType::ePartial;
      }
    }
    template <PlaneIntersectable T> [[nodiscard]] IntersectionType intersects(const T& obj) const { return obj.inPlane(*this); }
  };
} // namespace kt
