#pragma once

#include <spdlog/spdlog.h>

#ifndef RHI_LOG_LEVEL
#define RHI_LOG_LEVEL SPDLOG_ACTIVE_LEVEL
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_TRACE
#define DX_TRACE(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::trace, __VA_ARGS__)
#else
#define DX_TRACE(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_DEBUG
#define DX_DEBUG(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::debug, __VA_ARGS__)
#else
#define DX_DEBUG(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_INFO
#define DX_INFO(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::info, __VA_ARGS__)
#else
#define DX_INFO(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_WARN
#define DX_WARN(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::warn, __VA_ARGS__)
#else
#define DX_WARN(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_ERROR
#define DX_ERROR(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::err, __VA_ARGS__)
#else
#define DX_ERROR(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL
#define DX_CRITICAL(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::critical, __VA_ARGS__)
#else
#define DX_CRITICAL(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_TRACE && RHI_VERBOSE_LOGGING
#define DX_VTRACE(...)                                                                                                                     \
  kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::trace, "V: " __VA_ARGS__)
#else
#define DX_VTRACE(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_DEBUG && RHI_VERBOSE_LOGGING
#define DX_VDEBUG(...)                                                                                                                     \
  kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::debug, "V: " __VA_ARGS__)
#else
#define DX_VDEBUG(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_INFO && RHI_VERBOSE_LOGGING
#define DX_VINFO(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::info, "V: " __VA_ARGS__)
#else
#define DX_VINFO(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_WARN && RHI_VERBOSE_LOGGING
#define DX_VWARN(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::warn, "V: " __VA_ARGS__)
#else
#define DX_VWARN(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_ERROR && RHI_VERBOSE_LOGGING
#define DX_VERROR(...) kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::err, "V: " __VA_ARGS__)
#else
#define DX_VERROR(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL && RHI_VERBOSE_LOGGING
#define DX_VCRITICAL(...)                                                                                                                  \
  kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::critical, "V: " __VA_ARGS__)
#else
#define DX_VCRITICAL(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_WARN && !defined(NDEBUG)
#define DX_DWARN(...)                                                                                                                      \
  kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::warn, "DEBUG: " __VA_ARGS__)
#else
#define DX_DWARN(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_ERROR && !defined(NDEBUG)
#define DX_DERROR(...)                                                                                                                     \
  kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::err, "DEBUG: " __VA_ARGS__)
#else
#define DX_DERROR(...) (void)0
#endif

#if RHI_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL && !defined(NDEBUG)
#define DX_DCRITICAL(...)                                                                                                                  \
  kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::critical, "DEBUG: " __VA_ARGS__)
#else
#define DX_DCRITICAL(...) (void)0
#endif

#ifndef NDEBUG
/// Assert macro that logs a critical message and aborts if the expression is false. Only active in debug builds.
#define DX_ASSERT(expr, ...)                                                                                                               \
  if (!(expr)) {                                                                                                                           \
    kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::critical,                                 \
                         "Assertion failed: " __VA_ARGS__);                                                                                \
    spdlog::shutdown();                                                                                                                    \
    throw std::runtime_error("Assertion failed");                                                                                          \
  }
#else
/// Assert macro that logs a critical message and aborts if the expression is false. Only active in debug builds.
#define DX_ASSERT(expr, ...) (void)0;
#endif

/// Same as #DX_ASSERT, but always active regardless of build type.
#define DX_REQUIRE(expr, ...)                                                                                                              \
  if (!(expr)) {                                                                                                                           \
    kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::critical,                                 \
                         "Requirement failed: " __VA_ARGS__);                                                                              \
    spdlog::shutdown();                                                                                                                    \
    throw std::runtime_error("Requirement failed");                                                                                        \
  }

#define DX_ABORT(...)                                                                                                                      \
  kt::rhi::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, spdlog::level::critical, "Aborting: " __VA_ARGS__);        \
  spdlog::shutdown();                                                                                                                      \
  std::terminate();

namespace kt::rhi {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace kt::rhi
