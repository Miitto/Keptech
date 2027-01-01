#pragma once

#include "keptech/material.hpp"
#include "keptech/maths/sphere.hpp"
#include "keptech/std/float2.hpp"
#include "keptech/std/float3.hpp"
#include "keptech/std/float4.hpp"
#include "keptech/std/vec.hpp"

namespace kt {
  namespace constants {
    constexpr size_t VERTICES_PER_MESHLET = 64;
    constexpr size_t PRIMITIVES_PER_MESHLET = 64;
  } // namespace constants

  struct VertexAttribs {
    float4 tangent;
    float3 normal;
    uint32_t packedUv;

    float2 uv() const { return glm::unpackHalf2x16(packedUv); }
    VertexAttribs& setUv(float2 uv) {
      packedUv = glm::packHalf2x16(uv);
      return *this;
    }

    VertexAttribs() = default;
    VertexAttribs(float3 normal, float2 uv, glm::vec4 tangent) : tangent(tangent), normal(normal), packedUv(glm::packHalf2x16(uv)) {}
  };

  struct Meshlet {
    uint32_t vertexCount = 0;
    uint32_t vertexOffset = 0;
    uint32_t triangleCount = 0;
    uint32_t triangleOffset = 0;
    kt::Sphere boundingSphere{};
  };

  struct Submesh {
    /// Number of indices in the submesh.
    uint32_t indexCount = 0;
    /// Index of the first index in the submesh in the global index buffer.
    uint32_t indexOffset = 0;
    /// Index of the first vertex in the submesh in the global vertex buffer.
    int32_t vertexOffset = 0;
    /// Index of the first meshlet in the submesh in the global meshlet buffer.
    uint32_t meshletOffset = 0;
    /// Number of meshlets in the submesh
    uint32_t meshletCount = 0;
    /// Index of the first meshlet vertex in the submesh in the global meshlet vertex buffer
    uint32_t meshletVertexOffset = 0;
    /// Index of the first meshlet triangle in the submesh in the global meshlet triangle buffer
    uint32_t meshletTriangleOffset = 0;

    uint32_t vertexCount = 0;
    uint32_t meshletVertexCount = 0;
    uint32_t meshletTriangleCount = 0;

    /// Index of the default material in the global material buffer
    Material defaultMaterial{};
    kt::Sphere boundingSphere{};
    uint32_t id = ~0u;
  };

  class Mesh {
  public:
    [[nodiscard]] bool isValid() const { return !submeshes.empty(); }
    [[nodiscard]] const Vec<Submesh>& getSubmeshes() const { return submeshes; }
    [[nodiscard]] const std::string& getName() const { return name; }

    Mesh() = default;
    Mesh(std::string name, Vec<Submesh> submeshes) : name(std::move(name)), submeshes(std::move(submeshes)) {}

  private:
    std::string name;
    Vec<Submesh> submeshes;
  };

  struct GpuSubmesh {
    uint32_t indexCount = 0;
    uint32_t indexOffset = 0;

    uint32_t vertexCount = 0;
    int32_t vertexOffset = 0;

    uint32_t meshletCount = 0;
    uint32_t meshletOffset = 0;

    uint32_t meshletVertexCount = 0;
    uint32_t meshletVertexOffset = 0;

    uint32_t meshletTriangleCount = 0;
    uint32_t meshletTriangleOffset = 0;

    kt::Sphere boundingSphere{};
  };
} // namespace kt