#include "vkRender.h"

#include <cstdint>
#include <algorithm>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <vulkan/vulkan_core.h>

#include "vkInit.h"
#include "vkManager.h"
#include "../util/log.h"
#include "threads/thread.h"
#include "threads/threadProfiler.h"
#include "vkPipelines.h"

namespace {
    constexpr float uiHeight = 1080.0f;
    constexpr float uiWidth = 1920.0f;
    uint8_t framesEmptyCounter = 0;

    int recreateElement2DSSBO(salf::vk::detail::VulkanContext& vulkanContext, salf::vk::detail::FrameData& frame,
                              uint32_t newCapacity) {
        vmaDestroyBuffer(vulkanContext.allocator, frame.element2DSSBO.buffer, frame.element2DSSBO.allocation);

        frame.element2DSSBO = salf::vk::detail::createMappedBuffer(vulkanContext.allocator,
                                                                   static_cast<VkDeviceSize>(newCapacity) * sizeof(
                                                                       salf::vk::Element2D),
                                                                   VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
        if (!frame.element2DSSBO.buffer) return -1;
        frame.element2DCapacity = newCapacity;

        VkDescriptorBufferInfo bufferInfo = {};
        bufferInfo.buffer = frame.element2DSSBO.buffer;
        bufferInfo.offset = 0;
        bufferInfo.range = VK_WHOLE_SIZE;

        VkWriteDescriptorSet write = {};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = frame.element2DSet;
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo = &bufferInfo;

        vkUpdateDescriptorSets(vulkanContext.device, 1, &write, 0, nullptr);
        return 0;
    }
}

namespace salf::vk::detail {
    int recordCommandBuffer(VulkanContext& vulkanContext, uint32_t imageIndex, uint32_t elementCount) {
        FrameData& frame = vulkanContext.frames[vulkanContext.frameNumber % FRAMES_IN_FLIGHT];
        SwapchainImage& image = vulkanContext.swapchain.images[imageIndex];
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
            {std::max(0, (int32_t)std::floor(viewport.x)), std::max(0, (int32_t)std::floor(viewport.y))},
            {(uint32_t)std::ceil(vw), (uint32_t)std::ceil(vh)}
        };
        scissor.extent.width = std::min(scissor.extent.width, extent.width - scissor.offset.x);
        scissor.extent.height = std::min(scissor.extent.height, extent.height - scissor.offset.y);
        vkCmdSetViewport(cmd, 0, 1, &viewport);
        vkCmdSetScissor(cmd, 0, 1, &scissor);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          vulkanContext.graphicsPipelines[static_cast<int>(GraphicsPipeline::TOP2D)]);

        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, vulkanContext.element2DPipelineLayout, 0, 1,
                                &frame.element2DSet, 0, nullptr);

        Element2DPush push = {
            {2.0f / uiWidth, 2.0f / uiHeight}, {vulkanContext.element2DAtlasWidth, vulkanContext.element2DAtlasHeight},
            vulkanContext.element2DSDFSpread
        };
        vkCmdPushConstants(cmd, vulkanContext.element2DPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push),
                           &push);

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

    int recreateSwapchain(VulkanContext& vulkanContext, thread::FrameRateData& frameData) {
        auto time = thread::detail::getTime();
        vkDeviceWaitIdle(vulkanContext.device);
        for (auto& image : vulkanContext.swapchain.images) {
            vkDestroyImageView(vulkanContext.device, image.imageView, nullptr);
            vkDestroySemaphore(vulkanContext.device, image.renderFinishedSemaphore, nullptr);
        }
        vulkanContext.swapchain.images.clear();

        int result = createSwapchain(vulkanContext);
        if (result == 0) result = createSwapchainImageData(vulkanContext);

        frameData.swapchain = thread::detail::getTime() - time;
        thread::ThreadProfiler::getInstance().clearHistory();
        return result;
    }

    int drawFrame(VulkanContext& vulkanContext, thread::FrameRateData& frameData) {
        FrameData& frame = vulkanContext.frames[vulkanContext.frameNumber % FRAMES_IN_FLIGHT];
        auto t0 = thread::detail::getTime();
        vkWaitForFences(vulkanContext.device, 1, &frame.inFlightFence, VK_TRUE, UINT64_MAX);
        auto t1 = thread::detail::getTime();
        frameData.fence = t1 - t0;
        uint32_t imageIndex = 0;
        VkResult result = vkAcquireNextImageKHR(vulkanContext.device, vulkanContext.swapchain.swapchain, UINT64_MAX,
                                                frame.imageAvailableSemaphore, VK_NULL_HANDLE, &imageIndex);
        auto t2 = thread::detail::getTime();
        frameData.acquire = t2 - t1;
        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            return recreateSwapchain(vulkanContext, frameData);

        }
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) return -1;
        vkResetFences(vulkanContext.device, 1, &frame.inFlightFence);

        const uint32_t elementCount = static_cast<uint32_t>(vulkanContext.elements.size());

        if (elementCount > frame.element2DCapacity) {
            framesEmptyCounter = 0;
            uint32_t newCapacity = std::max(elementCount,
                                            static_cast<uint32_t>(std::ceil(frame.element2DCapacity * 1.5)));

            if (recreateElement2DSSBO(vulkanContext, frame, newCapacity) != 0) return -1;
        } else if (elementCount < frame.element2DCapacity * 0.33 && frame.element2DCapacity > 16384) {
            framesEmptyCounter++;
            if (framesEmptyCounter > 200) {
                framesEmptyCounter = 0;
                if (recreateElement2DSSBO(vulkanContext, frame,
                                          std::max(static_cast<uint32_t>(std::ceil(frame.element2DCapacity * 0.5)),
                                                   16384u)) != 0) return -1;
            }
        } else {
            framesEmptyCounter = 0;
        }

        if (elementCount > 0) {
            memcpy(frame.element2DSSBO.info.pMappedData, vulkanContext.elements.data(),
                   static_cast<size_t>(elementCount) * sizeof(Element2D));
        }

        vkResetCommandBuffer(frame.commandBuffer, 0);
        if (recordCommandBuffer(vulkanContext, imageIndex, elementCount) != 0) return -1;

        SwapchainImage& swapchainImage = vulkanContext.swapchain.images[imageIndex];

        VkSemaphoreSubmitInfo waitInfo{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
        waitInfo.semaphore = frame.imageAvailableSemaphore;
        waitInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

        VkSemaphoreSubmitInfo signalInfo{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
        signalInfo.semaphore = swapchainImage.renderFinishedSemaphore;
        signalInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;

        VkCommandBufferSubmitInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
        commandInfo.commandBuffer = frame.commandBuffer;

        VkSubmitInfo2 submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
        submitInfo.waitSemaphoreInfoCount = 1;
        submitInfo.pWaitSemaphoreInfos = &waitInfo;
        submitInfo.commandBufferInfoCount = 1;
        submitInfo.pCommandBufferInfos = &commandInfo;
        submitInfo.signalSemaphoreInfoCount = 1;
        submitInfo.pSignalSemaphoreInfos = &signalInfo;
        auto t3 = thread::detail::getTime();
        frameData.record = t3 - t2;
        if (vkQueueSubmit2(vulkanContext.graphicsQueue, 1, &submitInfo, frame.inFlightFence) != VK_SUCCESS) return -1;
        auto t4 = thread::detail::getTime();
        frameData.submit = t4 - t3;
        VkSwapchainKHR swapchainHandle = vulkanContext.swapchain.swapchain;
        VkPresentInfoKHR presentInfo{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &swapchainImage.renderFinishedSemaphore;
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchainHandle;
        presentInfo.pImageIndices = &imageIndex;
        result = vkQueuePresentKHR(vulkanContext.presentQueue, &presentInfo);
        auto t5 = thread::detail::getTime();

        frameData.present = t5 - t4;

        vulkanContext.frameNumber++;
        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            return recreateSwapchain(vulkanContext, frameData);
        }
        if (result == VK_SUBOPTIMAL_KHR) {

            VkSurfaceCapabilitiesKHR caps;
            vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vulkanContext.physicalDevice, vulkanContext.surface, &caps);
            if (caps.currentExtent.width != vulkanContext.swapchain.swapchain.extent.width || caps.currentExtent.height
                != vulkanContext.swapchain.swapchain.extent.height) {
                return recreateSwapchain(vulkanContext, frameData);
            }
            return 0;
        }
        return result == VK_SUCCESS ? 0 : -1;
    }
}
