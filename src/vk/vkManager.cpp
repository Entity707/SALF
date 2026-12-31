#include "vkManager.h"


#include "threads/threadProfiler.h"
#include "vkCleanup.h"
#include "vkInit.h"
#include "vkRender.h"
#include "../util/log.h"

int salf::vk::VkManager::init() {
    vulkanContext = new detail::VulkanContext();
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
    Element2D rect{};
    rect.pos[0] = 1;
    rect.pos[1] = 0;
    rect.size[0] = 1920;
    rect.size[1] = 1080;
    rect.color = 0x202020FF;
    rect.borderColor = 0x202020FF;
    rect.borderWidth = 0;
    vulkanContext->elements.push_back(rect);

    std::random_device rd;
    std::mt19937 gen(rd());

    std::uniform_int_distribution<uint32_t> color_dist(0, 0xFFFFFF);
    std::uniform_int_distribution<int> x_dist(0, 1910);
    std::uniform_int_distribution<int> y_dist(0, 1070);
    uint32_t num = 100000;//100k
    vulkanContext->elements.reserve(num + 1);
    for (long long i = 0; i < num; i++) {
        Element2D rect{};
        rect.pos[0] = x_dist(gen);
        rect.pos[1] = y_dist(gen);
        rect.size[0] = 10;
        rect.size[1] = 10;
        rect.color = (color_dist(gen) << 8) | 0xFF;
        rect.borderColor = (color_dist(gen) << 8) | 0xFF;
        rect.borderWidth = 2;
        vulkanContext->elements.push_back(rect);
    }
    return 0;
}

void salf::vk::VkManager::render(thread::FrameRateData& frameData) {
    drawFrame(*vulkanContext, frameData);
}

void salf::vk::VkManager::vkInitFailed(char const* message) {
    util::logError(message);
}

void salf::vk::VkManager::cleanup() {
    detail::cleanup(*vulkanContext);
}
