#pragma once

#include "keptech/rhi/imageRef.hpp"
#include "keptech/rhi/sync.hpp"
#include "keptech/std/vec.hpp"
#include <expected>

namespace kt {

  namespace rhi {
    class DescriptorSet;
  }

  class EnvMap {
  public:
    EnvMap() = default;
    EnvMap(rhi::ImageRef envMap, rhi::ImageRef envMapIrr, rhi::ImageRef envMapPreFilter)
        : envMap(std::move(envMap)), envMapIrr(std::move(envMapIrr)), envMapPreFilter(std::move(envMapPreFilter)) {}

    /// Creates an environment map from an equirectangular image file.
    /// @param name The name of the environment map.
    /// @param path The path to the equirectangular image file.
    /// @return A tuple containing the environment map, a graphics wait value, and the equirectangular image, or an error message if the
    /// operation fails.
    /// @warning The returned equirectangular image must stay alive until the graphics wait value has been signaled, otherwise the
    /// environment map may be incomplete or corrupted.
    static std::expected<std::tuple<EnvMap, rhi::GraphicsWaitValue, std::array<rhi::Image, 2>, Vec<rhi::DescriptorSet>>, std::string>
    fromEquirectangular(const std::string& name, const std::string& path);

    const rhi::ImageRef& getEnvMap() const { return envMap; }
    const rhi::ImageRef& getEnvMapIrr() const { return envMapIrr; }
    const rhi::ImageRef& getEnvMapPreFilter() const { return envMapPreFilter; }

  private:
    rhi::ImageRef envMap;
    rhi::ImageRef envMapIrr;
    rhi::ImageRef envMapPreFilter;
  };
} // namespace kt