#include "frustum.hpp"
#include <span>

namespace kt {
  Frustum Frustum::fromViewProjectionMatrix(const glm::mat4& vpMatrix) {
    Frustum frustum = {};

    float3 x = {vpMatrix[0][0], vpMatrix[1][0], vpMatrix[2][0]};
    float3 y = {vpMatrix[0][1], vpMatrix[1][1], vpMatrix[2][1]};
    float3 z = {vpMatrix[0][2], vpMatrix[1][2], vpMatrix[2][2]};
    float3 w = {vpMatrix[0][3], vpMatrix[1][3], vpMatrix[2][3]};

    float xd = vpMatrix[3][0];
    float yd = vpMatrix[3][1];
    float zd = vpMatrix[3][2];
    float d = vpMatrix[3][3];

    frustum.planes[0] = Plane(w - x, d - xd);
    frustum.planes[1] = Plane(w + x, d + xd);
    frustum.planes[2] = Plane(w - y, d - yd);
    frustum.planes[3] = Plane(w + y, d + yd);
    frustum.planes[4] = Plane(w - z, d - zd);
    frustum.planes[5] = Plane(w + z, d + zd);

    return frustum;
  }

  namespace {
    float3 intersectPlanes(const Plane& p1, const Plane& p2, const Plane& p3) {
      float3 c23 = p2.normal.cross(p3.normal);
      float3 c31 = p3.normal.cross(p1.normal);
      float3 c12 = p1.normal.cross(p2.normal);
      float denom = p1.normal.dot(c23);
      return (c23 * -p1.distance + c31 * -p2.distance + c12 * -p3.distance) / denom;
    }
  } // namespace

  float3 Frustum::getCorner(u32 index) const {
    switch (index) {
    case 0:
      return intersectPlanes(planes[0], planes[2], planes[4]); // LB Near
    case 1:
      return intersectPlanes(planes[1], planes[2], planes[4]); // RB Near
    case 2:
      return intersectPlanes(planes[1], planes[3], planes[4]); // RT Near
    case 3:
      return intersectPlanes(planes[0], planes[3], planes[4]); // LT Near
    case 4:
      return intersectPlanes(planes[0], planes[2], planes[5]); // LB Far
    case 5:
      return intersectPlanes(planes[1], planes[2], planes[5]); // RB Far
    case 6:
      return intersectPlanes(planes[1], planes[3], planes[5]); // RT Far
    case 7:
      return intersectPlanes(planes[0], planes[3], planes[5]); // LT Far
    default:
      throw std::out_of_range("Frustum corner index must be in the range [0, 7]");
    }
    return float3(0.0f);
  }

  namespace {
    struct FrustumInfo {
      std::array<float3, 8> corners;
    };

    bool overlapsOnAxis(const std::array<float3, 8>& a, const std::array<float3, 8>& b, const float3& axis) {
      if (axis.lengthSq() < 1e-6f) {
        return true; // Skip near-zero axes
      }

      float aMin = std::numeric_limits<float>::max();
      float aMax = std::numeric_limits<float>::lowest();
      float bMin = std::numeric_limits<float>::max();
      float bMax = std::numeric_limits<float>::lowest();

      for (u32 i = 0; i < 8; ++i) {
        float aProj = a[i].dot(axis);
        aMin = std::min(aMin, aProj);
        aMax = std::max(aMax, aProj);

        float bProj = b[i].dot(axis);
        bMin = std::min(bMin, bProj);
        bMax = std::max(bMax, bProj);
      }

      return !(aMax < bMin || bMax < aMin);
    }
  } // namespace

  IntersectionType Frustum::intersects(const Frustum& other) const {
    std::array<float3, 8> aCorners{};
    for (u32 i = 0; i < 8; ++i) {
      aCorners[i] = other.getCorner(i);
    }

    std::array<float3, 8> bCorners{};
    for (u32 i = 0; i < 8; ++i) {
      bCorners[i] = getCorner(i);
    }

    std::array<float3, 6> aEdges = {
        aCorners[4] - aCorners[0], aCorners[5] - aCorners[1], aCorners[6] - aCorners[2],
        aCorners[7] - aCorners[3], aCorners[1] - aCorners[0], aCorners[3] - aCorners[0],
    };

    std::array<float3, 6> bEdges = {
        bCorners[4] - bCorners[0], bCorners[5] - bCorners[1], bCorners[6] - bCorners[2],
        bCorners[7] - bCorners[3], bCorners[1] - bCorners[0], bCorners[3] - bCorners[0],
    };

    // Test unique normals of this frustum's planes
    for (const auto& plane : planes) {
      if (!overlapsOnAxis(aCorners, bCorners, plane.normal)) {
        return IntersectionType::eNone;
      }
    }

    // Test unique normals of the other frustum's planes
    for (const auto& plane : other.planes) {
      if (!overlapsOnAxis(aCorners, bCorners, plane.normal)) {
        return IntersectionType::eNone;
      }
    }

    for (const auto& aEdge : aEdges) {
      for (const auto& bEdge : bEdges) {
        float3 axis = aEdge.cross(bEdge);
        if (!overlapsOnAxis(aCorners, bCorners, axis)) {
          return IntersectionType::eNone;
        }
      }
    }

    return IntersectionType::eWhole;
  }
} // namespace kt