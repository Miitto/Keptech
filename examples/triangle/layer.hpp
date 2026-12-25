#pragma once

#include "keptech/core/layers/layer.hpp"
#include "keptech/core/window.hpp"
#include "keptech/graph/graph.hpp"
#include "keptech/rhi/rhi.hpp"
#include "pass.hpp"

class ExampleLayer : public kt::Layer {
public:
  ExampleLayer(kt::Window& window, kt::RenderGraph& builder, kt::rhi::RHI& rhi) : kt::Layer("Example Mesh Shader") {
    auto& pass = builder.addPass("Triangle");
    pass.setInterface(&trianglePass);

    builder.setBackbufferSource("color");
  }

  void onUpdate(kt::Timestep ts) final {}

  void onEvent(kt::Event& event, kt::Timestep ts) final {}

private:
  TrianglePass trianglePass{};
};