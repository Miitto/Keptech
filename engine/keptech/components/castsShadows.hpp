#pragma once

namespace kt::components {
  struct CastsShadows {
    uint32_t shadowMapIndex = -1u;
    uint32_t staticShadowMapIndex = -1u;
    uint32_t flags = 0;
  };
} // namespace kt::components