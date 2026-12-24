#include "dx/dx-logger.hpp"
#include "rhi.hpp"

#include "keptech/rhi/pipelineBuilder.hpp"
#include "shaders/keptech/rhi/compressToBC6HUF.hpp"
#include "shaders/keptech/rhi/compressToBC6HUFCube.hpp"
#include "shaders/keptech/rhi/convoluteIrradiance.hpp"
#include "shaders/keptech/rhi/cubeFromEquirectangular.hpp"
#include "shaders/keptech/rhi/generateMips.hpp"
#include "shaders/keptech/rhi/preFilterEnvMap.hpp"

namespace kt::rhi {
  Result<void, RhiInitError> RHI::initPipelines() {
    {
      PipelineBuilder builder{};

      builder.setShader(::shaders::kt::cubeFromEquirectangular).setName("KT Cube From Equirectangular");

      auto pipelineRes = builder.build();
      if (!pipelineRes) {
        DX_VERROR("Failed to create cube from equirectangular pipeline: {}", pipelineRes.error());
        return kt::Err(RhiInitError::PipelineCreationFailed);
      }

      m.cubeFromEquirectangularPipeline = std::move(pipelineRes.value());
    }

    {
      PipelineBuilder builder{};

      builder.setShader(::shaders::kt::convoluteIrradiance)
          .addColorAttachment(ImageFormat::R32G32B32A32_FLOAT)
          .setName("KT Convolute Irradiance");

      auto pipelineRes = builder.build();
      if (!pipelineRes) {
        DX_VERROR("Failed to create convolute irradiance pipeline: {}", pipelineRes.error());
        return kt::Err(RhiInitError::PipelineCreationFailed);
      }

      m.convoluteIrradiancePipeline = std::move(pipelineRes.value());
    }

    {
      PipelineBuilder builder{};

      builder.setShader(::shaders::kt::preFilterEnvMap)
          .addColorAttachment(ImageFormat::R32G32B32A32_FLOAT)
          .setName("KT Pre-Filter Environment Map");
      auto pipelineRes = builder.build();
      if (!pipelineRes) {
        DX_VERROR("Failed to create pre-filter environment map pipeline: {}", pipelineRes.error());
        return kt::Err(RhiInitError::PipelineCreationFailed);
      }

      m.preFilterPipeline = std::move(pipelineRes.value());
    }

    {
      PipelineBuilder builder{};

      builder.setShader(::shaders::kt::generateMips).setName("KT Generate Mips");
      auto pipelineRes = builder.build();
      if (!pipelineRes) {
        DX_VERROR("Failed to create generate mips pipeline: {}", pipelineRes.error());
        return kt::Err(RhiInitError::PipelineCreationFailed);
      }

      m.genMipsPipelines = std::move(pipelineRes.value());
    }

    {
      PipelineBuilder builder{};

      builder.setShader(::shaders::kt::compressToBC6HUF).setName("KT Compress to BC6H UFloat");
      auto pipelineRes = builder.build();
      if (!pipelineRes) {
        DX_VERROR("Failed to create compress to BC6H UFloat pipeline: {}", pipelineRes.error());
        return kt::Err(RhiInitError::PipelineCreationFailed);
      }

      m.compressBC6HUFloatPipeline = std::move(pipelineRes.value());
    }

    {
      PipelineBuilder builder{};

      builder.setShader(::shaders::kt::compressToBC6HUFCube).setName("KT Compress to BC6H UFloat Cube");
      auto pipelineRes = builder.build();
      if (!pipelineRes) {
        DX_VERROR("Failed to create compress to BC6H UFloat Cube pipeline: {}", pipelineRes.error());
        return kt::Err(RhiInitError::PipelineCreationFailed);
      }

      m.compressBC6HUFloatCubePipeline = std::move(pipelineRes.value());
    }

    return {};
  }
} // namespace kt::rhi