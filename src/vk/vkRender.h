#pragma once
#include "vkManager.h"
#include "threads/threadProfiler.h"

namespace salf::vk::detail {
    int drawFrame(VulkanContext& vulkanContext, thread::FrameData& frameData);
    int recordCommandBuffer(VulkanContext& vulkanContext);
}
