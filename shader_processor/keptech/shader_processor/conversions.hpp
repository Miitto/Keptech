#pragma once

#include "keptech/shaders/dataType.hpp"
#include "keptech/shaders/stages.hpp"
#include <slang-com-ptr.h>
#include <slang.h>
#include <vector>

const char* slangStagetoString(SlangStage stage);

kt::shaders::ShaderStages slangStagetoKeptechStage(SlangStage stage);

const std::vector<kt::shaders::DataType> slangTypeToKeptechTypes(slang::TypeReflection* type);
