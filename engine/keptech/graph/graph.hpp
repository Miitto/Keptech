#pragma once

#include "keptech/core/base.hpp"
#include "keptech/graph/pass.hpp"
#include "keptech/rhi/buffer.hpp"
#include "keptech/rhi/constants.hpp"
#include "keptech/rhi/image.hpp"
#include "keptech/rhi/sync.hpp"
#include "keptech/std/uint2.hpp"
#include "keptech/std/vec.hpp"
#include <array>
#include <ranges>
#include <string>

namespace kt {
  namespace rhi {
    class RHI;
  }
  class RenderGraph;

  /// @brief Boolean settings for the RenderGraph.
  enum class RenderGraphSettingsFlags : uint8_t {
    /// Do not reuse resources. This will disable reusing the same Image object for multiple virtual resources that have the same format and
    /// size..
    DontReuseResources = 1 << 0,
    /// Do not alias resources. This will disable using memory aliasing for resources.
    DontAliasResources = 1 << 1,
    /// Do not combine resources. Disables both reusing and aliasing resources. This is equivalent to setting both DontReuseResources and
    /// DontAliasResources.
    DontCombineResources = DontReuseResources | DontAliasResources,
    /// Ensure that render targets are blitable.
    RenderTargetsBlitable = 1 << 2,
    /// Ensure that storage image outputs are blitable.
    StorageImagesBlitable = 1 << 3,
  };

  enum class OptimizeForVendor : uint8_t {
    /// Optimize for the current GPU vendor. This will replace the OptimizeForVendor::Auto value with the current GPU vendor.
    /// GpuVendor::Unknown will convert to OptimizeForVendor::None.
    Auto,
    /// Do not apply any vendor specific optimizations.
    None,
    /// No current vendor specific optimizations are implemented.
    Intel,
    /// No current vendor specific optimizations are implemented.
    Amd,
    /// Optimize for Nvidia GPUs. Will:
    /// - Attempt to reorder passes to minimize switching between graphics and compute operations.
    Nvidia,
  };

  /// @brief Settings for the RenderGraph.
  /// @details These settings control how the RenderGraph will build the render graph. They can be used to disable certain
  /// optimizations or features.
  struct RenderGraphSettings {
    /// @brief Flags for the RenderGraph. All boolean settings are controlled by these flags.
    /// @ref RenderGraphSettingsFlags for more information.
    Bitflag<RenderGraphSettingsFlags> flags{};
    /// @brief Optimize the render graph for a specific GPU vendor. This will apply vendor specific optimizations to the render graph.
    OptimizeForVendor optimizeForVendor = OptimizeForVendor::Auto;
  };

  class RenderGraph {
  public:
    friend class RenderGraphBuilder;

#pragma region Public graph manipulation functions
    /// @brief Adds a new render pass to the render graph.
    /// @param name The name of the render pass. Must be unique.
    /// @param queueType The queue type the render pass will be executed on.
    RenderPass& addPass(const std::string& name, QueueType queueType = QueueType::Graphics);
    RenderPass* findPass(const std::string& name);

    bool hasBufferResource(const std::string& name) const;
    bool hasTextureResource(const std::string& name) const;
    RenderTextureResource& getTextureResource(const std::string& name);
    RenderBufferResource& getBufferResource(const std::string& name);
    auto getTextureResources() {
      return virtualResources | std::views::filter([](const auto& res) { return res->getType() == RenderResource::Type::Texture; }) |
             std::views::transform([](const auto& res) { return static_cast<RenderTextureResource&>(*res); });
    }

    RenderGraph& setBackbufferSource(const std::string& name) {
      backbufferSource = name;
      return *this;
    }
    [[nodiscard]] const std::string& getBackbufferSource() const { return backbufferSource; }
#pragma endregion

    [[nodiscard]] const Vec<bool>& getImageHasHistory() const;

#pragma region Public post build interaction
    /// Get the index of the image resource with the given name. Throws if the resource does not exist.
    /// The returned index is safe to store as it will remain constant even if the image is resized. Use getImage() to get the image at
    /// the index.
    [[nodiscard]] size_t getImageIndex(const std::string& name) const;

    /// Get the index of the buffer resource with the given name. Throws if the resource does not exist.
    /// The returned index is safe to store as it will remain constant even if the buffer is resized. Use getBuffer() to get the buffer at
    /// the index. CPU Mapped buffers are contiguous so to get the current frames buffer you can use the index returned by this function and
    /// add the current frame index to it.
    [[nodiscard]] size_t getBufferIndex(const std::string& name) const;

    /// Get the image at the given index. Do not store a reference to the image as it may become invalid if the image is resized. Use the
    /// index to get the image again if needed.
    [[nodiscard]] const rhi::Image& getImage(size_t index) const;

    /// Get the history image at the given index. Do not store a reference to the image as it may become invalid if the image is resized.
    /// Use the index to get the image again if needed. This will return the image from the previous frame.
    [[nodiscard]] const rhi::Image& getHistoryImage(size_t index) const;

    /// Get the buffer at the given index. Do not store a reference to the buffer as it may become invalid if the buffer is resized. Use the
    /// index to get the buffer again if needed. Use getFrameBuffer() to get the buffer for the current frame, or since per-frame buffers
    /// are contiguous you can also add the current frame index to the index given to this method.
    [[nodiscard]] const rhi::Buffer& getBuffer(size_t index) const;

    /// Get the buffer at the given index for the current frame. Do not store a reference to the buffer as it may become invalid if the
    /// buffer is resized. Use the index to get the buffer again if needed.
    [[nodiscard]] const rhi::Buffer& getFrameBuffer(size_t index) const;

    /// Reallocates the buffer at the given index to the new size. This should not be used for CPU Mapped buffers that are allocated
    /// per-frame, use reallocatePerFrameBuffer() for those. If copyOldData is true, the old data will be copied to the new buffer.
    /// @warning This should only be called for the first pass to use this buffer in the frame, otherwise it will likely write to an in-use
    /// descriptor set.
    /// @returns A reference to the old buffer that was replaced. This buffer will be dropped at the end of the frame and should not be used
    /// after that.
    const rhi::Buffer& reallocateBuffer(size_t index, size_t newSize, bool copyOldData);

    /// Reallocates the per-frame buffer at the given index. This should only be used for CPU Mapped buffers that are allocated per-frame.
    /// @warning This should only be called for the first pass to use this buffer in the frame, otherwise it will likely write to an in-use
    /// descriptor set.
    /// @returns A reference to the old buffer that was replaced. This buffer will be dropped at the end of the frame and should not be used
    /// after that.
    const rhi::Buffer& reallocatePerFrameBuffer(size_t index, size_t newSize, bool copyOldData);

    void setUserData(const std::string& key, void* data);
    [[nodiscard]] void* getUserData(const std::string& key) const;
    template <typename T> void setUserData(const std::string& key, T* data) { setUserData(key, static_cast<void*>(data)); }
    template <typename T> [[nodiscard]] T* getUserData(const std::string& key) const { return static_cast<T*>(getUserData(key)); }

    RenderGraph& waitFor(rhi::GraphicsWaitValue waitValue) {
      graphicsWaitValue = waitValue;
      return *this;
    }
    RenderGraph& waitFor(rhi::ComputeWaitValue waitValue) {
      computeWaitValue = waitValue;
      return *this;
    }
    RenderGraph& waitFor(rhi::CopyWaitValue waitValue) {
      copyWaitValue = waitValue;
      return *this;
    }
#pragma endregion

    void destroy();

    [[nodiscard]] const rhi::Image& getBackbufferImage() const;

    void queueBuild() { shouldRebuild = true; }
    [[nodiscard]] bool needsRebuild() const { return shouldRebuild; }
    void build();
    void log() const;

    void onResolutionChanged(const uint2& newResolution);
    void onSwapchainSizeChanged(const uint2& newSize);

    static RenderGraph& getActiveGraph();

    [[nodiscard]] static RenderGraph* getActiveGraphPtr() { return activeGraph; }

    // For internal use only.

    void execute(kt::Timestep dt);
    static void setActiveGraph(RenderGraph* graph) { activeGraph = graph; }

    const Vec<rhi::Image>& getImages() const;

    [[nodiscard]] const uint2& getSwapchainSize() const { return swapchainSize; }
    [[nodiscard]] const uint2& getRenderResolution() const { return renderResolution; }
    [[nodiscard]] rhi::ImageFormat getSwapchainFormat() const { return swapchainFormat; }

    RenderGraph& setSwapchainSize(const uint2& size) {
      swapchainSize = size;
      return *this;
    }

    RenderGraph& setSwapchainFormat(rhi::ImageFormat format) {
      swapchainFormat = format;
      return *this;
    }

    RenderGraph& setRenderResolution(const uint2& resolution) {
      renderResolution = resolution;
      return *this;
    }

    [[nodiscard]] RenderGraphSettings& getSettings() { return settings; }

    std::span<std::unique_ptr<RenderPass>> activePasses() { return std::span(passes).subspan(0, activePassCount); }
    std::span<const std::unique_ptr<RenderPass>> activePasses() const { return std::span(passes).subspan(0, activePassCount); }

  private:
    RenderGraphSettings settings;
    uint2 renderResolution{0, 0};
    uint2 swapchainSize{0, 0};
    rhi::ImageFormat swapchainFormat = rhi::ImageFormat::Undefined;

    // Vec of pointers since references need to survive the vector resizing.
    /// The render passes. After building the graph, this will be in the order they will be executed.
    /// Culled passes will be stored at the end after the active passes.
    Vec<std::unique_ptr<RenderPass>> passes;
    /// Number of active passes in the passes vector. The rest are culled and will not be executed.
    size_t activePassCount = 0;
    Vec<std::unique_ptr<RenderResource>> virtualResources;
    std::unordered_map<std::string, PassId> passNameToId;
    std::unordered_map<std::string, ResourceId> resourceNameToId;

    std::string backbufferSource = "";

    std::unordered_map<std::string, void*> userData;

    size_t graphicsQueuePassCount = 0;
    size_t computeQueuePassCount = 0;
    Vec<PassGroup> passGroups;

    Resources resources;

    Vec<Descriptors> passDescriptors;

    size_t backbufferSourceIndex = 0;

    std::array<Vec<rhi::Buffer>, MAX_FRAMES_IN_FLIGHT> buffersToDrop;
    std::array<Vec<size_t>, MAX_FRAMES_IN_FLIGHT> buffersToUpdate;

    rhi::GraphicsWaitValue graphicsWaitValue = 0;
    rhi::ComputeWaitValue computeWaitValue = 0;
    rhi::CopyWaitValue copyWaitValue = 0;

    void updateDescriptors();
    void runPassBarriers(rhi::CommandBuffer& cmd, const Barriers& barriers);

    void debugUi(kt::Timestep dt);

    static RenderGraph* activeGraph;

    uint32_t historyFrame = 0;

#ifndef NDEBUG
    struct AliasItem {
      std::string name;
      std::string combinedName;
      size_t lifetimeStart;
      size_t lifetimeEnd;
      size_t offset;
      size_t size;
    };

    struct AliasMap {
      std::vector<AliasItem> items;
      size_t totalSize = 0;
    };

    AliasMap aliasMap;
#endif

    bool shouldRebuild = false;
  };
} // namespace kt

DEFINE_BITFLAG_ENUM_OPERATORS(kt::RenderGraphSettingsFlags)