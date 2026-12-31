#pragma once
#include <vulkan/vulkan_core.h>

#include "vkManager.h"
#include "SDL3/SDL_video.h"

namespace salf::vk::detail {
    int deviceInit(VulkanContext & vulkanContext);
    int createSwapchain(VulkanContext & vulkanContext);
    int getQueues(VulkanContext & vulkanContext);
    int createPipelines(VulkanContext & vulkanContext);
    int createFrameData(VulkanContext & vulkanContext);
    int createSwapchainImageData(VulkanContext & vulkanContext);
    int createElement2DDescriptors(VulkanContext& vulkanContext, VkImageView atlasView);
    int createElement2DBuffers(VulkanContext & vulkanContext);
    int createAtlas(VulkanContext & vulkanContext);

    AllocatedBuffer createMappedBuffer(VmaAllocator allocator, VkDeviceSize size, VkBufferUsageFlags usage);
}
