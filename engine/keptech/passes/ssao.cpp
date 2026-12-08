#include "ssao.hpp"

#include "graph/graph.hpp"
#include "keptech/core/profile.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/imageFormat.hpp"
#include "keptech/rhi/pipelineBuilder.hpp"
#include "keptech/rhi/rhi.hpp"
#include "keptech/rhi/rhi_impl.hpp"
#include "shaders/keptech/ssao.h"
#include "shaders/keptech/ssaoBlur.h"
#include <random>

namespace kt {

  static constexpr size_t SSAO_KERNEL_SIZE = 64;

  void SsaoNoisyPass::setupDependencies(RenderPass& self, RenderGraph&) {

    self.addUniformInput("kt::camera", rhi::PipelineStageFlags::ComputeShader);
    self.addUniformInput("kt::ssaoKernel", rhi::PipelineStageFlags::ComputeShader);
    self.addTextureInput("kt::normal");
    self.addTextureInput("kt::depth");
    self.addTextureInput("kt::ssaoNoise");
    self.addStorageImageOutput("kt::ssaoNoisy", {.format = rhi::ImageFormat::R8_UNORM});

    self.addGeneratedBuffer("kt::ssaoKernel", {.size = sizeof(glm::vec4) * SSAO_KERNEL_SIZE});
    self.addGeneratedImage("kt::ssaoNoise", {
                                                .sizeType = AttachmentSize::Absolute,
                                                .size = glm::uvec3(4, 4, 1),
                                                .format = rhi::ImageFormat::R16G16_FLOAT,
                                            });
  }

  void SsaoNoisyPass::setup(RenderGraph& graph, const rhi::DescriptorLayout&, bool isFirstBuild) {
    if (isFirstBuild) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::ssao).setName("SSAO");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }

    std::uniform_real_distribution<float> randomFloats(0.0f, 1.0f); // random floats between [0.0, 1.0]
    std::default_random_engine generator{0};                        // NOLINT, predictable is good.
    std::vector<glm::vec3> ssaoKernel;
    for (unsigned int i = 0; i < 64; ++i) {
      glm::vec3 sample(randomFloats(generator) * 2.0f - 1.0f, randomFloats(generator) * 2.0f - 1.0f, randomFloats(generator));
      sample = glm::normalize(sample);
      sample *= randomFloats(generator);
      float scale = (float)i / 64.0f;
      scale = std::lerp(0.1f, 1.0f, scale * scale);
      sample *= scale;
      ssaoKernel.push_back(sample);
      ssaoKernel.push_back(sample);
    }

    std::vector<glm::vec2> ssaoNoise;
    for (unsigned int i = 0; i < 16; i++) {
      glm::vec2 noise(randomFloats(generator) * 2.0f - 1.0f, randomFloats(generator) * 2.0f - 1.0f);
      ssaoNoise.push_back(noise);
    }

    auto& kernelBuffer = graph.getBuffer(graph.getBufferIndex("kt::ssaoKernel"));
    auto& noiseImage = graph.getImage(graph.getImageIndex("kt::ssaoNoise"));
    size_t noiseSize = sizeof(glm::vec2) * ssaoNoise.size();

    auto stagingRes = kt::rhi::Buffer::create({
        sizeof(glm::vec4) * SSAO_KERNEL_SIZE + noiseSize,
        kt::rhi::BufferUsage::TransferSrc,
        kt::rhi::BufferType::Staging,
        "SSAO Kernel Staging Buffer",
    });

    KT_REQUIRE(stagingRes, "Failed to create SSAO kernel staging buffer: {}", stagingRes.error());

    auto& stagingBuffer = stagingRes.value();
    std::memcpy(stagingBuffer.mapping(), ssaoKernel.data(), sizeof(glm::vec4) * SSAO_KERNEL_SIZE);
    std::memcpy(stagingBuffer.mapping(sizeof(glm::vec4) * SSAO_KERNEL_SIZE), ssaoNoise.data(), noiseSize);

    auto waitValue = rhi::RHI::get().oneshotCopy([&](rhi::CommandBuffer& cmd) -> rhi::SubmittedResources {
      cmd.copyBufferRegion(kernelBuffer, stagingBuffer, 0, 0, sizeof(glm::vec4) * SSAO_KERNEL_SIZE);
      cmd.copyBufferToImage(stagingBuffer, noiseImage, 4, 4, 0, 0, sizeof(glm::vec4) * SSAO_KERNEL_SIZE);

      Vec<rhi::Buffer> buffersToDrop;
      buffersToDrop.push_back(std::move(stagingBuffer));
      return {std::move(buffersToDrop)};
    });

    graph.waitFor(waitValue);
  }

  void SsaoNoisyPass::debugUi(RenderGraph&) {
    ImGui::Text("SSAO Noisy Pass");
    ImGui::SliderFloat("Power", &power, 0.1f, 10.f);
    ImGui::SliderFloat("Radius", &radius, 0.1f, 1.0f);
  }

  void SsaoNoisyPass::execute(RenderGraph&, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    cmd.bindComputePipeline(pipeline);
    cmd.bindComputeDescriptorSet(set);

    struct PushConstants {
      glm::uvec2 resolution;
      float power;
      float radius;
    } pushConstants{.resolution = framebufferSize, .power = power, .radius = radius};

    cmd.writeComputePushConstants(pushConstants);
    cmd.dispatch((framebufferSize.x + 31) / 32, (framebufferSize.y + 31) / 32, 1);
  }

  void SsaoNoisyPass::addToGraph(RenderGraph& graph, bool asyncCompute) {
    auto& pass = graph.addPass("kt::ssao", asyncCompute ? QueueType::AsyncCompute : QueueType::Compute);
    pass.setInterface(this);
  }

  void SsaoBlurPass::setupDependencies(RenderPass& self, RenderGraph&) {

    self.addTextureInput("kt::ssaoNoisy");
    self.addStorageImageOutput("kt::ssao", {
                                               .size = {0.5f, 0.5f, 1.f},
                                               .format = rhi::ImageFormat::R8_UNORM,
                                           });
  }

  void SsaoBlurPass::setup(RenderGraph&, const rhi::DescriptorLayout&, bool isFirstBuild) {
    if (isFirstBuild) {
      kt::rhi::PipelineBuilder pipelineBuilder{};
      pipelineBuilder.setShader(::shaders::kt::ssaoBlur).setName("SSAO Blur");

      auto pipeline_res = pipelineBuilder.build();
      if (!pipeline_res.has_value()) {
        KT_ABORT("Failed to create graphics pipeline: {}", pipeline_res.error());
      }
      pipeline = pipeline_res.value();
    }
  }

  void SsaoBlurPass::execute(RenderGraph&, rhi::CommandBuffer& cmd, const rhi::DescriptorSet& set, glm::uvec2 framebufferSize) {
    KT_PROFILE_FUNCTION

    struct PushConstants {
      glm::vec2 texelSize;
      glm::uvec2 resolution;
    } pushConstants{.texelSize = 1.f / glm::vec2(framebufferSize), .resolution = framebufferSize};

    cmd.bindComputePipeline(pipeline);
    cmd.bindComputeDescriptorSet(set);
    cmd.writeComputePushConstants(pushConstants);
    cmd.dispatch((framebufferSize.x + 7) / 8, (framebufferSize.y + 7) / 8, 1);
  }

  void SsaoBlurPass::addToGraph(RenderGraph& graph, bool asyncCompute) {
    auto& pass = graph.addPass("kt::ssaoBlur", asyncCompute ? QueueType::AsyncCompute : QueueType::Compute);
    pass.setInterface(this);
  }

  void SsaoPass::addToGraph(RenderGraph& graph, bool asyncCompute) {
    noisyPass.addToGraph(graph, asyncCompute);
    blurPass.addToGraph(graph, asyncCompute);
  }
} // namespace kt