#include "vkRender.h"

#include <iostream>
#include <vulkan/vulkan_core.h>

#include "vkInit.h"
#include "vkManager.h"
#include "../util/log.h"

namespace {
    // int recreateSwapchain(salf::vk::detail::VulkanContext &vulkanContext, salf::vk::detail::RenderData &data) {
    //     vulkanContext.
    //
    //     for (auto swapchain_image_data: data.swapchainImageData) {
    //         vulkanContext.disp.destroyFramebuffer(swapchain_image_data.framebuffer, nullptr);
    //         vulkanContext.disp.destroyImageView(swapchain_image_data.swapchainImageView, nullptr);
    //         vulkanContext.disp.destroySemaphore(swapchain_image_data.semaphoreFinished, nullptr);
    //     }
    //
    //     if (0 != salf::vk::detail::createSwapchain(vulkanContext)) return -1;
    //     if (0 != salf::vk::detail::createSwapchainImageData(vulkanContext, data)) return -1;
    //     return 0;
    // }
    constexpr float uiHeight = 1920.0f;
    constexpr float uiWidth = 1080.0f;
}

namespace salf::vk::detail {
    int recordCommandBuffer(VulkanContext &vulkanContext, uint32_t imageIndex, uint32_t elementCount) {
        FrameData &frame = vulkanContext.frames[vulkanContext.frameNumber % FRAMES_IN_FLIGHT];
        SwapchainImage &image = vulkanContext.swapchain.images[imageIndex];
        VkCommandBuffer cmd = frame.commandBuffer;
        const VkExtent2D extent = vulkanContext.swapchain.swapchain.extent;

        VkCommandBufferBeginInfo beginInfo = {};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if (vkBeginCommandBuffer(cmd, &beginInfo) != VK_SUCCESS) {
            util::logError("failed to begin command buffer");
            return -1;
        }

        VkImageMemoryBarrier2 toAttachment = {};
        toAttachment.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        toAttachment.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        toAttachment.srcAccessMask = 0;
        toAttachment.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        toAttachment.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        toAttachment.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        toAttachment.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        toAttachment.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toAttachment.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toAttachment.image = image.image;
        toAttachment.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

        VkDependencyInfo dependencyInfo = {};
        dependencyInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependencyInfo.imageMemoryBarrierCount = 1;
        dependencyInfo.pImageMemoryBarriers = &toAttachment;
        vkCmdPipelineBarrier2(cmd, &dependencyInfo);

        VkRenderingAttachmentInfo colorAttachment = {};
        colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        colorAttachment.imageView = image.imageView;
        colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAttachment.clearValue.color = {{0.0f, 0.0f, 0.0f, 1.0f}};

        VkRenderingInfo renderingInfo = {};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea = {{0, 0}, extent};
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachments = &colorAttachment;
        vkCmdBeginRendering(cmd, &renderingInfo);

        const float scale = std::min(extent.width / uiWidth, extent.height / uiHeight);
        const float vw = uiWidth * scale;
        const float vh = uiHeight * scale;
        VkViewport viewport = {(extent.width - vw) * 0.5f, (extent.height - vh) * 0.5f, vw, vh, 0.0f, 1.0f};
        VkRect2D scissor = {
            {(int32_t) std::floor(viewport.x), (int32_t) std::floor(viewport.y)},
            {(uint32_t) std::ceil(vw), (uint32_t) std::ceil(vh)}
        };
        scissor.extent.width = std::min(scissor.extent.width, extent.width - scissor.offset.x);
        scissor.extent.height = std::min(scissor.extent.height, extent.height - scissor.offset.y);
        vkCmdSetViewport(cmd, 0, 1, &viewport);
        vkCmdSetScissor(cmd, 0, 1, &scissor);

        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          vulkanContext.graphicsPipelines[static_cast<int>(GraphicsPipeline::TOP2D)]);

        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkanContext.element2DPipelineLayout, 0, 1,
                                &frame.element2DSet, 0, nullptr);

        Element2DPush pc = {
            {2.0f / uiWidth, 2.0f / uiHeight}, {vulkanContext.element2DAtlasWidth, vulkanContext.element2DAtlasHeight},
            vulkanContext.element2DSDFSpread
        };
        vkCmdPushConstants(cmd, vulkanContext.element2DPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(pc), &pc);

        vkCmdDraw(cmd, 4, elementCount, 0, 0);

        vkCmdEndRendering(cmd);

        VkImageMemoryBarrier2 toPresent = toAttachment;
        toPresent.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        toPresent.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        toPresent.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
        toPresent.dstAccessMask = 0;
        toPresent.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        VkDependencyInfo presentDep = {};
        presentDep.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        presentDep.imageMemoryBarrierCount = 1;
        presentDep.pImageMemoryBarriers = &toPresent;
        vkCmdPipelineBarrier2(cmd, &presentDep);

        if (vkEndCommandBuffer(cmd) != VK_SUCCESS) {
            util::logError("failed to record command buffer");
            return -1;
        }
        return 0;
    }
    int drawFrame(VulkanContext &vulkanContext) {
        return recordCommandBuffer(vulkanContext, 0, 0);
    }
}
