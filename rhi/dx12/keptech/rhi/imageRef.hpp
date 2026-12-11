#pragma once

#include "glm/ext/vector_uint3.hpp"
#include "keptech/rhi/imageCreateInfo.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/textureHandle.hpp"
#include <d3d12.h>
#include <wrl/client.h>

namespace kt::rhi {
  class Image;

  class ImageRef {
  public:
    ImageRef() = default;
    ImageRef(const char* name, ID3D12Resource* resource, ImageDim dimension, ImageFormat format, Bitflag<ImageUsage> usage,
             glm::uvec3 extent, uint32_t mips, uint32_t layers, Bitflag<ImageCreateFlags> flags,
             D3D12_CPU_DESCRIPTOR_HANDLE rtvDsvHandle = {}, TextureHandle texIndex = TextureHandle::invalid())
        : name(name), resource(resource), dimension(dimension), _format(format), _usage(usage), _mips(mips), _layers(layers),
          _extent(extent), _flags(flags), rtvDsvHandle(rtvDsvHandle), texIndex(texIndex) {}
    ImageRef(const ImageRef&) = default;
    ImageRef& operator=(const ImageRef&) = default;
    ImageRef(ImageRef&&) = default;
    ImageRef& operator=(ImageRef&&) = default;
    ~ImageRef() = default;

    const char* getName() const { return name; }
    operator ID3D12Resource*() const { return resource; }
    ImageFormat format() const { return _format; }
    ImageDim dim() const { return dimension; }
    uint32_t mips() const { return _mips; }
    uint32_t layers() const { return _layers; }
    glm::uvec3 extent() const { return _extent; }
    Bitflag<ImageUsage> usage() const { return _usage; }
    Bitflag<ImageCreateFlags> flags() const { return _flags; }

    bool valid() const { return resource != nullptr; }

    TextureHandle getTextureHandle() const { return texIndex; }

    D3D12_CPU_DESCRIPTOR_HANDLE dxGetRtvDsvHandle() const { return rtvDsvHandle; }

    ID3D12Resource* dxGetResource() const { return resource; }

    D3D12_SHADER_RESOURCE_VIEW_DESC dxGetSrvDesc(uint32_t mipLevel = 0, uint32_t mipCount = 0, uint32_t layer = 0, uint32_t layerCount = 0,
                                                 bool cubeToArray = false) const;
    D3D12_UNORDERED_ACCESS_VIEW_DESC dxGetUavDesc(uint32_t mipLevel = 0, uint32_t layer = 0, uint32_t layerCount = 1) const;

  private:
    const char* name = nullptr;
    ID3D12Resource* resource = nullptr;
    ImageDim dimension = ImageDim::e2D;
    ImageFormat _format = ImageFormat::Undefined;
    Bitflag<ImageUsage> _usage{};
    uint32_t _mips = 1;
    uint32_t _layers = 1;
    glm::uvec3 _extent{};
    Bitflag<ImageCreateFlags> _flags{};
    D3D12_CPU_DESCRIPTOR_HANDLE rtvDsvHandle{};
    TextureHandle texIndex = TextureHandle::invalid();
  };
} // namespace kt::rhi