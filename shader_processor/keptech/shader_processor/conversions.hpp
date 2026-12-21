#pragma once

#include "keptech/shaders/dataType.hpp"
#include "keptech/shaders/stages.hpp"
#include <slang-com-ptr.h>
#include <slang.h>
#include <vector>

const char* slangStagetoString(SlangStage stage);

kt::ShaderStages slangStageToKeptechStage(SlangStage stage);

const std::vector<kt::ShaderDataType> slangTypeToKeptechTypes(slang::TypeReflection* type);
