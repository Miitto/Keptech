#pragma once

#include "keptech/core/bitflag.hpp"

#ifdef KT_VULKAN
#include <Volk/volk.h>
#define STAGE(vk, dx12) vk // NOLINT
#else
#include <dxgiformat.h>
#define STAGE(vk, dx12) dx12 // NOLINT
#endif

namespace kt::rhi {
  enum class PipelineStageFlags : uint32_t {
    TopOfPipe = STAGE(VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0),
    DrawIndirect = STAGE(VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT, 0),
    VertexInput = STAGE(VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT, 0),
    VertexShader = STAGE(VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, 0),
    GeometryShader = STAGE(VK_PIPELINE_STAGE_2_GEOMETRY_SHADER_BIT, 0),
    FragmentShader = STAGE(VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0),
    EarlyFragmentTests = STAGE(VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT, 0),
    LateFragmentTests = STAGE(VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, 0),
    ColorAttachmentOutput = STAGE(VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0),
    ComputeShader = STAGE(VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0),
    AllTransfer = STAGE(VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0),
    Transfer = STAGE(VK_PIPELINE_STAGE_2_TRANSFER_BIT, 0),
    Copy = STAGE(VK_PIPELINE_STAGE_2_COPY_BIT, 0),
    TaskShader = STAGE(VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT, 0),
    MeshShader = STAGE(VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT, 0),
    IndexInput = STAGE(VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT, 0),
    Blit = STAGE(VK_PIPELINE_STAGE_2_BLIT_BIT, 0),
    BottomOfPipe = STAGE(VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, 0),
  };
}

#undef STAGE

DEFINE_BITFLAG_ENUM_OPERATORS(kt::rhi::PipelineStageFlags)