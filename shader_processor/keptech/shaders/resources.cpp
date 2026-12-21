#include "resources.hpp"

namespace kt {
  uint32_t ShaderResources::getResourceBinding(uint32_t set, uint32_t resourceIndex) const {
    if (set >= sets.size()) {
      return INVALID_BINDING;
    }
    const auto& resourceSet = sets[set];
    if (resourceIndex >= resourceSet.resources.size()) {
      return INVALID_BINDING;
    }
    return resourceSet.resources[resourceIndex].binding;
  }

  ShaderFieldInfo ShaderResources::getPushConstantInfo(const std::string& name) const {
    auto it = pushConstants.fieldOffsets.find(name);
    if (it != pushConstants.fieldOffsets.end()) {
      return it->second;
    }
    return ShaderFieldInfo{};
  }

  uint32_t ShaderResources::getResourceBinding(uint32_t set, const std::string& name) const {
    if (set >= sets.size()) {
      return INVALID_BINDING;
    }
    const auto& resourceSet = sets[set];
    for (const auto& resource : resourceSet.resources) {
      if (resource.name == name) {
        return resource.binding;
      }
    }
    return INVALID_BINDING;
  }
} // namespace kt