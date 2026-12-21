#pragma once

#include "keptech/passes/data.hpp"
#include "keptech/passes/geometry.hpp"
#include "keptech/passes/lightCombine.hpp"
#include "keptech/passes/lights.hpp"
#include "keptech/passes/shadows.hpp"
#include "keptech/passes/ssao.hpp"

namespace kt {
  struct DefaultDeferredPasses {
    DataPass data{};
    GeometryPass geometry{};
    ShadowsPass shadows{};
    LightPass lights{};
    SsaoPass ssao{};
    LightCombinePass lightCombine{LightCombinePass::Mode::Basic};

    void addToGraph(RenderGraph& graph) {
      data.addToGraph(graph);
      geometry.addToGraph(graph);
      shadows.addToGraph(graph);
      lights.addToGraph(graph);
      ssao.addToGraph(graph);
      lightCombine.addToGraph(graph);
    }
  };
} // namespace kt