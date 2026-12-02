#pragma once

#include "keptech/graph/graph.hpp"
#include "keptech/graph/pass.hpp"
#include "keptech/graph/renderResources.hpp"
#include "keptech/std/vec.hpp"
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_uint2.hpp>

namespace kt {
  namespace rhi {
    class RHI;
    struct Members;
  } // namespace rhi

  class RenderGraphBuilder {
  public:
    RenderGraphBuilder(RenderGraph& g, bool isFirstBuild) : graph(&g), isFirstBuild(isFirstBuild) {}

    /// @brief Constructs the render graph.
    void build();

    /// Logs the current state of the render graph to the console. This includes the passes, resources, and their dependencies.
    /// Graph should be built before calling this function. Uses log level DEBUG.
    void log() const;

  private:
    RenderGraph* graph = nullptr;
    Vec<std::unordered_set<PassId>> passDependencies;
    Vec<ImageTransition> finalLayouts;
    Vec<ResourceInfo> physicalResourceInfos;
    Vec<bool> physicalImageHasHistory;
    std::unordered_map<PhysResourceId, Vec<std::string>> combinedPhysicalResourceNames;
    bool isFirstBuild = true;

#pragma region Internal building functions
    void clearBuildState();

    /// Validate the registered passes. Aborts if any pass has invalid inputs or outputs.
    void validatePasses() const;

    void traverseDependencies(const RenderPass& pass, Vec<RenderPass*>& passStack, size_t stackCount);
    void dependPassesRecursive(const RenderPass& self, Vec<RenderPass*>& passStack, const std::unordered_set<PassId>& writtenPasses,
                               size_t stackCount, bool noCheck, bool ignoreSelf);

    /// Returns true if the pass with id `dst` depends on the pass with id `src`, false otherwise.
    [[nodiscard]] bool dependsOnPass(PassId dst, PassId src);

    /// Populates `passStack` with the passes that are actually used in the render graph. Passes that are not used by any other pass or the
    /// backbuffer will be culled. This function must be called before `reorderPasses()`. Passes will **not** be reordered by this function.
    Vec<RenderPass*> cullPasses();

    /// Reorder the passes in `passOrder` based on their dependencies.
    /// After this function completes, the passes in `passOrder` can be run in the order they appear in the vector without violating any
    /// dependencies.
    void reorderPasses(Vec<RenderPass*> passOrder);

    /// Populates `physicalResourceInfos` with deduplicated resources based on the registered virtual resources. This function must be
    /// called before `buildRequirements()`.
    void deduplicateResources();

    /// Combines image resources that share a format and are not used at the same time into a single physical resource.
    void combineResources();

    /// Finds resources that can have their memory aliased.
    void aliasResources();

    /// Calculate what resources each pass needs to access and how they need to access them. This is used to build the barriers for each
    /// pass.
    void buildRequirements();

    /** Build the barriers for each pass based on the registered resources and their usage.
     *  @see buildRequirements()
     */
    void buildBarriers();

    void buildResources();

    void buildDescriptors();

    void bakePasses();

    ResourceInfo getResourceInfo(RenderTextureResource& resource) const;
    ResourceInfo getResourceInfo(RenderBufferResource& resource) const;
#pragma endregion
  };
} // namespace kt