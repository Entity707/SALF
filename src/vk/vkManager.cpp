#include "vkManager.h"

#include <iostream>

#include "vkCleanup.h"
#include "vkInit.h"
#include "vkRender.h"
#include "../util/log.h"
#include "quill/Logger.h"

int VkManager::init() {
    if (0 != salf::vk::detail::deviceInitialization(initData)) {
        vkInitFailed("device init failed");
        return -1;
    }
    if (0 != salf::vk::detail::createSwapchain(initData)) {
        vkInitFailed("create swapchain failed");
        return -1;
    }
    if (0 != salf::vk::detail::getQueues(initData, renderData)) {
        vkInitFailed("get queues failed");
        return -1;
    }
    if (0 != salf::vk::detail::createRenderPass(initData, renderData)) {
        vkInitFailed("create render pass failed");
        return -1;
    }
    if (0 != salf::vk::detail::createGraphicsPipeline(initData, renderData)) {
        vkInitFailed("create graphics pipeline failed");
        return -1;

    }
    if (0 != salf::vk::detail::createCommandPool(initData, renderData)) {
        vkInitFailed("create command pool failed");
        return -1;
    }
    if (0 != salf::vk::detail::createFrameData(initData, renderData)) {
        vkInitFailed("create frame data failed");
        return -1;
    }
    if (0 != salf::vk::detail::createSwapchainImageData(initData, renderData)) {
        vkInitFailed("create swapchain image failed");
        return -1;
    }

    while (!glfwWindowShouldClose(initData.window)) {
        glfwPollEvents();
        int res = salf::vk::detail::drawFrame(initData, renderData);
        if (res != 0) {
            salf::util::logError("frame failed");
            return -1;
        }
    }
    initData.disp.deviceWaitIdle();

    salf::vk::detail::cleanup(initData, renderData);
    return 0;
}

void VkManager::vkInitFailed(char const* message) {
    salf::util::logError(message);
}
