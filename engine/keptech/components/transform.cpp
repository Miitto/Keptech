#include "keptech/components/transform.hpp"
#include "imgui.h"
#include "keptech/components/name.hpp"
#include "keptech/core/gui.h"
#include "keptech/core/kt-logger.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/ecs/context.hpp"

namespace kt::components {
  namespace {
    struct TransformDepthSortState {};
  } // namespace

  void Transform::markDirty(Entity self) { self.emplace_or_replace<TransformDirtyTag>(); }

  void Transform::markDepthDirty(Entity self) {
    Registry::getActive().ctx().insert_or_assign<TransformDepthSortState>(TransformDepthSortState{});
    self.emplace_or_replace<TransformDirtyTag>();
  }
  bool Transform::wasDirty(Registry& ecs) { return ecs.ctx().find<TransformWasDirtyTag>() != nullptr; }
  bool Transform::wasStaticDirty(Registry& ecs) { return ecs.ctx().find<TransformStaticWasDirtyTag>() != nullptr; }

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
      markDepthDirty(self);
    }
  }

  void Transform::recalculateGlobalTransform(Entity self, bool batch) {
    KT_PROFILE_FUNCTION
    prevGlobal = global;

    bool isDirty = self.all_of<TransformDirtyTag>();
    if (isDirty) {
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

    bool isStaticDirty = ecs.ctx().find<TransformStaticDirtyTag>() != nullptr;

    if (isStaticDirty) {
      ecs.ctx().insert_or_assign<TransformStaticWasDirtyTag>(TransformStaticWasDirtyTag{});
    } else if (ecs.ctx().find<TransformStaticWasDirtyTag>() != nullptr) {
      ecs.ctx().erase<TransformStaticWasDirtyTag>();
    }
    ecs.ctx().erase<TransformStaticDirtyTag>();

    auto g = ecs.group<Transform, TransformDirtyTag>();
    bool needsDepthSort = ecs.ctx().find<TransformDepthSortState>() != nullptr;
    if (needsDepthSort) {
      g.sort<0>([](const auto& a, const auto& b) { return a.getDepth() < b.getDepth(); });
      ecs.sort<Transform>([](const auto& a, const auto& b) { return a.getDepth() < b.getDepth(); });
      ecs.ctx().erase<TransformDepthSortState>();
    }

    bool hasDirty = false;
    for (const auto& [entity, transform] : g.each()) {
      transform.recalculateGlobalTransform({ecs, entity}, true);
      hasDirty = true;
    }

    ecs.clear<TransformDirtyTag>();

    if (hasDirty) {
      ecs.ctx().insert_or_assign<TransformWasDirtyTag>(TransformWasDirtyTag{});
    } else {
      ecs.ctx().erase<TransformWasDirtyTag>();
    }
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
      markDepthDirty(self);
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

  void Transform::on_construct(entt::registry& registry, const entt::entity entity) {
    auto self = Entity{registry, entity};
    self.emplace<TransformDirtyTag>();
  }

  void Transform::on_update(entt::registry& registry, const entt::entity entity) {
    auto self = Entity{registry, entity};
    self.emplace<TransformDirtyTag>();

    if (self.all_of<TransformStaticTag>()) {
      registry.ctx().insert_or_assign<TransformStaticDirtyTag>({});
    }
  }

  void Transform::on_destroy(entt::registry& registry, const entt::entity entity) {
    auto self = Entity{registry, entity};
    self.remove<TransformDirtyTag>();
    self.remove<TransformStaticTag>();
  }

  void TransformStaticTag::on_construct(entt::registry& registry, const entt::entity entity) {
    auto self = Entity{registry, entity};

    registry.ctx().insert_or_assign<TransformStaticDirtyTag>({});

#ifndef NDEBUG
    if (!self.all_of<Transform>()) {
      KT_WARN("Entity {} has TransformStaticTag but does not have a Transform component. This may lead to unexpected behavior.",
              *self.get<components::Name>());
    }
#endif
  }

  void TransformStaticTag::on_destroy(entt::registry& registry, const entt::entity entity) {
    auto self = Entity{registry, entity};

    registry.ctx().insert_or_assign<TransformStaticDirtyTag>({});
  }
} // namespace kt::components
