#pragma once

#include "keptech/rhi/loadStoreOps.hpp"
#include "keptech/std/vec.hpp"
#include "renderResources.hpp"
#include <functional>
#include <glm/ext/vector_uint2.hpp>

namespace kt {
  namespace rhi {
    class RHI;
    class CommandBuffer;
    struct DepthClearValue;
    struct ColorClearValue;
  } // namespace rhi

  class RenderGraph;
  class RenderPass;
  class RenderPassInterface;

  struct AccessedResource {
    Bitflag<rhi::PipelineStageFlags> stages{};
    Bitflag<rhi::AccessFlags> access{};
    rhi::ImageLayout layout = rhi::ImageLayout::Undefined;
  };

  struct AccessedTextureResource : public AccessedResource {
    RenderTextureResource* texture = nullptr;
  };

  struct AccessedBufferResource : public AccessedResource {
    RenderBufferResource* buffer = nullptr;
    uint32_t stride = 0;
  };

  struct Requirement {
    PhysResourceId resourceId;
    rhi::ImageLayout layout = rhi::ImageLayout::Undefined;
    Bitflag<rhi::AccessFlags> access{};
    Bitflag<rhi::PipelineStageFlags> stages{};
    bool history = false;

    operator bool() const { return layout != rhi::ImageLayout::Undefined || access.any() || stages.any() || history; }

    bool needsBarrier(const Requirement& other) const {
      if (resourceId != other.resourceId)
        return false;

      if (layout != other.layout)
        return true;

      if (!access.intersects(other.access))
        return true;

      if (!stages.intersects(other.stages))
        return true;

      return false;
    }

    bool canCombine(const Requirement& other) const {
      if (resourceId != other.resourceId)
        return false;

      if (history || other.history)
        return false;

      constexpr Bitflag<rhi::ImageLayout> readOnlyLayouts = rhi::ImageLayout::ShaderReadOnly | rhi::ImageLayout::DepthStencilReadOnly |
                                                            rhi::ImageLayout::TransferSrc | rhi::ImageLayout::GenericRead;

      return layout == other.layout || (readOnlyLayouts.has(layout) && readOnlyLayouts.has(other.layout));
    }
  };

  struct Requirements {
    /// Barriers for resources we read from
    Vec<Requirement> invalidate;
    /// Barriers for resources we write to
    Vec<Requirement> flush;
  };

  struct RenderAttachment {
    PhysResourceId resourceId{};
    rhi::LoadOp loadOp = rhi::LoadOp::DontCare;
    rhi::StoreOp storeOp = rhi::StoreOp::DontCare;

    operator bool() const { return resourceId.used(); }
  };

  class RenderPass {
  public:
    friend class RenderGraph;
    friend class RenderGraphBuilder;

    RenderPass(const RenderPass&) = delete;
    RenderPass& operator=(const RenderPass&) = delete;
    RenderPass(RenderPass&&) = delete;
    RenderPass& operator=(RenderPass&&) = delete;
    ~RenderPass() = default;

    RenderPass(RenderGraph& graph, PassId id, Bitflag<QueueType> queue) : graph(&graph), id(id), queue(queue) {}

    /// Sets the depth stencil attachment for this pass using VK_LOAD_OP_LOAD. To store the image after the pass, use setDepthStencilOutput
    /// with the same name.
    /// @note If there is a depth stencil input and output, they must use the same image.
    RenderTextureResource& setDepthStencilInput(const std::string& name);
    /// Sets the depth stencil attachment for this pass using VK_STORE_OP_STORE. To load the image before the pass, use setDepthStencilInput
    /// with the same name. The load operation will be LOAD if there is a depth stencil input, CLEAR if the pass returns true from
    /// getClearDepthStencil, or DontCare otherwise.
    /// @note If there is a depth stencil input and output, they must use the same image.
    RenderTextureResource& setDepthStencilOutput(const std::string& name, const AttachmentInfo& info);
    /// Adds a color attachment output for this pass. Will alias with the input and use VK_LOAD_OP_LOAD if the input name is provided.
    /// The attachment index is determined by the order of addition.
    RenderTextureResource& addColorOutput(const std::string& name, const AttachmentInfo& info, const std::string& input = "");

    /// Adds a blit output for this pass.
    RenderTextureResource& addBlitOutput(const std::string& name, const AttachmentInfo& info, const std::string& input = "");

    /// Add a texture that is used from last frame.
    RenderTextureResource& addHistoryInput(const std::string& name);

    /// Adds a texture input for this pass. The texture will be used as a sampled image in the shader.
    /// @param stages The pipeline stages that will read from this texture. This is used to determine the correct barriers for the pass.
    /// Will default to FragmentShader for graphics passes and ComputeShader for compute passes if not specified.
    RenderTextureResource& addTextureInput(const std::string& name, Bitflag<rhi::PipelineStageFlags> stages = {});
    /// Adds a uniform buffer input for this pass. The buffer will be used as a uniform buffer in the shader.
    RenderBufferResource& addUniformInput(const std::string& name, Bitflag<rhi::PipelineStageFlags> stages);
    /// Adds a storage buffer input for this pass. The buffer will be used as a storage buffer in the shader. To read and write to the same
    /// buffer, use addStorageOutput with the input parameter.
    RenderBufferResource& addStorageReadOnlyInput(const std::string& name, uint32_t stride, Bitflag<rhi::PipelineStageFlags> stages);

    /// Adds a storage image output for this pass. The image will be used as a storage image in the shader. Will alias with the input and
    /// use VK_LOAD_OP_LOAD if the input name is provided.
    /// @note The input must be added prior to baking, and the input and output must share the same AttachmentInfo.
    RenderTextureResource& addStorageImageOutput(const std::string& name, const AttachmentInfo& info, const std::string& input = "");

    /// Adds a storage buffer output for this pass. The buffer will be used as a storage buffer in the shader.
    RenderBufferResource& addStorageOutput(const std::string& name, const BufferInfo& info, const std::string& input = "");
    /// Adds a buffer that will be written to by a transfer operation in this pass. The buffer will be used as a transfer destination.
    RenderBufferResource& addTransferOutput(const std::string& name, const BufferInfo& info);

    /// Adds a vertex buffer input for this pass.
    RenderBufferResource& addVertexBufferInput(const std::string& name);
    /// Adds an index buffer input for this pass.
    RenderBufferResource& addIndexBufferInput(const std::string& name);
    /// Adds an indirect buffer input for this pass.
    RenderBufferResource& addIndirectBufferInput(const std::string& name);

    /// Adds a mapped buffer for this pass. The buffer will be mapped to the CPU and can be used for data transfer.
    RenderBufferResource& addMappedBuffer(const std::string& name, size_t size, bool writtenPerFrame = true);
    RenderBufferResource& addStagingBuffer(const std::string& name, size_t size);

    RenderBufferResource& addGeneratedBuffer(const std::string& name, const BufferInfo& info);
    RenderTextureResource& addGeneratedImage(const std::string& name, const AttachmentInfo& info);

    /// Makes an explicit dependency on another pass without any resource usage. This is useful for synchronizing passes that share
    /// resources not tracked by the render graph.
    RenderPass& addProxyPass(const std::string& name, QueueType queue = QueueType::Graphics);

    RenderPass& setProxyOutput(bool proxy) {
      proxyOutput = proxy;
      return *this;
    }
    [[nodiscard]] bool hasProxyOutput() const { return proxyOutput; }

    RenderPass& clearDependencies();

    RenderPass& setGraph(RenderGraph& g);
    [[nodiscard]] const Vec<RenderAttachment>& getColorAttachments() const;
    const RenderAttachment& getDepthStencilAttachment() const;

    void setupDependencies();
    bool validate() const;

    void setup(rhi::DescriptorLayout& layout);
    void prepare();
    void execute(rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 renderResolution);

    void shutdown();

    RenderPass& setName(const std::string& n);
    [[nodiscard]] std::string& getName();
    [[nodiscard]] const std::string& getName() const;

    [[nodiscard]] PassId getId() const;
    [[nodiscard]] QueueType getQueue() const;

    bool hasInterface() const;
    [[nodiscard]] RenderPassInterface* getInterface() const;
    RenderPass& setInterface(RenderPassInterface* i);
    RenderPass& setBuildCallback(PassExecuteCb&& cb);
    [[nodiscard]] PassExecuteCb& getBuildCallback();
    RenderPass& setGetClearDepthStencilCallback(std::function<bool(rhi::DepthClearValue*)> cb);
    [[nodiscard]] std::function<bool(rhi::DepthClearValue*)>& getGetClearDepthStencilCallback();
    RenderPass& setGetClearColorCallback(std::function<bool(unsigned, rhi::ColorClearValue*)> cb);
    [[nodiscard]] std::function<bool(unsigned, rhi::ColorClearValue*)>& getGetClearColorCallback();
    bool hasDebugUi() const;
    void debugUi();

    bool getClearColor(uint32_t attachmentIndex, rhi::ColorClearValue* value = nullptr) const;
    bool getClearDepthStencil(rhi::DepthClearValue* value = nullptr) const;

    [[nodiscard]] const Vec<RenderTextureResource*>& getColorOutputs() const;
    [[nodiscard]] const Vec<RenderTextureResource*>& getColorInputs() const;
    [[nodiscard]] const Vec<RenderTextureResource*>& getBlitOutputs() const;
    [[nodiscard]] const Vec<RenderTextureResource*>& getBlitInputs() const;
    [[nodiscard]] const Vec<RenderTextureResource*>& getHistoryInputs() const;
    [[nodiscard]] const Vec<RenderTextureResource*>& getStorageImageOutputs() const;
    [[nodiscard]] const Vec<RenderTextureResource*>& getStorageImageInputs() const;
    [[nodiscard]] const Vec<RenderBufferResource*>& getStorageOutputs() const;
    [[nodiscard]] const Vec<RenderBufferResource*>& getStorageInputs() const;
    [[nodiscard]] const Vec<RenderBufferResource*>& getTransferOutputs() const;
    [[nodiscard]] const Vec<RenderBufferResource*>& getMappedBuffers() const;
    [[nodiscard]] const Vec<RenderTextureResource*>& getGeneratedImages() const;
    [[nodiscard]] const Vec<RenderBufferResource*>& getGeneratedBuffers() const;
    [[nodiscard]] RenderTextureResource* getDepthStencilInput() const;
    [[nodiscard]] RenderTextureResource* getDepthStencilOutput() const;
    [[nodiscard]] const Vec<AccessedTextureResource>& getGenericTextureInputs() const;
    [[nodiscard]] const Vec<AccessedBufferResource>& getGenericBufferInputs() const;
    const std::unordered_set<PassId>& getProxyPasses() const;

    RenderPass& setIndex(size_t index);
    [[nodiscard]] size_t getIndex() const;

    void setDepthStencilLayout(rhi::ImageLayout layout);
    [[nodiscard]] rhi::ImageLayout getDepthStencilLayout() const;

    const PrePostBarriers& getBarriers() const;
    PhysResourceId getExtentSourceId() const;
    void setExtentSourceId(PhysResourceId id);

  private:
    RenderGraph* graph = nullptr;
    std::string name;
    PassId id;
    size_t index = ~0u;
    QueueType queue;

    RenderPassInterface* passInterface = nullptr;
    PassExecuteCb buildCb = nullptr;
    std::function<bool(rhi::DepthClearValue*)> getClearDepthStencilCb = nullptr;
    std::function<bool(unsigned, rhi::ColorClearValue*)> getClearColorCb = nullptr;

    Vec<RenderTextureResource*> colorOutputs;
    Vec<RenderTextureResource*> colorInputs;
    Vec<RenderTextureResource*> blitOutputs;
    Vec<RenderTextureResource*> blitInputs;
    Vec<RenderTextureResource*> historyInputs;
    Vec<RenderTextureResource*> storageImageOutputs;
    Vec<RenderTextureResource*> storageImageInputs;
    Vec<RenderBufferResource*> storageOutputs;
    Vec<RenderBufferResource*> storageInputs;
    Vec<RenderBufferResource*> transferOutputs;
    Vec<RenderBufferResource*> mappedBuffers;
    Vec<AccessedTextureResource> genericTexture;
    Vec<RenderTextureResource*> generatedImages;
    Vec<AccessedBufferResource> genericBuffers;
    Vec<RenderBufferResource*> generatedBuffers;
    RenderTextureResource* depthStencilInput = nullptr;
    RenderTextureResource* depthStencilOutput = nullptr;
    std::unordered_set<PassId> proxyPasses;

    rhi::ImageLayout depthStencilLayout = rhi::ImageLayout::Undefined;

    bool proxyOutput = false;

    PhysResourceId extentSourceId{};
    Requirements requirements;
    PrePostBarriers barriers;
    Vec<RenderAttachment> colorAttachments;
    RenderAttachment depthStencilAttachment;
    rhi::ImageLayout depthStencilAttachmentLayout = rhi::ImageLayout::Undefined;

    RenderBufferResource& addGenericBufferInput(const std::string& name, rhi::BufferUsage usage, uint32_t stride,
                                                Bitflag<rhi::PipelineStageFlags> stages, Bitflag<rhi::AccessFlags> access);
  };
} // namespace kt

#undef KT_PIPELINE_STAGES