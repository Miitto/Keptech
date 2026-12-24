#include "image.hpp"
#include "d3dx12.h"
#include "dx/dx-logger.hpp"
#include "imageRef.hpp"
#include "keptech/maths/maths.hpp"
#include "keptech/rhi/imageCreateInfo.hpp"
#include "rhi.hpp"
#include <D3D12MemAlloc.h>
#include <d3d12.h>
#include <dxgiformat.h>

namespace kt::rhi {
  void ImageBase::setName(this Image& self, const std::string& newName) {
    self.name = newName;
    std::string debugName = fmt::format("Image {}", self.name);
    std::wstring wDebugName(debugName.begin(), debugName.end());
    self.allocation->SetName(wDebugName.c_str());
    self.allocation->GetResource()->SetName(wDebugName.c_str());
  }

  bool ImageBase::operator==(this const Image& self, const Image& other) { return self.resource == other.resource; }

  bool ImageBase::isDepth(this const Image& self) {
    switch (self._format) {
    case ImageFormat::D16_UNORM:
    case ImageFormat::D32_FLOAT:
      return true;
    default:
      return false;
    }
  }

  Microsoft::WRL::ComPtr<ID3D12Resource> Image::dxresource() const { return resource; }

  size_t ImageBase::getSizeInBytes(this const Image& self) {
    if (!self.allocation) {
      return 0;
    }
    return self.allocation->GetSize();
  }

  kt::Result<Image, ImageCreateError> ImageBase::create(const ImageCreateInfo& info) {
    DX_ASSERT(info.getExtent().x > 0 && info.getExtent().y > 0 && info.getExtent().z > 0, "Image extent must be greater than 0");
    DX_ASSERT(info.getUsage().intersect(kt::rhi::ImageUsage::RenderTarget | kt::rhi::ImageUsage::DepthStencil) !=
                  (kt::rhi::ImageUsage::RenderTarget | kt::rhi::ImageUsage::DepthStencil),
              "Image cannot be both a render target and a depth stencil");

    auto desc = Image::dxGetResourceDesc(info);

    auto mips = desc.MipLevels;

    D3D12MA::ALLOCATION_DESC allocDesc{
        .HeapType = D3D12_HEAP_TYPE_DEFAULT,
    };

    auto castableFormats = Image::dxGetCastableFormats(desc.Format, info.getUsage());

    D3D12MA::Allocation* allocation = nullptr;
    auto hr = RHI::get().dxGetAllocator()->CreateResource3(&allocDesc, &desc, D3D12_BARRIER_LAYOUT_COMMON, nullptr,
                                                           static_cast<UINT>(castableFormats.size()), castableFormats.data(), &allocation,
                                                           IID_NULL, NULL);

    if (FAILED(hr)) {
      auto e = Image::dxGetError(hr);
      DX_VERROR("Failed to create image resource: {}", e);
      return kt::Err(e);
    }

    if (!allocation) {
      DX_VCRITICAL("Failed to create image resource: allocation is null");
      return kt::Err(ImageCreateError::AllocationFailed);
    }

    auto name = info.getName() == nullptr ? "Unnamed Image" : info.getName();

    Image i(std::move(name), info.getImageDim(), info.getFormat(), info.getExtent(), info.getUsage(), mips, info.getArrayLayers(),
            info.getFlags(), Allocation::unique(allocation));

    i.setName(i.name);

    if (info.getUsage().has(kt::rhi::ImageUsage::RenderTarget)) {
      RHI::get().dxRegisterRenderTargetImage(i);
    } else if (info.getUsage().has(kt::rhi::ImageUsage::DepthStencil)) {
      RHI::get().dxRegisterDepthStencilImage(i);
    }

    if (info.getUsage().has(kt::rhi::ImageUsage::Sampled)) {
      RHI::get().dxRegisterSampledImage(i);
    }

#ifndef KT_DISABLE_STATS
    if (!info.getFlags().has(ImageCreateFlags::Texture)) {
      auto& stats = RHI::get().getStats();
      if (info.getFlags().has(ImageCreateFlags::EngineImage)) {
        ++stats.engineImageCount;
        stats.engineImageMemUsage += allocation->GetSize();
      } else {
        ++stats.userImageCount;
        stats.userImageMemUsage += allocation->GetSize();
      }
    }
#endif

    return std::move(i);
  }

  kt::Result<Image, ImageCreateError> ImageBase::resize(this const Image& self, const glm::uvec3& newExtent) {
    if (!self.allocation) {
      return {ImageCreateError::AllocationFailed};
    }

    auto i = ImageBase::create({self._dim, self._format, newExtent, self.usage, self._mips, self._layers, self.name.c_str()});
    if (i.isOk()) {
      i.value().dxSetRtvDsvIndex(self.rtvDsvIndex);
      if (self.usage.has(kt::rhi::ImageUsage::RenderTarget)) {
        RHI::get().dxUpdateRenderTargetImage(i.value());
      } else if (self.usage.has(kt::rhi::ImageUsage::DepthStencil)) {
        RHI::get().dxUpdateDepthStencilImage(i.value());
      }
      if (self.usage.has(kt::rhi::ImageUsage::Sampled)) {
        RHI::get().dxUpdateSampledImage(i.value());
      }
    }
    return i;
  }

  void ImageBase::destroy(this Image& self) {
    if (self.allocation) {
#ifndef KT_DISABLE_STATS
      if (!self._flags.has(ImageCreateFlags::Texture)) {
        auto& stats = RHI::get().getStats();
        if (self._flags.has(ImageCreateFlags::EngineImage)) {
          --stats.engineImageCount;
          if (self.allocation->GetResource() != nullptr) {
            stats.engineImageMemUsage -= self.allocation->GetSize();
          }
        } else {
          --stats.userImageCount;
          if (self.allocation->GetResource() != nullptr) {

            stats.userImageMemUsage -= self.allocation->GetSize();
          }
        }
      }
#endif

      if (self.rtvDsvIndex != 65535) {
        if (self.usage.has(kt::rhi::ImageUsage::RenderTarget)) {
          RHI::get().dxFreeRenderTargetImage(self);
        } else if (self.usage.has(kt::rhi::ImageUsage::DepthStencil)) {
          RHI::get().dxFreeDepthStencilImage(self);
        }
      }

      if (self.textureHandle) {
        RHI::get().dxFreeSampledImage(self);
      }

      self.resource->Release();

      self.resource = nullptr;
      self.allocation.reset();
    }
  }

  Image::Image(Image&& other) noexcept
      : ImageBase(std::move(other)), allocation(std::move(other.allocation)), resource(other.resource), rtvDsvIndex(other.rtvDsvIndex) {}

  Image& Image::operator=(Image&& other) noexcept {
    if (this != &other) {
      ImageBase::operator=(std::move(other));

      allocation = std::move(other.allocation);
      resource = other.resource;
      rtvDsvIndex = other.rtvDsvIndex;
    }
    return *this;
  }

  ImageBase::operator ImageRef(this const Image& self) {

    return ImageRef(self.name.c_str(), self.dxresource().Get(), self._dim, self._format, self.usage, self.extent, self._mips, self._layers,
                    self._flags,
                    self.usage.has(kt::rhi::ImageUsage::RenderTarget) ? RHI::get().dxGetRtvHandle(self.rtvDsvIndex)
                    : self.usage.has(ImageUsage::DepthStencil)        ? RHI::get().dxGetDsvHandle(self.rtvDsvIndex)
                                                                      : CD3DX12_CPU_DESCRIPTOR_HANDLE(),
                    self.textureHandle);
  }

  Allocation Image::dxTakeAllocation() { return std::move(allocation); }

  Image::~Image() { destroy(); }
  Image::Image(const ImageCreateInfo& info, Allocation allocation, ID3D12Resource* resource)
      : ImageBase(info), allocation(std::move(allocation)), resource(resource) {
    if (info.getUsage().has(kt::rhi::ImageUsage::RenderTarget)) {
      RHI::get().dxRegisterRenderTargetImage(*this);
    } else if (info.getUsage().has(kt::rhi::ImageUsage::DepthStencil)) {
      RHI::get().dxRegisterDepthStencilImage(*this);
    }

    if (info.getUsage().has(kt::rhi::ImageUsage::Sampled)) {
      RHI::get().dxRegisterSampledImage(*this);
    }
  }
  Image::Image(std::string name, ImageDim dim, ImageFormat format, glm::uvec3 extent, Bitflag<ImageUsage> usage, uint32_t mips,
               uint32_t layers, Bitflag<ImageCreateFlags> flags, Allocation allocation)
      : ImageBase(std::move(name), dim, format, extent, usage, mips, layers, flags), allocation(allocation),
        resource(allocation->GetResource()) {
    resource->AddRef();
  }

  D3D12_RESOURCE_DESC1 Image::dxGetResourceDesc(const ImageCreateInfo& info) {
    CD3DX12_RESOURCE_DESC desc;

    auto format = raw(info.getFormat());

    uint16_t mipLevels = static_cast<uint16_t>(info.getMipLevels());
    if (mipLevels == 0) {
      mipLevels = static_cast<uint16_t>(kt::calcMipLevels(info.getExtent()));
    }

    switch (info.getImageDim()) {
    case ImageDim::e1D:
      desc = CD3DX12_RESOURCE_DESC::Tex1D(format, info.getWidth(), static_cast<uint16_t>(info.getArrayLayers()), mipLevels,
                                          raw(info.getUsage().as_enum()));
      break;
    case ImageDim::e2D:
      desc = CD3DX12_RESOURCE_DESC::Tex2D(format, info.getWidth(), info.getHeight(), static_cast<uint16_t>(info.getArrayLayers()),
                                          mipLevels, 1, 0, raw(info.getUsage().as_enum()));
      break;
    case ImageDim::e3D:
      desc = CD3DX12_RESOURCE_DESC::Tex3D(format, info.getWidth(), info.getHeight(), static_cast<uint16_t>(info.getDepth()), mipLevels,
                                          raw(info.getUsage().as_enum()));
      break;
    case ImageDim::eCube:
#ifndef NDEBUG
      if (info.getArrayLayers() % 6 != 0) {
        DX_ERROR("Creating a cube map with {} array layers, which is not a multiple of 6. This will cause problems.",
                 info.getArrayLayers());
      }
#endif
      desc = CD3DX12_RESOURCE_DESC::Tex2D(format, info.getWidth(), info.getHeight(), static_cast<uint16_t>(info.getArrayLayers()),
                                          mipLevels, 1, 0, raw(info.getUsage().as_enum()));
    }

    D3D12_MIP_REGION mipRegion{};

    return {
        desc.Dimension,  desc.Alignment, desc.Width, desc.Height, desc.DepthOrArraySize, desc.MipLevels, desc.Format,
        desc.SampleDesc, desc.Layout,    desc.Flags, mipRegion,
    };
  }

  uint32_t Image::dxNeededRtvDsvDescriptors() const {
    uint32_t mipMul = 1;

    if (_flags.has(ImageCreateFlags::RenderToMips)) {
      mipMul = _mips;
    }

    if (_dim == ImageDim::eCube) {
      return (_layers + 1) * mipMul;
    }

    return _layers * mipMul;
  }

  namespace {
    D3D12_SHADER_RESOURCE_VIEW_DESC getSrvDesc(ImageDim dim, ImageFormat ktFormat, uint32_t mips, uint32_t layers, uint32_t mipLevel,
                                               uint32_t mipCount, uint32_t layer, uint32_t layerCount, bool cubeToArray) {
      if (mipCount == 0) {
        mipCount = mips - mipLevel;
      }
      if (layerCount == 0) {
        layerCount = layers - layer;
      }

      if (cubeToArray && dim == ImageDim::eCube) {
        dim = ImageDim::e2D;
      }

      auto format = raw(ktFormat);
      switch (format) {
      case DXGI_FORMAT_D32_FLOAT:
        format = DXGI_FORMAT_R32_FLOAT;
        break;
      case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
        format = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
        break;
      case DXGI_FORMAT_D24_UNORM_S8_UINT:
        format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        break;
      case DXGI_FORMAT_D16_UNORM:
        format = DXGI_FORMAT_R16_UNORM;
        break;
      default:
        break;
      }

      D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{
          .Format = format,
          .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
      };

      bool isArray = layerCount > 1 || layer != 0 || dim == ImageDim::e3D;

      if (isArray) {
        switch (dim) {
        case ImageDim::e1D:
          srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE1DARRAY;
          srvDesc.Texture1DArray.MostDetailedMip = mipLevel;
          srvDesc.Texture1DArray.MipLevels = mipCount;
          srvDesc.Texture1DArray.FirstArraySlice = layer;
          srvDesc.Texture1DArray.ArraySize = layerCount;
          break;

        case ImageDim::e2D:
          srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
          srvDesc.Texture2DArray.MostDetailedMip = mipLevel;
          srvDesc.Texture2DArray.MipLevels = mipCount;
          srvDesc.Texture2DArray.FirstArraySlice = layer;
          srvDesc.Texture2DArray.ArraySize = layerCount;
          srvDesc.Texture2DArray.PlaneSlice = 0;
          break;
        case ImageDim::e3D:
          srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
          srvDesc.Texture3D.MostDetailedMip = mipLevel;
          srvDesc.Texture3D.MipLevels = mipCount;
          break;
        case ImageDim::eCube:
          srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBEARRAY;
          srvDesc.TextureCubeArray.MostDetailedMip = mipLevel;
          srvDesc.TextureCubeArray.MipLevels = mipCount;
          srvDesc.TextureCubeArray.First2DArrayFace = layer;
          srvDesc.TextureCubeArray.NumCubes = layerCount / 6;
          break;
        }
      } else {
        switch (dim) {
        case ImageDim::e1D:
          srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE1D;
          srvDesc.Texture1D.MostDetailedMip = mipLevel;
          srvDesc.Texture1D.MipLevels = mipCount;
          break;

        case ImageDim::e2D:
          srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
          srvDesc.Texture2D.MostDetailedMip = mipLevel;
          srvDesc.Texture2D.MipLevels = mipCount;
          srvDesc.Texture2D.PlaneSlice = 0;
          break;
        case ImageDim::e3D:
          break;
        case ImageDim::eCube:
          srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
          srvDesc.TextureCube.MostDetailedMip = mipLevel;
          srvDesc.TextureCube.MipLevels = mipCount;
          break;
        }
      }
      return srvDesc;
    }

    D3D12_UNORDERED_ACCESS_VIEW_DESC getUavDesc(ImageDim dim, ImageFormat ktFormat, uint32_t wSize, uint32_t mipLevel, uint32_t layer,
                                                uint32_t layerCount) {
      auto format = raw(ktFormat);

      switch (format) {
      case DXGI_FORMAT_D32_FLOAT:
        format = DXGI_FORMAT_R32_FLOAT;
        break;
      case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
        format = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
        break;
      case DXGI_FORMAT_D24_UNORM_S8_UINT:
        format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        break;
      case DXGI_FORMAT_D16_UNORM:
        format = DXGI_FORMAT_R16_UNORM;
        break;
      case DXGI_FORMAT_BC6H_UF16:
      case DXGI_FORMAT_BC6H_SF16:
        format = DXGI_FORMAT_R32G32B32A32_UINT;
        break;
      default:
        break;
      }

      D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{
          .Format = format,
      };

      bool isArray = layerCount > 1 || layer != 0 || dim == ImageDim::eCube || dim == ImageDim::e3D;

      if (isArray) {
        switch (dim) {
        case ImageDim::e1D:
          uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE1DARRAY;
          uavDesc.Texture1DArray.MipSlice = mipLevel;
          uavDesc.Texture1DArray.FirstArraySlice = layer;
          uavDesc.Texture1DArray.ArraySize = layerCount;
          break;
        case ImageDim::e2D:
          uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2DARRAY;
          uavDesc.Texture2DArray.MipSlice = mipLevel;
          uavDesc.Texture2DArray.FirstArraySlice = layer;
          uavDesc.Texture2DArray.ArraySize = layerCount;
          uavDesc.Texture2DArray.PlaneSlice = 0;
          break;

        case ImageDim::e3D:
          uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
          uavDesc.Texture3D.MipSlice = mipLevel;
          uavDesc.Texture3D.FirstWSlice = 0;
          uavDesc.Texture3D.WSize = wSize;
          break;

        case ImageDim::eCube:
          uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2DARRAY;
          uavDesc.Texture2DArray.MipSlice = mipLevel;
          uavDesc.Texture2DArray.FirstArraySlice = layer;
          uavDesc.Texture2DArray.ArraySize = layerCount;
          uavDesc.Texture2DArray.PlaneSlice = 0;
          break;
        }
      } else {
        switch (dim) {
        case ImageDim::e1D:
          uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE1D;
          uavDesc.Texture1D.MipSlice = mipLevel;
          break;

        case ImageDim::e2D:
          uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
          uavDesc.Texture2D.MipSlice = mipLevel;
          uavDesc.Texture2D.PlaneSlice = 0;
          break;
        case ImageDim::e3D:
        case ImageDim::eCube:
          break;
        }
      }
      return uavDesc;
    }
  } // namespace

  D3D12_SHADER_RESOURCE_VIEW_DESC Image::dxGetSrvDesc(uint32_t mipLevel, uint32_t mipCount, uint32_t layer, uint32_t layerCount,
                                                      bool cubeToArray) const {
    return getSrvDesc(_dim, _format, _mips, _layers, mipLevel, mipCount, layer, layerCount, cubeToArray);
  }

  D3D12_UNORDERED_ACCESS_VIEW_DESC Image::dxGetUavDesc(uint32_t mipLevel, uint32_t layer, uint32_t layerCount) const {
    return getUavDesc(_dim, _format, extent.z, mipLevel, layer, layerCount);
  }

  D3D12_SHADER_RESOURCE_VIEW_DESC ImageRef::dxGetSrvDesc(uint32_t mipLevel, uint32_t mipCount, uint32_t layer, uint32_t layerCount,
                                                         bool cubeToArray) const {
    return getSrvDesc(dimension, _format, _mips, _layers, mipLevel, mipCount, layer, layerCount, cubeToArray);
  }

  D3D12_UNORDERED_ACCESS_VIEW_DESC ImageRef::dxGetUavDesc(uint32_t mipLevel, uint32_t layer, uint32_t layerCount) const {
    return getUavDesc(dimension, _format, _extent.z, mipLevel, layer, layerCount);
  }

  Vec<DXGI_FORMAT> Image::dxGetCastableFormats(DXGI_FORMAT format, Bitflag<ImageUsage> usage) {
    Vec<DXGI_FORMAT> castableFormats;
    bool isSampled = usage.has(ImageUsage::Sampled);
    bool isUav = usage.has(ImageUsage::Storage);

    switch (format) {
    case DXGI_FORMAT_D32_FLOAT:
      if (isSampled || isUav)
        castableFormats.push_back(DXGI_FORMAT_R32_FLOAT);
      break;
    case DXGI_FORMAT_D16_UNORM:
      if (isSampled || isUav)
        castableFormats.push_back(DXGI_FORMAT_R16_UNORM);
      break;
    case DXGI_FORMAT_BC6H_UF16:
    case DXGI_FORMAT_BC6H_SF16:
      if (isSampled || isUav)
        castableFormats.push_back(DXGI_FORMAT_R32G32B32A32_UINT);
      break;
    default:
      break;
    }

    return castableFormats;
  }

  bool Image::dxCanUavLayer(ImageFormat format) {
    switch (format) {
    case ImageFormat::BC6H_UFLOAT:
    case ImageFormat::BC6H_SFLOAT:
      return false;
    default:
      return true;
    }
  }

  ImageCreateError Image::dxGetError(HRESULT hr) {
    switch (hr) {
    case E_OUTOFMEMORY:
      return ImageCreateError::OutOfMemory;
    default:
      return ImageCreateError::Unknown;
    }
  }
} // namespace kt::rhi