#include "keptech/components/transform.hpp"
#include "imgui.h"
#include "keptech/core/gui.h"
#include "keptech/core/profile.hpp"
#include "keptech/ecs/context.hpp"

namespace kt::components {
  namespace {
    struct TransformDepthSortState {
      bool needsDepthSort = true;
    };
    struct TransformRecalcState {
      bool needsRecalc = true;
    };
  } // namespace

  void Transform::markDirty(Entity self) {
    self.emplace_or_replace<TransformDirtyTag>();
    Registry::getActive().ctx().insert_or_assign<TransformRecalcState>(TransformRecalcState{.needsRecalc = true});
  }

  void Transform::markDepthDirty() {
    Registry::getActive().ctx().insert_or_assign<TransformDepthSortState>(TransformDepthSortState{.needsDepthSort = true});
    Registry::getActive().ctx().insert_or_assign<TransformRecalcState>(TransformRecalcState{.needsRecalc = true});
  }

  void Transform::recalculateDepth(Entity self) {
    KT_PROFILE_FUNCTION
    bool depthChanged = false;
    for (auto& child : children) {
      auto& childTransform = child.get<Transform>();
      if (childTransform.depth != depth + 1) {
        depthChanged = true;
      }
      childTransform.depth = depth + 1;
      childTransform.markDirty(self);
      childTransform.recalculateDepth(self);
    }

    if (depthChanged) {
      markDepthDirty();
    }
  }

  void Transform::recalculateGlobalTransform(Entity self, bool batch) {
    KT_PROFILE_FUNCTION
    prevGlobal = global;
    if (batch || self.all_of<TransformDirtyTag>()) {
      if (!batch)
        self.remove<TransformDirtyTag>();
      global = local.toMatrix();

      for (auto& child : children) {
        child.emplace_or_replace<TransformDirtyTag>();
      }

      if (parent) {
        auto& parentTransform = parent.get<Transform>();
        global = parentTransform.getGlobal() * global;
      }
    }
  }

  void Transform::recalcAllTransforms(Registry& ecs) {
    KT_PROFILE_FUNCTION

    auto* depthSortState = ecs.ctx().find<TransformDepthSortState>();
    if (!depthSortState || depthSortState->needsDepthSort) {
      ecs.sort<Transform>([](const auto& a, const auto& b) { return a.getDepth() < b.getDepth(); });
      ecs.ctx().insert_or_assign<TransformDepthSortState>(TransformDepthSortState{.needsDepthSort = false});
    }

    auto* recalcState = ecs.ctx().find<TransformRecalcState>();
    if (recalcState && !recalcState->needsRecalc) {
      return;
    }

    auto view = ecs.view<Transform, TransformDirtyTag>();
    for (const auto& [entity, transform] : view.each()) {
      transform.recalculateGlobalTransform({ecs, entity}, true);
    }

    ecs.clear<TransformDirtyTag>();

    ecs.ctx().insert_or_assign<TransformRecalcState>(TransformRecalcState{.needsRecalc = false});
  }

  void Transform::setParent(const Entity self, const Entity newParent) {
    if (parent == newParent) {
      return;
    }

    auto oldDepth = depth;

    markDirty(self);
    if (parent && parent.all_of<Transform>()) {
      auto& p = parent.get<Transform>();
      p.removeChild(self);
      depth = p.depth + 1;
    } else {
      depth = 1;
    }
    parent = newParent;
    if (newParent && newParent.all_of<Transform>()) {
      auto& p = newParent.get<Transform>();
      p.children.push_back(self);
    }

    if (depth != oldDepth) {
      recalculateDepth(self);
      markDepthDirty();
    }

    recalculateDepth(self);
  }
  [[nodiscard]] uint32_t Transform::getDepth() const { return depth; }

  [[nodiscard]] const maths::Transform& Transform::getLocal() const { return local; }
  [[nodiscard]] const glm::mat4& Transform::getGlobal() const { return global; }
  [[nodiscard]] const glm::mat4& Transform::getPrevGlobal() const { return prevGlobal; }

  glm::vec3 Transform::getGlobalPosition() const { return glm::vec3(global[3]); }

  maths::Transform& Transform::getLocalMut(Entity self) {
    markDirty(self);
    return local;
  }

  [[nodiscard]] Entity Transform::getParent() const { return parent; }
  void Transform::inspectorUi(kt::gui::Frame& frame, bool readOnly) {
    frame.separatorText("Transform");

    ImGuiInputTextFlags iflags = !readOnly ? 0 : ImGuiInputTextFlags_ReadOnly;

    glm::vec3 pos = local.pos();
    glm::vec3 rot = glm::degrees(glm::eulerAngles(local.rot()));
    glm::vec3 scale = local.scale();

    if (frame.inputFloat3("Pos:", &pos.x, "%.3f", iflags)) {
      local.setPosition(pos);
    }
    if (frame.inputFloat3("Rot:", &rot.x, "%.3f", iflags)) {
      local.setRotation(glm::radians(rot));
    }
    if (frame.inputFloat3("Scl:", &scale.x, "%.3f", iflags)) {
      local.setScale(scale);
    }
  }

  void Transform::removeChild(const Entity child) { children.erase(std::remove(children.begin(), children.end(), child), children.end()); }

} // namespace kt::components
