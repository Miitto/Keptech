#pragma once

#include "keptech/rhi/cmdBuf.hpp"
#include "keptech/rhi/rhi.hpp"
#include "keptech/std/vec.hpp"

namespace kt::rhi {
  template <typename F>
    requires(std::is_invocable_v<F, CommandBuffer&> && std::is_same_v<std::invoke_result_t<F, CommandBuffer&>, SubmittedResources>)
  CopyWaitValue RhiBase::oneshotCopy(this RHI& self, const F& copyFunc) {
    CommandBuffer cmdBuf = self.allocateCopyCommandBuffers(1).front();

    SubmittedResources resources = [&]() {
      auto evt = cmdBuf.scopedEvent("Oneshot Copy", glm::u8vec3(255, 200, 200));
      return copyFunc(cmdBuf);
    }();
    cmdBuf.end();

    self.m.queues.copy->ExecuteCommandLists(1, cmdBuf);

    uint64_t fenceValue = self.m.copyFence.signal(self.m.queues.copy);

    self.m.ongoingCopies.push_back({{cmdBuf.dxGetAlloc(), cmdBuf.dxGetCmd(), fenceValue}, std::move(resources)});

    return fenceValue;
  }
} // namespace kt::rhi