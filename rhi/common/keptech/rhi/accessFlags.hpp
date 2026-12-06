#pragma once

#include "keptech/core/bitflag.hpp"

#ifdef KT_VULKAN
#include <Volk/volk.h>
#define ACCESS(vk, dx12) vk // NOLINT
#else
#include <dxgiformat.h>
#define ACCESS(vk, dx12) dx12 // NOLINT
#endif

namespace kt::rhi {
  enum class AccessFlags : uint32_t {
    IndirectCommandRead = ACCESS(VK_ACCESS_INDIRECT_COMMAND_READ_BIT, 0),
    IndexRead = ACCESS(VK_ACCESS_INDEX_READ_BIT, 0),
    VertexAttributeRead = ACCESS(VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT, 0),
    UniformRead = ACCESS(VK_ACCESS_UNIFORM_READ_BIT, 0),
    InputAttachmentRead = ACCESS(VK_ACCESS_INPUT_ATTACHMENT_READ_BIT, 0),
    ShaderRead = ACCESS(VK_ACCESS_SHADER_READ_BIT, 0),
    ShaderWrite = ACCESS(VK_ACCESS_SHADER_WRITE_BIT, 0),
    ColorAttachmentRead = ACCESS(VK_ACCESS_COLOR_ATTACHMENT_READ_BIT, 0),
    ColorAttachmentWrite = ACCESS(VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0),
    DepthStencilAttachmentRead = ACCESS(VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT, 0),
    DepthStencilAttachmentWrite = ACCESS(VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, 0),
    TransferRead = ACCESS(VK_ACCESS_TRANSFER_READ_BIT, 0),
    TransferWrite = ACCESS(VK_ACCESS_TRANSFER_WRITE_BIT, 0),
    HostRead = ACCESS(VK_ACCESS_HOST_READ_BIT, 0),
    HostWrite = ACCESS(VK_ACCESS_HOST_WRITE_BIT, 0),
    MemoryRead = ACCESS(VK_ACCESS_MEMORY_READ_BIT, 0),
    MemoryWrite = ACCESS(VK_ACCESS_MEMORY_WRITE_BIT, 0),
    ShaderSampledRead = ACCESS(VK_ACCESS_SHADER_SAMPLED_READ_BIT, 0),
    ShaderStorageRead = ACCESS(VK_ACCESS_SHADER_STORAGE_READ_BIT, 0),
    ShaderStorageWrite = ACCESS(VK_ACCESS_SHADER_STORAGE_WRITE_BIT, 0),
    BlitSrcRead = ACCESS(VK_ACCESS_TRANSFER_READ_BIT, 0),
    BlitDstWrite = ACCESS(VK_ACCESS_TRANSFER_WRITE_BIT, 0),
  };
}

#undef ACCESS

DEFINE_BITFLAG_ENUM_OPERATORS(kt::rhi::AccessFlags)