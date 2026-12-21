#include "conversions.hpp"

#include <stdexcept>
#include <utility>

const char* slangStagetoString(SlangStage stage) {
  switch (stage) {
  case SLANG_STAGE_VERTEX:
    return "vertex";
  case SLANG_STAGE_FRAGMENT:
    return "fragment";
  case SLANG_STAGE_COMPUTE:
    return "compute";
  case SLANG_STAGE_NONE:
    return "none";
  case SLANG_STAGE_HULL:
    return "hull";
  case SLANG_STAGE_DOMAIN:
    return "domain";
  case SLANG_STAGE_GEOMETRY:
    return "geometry";
  case SLANG_STAGE_RAY_GENERATION:
    return "ray generation";
  case SLANG_STAGE_INTERSECTION:
    return "intersection";
  case SLANG_STAGE_ANY_HIT:
    return "any hit";
  case SLANG_STAGE_CLOSEST_HIT:
    return "closest hit";
  case SLANG_STAGE_MISS:
    return "miss";
  case SLANG_STAGE_CALLABLE:
    return "callable";
  case SLANG_STAGE_MESH:
    return "mesh";
  case SLANG_STAGE_AMPLIFICATION:
    return "amplification";
  case SLANG_STAGE_DISPATCH:
    return "dispatch";
  case SLANG_STAGE_COUNT:
    return "count";
  }

  throw std::runtime_error("Unsupported shader stage");
}

kt::ShaderStages slangStageToKeptechStage(SlangStage stage) {
  switch (stage) {
  case SLANG_STAGE_VERTEX:
    return kt::ShaderStages::Vertex;
  case SLANG_STAGE_FRAGMENT:
    return kt::ShaderStages::Fragment;
  case SLANG_STAGE_GEOMETRY:
    return kt::ShaderStages::Geometry;
  case SLANG_STAGE_COMPUTE:
    return kt::ShaderStages::Compute;
  case SLANG_STAGE_MESH:
    return kt::ShaderStages::Mesh;
  case SLANG_STAGE_AMPLIFICATION:
    return kt::ShaderStages::Task;
  default:
    throw std::runtime_error("Unsupported shader stage");
  }
}
const std::vector<kt::ShaderDataType> slangTypeToKeptechTypes(slang::TypeReflection* type) {
  using namespace kt;

  switch (type->getKind()) {
  case slang::TypeReflection::Kind::Scalar: {
    auto scalarType = type->getScalarType();
    switch (scalarType) {
    case slang::TypeReflection::None:
      return {ShaderDataType::None};
    case slang::TypeReflection::Void:
      return {ShaderDataType::Void};
    case slang::TypeReflection::Bool:
      return {ShaderDataType::Bool};
    case slang::TypeReflection::Int32:
      return {ShaderDataType::I32};
    case slang::TypeReflection::UInt32:
      return {ShaderDataType::U32};
    case slang::TypeReflection::Int64:
      return {ShaderDataType::I64};
    case slang::TypeReflection::UInt64:
      return {ShaderDataType::U64};
    case slang::TypeReflection::Float16:
      return {ShaderDataType::F16};
    case slang::TypeReflection::Float32:
      return {ShaderDataType::F32};
    case slang::TypeReflection::Float64:
      return {ShaderDataType::F64};
    case slang::TypeReflection::Int8:
      return {ShaderDataType::I8};
    case slang::TypeReflection::UInt8:
      return {ShaderDataType::U8};
    case slang::TypeReflection::Int16:
      return {ShaderDataType::I16};
    case slang::TypeReflection::UInt16:
      return {ShaderDataType::U16};
    case slang::TypeReflection::IntPtr:
    case slang::TypeReflection::UIntPtr:
    case slang::TypeReflection::BFloat16:
    case slang::TypeReflection::FloatE4M3:
    case slang::TypeReflection::FloatE5M2:
      throw std::runtime_error("Unsupported scalar type for resource type extraction");
    }
  } break;
  case slang::TypeReflection::Kind::Vector: {
    auto elemType = type->getElementType()->getScalarType();
    auto elemCount = type->getElementCount();
    switch (elemCount) {
    case 2:
      switch (elemType) {
      case slang::TypeReflection::None:
      case slang::TypeReflection::Void:
      case slang::TypeReflection::Bool:
      case slang::TypeReflection::IntPtr:
      case slang::TypeReflection::UIntPtr:
      case slang::TypeReflection::BFloat16:
      case slang::TypeReflection::FloatE4M3:
      case slang::TypeReflection::FloatE5M2:
        throw std::runtime_error("Unsupported type in vector for resource type extraction");
      case slang::TypeReflection::Int32:
        return {ShaderDataType::I32_2};
      case slang::TypeReflection::UInt32:
        return {ShaderDataType::U32_2};
      case slang::TypeReflection::Int64:
        return {ShaderDataType::I64_2};
      case slang::TypeReflection::UInt64:
        return {ShaderDataType::U64_2};
      case slang::TypeReflection::Float16:
        return {ShaderDataType::F16_2};
      case slang::TypeReflection::Float32:
        return {ShaderDataType::F32_2};
      case slang::TypeReflection::Float64:
        return {ShaderDataType::F64_2};
      case slang::TypeReflection::Int8:
        return {ShaderDataType::I8_2};
      case slang::TypeReflection::UInt8:
        return {ShaderDataType::U8_2};
      case slang::TypeReflection::Int16:
        return {ShaderDataType::I16_2};
      case slang::TypeReflection::UInt16:
        return {ShaderDataType::U16_2};
      }
    case 3:
      switch (elemType) {
      case slang::TypeReflection::None:
      case slang::TypeReflection::Void:
      case slang::TypeReflection::Bool:
      case slang::TypeReflection::IntPtr:
      case slang::TypeReflection::UIntPtr:
      case slang::TypeReflection::BFloat16:
      case slang::TypeReflection::FloatE4M3:
      case slang::TypeReflection::FloatE5M2:
        throw std::runtime_error("Unsupported type in vector for resource type extraction");
      case slang::TypeReflection::Int32:
        return {ShaderDataType::I32_3};
      case slang::TypeReflection::UInt32:
        return {ShaderDataType::U32_3};
      case slang::TypeReflection::Int64:
        return {ShaderDataType::I64_3};
      case slang::TypeReflection::UInt64:
        return {ShaderDataType::U64_3};
      case slang::TypeReflection::Float16:
        return {ShaderDataType::F16_3};
      case slang::TypeReflection::Float32:
        return {ShaderDataType::F32_3};
      case slang::TypeReflection::Float64:
        return {ShaderDataType::F64_3};
      case slang::TypeReflection::Int8:
        return {ShaderDataType::I8_3};
      case slang::TypeReflection::UInt8:
        return {ShaderDataType::U8_3};
      case slang::TypeReflection::Int16:
        return {ShaderDataType::I16_3};
      case slang::TypeReflection::UInt16:
        return {ShaderDataType::U16_3};
      }

    case 4:
      switch (elemType) {
      case slang::TypeReflection::None:
      case slang::TypeReflection::Void:
      case slang::TypeReflection::Bool:
      case slang::TypeReflection::IntPtr:
      case slang::TypeReflection::UIntPtr:
      case slang::TypeReflection::BFloat16:
      case slang::TypeReflection::FloatE4M3:
      case slang::TypeReflection::FloatE5M2:
        throw std::runtime_error("Unsupported type in vector for resource type extraction");
      case slang::TypeReflection::Int32:
        return {ShaderDataType::I32_4};
      case slang::TypeReflection::UInt32:
        return {ShaderDataType::U32_4};
      case slang::TypeReflection::Int64:
        return {ShaderDataType::I64_4};
      case slang::TypeReflection::UInt64:
        return {ShaderDataType::U64_4};
      case slang::TypeReflection::Float16:
        return {ShaderDataType::F16_4};
      case slang::TypeReflection::Float32:
        return {ShaderDataType::F32_4};
      case slang::TypeReflection::Float64:
        return {ShaderDataType::F64_4};
      case slang::TypeReflection::Int8:
        return {ShaderDataType::I8_4};
      case slang::TypeReflection::UInt8:
        return {ShaderDataType::U8_4};
      case slang::TypeReflection::Int16:
        return {ShaderDataType::I16_4};
      case slang::TypeReflection::UInt16:
        return {ShaderDataType::U16_4};
      }

    default:
      std::unreachable();
    }
  } break;
  case slang::TypeReflection::Kind::Array: {
    auto typeElem = type->getElementType();
    auto t = slangTypeToKeptechTypes(typeElem)[0];
    auto elemCount = type->getElementCount();
    std::vector<ShaderDataType> arrayTypes;
    arrayTypes.reserve(elemCount);
    for (size_t i = 0; i < elemCount; ++i) {
      arrayTypes.push_back(t);
    }
    return arrayTypes;
  }
  case slang::TypeReflection::Kind::Struct: {
    auto fieldCount = type->getFieldCount();
    std::vector<ShaderDataType> fieldTypes{};
    for (uint32_t i = 0; i < fieldCount; ++i) {
      slang::VariableReflection* field = type->getFieldByIndex(i);
      auto fieldType = field->getType();
      auto t = slangTypeToKeptechTypes(fieldType);
      fieldTypes.append_range(t);
    }
    return fieldTypes;
  }
  case slang::TypeReflection::Kind::Matrix: {
    auto elemType = type->getElementType()->getScalarType();
    auto rowCount = type->getRowCount();
    auto colCount = type->getColumnCount();

    if (rowCount != 4 || colCount != 4) {
      throw std::runtime_error("Unsupported matrix size in type for resource type extraction");
    }
    if (elemType != slang::TypeReflection::Float32) {
      throw std::runtime_error("Unsupported matrix element type for resource type extraction");
    }
  }

    return {ShaderDataType::F32_4x4};
  }
  throw std::runtime_error("Unsupported type kind for resource type extraction");
}
