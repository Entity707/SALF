#include "vkManager.h"

#include <iostream>

#include "vkCleanup.h"
#include "vkInit.h"
#include "vkRender.h"
#include "../util/log.h"
#include "quill/Logger.h"

int VkManager::init() {
    vulkanContext = new salf::vk::detail::VulkanContext();
    if (0 != salf::vk::detail::deviceInitialization(*vulkanContext)) {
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
    if (0 != salf::vk::detail::createRenderPass(*vulkanContext)) {
        vkInitFailed("create render pass failed");
        return -1;
    }
    if (0 != salf::vk::detail::createPipeline(*vulkanContext)) {
        vkInitFailed("create graphics pipeline failed");
        return -1;

    }
    if (0 != salf::vk::detail::createCommandPool(*vulkanContext)) {
        vkInitFailed("create command pool failed");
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

    // while (!glfwWindowShouldClose(vulkanContext.window)) {
    //     glfwPollEvents();
    //     int res = salf::vk::detail::drawFrame(vulkanContext);
    //     if (res != 0) {
    //         salf::util::logError("frame failed");
    //         return -1;
    //     }
    // }
    // vulkanContext.disp.deviceWaitIdle();

    salf::vk::detail::cleanup(vulkanContext);
    return 0;
}

void VkManager::vkInitFailed(char const* message) {
    salf::util::logError(message);
}
