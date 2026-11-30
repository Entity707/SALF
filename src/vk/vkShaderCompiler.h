#pragma once
#include <shaderc/shaderc.h>
#include <vulkan/vulkan_core.h>

#include "vkManager.h"

namespace salf::vk::detail {
    VkShaderModule createShaderModule(VulkanContext &vulkanContext, std::string_view relativePath,
                                      shaderc_shader_kind shaderKind);
}
