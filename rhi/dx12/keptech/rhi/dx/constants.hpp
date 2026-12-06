#pragma once

#include "keptech/rhi/constants.hpp"
#include <d3d12.h>

namespace kt::rhi {
  constexpr size_t SWAPCHAIN_IMAGE_COUNT = 3;

  extern uint32_t RTV_DESCRIPTOR_SIZE;         // NOLINT
  extern uint32_t DSV_DESCRIPTOR_SIZE;         // NOLINT
  extern uint32_t SAMPLER_DESCRIPTOR_SIZE;     // NOLINT
  extern uint32_t CBV_SRV_UAV_DESCRIPTOR_SIZE; // NOLINT

  extern D3D_ROOT_SIGNATURE_VERSION ROOT_SIGNATURE_VERSION; // NOLINT
} // namespace kt::rhi