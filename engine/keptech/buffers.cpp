#include "buffers.hpp"
#include "keptech/core/kt-logger.hpp"
#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/descriptorInfo.hpp"
#include "keptech/rhi/rhi.hpp"
#include "keptech/rhi/rhi_impl.hpp"


namespace kt {
  Buffers Buffers::instance;
  rhi::DescriptorLayout Buffers::layout;

  template <typename T> using R = ::kt::Result<Buffers::SB<T>, rhi::BufferCreateError>;

  namespace {
    template <typename T> R<T> reallocBuffer(SubdivBuffer<T>& buffer, size_t newSize, const char* name) {
      if (buffer->size() == 0) {
        auto newBufferRes = rhi::Buffer::create(
            {newSize * sizeof(T), rhi::BufferUsage::Storage, rhi::BufferType::Default, name, rhi::BufferCreateFlags::EngineBuffer});
        KT_ASSERT(newBufferRes, "Failed to create buffer {}: {}", name, newBufferRes.error());
        buffer = SubdivBuffer<T>(std::move(newBufferRes.value()), 0);
      }
      auto result = buffer->reallocate(newSize * sizeof(T));
      if (!result) {
        return result.error();
      }
      R<T> oldBuffer = std::move(buffer);
      buffer = SubdivBuffer<T>(std::move(result.value()), 0);
      return oldBuffer;
    }

    void ensureDescriptor(rhi::DescriptorSet& set) {
      Buffers::ensureDescriptorLayout();
      if (!set) {
        KT_DEBUG("Allocating descriptor set for engine buffers");
        auto& rhi = rhi::RHI::get();
        set = rhi.allocateDescriptorSet(Buffers::getLayout());
      }
    }

    template <typename T>
    R<T> reallocAndWriteDescriptor(SubdivBuffer<T>& buffer, size_t newSize, rhi::DescriptorSet& set, uint32_t binding, const char* name) {
      auto result = reallocBuffer(buffer, newSize, name);
      if (!result) {
        return result.error();
      }
      KT_ASSERT(buffer->isValid(), "Buffer {} is invalid after reallocation", name);
      ensureDescriptor(set);
      auto& layout = Buffers::getLayout();
      set.write(layout, binding, 0, rhi::DescriptorWriteBufferType::Storage, buffer, 0, newSize * sizeof(T), sizeof(T));
      return result;
    }
  } // namespace

  void Buffers::ensureDescriptorLayout() {
    if (!layout) {
      KT_DEBUG("Creating descriptor layout for engine buffers");
      auto& rhi = rhi::RHI::get();
      std::array<kt::rhi::DescriptorInfo, 8> descriptorInfos = {{
          {rhi::DescriptorType::StorageBuffer, 0, 1},
          {rhi::DescriptorType::StorageBuffer, 1, 1},
          {rhi::DescriptorType::StorageBuffer, 2, 1},
          {rhi::DescriptorType::StorageBuffer, 3, 1},
          {rhi::DescriptorType::StorageBuffer, 4, 1},
          {rhi::DescriptorType::StorageBuffer, 5, 1},
          {rhi::DescriptorType::StorageBuffer, 6, 1},
          {rhi::DescriptorType::StorageBuffer, 7, 1},
      }};
      layout = rhi.createDescriptorLayout(descriptorInfos);
    }
  }

  void Buffers::init() {
    ensureDescriptorLayout();
    auto& rhi = rhi::RHI::get();
    descriptor = rhi.allocateDescriptorSet(layout);

    reallocatePositions(1000);
    reallocateVertexAttribs(1000);
    reallocateIndices(1000);
    reallocateMeshlets(1000);
    reallocateMeshletVertices(1000);
    reallocateMeshletTriangles(1000);
    reallocateSubmeshes(1000);
    reallocateMaterials(100);

    rhi.oneshotCopy([&](rhi::CommandBuffer& cmd) -> rhi::SubmittedResources {
      auto stagingRes =
          rhi::Buffer::create({sizeof(GpuMaterial), rhi::BufferUsage::TransferSrc, rhi::BufferType::Staging, "KT Material Staging"});
      KT_ASSERT(stagingRes, "Failed to create staging buffer for materials: {}", stagingRes.error());
      auto stagingBuffer = std::move(stagingRes.value());

      GpuMaterial defaultMaterial{};

      memcpy(stagingBuffer.mapping(), &defaultMaterial, sizeof(GpuMaterial));

      cmd.copyBufferRegion(materials, stagingBuffer, 0, 0, sizeof(GpuMaterial));

      Vec<rhi::Buffer> buffersToCopy;
      buffersToCopy.push_back(std::move(stagingBuffer));
      return rhi::SubmittedResources{std::move(buffersToCopy)};
    });
  }

  R<glm::vec3> Buffers::reallocatePositions(size_t newSize) {
    KT_TRACE("Reallocating positions buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(positions, newSize, descriptor, 0, "KT Vertex Positions");
  }

  R<VertexAttribs> Buffers::reallocateVertexAttribs(size_t newSize) {
    KT_TRACE("Reallocating vertex attribs buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(vertexAttribs, newSize, descriptor, 1, "KT Vertex Attributes");
  }

  R<uint32_t> Buffers::reallocateIndices(size_t newSize) {
    KT_TRACE("Reallocating indices buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(indices, newSize, descriptor, 2, "KT Indices");
  }

  R<Meshlet> Buffers::reallocateMeshlets(size_t newSize) {
    KT_TRACE("Reallocating meshlets buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(meshlets, newSize, descriptor, 3, "KT Meshlets");
  }

  R<uint32_t> Buffers::reallocateMeshletVertices(size_t newSize) {
    KT_TRACE("Reallocating meshlet vertices buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(meshletVertices, newSize, descriptor, 4, "KT Meshlet Vertices");
  }

  R<uint32_t> Buffers::reallocateMeshletTriangles(size_t newSize) {
    KT_TRACE("Reallocating meshlet triangles buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(meshletTriangles, newSize, descriptor, 5, "KT Meshlet Triangles");
  }

  R<GpuSubmesh> Buffers::reallocateSubmeshes(size_t newSize) {
    KT_TRACE("Reallocating submeshes buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(submeshes, newSize, descriptor, 6, "KT Submeshes");
  }

  R<GpuMaterial> Buffers::reallocateMaterials(size_t newSize) {
    KT_TRACE("Reallocating materials buffer to {} elements", newSize);
    return reallocAndWriteDescriptor(materials, newSize, descriptor, 7, "KT Materials");
  }

} // namespace kt