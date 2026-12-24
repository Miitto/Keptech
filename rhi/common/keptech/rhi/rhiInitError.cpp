#include "rhiInitError.hpp"

fmt::format_context::iterator fmt::formatter<kt::rhi::RhiInitError>::format(kt::rhi::RhiInitError e, fmt::format_context& ctx) const {
  string_view name = "Unknown";
  switch (e) {
  case kt::rhi::RhiInitError::Unknown:
    break;
  case kt::rhi::RhiInitError::AlreadyInitialized:
    name = "AlreadyInitialized";
    break;
  case kt::rhi::RhiInitError::DebugLayerNotAvailable:
    name = "DebugLayerNotAvailable";
    break;
  case kt::rhi::RhiInitError::InstanceCreationFailed:
    name = "InstanceCreationFailed";
    break;
  case kt::rhi::RhiInitError::AdapterNotFound:
    name = "AdapterNotFound";
    break;
  case kt::rhi::RhiInitError::DeviceCreationFailed:
    name = "DeviceCreationFailed";
    break;
  case kt::rhi::RhiInitError::AllocatorCreationFailed:
    name = "AllocatorCreationFailed";
    break;
  case kt::rhi::RhiInitError::FeatureSupportQueryFailed:
    name = "FeatureSupportQueryFailed";
    break;
  case kt::rhi::RhiInitError::CommandQueueCreationFailed:
    name = "CommandQueueCreationFailed";
    break;
  case kt::rhi::RhiInitError::FenceCreationFailed:
    name = "FenceCreationFailed";
    break;
  case kt::rhi::RhiInitError::CommandSignatureCreationFailed:
    name = "CommandSignatureCreationFailed";
    break;
  case kt::rhi::RhiInitError::SwapChainCreationFailed:
    name = "SwapChainCreationFailed";
    break;
  case kt::rhi::RhiInitError::DescriptorHeapCreationFailed:
    name = "DescriptorHeapCreationFailed";
    break;
  case kt::rhi::RhiInitError::PipelineCreationFailed:
    name = "PipelineCreationFailed";
  }
  return formatter<string_view>::format(name, ctx);
}
