#include "pass.hpp"

#include "graph.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "passInterface.hpp"
#include <algorithm>

#ifdef KT_VULKAN
#include <volk.h>
#endif

namespace kt {
  using namespace rhi;

#define LOG(...) KT_TRACE(__VA_ARGS__) // NOLINT

  void RenderPass::setup(rhi::DescriptorLayout& layout, bool isFirstBuild) {
    if (passInterface)
      passInterface->setup(*graph, layout, isFirstBuild);
  }

  void RenderPass::prepare() {
    if (passInterface)
      passInterface->prepare(*graph);
  }

  const PrePostBarriers& RenderPass::getBarriers() const { return barriers; }
  PhysResourceId RenderPass::getExtentSourceId() const { return extentSourceId; }
  void RenderPass::setExtentSourceId(PhysResourceId i) { extentSourceId = i; }

  void RenderPass::execute(rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    if (passInterface)
      passInterface->execute(*graph, cmd, set, framebufferSize);
    else if (buildCb)
      buildCb(*graph, cmd, set, framebufferSize);
  }

  void RenderPass::shutdown() {
    if (passInterface)
      passInterface->shutdown(*graph);
  }

  RenderTextureResource& RenderPass::addHistoryInput(const std::string& n) {
    LOG("Adding history input '{}' to pass '{}'", name, this->name);
    auto& res = graph->getTextureResource(n);
    res.addImageUsage(ImageUsage::Sampled);
    historyInputs.push_back(&res);
    return res;
  }

  RenderBufferResource& RenderPass::addGenericBufferInput(const std::string& n, BufferUsage usage, uint32_t stride
#ifdef KT_VULKAN
                                                          ,
                                                          VkPipelineStageFlags2 stages, VkAccessFlags2 access
#endif
  ) {
    LOG("Adding generic buffer input '{}' to pass '{}'", name, this->name);
    auto& res = graph->getBufferResource(n);

    res.addBufferUsage(usage).addQueue(queue).readInPass(id);

    KT_ASSERT(res.getBufferUsage().intersect(rhi::BufferUsage::Uniform | rhi::BufferUsage::Storage).bitCount() != 2,
              "Generic buffer input '{}' must be either a uniform or storage buffer", res.getName());

    // Check if we already use this buffer. The same buffer may be used as multiple types of inputs in the same pass.
    auto it = std::ranges::find_if(genericBuffers, [&](const AccessedBufferResource& b) { return b.buffer->getId() == res.getId(); });
    if (it != genericBuffers.end()) {
#ifdef KT_VULKAN
      it->stages |= stages;
      it->access |= access;
#endif
      KT_ASSERT(it->stride == stride || it->stride == 0,
                "Generic buffer input '{}' has a different stride than previously added. Previous: {}, New: {}", res.getName(), it->stride,
                stride);
      it->stride = stride;
      return res;
    }
    AccessedBufferResource acc{.buffer = &res, .stride = stride};
    acc.layout = rhi::ImageLayout::General;
#ifdef KT_VULKAN
    acc.access = access;
    acc.stages = stages;
#endif

    genericBuffers.push_back(acc);

    return res;
  }

  RenderBufferResource& RenderPass::addVertexBufferInput(const std::string& n) {
    LOG("Adding vertex buffer input '{}' to pass '{}'", name, this->name);
    return addGenericBufferInput(n, rhi::BufferUsage::Vertex, 0
#ifdef KT_VULKAN
                                 ,
                                 VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT
#endif
    );
  }

  RenderBufferResource& RenderPass::addIndexBufferInput(const std::string& n) {
    LOG("Adding index buffer input '{}' to pass '{}'", name, this->name);
    return addGenericBufferInput(n, rhi::BufferUsage::Index, 0
#ifdef KT_VULKAN
                                 ,
                                 VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, VK_ACCESS_INDEX_READ_BIT
#endif
    );
  }

  RenderBufferResource& RenderPass::addIndirectBufferInput(const std::string& n) {
    LOG("Adding indirect buffer input '{}' to pass '{}'", name, this->name);
    return addGenericBufferInput(n, rhi::BufferUsage::Indirect, 0
#ifdef KT_VULKAN
                                 ,
                                 VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT, VK_ACCESS_INDIRECT_COMMAND_READ_BIT
#endif
    );
  }

  RenderPass& RenderPass::clearDependencies() {
    colorOutputs.clear();
    resolveOutputs.clear();
    colorInputs.clear();
    historyInputs.clear();
    attachmentInputs.clear();
    storageImageOutputs.clear();
    storageImageInputs.clear();
    storageOutputs.clear();
    storageInputs.clear();
    transferOutputs.clear();
    mappedBuffers.clear();
    genericTexture.clear();
    genericBuffers.clear();
    depthStencilInput = nullptr;
    depthStencilOutput = nullptr;
    proxyPasses.clear();
    return *this;
  }

  void RenderPass::setupDependencies() {
    if (passInterface) {

      clearDependencies();

      passInterface->setupDependencies(*this, *graph);
    }
  }

  bool RenderPass::validate() const {
    if (passInterface)
      return passInterface->validate(*this, *graph);
    return true;
  }

  RenderPass& RenderPass::setName(const std::string& n) {
    name = n;
    return *this;
  }

  RenderBufferResource& RenderPass::addMappedBuffer(const std::string& n, size_t size) {
    LOG("Adding mapped buffer input '{}' to pass '{}'", name, this->name);
    auto& res = graph->getBufferResource(n);

    res.setBufferInfo({.size = size, .type = BufferType::GpuMapped}).writtenInPass(id);

    mappedBuffers.push_back(&res);

    return res;
  }

  RenderBufferResource& RenderPass::addStagingBuffer(const std::string& n, size_t size) {
    LOG("Adding staging buffer input '{}' to pass '{}'", name, this->name);
    auto& res = graph->getBufferResource(n);

    res.setBufferInfo({.size = size, .type = BufferType::Staging}).addBufferUsage(rhi::BufferUsage::TransferSrc).writtenInPass(id);

    mappedBuffers.push_back(&res);

    return res;
  }

  [[nodiscard]] std::string& RenderPass::getName() { return name; }
  [[nodiscard]] const std::string& RenderPass::getName() const { return name; }
  [[nodiscard]] PassId RenderPass::getId() const { return id; }
  [[nodiscard]] QueueType RenderPass::getQueue() const { return queue; }
  bool RenderPass::hasInterface() const { return passInterface != nullptr; }
  [[nodiscard]] RenderPassInterface* RenderPass::getInterface() const { return passInterface; }
  RenderPass& RenderPass::setInterface(RenderPassInterface* i) {
    passInterface = i;
    return *this;
  }
  RenderPass& RenderPass::setBuildCallback(PassExecuteCb&& cb) {
    this->buildCb = std::move(cb);
    return *this;
  }
  [[nodiscard]] PassExecuteCb& RenderPass::getBuildCallback() { return buildCb; }
  RenderPass& RenderPass::setGetClearDepthStencilCallback(std::function<bool(DepthClearValue*)> cb) {
    this->getClearDepthStencilCb = std::move(cb);
    return *this;
  }
  [[nodiscard]] std::function<bool(DepthClearValue*)>& RenderPass::getGetClearDepthStencilCallback() { return getClearDepthStencilCb; }
  RenderPass& RenderPass::setGetClearColorCallback(std::function<bool(unsigned, ColorClearValue*)> cb) {
    this->getClearColorCb = std::move(cb);
    return *this;
  }
  [[nodiscard]] std::function<bool(unsigned, ColorClearValue*)>& RenderPass::getGetClearColorCallback() { return getClearColorCb; }

  bool RenderPass::getClearColor(uint32_t attachmentIndex, ColorClearValue* value) const {
    if (passInterface)
      return passInterface->getClearColor(attachmentIndex, value);
    else if (getClearColorCb)
      return getClearColorCb(attachmentIndex, value);

    return false;
  }
  bool RenderPass::getClearDepthStencil(DepthClearValue* value) const {
    if (passInterface)
      return passInterface->getClearDepthStencil(value);
    else if (getClearDepthStencilCb)
      return getClearDepthStencilCb(value);

    return false;
  }
  [[nodiscard]] const Vec<RenderTextureResource*>& RenderPass::getColorOutputs() const { return colorOutputs; }
  [[nodiscard]] const Vec<RenderTextureResource*>& RenderPass::getColorInputs() const { return colorInputs; }
  [[nodiscard]] const Vec<RenderTextureResource*>& RenderPass::getHistoryInputs() const { return historyInputs; }
  [[nodiscard]] const Vec<RenderTextureResource*>& RenderPass::getStorageImageOutputs() const { return storageImageOutputs; }
  [[nodiscard]] const Vec<RenderTextureResource*>& RenderPass::getStorageImageInputs() const { return storageImageInputs; }
  [[nodiscard]] const Vec<RenderBufferResource*>& RenderPass::getStorageOutputs() const { return storageOutputs; }
  [[nodiscard]] const Vec<RenderBufferResource*>& RenderPass::getStorageInputs() const { return storageInputs; }
  [[nodiscard]] const Vec<RenderBufferResource*>& RenderPass::getTransferOutputs() const { return transferOutputs; }
  const Vec<RenderBufferResource*>& RenderPass::getMappedBuffers() const { return mappedBuffers; }
  [[nodiscard]] RenderTextureResource* RenderPass::getDepthStencilInput() const { return depthStencilInput; }
  [[nodiscard]] RenderTextureResource* RenderPass::getDepthStencilOutput() const { return depthStencilOutput; }
  [[nodiscard]] const Vec<AccessedTextureResource>& RenderPass::getGenericTextureInputs() const { return genericTexture; }
  [[nodiscard]] const Vec<AccessedBufferResource>& RenderPass::getGenericBufferInputs() const { return genericBuffers; }
  const std::unordered_set<PassId>& RenderPass::getProxyPasses() const { return proxyPasses; }

  RenderPass& RenderPass::setIndex(size_t idx) {
    this->index = idx;
    return *this;
  }
  [[nodiscard]] size_t RenderPass::getIndex() const { return index; }
  void RenderPass::setDepthStencilLayout(ImageLayout layout) { depthStencilLayout = layout; }
  [[nodiscard]] ImageLayout RenderPass::getDepthStencilLayout() const { return depthStencilLayout; }

  RenderBufferResource& RenderPass::addUniformInput(const std::string& n
#ifdef KT_VULKAN
                                                    ,
                                                    VkPipelineStageFlags2 stages
#endif
  ) {
    KT_ASSERT(queue != QueueType::Cpu, "Uniform buffer inputs can only be used in graphics or compute passes");
    LOG("Adding uniform buffer input '{}' to pass '{}'", name, this->name);
#ifdef KT_VULKAN
    if (stages == 0) {
      if (COMPUTE_QUEUES.has(queue)) {
        stages = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
      } else {
        stages = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
      }
    }
    return addGenericBufferInput(n, rhi::BufferUsage::Uniform, 0, stages, VK_ACCESS_UNIFORM_READ_BIT);
#else
    return addGenericBufferInput(n, rhi::BufferUsage::Uniform, 0);
#endif
  } // namespace kt::rhi

  RenderBufferResource& RenderPass::addStorageReadOnlyInput(const std::string& n, uint32_t stride
#ifdef KT_VULKAN
                                                            ,
                                                            VkPipelineStageFlags2 stages
#endif
  ) {
    KT_ASSERT(queue != QueueType::Cpu, "Storage buffer inputs can only be used in graphics or compute passes");
    LOG("Adding storage buffer input '{}' to pass '{}'", name, this->name);
#ifdef KT_VULKAN
    if (stages == 0) {
      if (COMPUTE_QUEUES.has(queue)) {
        stages = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
      } else {
        stages = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
      }
    }
    return addGenericBufferInput(n, rhi::BufferUsage::Storage, stride, stages, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
#else
    return addGenericBufferInput(n, rhi::BufferUsage::Storage, stride);
#endif
  }

  RenderBufferResource& RenderPass::addStorageOutput(const std::string& n, const BufferInfo& info, const std::string& input) {
    LOG("Adding storage buffer output '{}' to pass '{}' from '{}'", name, this->name, input.empty() ? "nothing" : input.c_str());
    auto& res = graph->getBufferResource(n);
    res.setBufferInfo(info).addBufferUsage(rhi::BufferUsage::Storage).addQueue(queue).writtenInPass(id);
    storageOutputs.push_back(&res);

    if (!input.empty()) {
      auto& inputRes = graph->getBufferResource(input);
      inputRes.addBufferUsage(rhi::BufferUsage::Storage).addQueue(queue).readInPass(id);
      storageInputs.push_back(&inputRes);
    } else {
      storageInputs.push_back(nullptr);
    }

    return res;
  }

  RenderBufferResource& RenderPass::addTransferOutput(const std::string& n, const BufferInfo& info) {
    LOG("Adding transfer buffer output '{}' to pass '{}'", name, this->name);
    auto& res = graph->getBufferResource(n);
    res.setBufferInfo(info).addBufferUsage(rhi::BufferUsage::TransferDst).addQueue(queue).writtenInPass(id);
    transferOutputs.push_back(&res);
    return res;
  }

  RenderTextureResource& RenderPass::addTextureInput(const std::string& n
#ifdef KT_VULKAN
                                                     ,
                                                     VkPipelineStageFlags2 stages
#endif
  ) {
    KT_ASSERT(queue != QueueType::Cpu, "Texture inputs can only be used in graphics or compute passes");
    LOG("Adding texture input '{}' to pass '{}'", name, this->name);
    auto& res = graph->getTextureResource(n);
    res.addImageUsage(rhi::ImageUsage::Sampled).addQueue(queue).readInPass(id);

    auto it = std::ranges::find_if(genericTexture, [&](const AccessedTextureResource& acc) { return acc.texture == &res; });

    if (it != genericTexture.end()) {
      return *it->texture;
    }

    AccessedTextureResource acc{.texture = &res};
    acc.layout = rhi::ImageLayout::ShaderReadOnly;
#ifdef KT_VULKAN
    acc.access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;

    if (stages != 0) {
      acc.stages = stages;
    } else {
      if (COMPUTE_QUEUES.has(queue)) {
        acc.stages = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
      } else {
        acc.stages = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
      }
    }
#endif

    genericTexture.push_back(acc);

    return res;
  }

  RenderTextureResource& RenderPass::addColorOutput(const std::string& n, const AttachmentInfo& info, const std::string& input) {
    KT_ASSERT(queue == QueueType::Graphics, "Color outputs can only be used in graphics passes");
    LOG("Adding color output '{}' to pass '{}' from '{}'", name, this->name, input.empty() ? "nothing" : input.c_str());
    auto& res = graph->getTextureResource(n);
    res.setAttachmentInfo(info).addImageUsage(rhi::ImageUsage::RenderTarget).addQueue(queue).writtenInPass(id);

    if (info.mipLevels > 1)
      res.addImageUsage(rhi::ImageUsage::TransferDst).addImageUsage(rhi::ImageUsage::TransferSrc);

    colorOutputs.push_back(&res);

    if (!input.empty()) {
      auto& inputRes = graph->getTextureResource(input);
      inputRes.addImageUsage(rhi::ImageUsage::RenderTarget).addQueue(queue).readInPass(id);
      colorInputs.push_back(&inputRes);
    } else {
      colorInputs.push_back(nullptr);
    }

    return res;
  }

  RenderTextureResource& RenderPass::addStorageImageOutput(const std::string& n, const AttachmentInfo& info, const std::string& input) {
    LOG("Adding storage image output '{}' to pass '{}' from '{}'", name, this->name, input.empty() ? "nothing" : input.c_str());
    auto& res = graph->getTextureResource(n);
    res.setAttachmentInfo(info).addImageUsage(rhi::ImageUsage::Storage).addQueue(queue).writtenInPass(id);

    if (info.mipLevels > 1)
      res.addImageUsage(rhi::ImageUsage::TransferDst).addImageUsage(rhi::ImageUsage::TransferSrc);

    storageImageOutputs.push_back(&res);

    if (!input.empty()) {
      auto& inputRes = graph->getTextureResource(input);
      inputRes.addImageUsage(rhi::ImageUsage::Storage).addQueue(queue).readInPass(id);
      storageImageInputs.push_back(&inputRes);
    } else {
      storageImageInputs.push_back(nullptr);
    }

    return res;
  }

  RenderTextureResource& RenderPass::setDepthStencilInput(const std::string& n) {
    KT_ASSERT(queue == QueueType::Graphics, "Depth-stencil inputs can only be used in graphics passes");
    LOG("Setting depth-stencil input '{}' for pass '{}'", name, this->name);
    auto& res = graph->getTextureResource(n);
    res.addImageUsage(rhi::ImageUsage::DepthStencil).addImageUsage(rhi::ImageUsage::Sampled).addQueue(queue).readInPass(id);
    depthStencilInput = &res;
    return res;
  }

  RenderTextureResource& RenderPass::setDepthStencilOutput(const std::string& n, const AttachmentInfo& info) {
    KT_ASSERT(queue == QueueType::Graphics, "Depth-stencil outputs can only be used in graphics passes");
    LOG("Setting depth-stencil output '{}' for pass '{}'", name, this->name);
    auto& res = graph->getTextureResource(n);
    res.setAttachmentInfo(info).addImageUsage(rhi::ImageUsage::DepthStencil).addQueue(queue).writtenInPass(id);
    depthStencilOutput = &res;
    return res;
  }

  RenderPass& RenderPass::addProxyPass(const std::string& n, QueueType q) {
    LOG("Adding proxy pass '{}' to pass '{}'", n, this->name);
    auto* proxyPass = graph->findPass(n);

    if (!proxyPass) {
      KT_TRACE("Proxy pass '{}' not found, creating a new one", n);
      proxyPass = &graph->addPass(n, q);
    }

    proxyPasses.insert(proxyPass->getId());
    return *proxyPass;
  }

} // namespace kt