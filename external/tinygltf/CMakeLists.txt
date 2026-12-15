cmake_minimum_required(VERSION 3.10)

project(tinygltf_v3 C)

include(GNUInstallDirs)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED On)
set(CMAKE_C_EXTENSIONS Off)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(TINYGLTF3_INSTALL "Install tinygltf v3 files during install step" ON)

set(TINYGLTF3_INSTALL_DIR ${CMAKE_INSTALL_INCLUDEDIR})

if (TINYGLTF3_INSTALL)
  install(FILES
    tiny_gltf_v3.h
    tiny_gltf_v3.c
    tinygltf_json_c.h
    DESTINATION
    ${TINYGLTF3_INSTALL_DIR}
  )
endif ()
