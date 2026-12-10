#include "vkManager.h"

#include <iostream>

#include "vkCleanup.h"
#include "vkInit.h"
#include "vkRender.h"
#include "../util/log.h"
#include "quill/Logger.h"

int VkManager::init() {
    vulkanContext = new salf::vk::detail::VulkanContext();
    if (0 != salf::vk::detail::deviceInit(*vulkanContext)) {
        vkInitFailed("device init failed");
        return -1;
    }
    if (0 != salf::vk::detail::createSwapchain(*vulkanContext)) {
        vkInitFailed("create swapchain failed");
        return -1;
    }
    if (0 != salf::vk::detail::getQueues(*vulkanContext)) {
        vkInitFailed("get queues failed");
        return -1;
    }
    if (0 != salf::vk::detail::createPipelines(*vulkanContext)) {
        vkInitFailed("create graphics pipeline failed");
        return -1;

    }
    if (0 != salf::vk::detail::createFrameData(*vulkanContext)) {
        vkInitFailed("create frame data failed");
        return -1;
    }
    if (0 != salf::vk::detail::createSwapchainImageData(*vulkanContext)) {
        vkInitFailed("create swapchain image failed");
        return -1;
    }

    return 0;
}

void VkManager::render() {
    salf::vk::detail::drawFrame(*vulkanContext);
}

void VkManager::vkInitFailed(char const* message) {
    salf::util::logError(message);
}

void VkManager::cleanup() {
    salf::vk::detail::cleanup(*vulkanContext);
}
