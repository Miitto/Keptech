#pragma once
#include <spdlog/fmt/bundled/format.h>

namespace kt::rhi {
  enum class RhiInitError {
    AlreadyInitialized,
    DebugLayerNotAvailable,
    InstanceCreationFailed,
    AdapterNotFound,
    DeviceCreationFailed,
    AllocatorCreationFailed,
    FeatureSupportQueryFailed,
    CommandQueueCreationFailed,
    FenceCreationFailed,
    CommandSignatureCreationFailed,
    SwapChainCreationFailed,
    DescriptorHeapCreationFailed,
    PipelineCreationFailed,
    Unknown,
  };
}

template <> struct fmt::formatter<kt::rhi::RhiInitError> : formatter<string_view> {
  fmt::format_context::iterator format(kt::rhi::RhiInitError e, fmt::format_context& ctx) const;
};