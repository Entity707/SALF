#pragma once
#include <array>
#include <string_view>

namespace salf::vk {
    constexpr std::string_view SHADER_DIRECTORY = "resources/shaders/";

    enum class GraphicsPipeline {
        TOP2D,
        BOTTOM2D,
        COUNT
    };

    enum class ComputePipeline {
        COUNT
    };

    constexpr std::array<std::array<std::string_view, 2>, static_cast<size_t>(GraphicsPipeline::COUNT)>
    graphicsShaderFiles = {
        {
            {"ui.vert", "ui.frag"},
            {"ui.vert", "ui.frag"}
        }
    };

    constexpr std::array<std::string_view, static_cast<size_t>(GraphicsPipeline::COUNT)> computeShaderFiles = {

    };
}
