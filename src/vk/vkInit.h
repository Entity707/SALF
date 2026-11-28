#pragma once
#include <vulkan/vulkan_core.h>

#include "vkManager.h"
#include "SDL3/SDL_video.h"

namespace salf::vk::detail {

    int deviceInitialization(VulkanContext &vulkanContext);

    int createSwapchain(VulkanContext &vulkanContext);

    int getQueues(VulkanContext &vulkanContext);

    int createRenderPass(VulkanContext &vulkanContext, SwapchainContext &swapchainContext);

    int createGraphicsPipeline(VulkanContext &vulkanContext, SwapchainContext &swapchainContext);

    int createCommandPool(VulkanContext &vulkanContext, SwapchainContext &swapchainContext);

    int createFrameData(VulkanContext &vulkanContext, SwapchainContext &swapchainContext);

    int createSwapchainImageData(VulkanContext &vulkanContext, SwapchainContext &swapchainContext);

    int recordCommandBuffer(VulkanContext &vulkanContext, SwapchainContext &swapchainContext);
}
