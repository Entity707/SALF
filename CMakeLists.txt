cmake_minimum_required(VERSION 4.4)
project(SALF LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Vulkan REQUIRED)
message(STATUS "Vulkan_LIBRARY = ${Vulkan_LIBRARY}")
message(STATUS "ENV{VULKAN_SDK} = $ENV{VULKAN_SDK}")

set(ABSL_PROPAGATE_CXX_STD ON CACHE BOOL "" FORCE)
set(ABSL_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ABSL_USE_GOOGLETEST_HEAD OFF CACHE BOOL "" FORCE)
set(ABSL_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(external/abseil EXCLUDE_FROM_ALL)

set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_POWER OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_VULKAN ON CACHE BOOL "" FORCE)
set(SDL_ASSERTIONS "release" CACHE STRING "" FORCE)#[[disabled, enabled, release, and paranoid]]
set(SDL_ASSEMBLY ON CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory(external/sdl3 EXCLUDE_FROM_ALL)

set(GLM_TEST_ENABLE OFF CACHE BOOL "" FORCE)
add_subdirectory(external/glm EXCLUDE_FROM_ALL)

set(HWY_ENABLE_CONTRIB OFF CACHE BOOL "" FORCE)
set(HWY_ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(HWY_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(HWY_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(external/highway EXCLUDE_FROM_ALL)

set(HWINFO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(HWINFO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(external/hwinfo EXCLUDE_FROM_ALL)

set(MINIAUDIO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(MINIAUDIO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/miniaudio EXCLUDE_FROM_ALL)

add_library(stb INTERFACE)
target_include_directories(stb INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/external/stb/include)

set(QUILL_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QUILL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(QUILL_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(QUILL_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(external/quill EXCLUDE_FROM_ALL)

set(TF_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TF_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TF_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/taskflow EXCLUDE_FROM_ALL)

set(TINYGLTF_BUILD_LOADER_EXAMPLE OFF CACHE BOOL "" FORCE)
set(TINYGLTF_HEADER_ONLY ON CACHE BOOL "" FORCE)
set(TINYGLTF_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(external/tinygltf EXCLUDE_FROM_ALL)

set(VK_BOOTSTRAP_TEST OFF CACHE BOOL "" FORCE)
set(VK_BOOTSTRAP_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(external/vk-bootstrap EXCLUDE_FROM_ALL)

set(VMA_BUILD_DOCUMENTATION OFF CACHE BOOL "" FORCE)
set(VMA_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(external/VulkanMemoryAllocator EXCLUDE_FROM_ALL)

add_subdirectory(external/glaze EXCLUDE_FROM_ALL)

set(SHADERC_SKIP_TESTS ON CACHE BOOL "" FORCE)
set(SHADERC_SKIP_EXAMPLES ON CACHE BOOL "" FORCE)
set(SHADERC_SKIP_EXECUTABLES ON CACHE BOOL "" FORCE)
set(SHADERC_SKIP_COPYRIGHT_CHECK ON CACHE BOOL "" FORCE)
set(SHADERC_ENABLE_SHARED_CRT ON CACHE BOOL "" FORCE)

set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(SKIP_GLSLANG_INSTALL ON CACHE BOOL "" FORCE)

add_subdirectory(external/shaderc EXCLUDE_FROM_ALL)

if (WIN32)
    set(HWLOC_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(HWLOC_WITH_LIBXML2 OFF CACHE BOOL "" FORCE)
    set(HWLOC_WITH_CAIRO OFF CACHE BOOL "" FORCE)
    set(HWLOC_WITH_IO OFF CACHE BOOL "" FORCE)

    add_subdirectory(external/hwloc/contrib/windows-cmake EXCLUDE_FROM_ALL)

    if (TARGET libhwloc AND NOT TARGET hwloc)
        add_library(hwloc ALIAS libhwloc)
    endif ()
else ()
    include(ExternalProject)
    set(HWLOC_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/hwloc-build")
    set(HWLOC_INSTALL_DIR "${HWLOC_PREFIX}/install")
    set(HWLOC_BUILD_DIR "${HWLOC_PREFIX}/src/hwloc_external-build")
    set(HWLOC_LIBRARY "${HWLOC_BUILD_DIR}/hwloc/.libs/libhwloc_embedded.a")

    set(HWLOC_INCLUDE_DIRS
            "${CMAKE_CURRENT_SOURCE_DIR}/external/hwloc/include"
            "${HWLOC_BUILD_DIR}/include"
    )
    file(MAKE_DIRECTORY "${HWLOC_BUILD_DIR}/include")

    ExternalProject_Add(hwloc_external
            SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/hwloc"
            PREFIX "${HWLOC_PREFIX}"
            CONFIGURE_COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/external/hwloc/configure"
            --prefix=${HWLOC_INSTALL_DIR}
            --enable-embedded-mode
            --enable-static
            --disable-shared
            --disable-cairo
            --disable-libxml2
            --disable-io
            BUILD_COMMAND make -j
            INSTALL_COMMAND ""
            BUILD_BYPRODUCTS "${HWLOC_LIBRARY}"
    )

    add_library(hwloc STATIC IMPORTED GLOBAL)
    set_target_properties(hwloc PROPERTIES
            IMPORTED_LOCATION "${HWLOC_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${HWLOC_INCLUDE_DIRS}"
    )
    add_dependencies(hwloc hwloc_external)
endif ()


add_library(moodyCamel INTERFACE)
target_include_directories(moodyCamel INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/external/moodyCamel/include")


add_library(frozen INTERFACE)
target_include_directories(frozen INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/external/frozen/include")

add_executable(SALF MACOSX_BUNDLE
        src/main.cpp
        src/gameCore.cpp
        src/gameCore.h
        src/math/fixed.h
        src/math/fastMath.cpp
        src/math/fastMath.h
        src/screens/screen.h
        src/util/log.cpp
        src/util/log.h
        src/vk/vkInit.cpp
        src/vk/vkInit.h
        src/vk/vkRender.cpp
        src/vk/vkRender.h
        src/vk/vkManager.cpp
        src/vk/vkManager.h
        src/vk/vkCleanup.cpp
        src/vk/vkCleanup.h
        src/vk/vkShaderCompiler.cpp
        src/vk/vkShaderCompiler.h
        src/vk/vkPipelines.h
        src/input/eventHandler.cpp
        src/input/eventHandler.h
        src/threads/pollThread.cpp
        src/threads/pollThread.h
        src/threads/renderThread.cpp
        src/threads/renderThread.h
        src/threads/logicThread.cpp
        src/threads/logicThread.h
        src/threads/thread.h
        src/threads/thread.cpp
        src/threads/threadProfiler.cpp
        src/threads/threadProfiler.h
        src/threads/threadAffinity.cpp
        src/threads/threadAffinity.h
        src/ui/uiManager.cpp
        src/ui/uiManager.h
        src/ui/uiElement.cpp
        src/ui/uiElement.h
        src/vk/vkFont.cpp
        src/vk/vkFont.h
        src/threads/uiThread.cpp
        src/threads/uiThread.h
        src/threads/concurrency.h
)

add_executable(generateSinCache
        tools/sinCacheGenerator.cpp
)
add_executable(generateAtanCache
        tools/atanCacheGenerator.cpp
)


target_compile_definitions(SALF PRIVATE
        GLM_FORCE_RADIANS
        GLM_FORCE_DEPTH_ZERO_TO_ONE
        TINYGLTF_NO_INCLUDE_JSON
        $<$<PLATFORM_ID:Windows>:NOMINMAX WIN32_LEAN_AND_MEAN>
)

target_include_directories(SALF PRIVATE
        external/tinygltf
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(SALF PRIVATE
        Vulkan::Vulkan
        SDL3::SDL3-static
        vk-bootstrap::vk-bootstrap
        GPUOpen::VulkanMemoryAllocator
        glm::glm
        Taskflow::Taskflow
        hwy
        lfreist-hwinfo::hwinfo
        hwloc
        quill::quill
        miniaudio
        absl::flat_hash_map
        absl::flat_hash_set
        absl::inlined_vector
        moodyCamel
        frozen
        stb
        glaze::glaze
        shaderc_combined
        ${CMAKE_DL_LIBS}
)

target_compile_definitions(SALF PRIVATE PROJECT_ROOT_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

if (APPLE)
    target_link_libraries(SALF PRIVATE
            "-framework IOKit"
            "-framework CoreFoundation"
            "-framework CoreAudio"
            "-framework AudioToolbox"
    )
    get_filename_component(VULKAN_LIB_DIR "${Vulkan_LIBRARY}" DIRECTORY)
    set_target_properties(SALF PROPERTIES
            BUILD_RPATH "${VULKAN_LIB_DIR}")
    set_target_properties(SALF PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.ryan.salf"
)
endif ()
if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(SALF PRIVATE /Zc:preprocessor)
endif ()

