#pragma once
#include <vulkan/vulkan_core.h>

#include "vkManager.h"
#include "SDL3/SDL_video.h"

namespace salf::vk::detail {
    int deviceInit(VulkanContext &vulkanContext);
    int createSwapchain(VulkanContext &vulkanContext);
    int getQueues(VulkanContext &vulkanContext);
    int createPipelines(VulkanContext &vulkanContext);
    int createFrameData(VulkanContext &vulkanContext);
    int createSwapchainImageData(VulkanContext &vulkanContext);
}
