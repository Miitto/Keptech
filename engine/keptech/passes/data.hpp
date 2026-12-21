#pragma once

#include "keptech/envMap.hpp"
#include "keptech/graph/passInterface.hpp"
#include "keptech/maths/frustum.hpp"
#include "keptech/mesh.hpp"
#include "keptech/std/vec.hpp"

namespace kt {
  struct GpuObject {
    glm::mat4 modelMatrix;
    glm::mat4 prevModelMatrix;
    uint32_t meshIndex;
    uint32_t materialIndex;
  };

  struct Object {
    glm::mat4 modelMatrix{};
    Submesh submesh;
  };

  class DataPass : public RenderPassInterface {
  public:
    static constexpr const char* CAMERA_FRUSTUM_KEY = "kt::data::cameraFrustum";
    static constexpr const char* OBJECTS_KEY = "kt::data::objects";
    static constexpr const char* JITTER_KEY = "kt::data::jitter";

    DataPass() = default;

    void setupDependencies(RenderPass& self, RenderGraph& graph) final;
    void setup(RenderGraph& graph, const rhi::DescriptorLayout&) final;

    void prepare(RenderGraph& graph) final;

    void addToGraph(RenderGraph& graph);

    void setEnvironmentMap(EnvMap e) { envMap = std::move(e); }

    float haltonSequence(int index, int base);
    void calcJitter();

  private:
    size_t camIndex = 0;
    size_t objectsIndex = 0;
    Vec<Object> objects{};
    Frustum cameraFrustum{};
    EnvMap envMap{};
    glm::vec2 jitter{}; // Jitter[0] = x, Jitter[1] = y
    glm::uvec2 screenSize{};
    int jitterIndex = 0;
    int jitterSequenceLength = 8;
  };
} // namespace kt