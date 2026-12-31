#pragma once

#include <fstream>

#include <vulkan/vulkan_core.h>
#include <vk_mem_alloc.h>

#include <VkBootstrap.h>

#include "vkFont.h"
#include "vkPipelines.h"
#include "SDL3/SDL_video.h"
#include "threads/threadProfiler.h"

namespace salf::vk {
    namespace detail {
        struct VulkanContext;
    }

    enum class Pipeline {
        UI
    };

    struct Element2D {
        float pos[2];
        float size[2];
        float uvMin[2];
        float uvMax[2];
        uint32_t color;
        uint32_t borderColor;
        uint16_t borderWidth;
        uint16_t flags;
    };

    struct Element2DPush {
        float ndcPerUnit[2];
        float atlasTexels[2];
        float sdfSpread;
    };

    static_assert(sizeof(Element2D) == 44);

    class VkManager {
    public:
        int init();
        void cleanup();
        void render(thread::FrameRateData& frameData);

    private:
        detail::VulkanContext* vulkanContext;

        static void vkInitFailed(char const* message);
    };
}

namespace salf::vk::detail {
    constexpr int FRAMES_IN_FLIGHT = 2;

    struct AllocatedBuffer {
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VmaAllocationInfo info = {};
        VkDeviceAddress address = 0;
    };

    struct AllocatedImage {
        VkImage image = VK_NULL_HANDLE;
        VkImageView imageView = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkExtent3D extent = {};
        VkFormat format = VK_FORMAT_UNDEFINED;
    };

    struct SwapchainImage {
        VkImage image = VK_NULL_HANDLE;
        VkImageView imageView = VK_NULL_HANDLE;
        VkSemaphore renderFinishedSemaphore = VK_NULL_HANDLE;
    };

    struct SwapchainContext {
        //lasts until window change (e.g., resize)
        vkb::Swapchain swapchain;
        std::vector<SwapchainImage> images;
        AllocatedImage depthImage;
    };

    struct FrameData {
        //lasts for each frame
        VkCommandPool commandPool = VK_NULL_HANDLE;
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
        VkFence inFlightFence = VK_NULL_HANDLE;
        AllocatedBuffer element2DSSBO;
        uint32_t element2DCapacity = 0;
        VkDescriptorSet element2DSet = VK_NULL_HANDLE;
    };

    struct VulkanContext {
        //lasts for the entire application
        vkb::Instance instance;
        SDL_Window* window = nullptr;
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        vkb::PhysicalDevice physicalDevice;
        vkb::Device device;
        VkQueue graphicsQueue = VK_NULL_HANDLE;
        uint32_t graphicsQueueFamily = 0;
        VkQueue presentQueue = VK_NULL_HANDLE;
        uint32_t presentQueueFamily = 0;
        VmaAllocator allocator = VK_NULL_HANDLE;
        SwapchainContext swapchain;
        FrameData frames[FRAMES_IN_FLIGHT];
        uint64_t frameNumber = 0;
        std::vector<VkPipeline> graphicsPipelines;
        std::vector<VkPipeline> computePipelines;

        VkDescriptorSetLayout element2DSetLayout = VK_NULL_HANDLE;
        VkPipelineLayout element2DPipelineLayout = VK_NULL_HANDLE;
        VkSampleCountFlagBits sceneSamples = VK_SAMPLE_COUNT_1_BIT;
        float element2DAtlasWidth;
        float element2DAtlasHeight;
        float element2DSDFSpread;
        VkDescriptorPool element2DDescriptorPool = VK_NULL_HANDLE;
        VkSampler atlasSampler = VK_NULL_HANDLE;

        FontAtlas font;
        AllocatedImage atlasImage;
        std::vector<Element2D> elements;
    };

    inline VkPipeline getGraphicsPipeline(VulkanContext* vulkanContext, GraphicsPipeline graphicsPipeline) {
        return vulkanContext->graphicsPipelines[static_cast<int>(graphicsPipeline)];
    }

    inline VkPipeline getComputePipeline(VulkanContext* vulkanContext, ComputePipeline computePipeline) {
        return vulkanContext->computePipelines[static_cast<int>(computePipeline)];
    }
}
