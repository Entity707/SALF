#pragma once
#include "vkManager.h"

namespace salf::vk::detail {
    int drawFrame(VulkanContext& vulkanContext);
    int recordCommandBuffer(VulkanContext& vulkanContext);
}
