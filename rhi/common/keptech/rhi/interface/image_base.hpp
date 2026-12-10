
#include "keptech/core/result.hpp"
#include "keptech/rhi/imageCreateInfo.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/result.hpp"
#include "keptech/rhi/textureHandle.hpp"

#ifndef KT_DISABLE_STATS
#include "keptech/std/slotmap.hpp"
#endif
namespace kt::rhi {
  class Image;
  class ImageRef;

  class ImageBase {
  public:
    friend class Image;

    ImageFormat format() const;
    ImageDim dim() const;
    uint32_t mips() const;
    uint32_t layers() const;
    glm::uvec3 getExtent() const;
    const std::string& getName() const;
    Bitflag<ImageUsage> getUsage() const;
    void setTextureIndex(TextureHandle index);
    TextureHandle getTextureHandle() const;
    Bitflag<ImageCreateFlags> getFlags() const;

    size_t getSizeInBytes(this const Image& self);

    void setName(this Image& self, const std::string& newName);

    bool operator==(this const Image& self, const Image& other);

    bool isDepth(this const Image& self);

    void destroy(this Image& self);

    operator ImageRef(this const Image& self);

    static Result<Image, RawRhiResult, RawRhiResultOk> create(const ImageCreateInfo& info);
    kt::Result<Image, RawRhiResult, RawRhiResultOk> resize(this const Image& self, const glm::uvec3& newExtent);

    ImageBase() = default;
    ImageBase(const ImageBase&) = delete;
    ImageBase& operator=(const ImageBase&) = delete;
    ImageBase(ImageBase&& other) = default;
    ImageBase& operator=(ImageBase&& other) = default;
    ~ImageBase() = default;

  protected:
    ImageBase(const ImageCreateInfo& info)
        : name(info.getName()), _dim(info.getImageDim()), _format(info.getFormat()), extent(info.getExtent()), usage(info.getUsage()),
          _mips(info.getMipLevels()), _layers(info.getArrayLayers()), _flags(info.getFlags()) {}

    ImageBase(std::string name, ImageDim dim, ImageFormat format, glm::uvec3 extent, Bitflag<ImageUsage> usage, uint32_t mips,
              uint32_t layers, Bitflag<ImageCreateFlags> flags)
        : name(std::move(name)), _dim(dim), _format(format), extent(extent), usage(usage), _mips(mips), _layers(layers), _flags(flags) {}

  private:
    std::string name{};
    ImageDim _dim = ImageDim::e2D;
    ImageFormat _format = ImageFormat::Undefined;
    glm::uvec3 extent{};
    Bitflag<ImageUsage> usage{};
    uint32_t _mips = 1;
    uint32_t _layers = 1;
    TextureHandle textureHandle = TextureHandle::invalid();
    Bitflag<ImageCreateFlags> _flags = {};

#ifndef KT_DISABLE_STATS
    SlotMapHandle statsHandle{};
#endif
  };
} // namespace kt::rhi