#pragma once

#include <slang.h>
#include <spdlog/fmt/bundled/format.h>
#include <spdlog/fmt/bundled/ranges.h>
#include <string_view>

template <> struct fmt::formatter<SlangResult> : formatter<std::string_view> {
  fmt::format_context::iterator format(const SlangResult& res, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<slang::TypeReflection::Kind> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const slang::TypeReflection::Kind& kind, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<slang::ParameterCategory> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const slang::ParameterCategory& category, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<slang::TypeReflection::ScalarType> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const slang::TypeReflection::ScalarType& scalarType, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<SlangResourceShape> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const SlangResourceShape& shape, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<SlangResourceAccess> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const SlangResourceAccess& access, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<SlangMatrixLayoutMode> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const SlangMatrixLayoutMode& mode, fmt::format_context& ctx) const;
};

template <> struct fmt::formatter<SlangStage> : fmt::formatter<std::string_view> {
  fmt::format_context::iterator format(const SlangStage& stage, fmt::format_context& ctx) const;
};