#pragma once

#include "keptech/core/bitflag.hpp"
#include "keptech/core/macros.hpp"
#include "keptech/ecs/entity.hpp"
#include "keptech/maths/transform.hpp"
#include "keptech/std/vec.hpp"

namespace kt::gui {
  class Frame;
}

namespace kt {
  class Scene;
}

namespace kt::components {

  struct TransformDirtyTag {};

  struct TransformStaticTag {};

  class Transform {
  public:
    void recalculateDepth(Entity self);
    void recalculateGlobalTransform(Entity self, bool batch = false);

    static void recalcAllTransforms(Registry& ecs);

    void setParent(const Entity self, const Entity newParent);

    [[nodiscard]] uint32_t getDepth() const;
    [[nodiscard]] const maths::Transform& getLocal() const;
    [[nodiscard]] const glm::mat4& getGlobal() const;
    [[nodiscard]] const glm::mat4& getPrevGlobal() const;
    glm::vec3 getGlobalPosition() const;

    maths::Transform& getLocalMut(Entity self);

    [[nodiscard]] Entity getParent() const;

    void inspectorUi(kt::gui::Frame& frame, bool readOnly = false);

    void markDirty(Entity self);
    void markDepthDirty();

  private:
    void removeChild(const Entity child);

    maths::Transform local{};
    glm::mat4 global{};
    glm::mat4 prevGlobal{};
    Entity parent = Entity{};
    Vec<Entity> children{};
    uint32_t depth = 0;
  };
} // namespace kt::components
