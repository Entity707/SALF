#include "vkInit.h"

#include <iostream>
#include <vulkan/vulkan_core.h>

#include "vkManager.h"
#include "../util/log.h"
#include "SDL3/SDL_init.h"
#include "SDL3/SDL_vulkan.h"
#include <vulkan/vk_enum_string_helper.h>

#include "vkShaderCompiler.h"

namespace {
    // std::vector<char> readFile(const std::string &filename) {
    //     std::ifstream file(filename, std::ios::ate | std::ios::binary);
    //
    //     if (!file.is_open()) {
    //         throw std::runtime_error("failed to open file");
    //     }
    //
    //     size_t file_size = (size_t) file.tellg();
    //     std::vector<char> buffer(file_size);
    //
    //     file.seekg(0);
    //     file.read(buffer.data(), static_cast<std::streamsize>(file_size));
    //
    //     file.close();
    //
    //     return buffer;
    // }

    SDL_Window *createWindow() {
        SDL_SetAppMetadata("SALF", "0.5.0", "SALF");
        SDL_InitSubSystem(SDL_INIT_VIDEO);
        uint64_t windowFlags = 0 | 0x0000000000000020 | 0x0000000010000000;
        return SDL_CreateWindow("SALF", 1920, 1080, windowFlags);
    }

    VkSurfaceKHR createSurface(VkInstance instance, SDL_Window *window) {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        if (SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface)) {
            salf::util::logError("failed to create surface");
        }
        return surface;
    }
}

namespace salf::vk::detail {
    int deviceInitialization(VulkanContext &vulkanContext) {
        vulkanContext.window = createWindow();

        vkb::InstanceBuilder instanceBuilder;
        auto instanceReturn = instanceBuilder.use_default_debug_messenger().request_validation_layers().build();
        if (!instanceReturn) {
            util::logError(instanceReturn.error().message().c_str());
            return -1;
        }
        vulkanContext.instance = instanceReturn.value();

        vulkanContext.surface = createSurface(vulkanContext.instance, vulkanContext.window);

        vkb::PhysicalDeviceSelector physicalDeviceSelector(vulkanContext.instance);

        auto physicalDeviceReturn = physicalDeviceSelector.set_surface(vulkanContext.surface).select();
        if (!physicalDeviceReturn) {
            util::logError(physicalDeviceReturn.error().message().c_str());
            return -1;
        }

        vkb::DeviceBuilder deviceBuilder{physicalDeviceReturn.value()};

        auto deviceReturn = deviceBuilder.build();
        if (!deviceReturn) {
            util::logError(deviceReturn.error().message().c_str());
            return -1;
        }
        vulkanContext.device = deviceReturn.value();
        return 0;
    }

    int createSwapchain(VulkanContext &vulkanContext) {
        vkb::SwapchainBuilder swapchainBuilder{vulkanContext.device};
        auto swapchainReturn = swapchainBuilder.set_old_swapchain(vulkanContext.swapchain.swapchain).build();
        if (!swapchainReturn) {
            util::logError(
                (swapchainReturn.error().message() + " " + string_VkResult(swapchainReturn.vk_result())).c_str());
            return -1;
        }
        vkb::destroy_swapchain(vulkanContext.swapchain.swapchain);
        vulkanContext.swapchain.swapchain = swapchainReturn.value();
        return 0;
    }

    int getQueues(VulkanContext &vulkanContext) {
        auto gq = vulkanContext.device.get_queue(vkb::QueueType::graphics);
        if (!gq.has_value()) {
            std::cout << "failed to get graphics queue: " << gq.error().message() << "\n";
            return -1;
        }
        vulkanContext.graphicsQueue = gq.value();

        auto pq = vulkanContext.device.get_queue(vkb::QueueType::present);
        if (!pq.has_value()) {
            std::cout << "failed to get present queue: " << pq.error().message() << "\n";
            return -1;
        }
        vulkanContext.presentQueue = pq.value();
        return 0;
    }

    int createGraphicsPipeline(VulkanContext &vulkanContext, GraphicsPipeline graphicsPipeline) {
        //TODO: make this work
        VkShaderModule vertModule = createShaderModule(vulkanContext,
                                                       graphicsShaderFiles[static_cast<int>(graphicsPipeline)][0],
                                                       shaderc_vertex_shader);
        VkShaderModule fragModule = createShaderModule(vulkanContext,
                                                       graphicsShaderFiles[static_cast<int>(graphicsPipeline)][0],
                                                       shaderc_vertex_shader);
        VkPipelineShaderStageCreateInfo vertStageInfo = {};
        vertStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vertStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vertStageInfo.module = vertModule;
        vertStageInfo.pName = "main";

        VkPipelineShaderStageCreateInfo fragStageInfo = {};
        fragStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragStageInfo.module = fragModule;
        fragStageInfo.pName = "main";

        VkPipelineShaderStageCreateInfo shader_stages[] = {vertStageInfo, fragStageInfo};

        VkPipelineVertexInputStateCreateInfo vertexInputInfo = {};
        vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInputInfo.vertexBindingDescriptionCount = 0;
        vertexInputInfo.vertexAttributeDescriptionCount = 0;

        VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        inputAssembly.primitiveRestartEnable = VK_FALSE;

        VkPipelineRasterizationStateCreateInfo rasterizer = {};
        rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizer.depthClampEnable = VK_FALSE;
        rasterizer.rasterizerDiscardEnable = VK_FALSE;
        rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
        rasterizer.lineWidth = 1.0f;
        rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
        rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
        rasterizer.depthBiasEnable = VK_FALSE;

        // VkPipelineMultisampleStateCreateInfo multisampling = {};
        // multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        // multisampling.sampleShadingEnable = VK_FALSE;
        // multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState colorBlendAttachment = {};
        colorBlendAttachment.colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                VK_COLOR_COMPONENT_A_BIT;
        colorBlendAttachment.blendEnable = VK_FALSE;

        VkPipelineColorBlendStateCreateInfo colorBlending = {};
        colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlending.logicOpEnable = VK_FALSE;
        colorBlending.logicOp = VK_LOGIC_OP_COPY;
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &colorBlendAttachment;
        colorBlending.blendConstants[0] = 0.0f;
        colorBlending.blendConstants[1] = 0.0f;
        colorBlending.blendConstants[2] = 0.0f;
        colorBlending.blendConstants[3] = 0.0f;

        VkPipelineLayoutCreateInfo pipeline_layout_info = {};
        pipeline_layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout_info.setLayoutCount = 0;
        pipeline_layout_info.pushConstantRangeCount = 0;

        std::vector<VkDynamicState> dynamic_states = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};

        VkPipelineDynamicStateCreateInfo dynamic_info = {};
        dynamic_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic_info.dynamicStateCount = static_cast<uint32_t>(dynamic_states.size());
        dynamic_info.pDynamicStates = dynamic_states.swapchainContext.);

        VkGraphicsPipelineCreateInfo pipeline_info = {};
        pipeline_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipeline_info.stageCount = 2;
        pipeline_info.pStages = shader_stages;
        pipeline_info.pVertexInputState = &vertexInputInfo;
        pipeline_info.pInputAssemblyState = &inputAssembly;
        pipeline_info.pViewportState = &viewport_state;
        pipeline_info.pRasterizationState = &rasterizer;
        pipeline_info.pMultisampleState = &multisampling;
        pipeline_info.pColorBlendState = &colorBlending;
        pipeline_info.pDynamicState = &dynamic_info;
        pipeline_info.layout = swapchainContext.pipelineLayout;
        pipeline_info.renderPass = swapchainContext.renderPass;
        pipeline_info.subpass = 0;
        pipeline_info.basePipelineHandle = VK_NULL_HANDLE;

        VkPipeline pipeline;
        if (vkCreateGraphicsPipelines(vulkanContext.device, VK_NULL_HANDLE, ) != VK_SUCCESS) {
            util::logError("graphics pipeline creation failed"); //TODO: specify which one failed
        };
        vulkanContext.graphicsPipelines.push_back(pipeline);
        return 0;
    }

    int createComputePipeline(VulkanContext &vulkanContext, ComputePipeline computePipeline) {
        return 0; //TODO: make this
    }

    int createPipelines(VulkanContext &vulkanContext) {
        //TODO: do this for the compute shaders
        for (int pipeline = 0; pipeline < static_cast<int>(GraphicsPipeline::COUNT); pipeline++) {
            createGraphicsPipeline(vulkanContext, pipeline);
        }

        return 0;
    }


    int createFrameData(VulkanContext &vulkanContext, SwapchainContext &swapchainContext) {
        VkCommandPoolCreateInfo pool_info = {};
        pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool_info.queueFamilyIndex = vulkanContext.device.get_queue_index(vkb::QueueType::graphics).value();

        VkSemaphoreCreateInfo semaphore_info = {};
        semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fence_info = {};
        fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (auto &frame: vulkanContext.frames) {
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
                VK_SUCCESS ||
                vkCreateFence(vulkanContext.device, &fence_info, nullptr, &frame.inFlightFence) != VK_SUCCESS) {
                util::logError("failed to create sync objects");
                return -1;
            }
        }

        return 0;
    }

    int createSwapchainImageData(VulkanContext &vulkanContext, SwapchainContext &swapchainContext) {
        swapchainContext.swapchainImageData.resize(vulkanContext.swapchain.image_count);

        auto image_and_views = vulkanContext.swapchain.get_images_and_image_views();

        for (uint32_t i = 0; i < vulkanContext.swapchain.image_count; i++) {
            swapchainContext.swapchainImageData[i].swapchainImage = image_and_views->first[i];
            swapchainContext.swapchainImageData[i].swapchainImageView = image_and_views->second[i];
        }

        for (auto &swapchain_image_swapchainContext. swapchainContext.swapchainImageData)
        {
            VkImageView attachments[] = {swapchain_image_swapchainContext.swapchainImageView};

            // VkFramebufferCreateInfo framebuffer_info = {};
            // framebuffer_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            // framebuffer_info.renderPass = swapchainContext.renderPass;
            // framebuffer_info.attachmentCount = 1;
            // framebuffer_info.pAttachments = attachments;
            // framebuffer_info.width = vulkanContext.swapchain.extent.width;
            // framebuffer_info.height = vulkanContext.swapchain.extent.height;
            // framebuffer_info.layers = 1;
            //
            // if (vulkanContext.disp.createFramebuffer(&framebuffer_info, nullptr, &swapchain_image_swapchainContext.framebuffer) !=
            //     VK_SUCCESS) {
            //     return -1; // failed to create framebuffer
            // }

            VkSemaphoreCreateInfo semaphore_info = {};
            semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

            if (vulkanContext.disp.createSemaphore(&semaphore_info, nullptr,
                                                   &swapchain_image_swapchainContext.semaphoreFinished) !=
                VK_SUCCESS) {
                std::cout << "failed to create sync objects\n";
                return -1; // failed to create synchronization objects for a frame
            }
        }
        return 0;
    }

    int recordCommandBuffer(VulkanContext &vulkanContext, SwapchainContext &swapchainContext) {
        auto &current_frame_swapchainContext.= swapchainContext.frameData.at(swapchainContext.currentFrame);

        VkCommandBufferBeginInfo begin_info = {};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

        if (vulkanContext.disp.beginCommandBuffer(current_frame_swapchainContext.commandBuffer, &begin_info) !=
            VK_SUCCESS) {
            return -1; // failed to begin recording command buffer
        }

        VkRenderPassBeginInfo render_pass_info = {};
        render_pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        render_pass_info.renderPass = swapchainContext.renderPass;
        render_pass_info.framebuffer = swapchainContext.swapchainImageData.at(swapchainContext.currentSwapchainImage).
                framebuffer;
        render_pass_info.renderArea.offset = {0, 0};
        render_pass_info.renderArea.extent = vulkanContext.swapchain.extent;
        VkClearValue clearColor{{{0.0f, 0.0f, 0.0f, 1.0f}}};
        render_pass_info.clearValueCount = 1;
        render_pass_info.pClearValues = &clearColor;

        VkViewport viewport = {};
        viewport.x = 0.0f;
        viewport.y = 0.0f;
        viewport.width = (float) vulkanContext.swapchain.extent.width;
        viewport.height = (float) vulkanContext.swapchain.extent.height;
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;

        VkRect2D scissor = {};
        scissor.offset = {0, 0};
        scissor.extent = vulkanContext.swapchain.extent;

        vulkanContext.disp.cmdSetViewport(current_frame_swapchainContext.commandBuffer, 0, 1, &viewport);
        vulkanContext.disp.cmdSetScissor(current_frame_swapchainContext.commandBuffer, 0, 1, &scissor);

        vulkanContext.disp.cmdBeginRenderPass(current_frame_swapchainContext.commandBuffer, &render_pass_info,
                                              VK_SUBPASS_CONTENTS_INLINE);

        vulkanContext.disp.cmdBindPipeline(current_frame_swapchainContext.commandBuffer,
                                           VK_PIPELINE_BIND_POINT_GRAPHICS,
                                           swapchainContext.graphicsPipeline);

        vulkanContext.disp.cmdDraw(current_frame_swapchainContext.commandBuffer, 3, 1, 0, 0);

        vulkanContext.disp.cmdEndRenderPass(current_frame_swapchainContext.commandBuffer);

        if (vulkanContext.disp.endCommandBuffer(current_frame_swapchainContext.commandBuffer) != VK_SUCCESS) {
            std::cout << "failed to record command buffer\n";
            return -1; // failed to record command buffer!
        }

        return 0;
    }
}
