#include "scene.hpp"

#include "data.hpp"
#include "keptech/components/transform.hpp"
#include "keptech/core/kt-logger.hpp"

namespace kt::gltf {
  namespace {
    void addNodeToEcsScene(const Scene::Node& node, kt::Registry& scene, const Vec<Mesh>& meshes, EntityHandle parent) {
      auto entity = scene.create(node.name);
      auto& transformComp = entity.emplace<components::Transform>();
      transformComp.getLocalMut(entity)
          .setPosition(node.transform.pos())
          .setRotation(node.transform.rot())
          .setScale(node.transform.scale());

      if (parent != INVALID_ENTITY_HANDLE) {
        transformComp.setParent(entity, {scene, parent});
      }

      if (node.meshIndex != ~0u) {
        entity.emplace<Mesh>(meshes[node.meshIndex]);

        Vec<Material> materials;
        auto& mesh = meshes[node.meshIndex];
        materials.reserve(mesh.getSubmeshes().size());
        for (auto& submesh : mesh.getSubmeshes()) {
          materials.push_back(submesh.defaultMaterial);
        }

        entity.emplace<components::Material>(std::move(materials));
      }

      for (auto& child : node.children) {
        addNodeToEcsScene(child, scene, meshes, entity);
      }
    }

    gltf::Scene::Node createNode(const Data::Node& node, const Vec<Mesh>& meshes) {
      gltf::Scene::Node result{
          .name = std::string(node.node.name),
          .transform = node.transform,
          .meshIndex = node.meshIndex,
      };
      for (auto& child : node.children) {
        result.children.push_back(createNode(child, meshes));
      }

      return result;
    }
  } // namespace

  Scene::Scene(const gltf::Data& data, const Vec<Mesh>& meshes, rhi::CopyWaitValue copyFenceValue)
      : meshes(meshes), copyFenceValue(copyFenceValue) {
    roots.reserve(data.roots.size());
    for (auto& node : data.roots) {
      roots.push_back(createNode(node, meshes));
    }
  }

  void Scene::addToEcsScene(kt::Registry& scene, EntityHandle parent) const {
    KT_DEBUG("Adding glTF scene to ECS scene with {} roots", roots.size());

    if (parent != INVALID_ENTITY_HANDLE) {
      Entity entity = {scene, parent};
      if (!entity.all_of<components::Transform>()) {
        entity.emplace<components::Transform>();
      }
    }

    for (auto& root : roots) {
      addNodeToEcsScene(root, scene, meshes, parent);
    }
  }
} // namespace kt::gltf
