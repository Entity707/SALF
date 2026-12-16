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
    if (0 != salf::vk::detail::createFrameData(*vulkanContext)) {
        vkInitFailed("create frame data failed");
        return -1;
    }
    if (0 != salf::vk::detail::createSwapchainImageData(*vulkanContext)) {
        vkInitFailed("create swapchain image failed");
        return -1;
    }
    if (0 != salf::vk::detail::createAtlas(*vulkanContext)) {
        vkInitFailed("create swapchain image failed");
        return -1;
    }
    if (0 != salf::vk::detail::createElement2DBuffers(*vulkanContext)) {
        vkInitFailed("create swapchain image failed");
        return -1;
    }
    if (0 != salf::vk::detail::createPipelines(*vulkanContext)) {
        vkInitFailed("create graphics pipeline failed");
        return -1;
    }
    if (0 != salf::vk::detail::createElement2DDescriptors(*vulkanContext, vulkanContext->atlasImage.imageView)) {
        vkInitFailed("create swapchain image failed");
        return -1;
    }


    salf::vk::Element2D rect{};
    rect.pos[0] = 1;
    rect.pos[1] = 0;
    rect.size[0] = 1920;
    rect.size[1] = 1080;
    rect.color = 0x202020FF;
    rect.borderColor = 0x202020FF;
    rect.borderWidth = 0;
    vulkanContext->elements.push_back(rect);
    return 0;
}

void VkManager::render(salf::thread::FrameRateData& frameData) {
    salf::vk::detail::drawFrame(*vulkanContext, frameData);
}

void VkManager::vkInitFailed(char const* message) {
    salf::util::logError(message);
}

void VkManager::cleanup() {
    salf::vk::detail::cleanup(*vulkanContext);
}
