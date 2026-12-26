cmake_minimum_required(VERSION 3.21)
project(SkyDodgeLE VERSION 0.1.0 LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(WARNING "SkyDodgeLE targets Skyrim LE (32-bit / Win32). Configure with: cmake -B build -A Win32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(SKSE_DIR "${CMAKE_SOURCE_DIR}/extern/skse" CACHE PATH "Path to SKSE 1.7.3 source root")
set(SIMPLEINI_DIR "${CMAKE_SOURCE_DIR}/extern/simpleini" CACHE PATH "Path to SimpleIni headers")

set(PLUGIN_SOURCES
    src/Plugin.cpp
    src/Config.cpp
    src/BDIInterface.cpp
    src/InputHandler.cpp
    src/IFrameManager.cpp
    src/DodgeController.cpp
    src/NPCDodgeAI.cpp
)

set(PLUGIN_HEADERS
    src/pch.h
    src/Config.h
    src/BDIInterface.h
    src/InputHandler.h
    src/IFrameManager.h
    src/DodgeController.h
    src/NPCDodgeAI.h
)

add_library(${PROJECT_NAME} SHARED
    ${PLUGIN_SOURCES}
    ${PLUGIN_HEADERS}
    SkyDodgeLE.def
)

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${SKSE_DIR}"
    "${SKSE_DIR}/skse"
    "${SKSE_DIR}/common"
    "${SIMPLEINI_DIR}"
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    WIN32
    _WINDOWS
    _USRDLL
    SKYRIM_LE=1
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE
        /W3
        /MP
        /permissive-
        /Zc:inline
    )
    target_link_options(${PROJECT_NAME} PRIVATE
        /DEF:"${CMAKE_SOURCE_DIR}/SkyDodgeLE.def"
        /SUBSYSTEM:WINDOWS
    )
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
    PREFIX ""
    SUFFIX ".dll"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Data/SKSE/Plugins"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Data/SKSE/Plugins"
)
