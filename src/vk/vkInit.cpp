#include "SDL3/SDL_video.h"
#include "SDL3/SDL_error.h"
#include <cstdint>
#include "vkPipelines.h"
#include <shaderc/shaderc.h>
#include <cstdint>
#include <string>
#include <cstring>
#include "VkBootstrap.h"
#include "SDL3/SDL_stdinc.h"
#include "VkBootstrap.h"
#pragma clang diagnostic ignored "-Wnullability-completeness"
#define VMA_IMPLEMENTATION
#define VMA_STATIC_VULKAN_FUNCTIONS 1
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 0

#include "vkInit.h"

#include <vulkan/vulkan_core.h>

#include "vkManager.h"
#include "../util/log.h"
#include "SDL3/SDL_init.h"
#include "SDL3/SDL_vulkan.h"
#include <vulkan/vk_enum_string_helper.h>

#include "vkFont.h"
#include "vkShaderCompiler.h"

#ifdef NDEBUG
constexpr bool enableValidation = false;
#else
constexpr bool enableValidation = true;
#endif

namespace {
    SDL_Window* createWindow() {
        SDL_SetAppMetadata("SALF", "0.5.0", "SALF");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            salf::util::logError(SDL_GetError());
            return nullptr;
        }
        uint64_t windowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN;
        return SDL_CreateWindow("SALF", 1920, 1080, windowFlags);
    }

    VkSurfaceKHR createSurface(VkInstance instance, SDL_Window* window) {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface)) {
            salf::util::logError("failed to create surface: {}", SDL_GetError());
        }
        return surface;
    }

    int createElement2DPipelineLayout(salf::vk::detail::VulkanContext& vulkanContext) {
        VkDescriptorSetLayoutBinding bindings[2] = {};
        bindings[0].binding = 0;
        bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        bindings[0].descriptorCount = 1;
        bindings[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        bindings[1].binding = 1;
        bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindings[1].descriptorCount = 1;
        bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

        VkDescriptorSetLayoutCreateInfo setInfo = {};
        setInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        setInfo.bindingCount = 2;
        setInfo.pBindings = bindings;
        if (vkCreateDescriptorSetLayout(vulkanContext.device, &setInfo, nullptr, &vulkanContext.element2DSetLayout) !=
            VK_SUCCESS) {
            salf::util::logError("descriptor set layout creation failed");
            return -1;
        }

        VkPushConstantRange pcRange = {};
        pcRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pcRange.offset = 0;
        pcRange.size = 20;

        VkPipelineLayoutCreateInfo layoutInfo = {};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutInfo.setLayoutCount = 1;
        layoutInfo.pSetLayouts = &vulkanContext.element2DSetLayout;
        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &pcRange;
        if (vkCreatePipelineLayout(vulkanContext.device, &layoutInfo, nullptr, &vulkanContext.element2DPipelineLayout)
            != VK_SUCCESS) {
            salf::util::logError("pipeline layout creation failed");
            return -1;
        }
        return 0;
    }


    void destroyElement2DDescriptors(salf::vk::detail::VulkanContext& vulkanContext) {
        vkDestroyDescriptorPool(vulkanContext.device, vulkanContext.element2DDescriptorPool, nullptr);
        vkDestroySampler(vulkanContext.device, vulkanContext.atlasSampler, nullptr);
        vulkanContext.element2DDescriptorPool = VK_NULL_HANDLE;
        vulkanContext.atlasSampler = VK_NULL_HANDLE;
    }

    int createGraphicsPipeline2D(salf::vk::detail::VulkanContext& vulkanContext,
                                 salf::vk::GraphicsPipeline graphicsPipeline, bool isTop) {
        if (vulkanContext.element2DPipelineLayout == VK_NULL_HANDLE && createElement2DPipelineLayout(vulkanContext) !=
            0) return -1;

        const VkFormat colorFormat = isTop
                                         ? vulkanContext.swapchain.swapchain.image_format
                                         : VK_FORMAT_R16G16B16A16_SFLOAT;
        const VkFormat depthFormat = isTop ? VK_FORMAT_UNDEFINED : vulkanContext.swapchain.depthImage.format;
        const VkSampleCountFlagBits samples = isTop ? VK_SAMPLE_COUNT_1_BIT : vulkanContext.sceneSamples;
        const VkBool32 convertToLinear = isTop ? VK_FALSE : VK_TRUE;

        const int idx = static_cast<int>(graphicsPipeline);
        VkShaderModule vertModule = salf::vk::detail::createShaderModule(
            vulkanContext, salf::vk::graphicsShaderFiles[idx][0], shaderc_vertex_shader);
        VkShaderModule fragModule = salf::vk::detail::createShaderModule(
            vulkanContext, salf::vk::graphicsShaderFiles[idx][1], shaderc_fragment_shader);

        VkSpecializationMapEntry specEntry = {0, 0, sizeof(VkBool32)};
        VkSpecializationInfo specInfo = {1, &specEntry, sizeof(VkBool32), &convertToLinear};

        VkPipelineShaderStageCreateInfo stages[2] = {};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertModule;
        stages[0].pName = "main";
        stages[0].pSpecializationInfo = &specInfo;
        stages[1] = stages[0];
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragModule;

        VkPipelineVertexInputStateCreateInfo vertexInput = {};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        inputAssembly.primitiveRestartEnable = VK_FALSE;

        VkPipelineViewportStateCreateInfo viewportState = {};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkPipelineRasterizationStateCreateInfo rasterizer = {};
        rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
        rasterizer.cullMode = VK_CULL_MODE_NONE;
        rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
        rasterizer.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisampling = {};
        multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.rasterizationSamples = samples;

        VkPipelineDepthStencilStateCreateInfo depthStencil = {};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_FALSE;
        depthStencil.depthWriteEnable = VK_FALSE;

        VkPipelineColorBlendAttachmentState blendAttachment = {};
        blendAttachment.blendEnable = VK_TRUE;
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT
            | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo colorBlend = {};
        colorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlend.attachmentCount = 1;
        colorBlend.pAttachments = &blendAttachment;

        VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicInfo = {};
        dynamicInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicInfo.dynamicStateCount = 2;
        dynamicInfo.pDynamicStates = dynamicStates;

        VkPipelineRenderingCreateInfo renderingInfo = {};
        renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachmentFormats = &colorFormat;
        renderingInfo.depthAttachmentFormat = depthFormat;

        VkGraphicsPipelineCreateInfo pipelineInfo = {};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.pNext = &renderingInfo;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = stages;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterizer;
        pipelineInfo.pMultisampleState = &multisampling;
        pipelineInfo.pDepthStencilState = &depthStencil;
        pipelineInfo.pColorBlendState = &colorBlend;
        pipelineInfo.pDynamicState = &dynamicInfo;
        pipelineInfo.layout = vulkanContext.element2DPipelineLayout;
        pipelineInfo.renderPass = VK_NULL_HANDLE; // dynamic rendering
        pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;

        VkPipeline pipeline = VK_NULL_HANDLE;
        VkResult result = vkCreateGraphicsPipelines(vulkanContext.device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr,
                                                    &pipeline);

        vkDestroyShaderModule(vulkanContext.device, vertModule, nullptr);
        vkDestroyShaderModule(vulkanContext.device, fragModule, nullptr);

        if (result != VK_SUCCESS) {
            salf::util::logError("graphics pipeline creation failed");
            return -1;
        }
        vulkanContext.graphicsPipelines.push_back(pipeline);
        return 0;
    }
}

namespace salf::vk::detail {
    AllocatedBuffer createMappedBuffer(VmaAllocator allocator, VkDeviceSize size, VkBufferUsageFlags usage) {
        AllocatedBuffer buffer;
        VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bufferInfo.size = size;
        bufferInfo.usage = usage;
        VmaAllocationCreateInfo allocationInfo{};
        allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
        allocationInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT |
            VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
        vmaCreateBuffer(allocator, &bufferInfo, &allocationInfo, &buffer.buffer, &buffer.allocation, &buffer.info);
        return buffer;
    }

    int createElement2DBuffers(VulkanContext& vulkanContext) {
        for (auto& frame : vulkanContext.frames) {
            frame.element2DSSBO = createMappedBuffer(vulkanContext.allocator, 16384 * sizeof(Element2D),
                                                     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            if (!frame.element2DSSBO.buffer) return -1;
            frame.element2DCapacity = 16384;
        }
        return 0;
    }

    int createAtlas(VulkanContext& vulkanContext) {
        if (!buildFontAtlas(vulkanContext.font,
                            std::string(PROJECT_ROOT_DIR) + "/resources/fonts/SpaceMono-Regular.ttf")) {
            util::logError("failed to build atlas");
            return -1;
        }
        vulkanContext.element2DAtlasWidth = vulkanContext.font.width;
        vulkanContext.element2DAtlasHeight = vulkanContext.font.height;
        vulkanContext.element2DSDFSpread = vulkanContext.font.spread;

        AllocatedImage& image = vulkanContext.atlasImage;
        image.extent = {(uint32_t)vulkanContext.font.width, (uint32_t)vulkanContext.font.height, 1};
        image.format = VK_FORMAT_R8G8B8A8_UNORM;

        VkImageCreateInfo imageCreateInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
        imageCreateInfo.format = image.format;
        imageCreateInfo.extent = image.extent;
        imageCreateInfo.mipLevels = 1;
        imageCreateInfo.arrayLayers = 1;
        imageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageCreateInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        VmaAllocationCreateInfo allocationCreateInfo{};
        allocationCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
        if (vmaCreateImage(vulkanContext.allocator, &imageCreateInfo, &allocationCreateInfo, &image.image,
                           &image.allocation, nullptr) != VK_SUCCESS) return -1;

        VkImageViewCreateInfo imageViewCreateInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        imageViewCreateInfo.image = image.image;
        imageViewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        imageViewCreateInfo.format = image.format;
        imageViewCreateInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        if (vkCreateImageView(vulkanContext.device, &imageViewCreateInfo, nullptr, &image.imageView) != VK_SUCCESS)
            return -1;

        // staging
        const VkDeviceSize bytes = vulkanContext.font.rgba.size();
        AllocatedBuffer staging = createMappedBuffer(vulkanContext.allocator, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        memcpy(staging.info.pMappedData, vulkanContext.font.rgba.data(), bytes);

        VkCommandBufferAllocateInfo commandBufferAllocateInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        commandBufferAllocateInfo.commandPool = vulkanContext.frames[0].commandPool;
        commandBufferAllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        commandBufferAllocateInfo.commandBufferCount = 1;
        VkCommandBuffer cmd;
        vkAllocateCommandBuffers(vulkanContext.device, &commandBufferAllocateInfo, &cmd);
        VkCommandBufferBeginInfo commandBufferBeginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        commandBufferBeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(cmd, &commandBufferBeginInfo);

        auto barrier = [&](VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 srcS, VkAccessFlags2 srcA,
                           VkPipelineStageFlags2 dstS, VkAccessFlags2 dstA) {
            VkImageMemoryBarrier2 imageMemoryBarrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
            imageMemoryBarrier.srcStageMask = srcS;
            imageMemoryBarrier.srcAccessMask = srcA;
            imageMemoryBarrier.dstStageMask = dstS;
            imageMemoryBarrier.dstAccessMask = dstA;
            imageMemoryBarrier.oldLayout = from;
            imageMemoryBarrier.newLayout = to;
            imageMemoryBarrier.srcQueueFamilyIndex = imageMemoryBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            imageMemoryBarrier.image = image.image;
            imageMemoryBarrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            VkDependencyInfo dependencyInfo{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
            dependencyInfo.imageMemoryBarrierCount = 1;
            dependencyInfo.pImageMemoryBarriers = &imageMemoryBarrier;
            vkCmdPipelineBarrier2(cmd, &dependencyInfo);
        };
        barrier(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0,
                VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);

        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageExtent = image.extent;
        vkCmdCopyBufferToImage(cmd, staging.buffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

        barrier(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        vkEndCommandBuffer(cmd);

        VkCommandBufferSubmitInfo commandBufferSubmitInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
        commandBufferSubmitInfo.commandBuffer = cmd;
        VkSubmitInfo2 submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
        submitInfo.commandBufferInfoCount = 1;
        submitInfo.pCommandBufferInfos = &commandBufferSubmitInfo;
        vkQueueSubmit2(vulkanContext.graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
        vkQueueWaitIdle(vulkanContext.graphicsQueue);

        vkFreeCommandBuffers(vulkanContext.device, vulkanContext.frames[0].commandPool, 1, &cmd);
        vmaDestroyBuffer(vulkanContext.allocator, staging.buffer, staging.allocation);
        return 0;
    }

    int deviceInit(VulkanContext& vulkanContext) {
        vulkanContext.window = createWindow();

        vkb::InstanceBuilder instanceBuilder;
        Uint32 count;
        char const* const* instanceExtensions = SDL_Vulkan_GetInstanceExtensions(&count);
        auto instanceReturn = instanceBuilder.use_default_debug_messenger().request_validation_layers(enableValidation).
                                              //RELEASE: remove validation layers on release
                                              enable_extensions(count, instanceExtensions).require_api_version(1, 3, 0).
                                              build();
        if (!instanceReturn) {
            util::logError(instanceReturn.error().message().c_str());
            return -1;
        }
        vulkanContext.instance = instanceReturn.value();

        vulkanContext.surface = createSurface(vulkanContext.instance.instance, vulkanContext.window);

        VkPhysicalDeviceVulkan13Features physicalDeviceFeatures{};
        physicalDeviceFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        physicalDeviceFeatures.synchronization2 = VK_TRUE;
        physicalDeviceFeatures.dynamicRendering = VK_TRUE;

        vkb::PhysicalDeviceSelector physicalDeviceSelector(vulkanContext.instance);
        auto physicalDeviceReturn = physicalDeviceSelector.set_required_features_13(physicalDeviceFeatures).set_surface(
            vulkanContext.surface).select();
        if (!physicalDeviceReturn) {
            util::logError(physicalDeviceReturn.error().message().c_str());
            return -1;
        }
        vulkanContext.physicalDevice = physicalDeviceReturn.value();
        vkb::DeviceBuilder deviceBuilder{physicalDeviceReturn.value()};

        auto deviceReturn = deviceBuilder.build();
        if (!deviceReturn) {
            util::logError(deviceReturn.error().message().c_str());
            return -1;
        }
        vulkanContext.device = deviceReturn.value();
        VmaAllocatorCreateInfo allocatorCreateInfo{};
        allocatorCreateInfo.instance = vulkanContext.instance;
        allocatorCreateInfo.physicalDevice = vulkanContext.physicalDevice;
        allocatorCreateInfo.device = vulkanContext.device;
        allocatorCreateInfo.vulkanApiVersion = VK_API_VERSION_1_3;
        if (vmaCreateAllocator(&allocatorCreateInfo, &vulkanContext.allocator) != VK_SUCCESS) return -1;
        return 0;
    }

    int createSwapchain(VulkanContext& vulkanContext) {
        vkb::SwapchainBuilder swapchainBuilder{vulkanContext.device};
        auto swapchainReturn = swapchainBuilder.set_desired_format({
                                                    VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR
                                                }).set_old_swapchain(vulkanContext.swapchain.swapchain).
                                                set_desired_min_image_count(4).
                                                set_desired_present_mode(VK_PRESENT_MODE_IMMEDIATE_KHR).
                                                add_fallback_present_mode(VK_PRESENT_MODE_MAILBOX_KHR).
                                                add_fallback_present_mode(VK_PRESENT_MODE_FIFO_LATEST_READY_KHR).
                                                add_fallback_present_mode(
                                                    VK_PRESENT_MODE_FIFO_KHR).build();
        if (!swapchainReturn) {
            util::logError(
                (swapchainReturn.error().message() + " " + string_VkResult(swapchainReturn.vk_result())).c_str());
            return -1;
        }
        vkb::destroy_swapchain(vulkanContext.swapchain.swapchain);
        vulkanContext.swapchain.swapchain = swapchainReturn.value();

        util::logInfo(util::LogType::HARDWARE, "present mode: {} swapchain image count: {}",
                      string_VkPresentModeKHR(swapchainReturn.value().present_mode),
                      swapchainReturn.value().image_count);
        return 0;
    }

    int getQueues(VulkanContext& vulkanContext) {
        auto graphicsQueue = vulkanContext.device.get_queue(vkb::QueueType::graphics);
        if (!graphicsQueue.has_value()) {
            util::logError("failed to get graphics queue: {}", graphicsQueue.error().message());
            return -1;
        }
        vulkanContext.graphicsQueue = graphicsQueue.value();

        auto presentQueue = vulkanContext.device.get_queue(vkb::QueueType::present);
        if (!presentQueue.has_value()) {
            util::logError("failed to get present queue: ", presentQueue.error().message());
            return -1;
        }
        vulkanContext.presentQueue = presentQueue.value();
        return 0;
    }

    int createPipelines(VulkanContext& vulkanContext) {
        return createGraphicsPipeline2D(vulkanContext, GraphicsPipeline::TOP2D, true);
    }


    int createFrameData(VulkanContext& vulkanContext) {
        VkCommandPoolCreateInfo pool_info = {};
        pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool_info.queueFamilyIndex = vulkanContext.device.get_queue_index(vkb::QueueType::graphics).value();

        VkSemaphoreCreateInfo semaphore_info = {};
        semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fence_info = {};
        fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (auto& frame : vulkanContext.frames) {
            if (vkCreateCommandPool(vulkanContext.device, &pool_info, nullptr, &frame.commandPool) != VK_SUCCESS) {
                util::logError("command pool creation failed");
                return -1;
            }
            VkCommandBufferAllocateInfo allocInfo = {};
            allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocInfo.commandPool = frame.commandPool;
            allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocInfo.commandBufferCount = 1;


            if (vkAllocateCommandBuffers(vulkanContext.device, &allocInfo, &frame.commandBuffer) != VK_SUCCESS) {
                util::logError("failed to allocate command buffers");
                return -1;
            }

            if (vkCreateSemaphore(vulkanContext.device, &semaphore_info, nullptr, &frame.imageAvailableSemaphore) !=
                VK_SUCCESS || vkCreateFence(vulkanContext.device, &fence_info, nullptr, &frame.inFlightFence) !=
                VK_SUCCESS) {
                util::logError("failed to create sync objects");
                return -1;
            }
        }

        return 0;
    }

    int createSwapchainImageData(VulkanContext& vulkanContext) {
        SwapchainContext& swapchainContext = vulkanContext.swapchain;

        auto images = swapchainContext.swapchain.get_images();
        auto views = swapchainContext.swapchain.get_image_views();
        if (!images || !views) {
            util::logError("failed to create swapchain images");
            return -1;
        }

        swapchainContext.images.resize(swapchainContext.swapchain.image_count);
        for (uint32_t i = 0; i < swapchainContext.swapchain.image_count; i++) {
            swapchainContext.images[i].image = images.value()[i];
            swapchainContext.images[i].imageView = views.value()[i];

            VkSemaphoreCreateInfo semaphoreInfo = {};
            semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
            if (vkCreateSemaphore(vulkanContext.device, &semaphoreInfo, nullptr,
                                  &swapchainContext.images[i].renderFinishedSemaphore) != VK_SUCCESS) {
                util::logError("failed to create sync objects");
                return -1;
            }
        }
        return 0;
    }

    int createElement2DDescriptors(VulkanContext& vulkanContext, VkImageView atlasView) {
        VkSamplerCreateInfo samplerInfo = {};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.maxLod = 0.0f; // no mips
        samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
        if (vkCreateSampler(vulkanContext.device, &samplerInfo, nullptr, &vulkanContext.atlasSampler) != VK_SUCCESS) {
            salf::util::logError("atlas sampler creation failed");
            return -1;
        }

        VkDescriptorPoolSize poolSizes[2] = {};
        poolSizes[0].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        poolSizes[0].descriptorCount = FRAMES_IN_FLIGHT;
        poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        poolSizes[1].descriptorCount = FRAMES_IN_FLIGHT;

        VkDescriptorPoolCreateInfo poolInfo = {};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = FRAMES_IN_FLIGHT;
        poolInfo.poolSizeCount = 2;
        poolInfo.pPoolSizes = poolSizes;
        if (vkCreateDescriptorPool(vulkanContext.device, &poolInfo, nullptr, &vulkanContext.element2DDescriptorPool) !=
            VK_SUCCESS) {
            salf::util::logError("descriptor pool creation failed");
            return -1;
        }

        VkDescriptorSetLayout layouts[FRAMES_IN_FLIGHT];
        for (auto& l : layouts) l = vulkanContext.element2DSetLayout;

        VkDescriptorSet sets[FRAMES_IN_FLIGHT];
        VkDescriptorSetAllocateInfo allocInfo = {};
        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = vulkanContext.element2DDescriptorPool;
        allocInfo.descriptorSetCount = FRAMES_IN_FLIGHT;
        allocInfo.pSetLayouts = layouts;
        if (vkAllocateDescriptorSets(vulkanContext.device, &allocInfo, sets) != VK_SUCCESS) {
            salf::util::logError("descriptor set allocation failed");
            return -1;
        }

        VkDescriptorImageInfo imageInfo = {};
        imageInfo.sampler = vulkanContext.atlasSampler;
        imageInfo.imageView = atlasView;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        for (uint32_t i = 0; i < FRAMES_IN_FLIGHT; i++) {
            vulkanContext.frames[i].element2DSet = sets[i];

            VkDescriptorBufferInfo bufferInfo = {};
            bufferInfo.buffer = vulkanContext.frames[i].element2DSSBO.buffer;
            bufferInfo.offset = 0;
            bufferInfo.range = VK_WHOLE_SIZE;

            VkWriteDescriptorSet writes[2] = {};
            writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[0].dstSet = sets[i];
            writes[0].dstBinding = 0;
            writes[0].descriptorCount = 1;
            writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            writes[0].pBufferInfo = &bufferInfo;

            writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[1].dstSet = sets[i];
            writes[1].dstBinding = 1;
            writes[1].descriptorCount = 1;
            writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[1].pImageInfo = &imageInfo;

            vkUpdateDescriptorSets(vulkanContext.device, 2, writes, 0, nullptr);
        }
        return 0;
    }
}
