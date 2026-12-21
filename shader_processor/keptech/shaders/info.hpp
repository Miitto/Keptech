#pragma once

#include "keptech/shaders/fragment.hpp"
#include "keptech/shaders/resources.hpp"
#include "keptech/shaders/vertex.hpp"
#include <unordered_map>

namespace kt {
  struct PushConstantData {
    size_t size = 0;
    std::unordered_map<const char*, size_t> memberOffsets{};
  };

  struct ShaderInfo {
    const char* name = nullptr;
    ShaderVertexInfo vertex{};
    ShaderFragmentInfo fragment{};
    uint32_t bindlessIndex = ~0u;
    ShaderResources resources{};
  };
} // namespace kt