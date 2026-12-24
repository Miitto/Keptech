#pragma once

#include "keptech/rhi/allocation.hpp"
#include "keptech/rhi/imageCreateInfo.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/interface/image_base.hpp"
#include <wrl/client.h>

namespace D3D12MA {
  struct Allocation; // NOLINT
}

namespace kt::rhi {
  class ImageCreateInfo;
  class ImageRef;

  class Image : public ImageBase {

  public:
    friend class ImageBase;

    Microsoft::WRL::ComPtr<ID3D12Resource> dxresource() const;
    uint16_t dxGetRtvDsvIndex() const { return rtvDsvIndex; }
    void dxSetRtvDsvIndex(uint16_t index) { rtvDsvIndex = index; }
    Allocation dxTakeAllocation();

    static D3D12_RESOURCE_DESC1 dxGetResourceDesc(const ImageCreateInfo& info);

    uint32_t dxNeededRtvDsvDescriptors() const;

    D3D12_SHADER_RESOURCE_VIEW_DESC dxGetSrvDesc(uint32_t mipLevel = 0, uint32_t mipCount = 0, uint32_t layer = 0, uint32_t layerCount = 0,
                                                 bool cubeToArray = false) const;
    D3D12_UNORDERED_ACCESS_VIEW_DESC dxGetUavDesc(uint32_t mipLevel = 0, uint32_t layer = 0, uint32_t layerCount = 1) const;

    static Vec<DXGI_FORMAT> dxGetCastableFormats(DXGI_FORMAT format, Bitflag<ImageUsage> usage);

    static bool dxCanUavLayer(ImageFormat format);

    Image() = default;
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;
    Image(Image&& other) noexcept;
    Image& operator=(Image&& other) noexcept;
    ~Image();

    Image(const ImageCreateInfo& info, Allocation allocation, ID3D12Resource* resource);

    static ImageCreateError dxGetError(HRESULT hr);

  private:
    Image(std::string name, ImageDim dim, ImageFormat format, glm::uvec3 extent, Bitflag<ImageUsage> usage, uint32_t mips, uint32_t layers,
          Bitflag<ImageCreateFlags> flags, Allocation allocation);

    Allocation allocation{};
    ID3D12Resource* resource = nullptr;
    uint16_t rtvDsvIndex = 65535;
  };
} // namespace kt::rhi