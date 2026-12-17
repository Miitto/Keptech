#pragma once

#include "keptech/shaders/info.hpp"
#include "keptech/shaders/resources.hpp"
#include "keptech/shaders/stages.hpp"
#include <optional>
#include <slang.h>
#include <spdlog/fmt/bundled/ranges.h>

namespace kt::shader_processor {

  struct LayoutManager {
    struct AccessPath;

    shaders::ResourceBinding& addResource(size_t space, shaders::ResourceBinding resource);

    void addVariable(AccessPath& accessPath, slang::VariableLayoutReflection* variableLayout);

    void printVariableLayout(slang::VariableLayoutReflection* variableLayout, AccessPath accessPath, uint32_t arrayIndex = -1u,
                             uint32_t arraySize = 1);

    void printTypeLayout(slang::TypeLayoutReflection* typeLayout, AccessPath accessPath, uint32_t arraySize = 1);
    void printKindSpecificInfo(slang::TypeLayoutReflection* typeLayout, AccessPath accessPath, uint32_t arraySize = 1);

    void printProgramLayout(slang::ProgramLayout* programLayout, shaders::ShaderInfo& shaderInfo);

    void printScope(slang::VariableLayoutReflection* scopeVarLayout, AccessPath accessPath);

    void printVaryingParameterInfo(slang::VariableLayoutReflection* variableLayout, AccessPath accessPath);

    void setStage(shaders::ShaderStages s) { stage = s; }

    struct CumulativeOffset {
      size_t value = 0;
      size_t space = 0;
      std::vector<std::string> name;
    };

    struct AccessPathNode {
      slang::VariableLayoutReflection* variableLayout = nullptr;
      AccessPathNode* outer = nullptr;
      uint32_t arrayIndex = -1u;
      uint32_t arraySize = 0;
    };

    struct AccessPath {
      AccessPath() {}

      bool valid = false;
      AccessPathNode* deepestBuffer = nullptr;
      AccessPathNode* deepestParameterBlock = nullptr;
      AccessPathNode* leaf = nullptr;
    };

    CumulativeOffset calculateCumulativeOffset(slang::VariableLayoutReflection* variableLayout, slang::ParameterCategory layoutUnit,
                                               AccessPath accessPath);

    // ### Tracking Access Paths

    struct ExtendedAccessPath : AccessPath {
      ExtendedAccessPath(AccessPath const& base, slang::VariableLayoutReflection* variableLayout, uint32_t arrayIndex = -1u,
                         uint32_t arraySize = 0)
          : AccessPath(base) {
        if (!valid)
          return;

        element.variableLayout = variableLayout;
        element.outer = leaf;
        element.arrayIndex = arrayIndex;
        element.arraySize = arraySize;
        leaf = &element;
      }

      AccessPathNode element;
    };

    // ### Accumulating Offsets Along An Access Path

    CumulativeOffset calculateCumulativeOffset(slang::ParameterCategory layoutUnit, AccessPath accessPath, bool useArraySize = false);

    shaders::Vertex* vertexInfo = nullptr;
    shaders::Resources* resources = nullptr;
    std::optional<shaders::ShaderStages> stage{};
  };
} // namespace kt::shader_processor