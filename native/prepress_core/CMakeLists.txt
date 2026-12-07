cmake_minimum_required(VERSION 3.21)

project(prepress_core VERSION 0.1.0 LANGUAGES CXX)

# ---------------------------------------------------------------------------
# Toolchain contract (see AGENTS.md sections 5 and 7)
# ---------------------------------------------------------------------------
if(NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(PP_CORE_VERSION_STRING "${PROJECT_VERSION}-dev.0")

# Keep the layout predictable for tool/build_native.ps1:
#   build/bin/<Config>/prepress_core.dll
#   build/bin/<Config>/prepress_cli.exe
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# ---------------------------------------------------------------------------
# Core shared library
# ---------------------------------------------------------------------------
add_library(prepress_core SHARED
    src/core/engine.cpp
    src/core/project.cpp
    src/image/image_decoder.cpp
    src/image/proxy_builder.cpp
)
add_library(prepress::core ALIAS prepress_core)

target_include_directories(prepress_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_compile_definitions(prepress_core PRIVATE
    PP_CORE_BUILD=1
    "PP_VERSION_STRING=\"${PP_CORE_VERSION_STRING}\""
    _SILENCE_CXX20_U8PATH_DEPRECATION_WARNING
)

# ---------------------------------------------------------------------------
# Native dependencies (W2+)
#
# vcpkg manifest mode supplies these through tool/build_native.ps1. OpenCV is
# linked statically (x64-windows-static-md), so only prepress_core.dll ships.
# Licenses: OpenCV Apache-2.0, Little CMS MIT, libharu zlib. No GPL.
# ---------------------------------------------------------------------------
find_package(OpenCV CONFIG REQUIRED COMPONENTS core imgproc imgcodecs)
target_link_libraries(prepress_core PRIVATE
    opencv_core
    opencv_imgproc
    opencv_imgcodecs
)
target_compile_definitions(prepress_core PRIVATE PP_HAVE_OPENCV=1)

if(MSVC)
    target_compile_options(prepress_core PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(prepress_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# ABI selftest CLI
# ---------------------------------------------------------------------------
add_executable(prepress_cli tools/prepress_cli.cpp)
target_link_libraries(prepress_cli PRIVATE prepress_core)

if(MSVC)
    target_compile_options(prepress_cli PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(prepress_cli PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Tests
#
# W1 has no third-party dependencies. W2/W3/W8 will add optional
# find_package(...) calls guarded by PP_HAVE_* switches, never a hard
# requirement for the lifecycle target.
# ---------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    add_test(NAME prepress_abi_selftest COMMAND prepress_cli --selftest)
endif()
