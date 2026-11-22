#include "vkShaderCompiler.h"

#include <vulkan/vulkan_core.h>
#include <shaderc/shaderc.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "vkManager.h"
#include "../util/log.h"


namespace {
    std::string readFile(const std::string &relativePath) {
        std::filesystem::path path = std::filesystem::path(PROJECT_ROOT_DIR) / relativePath;
        std::ifstream file(path, std::ios::in);

        if (!file.is_open()) {
            salf::util::logError(("failed to open shader file" + path.string()).c_str());
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    std::vector<uint32_t> compileGLSLToSPIRV(const std::string &source, shaderc_shader_kind kind,
                                             const std::string &sourceName) {
        shaderc::Compiler compiler;
        shaderc::CompileOptions options;

        shaderc::SpvCompilationResult result = compiler.CompileGlslToSpv(source, kind, sourceName.c_str(), options);

        if (result.GetCompilationStatus() != shaderc_compilation_status_success) {
            throw std::runtime_error("Shader compilation error (" + sourceName + "):\n" + result.GetErrorMessage());
        }

        return {result.cbegin(), result.cend()};
    }
}
namespace salf::vk::detail {
    VkShaderModule createShaderModule(InitData &initData, std::string &relativePath, shaderc_shader_kind shaderKind) {

        std::string source = readFile(relativePath);
        std::string filename = std::filesystem::path(relativePath).filename().string();

        std::vector<uint32_t> spirv = compileGLSLToSPIRV(source, shaderKind, filename);

        VkShaderModuleCreateInfo create_info = {};
        create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        create_info.codeSize = spirv.size()*sizeof(uint32_t);
        create_info.pCode = spirv.data();

        VkShaderModule shaderModule;
        if (initData.disp.createShaderModule(&create_info, nullptr, &shaderModule) != VK_SUCCESS) {
            util::logError(("failed to create shader module for: " + relativePath).c_str());
        }

        return shaderModule;
    }
}
