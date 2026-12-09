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
find_package(lcms2 CONFIG REQUIRED)
find_package(unofficial-libharu CONFIG REQUIRED)
target_link_libraries(prepress_core PRIVATE
    opencv_core
    opencv_imgproc
    opencv_imgcodecs
)
target_compile_definitions(prepress_core PRIVATE PP_HAVE_OPENCV=1)

# ---------------------------------------------------------------------------
# Colour management module (W3)
#
# Kept as a static library so the internal colour tests can link it without
# exporting extra C ABI symbols. lcms2 is MIT and linked statically.
# ---------------------------------------------------------------------------
add_library(prepress_color STATIC
    src/color/color_manager.cpp
    src/color/delta_e2000.cpp
    src/color/icc_profile.cpp
)
target_include_directories(prepress_color
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(prepress_color PUBLIC lcms2::lcms2)
target_compile_definitions(prepress_color PRIVATE
    _SILENCE_CXX20_U8PATH_DEPRECATION_WARNING
)
if(MSVC)
    target_compile_options(prepress_color PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(prepress_color PRIVATE -Wall -Wextra -Wpedantic)
endif()

target_link_libraries(prepress_core PRIVATE prepress_color)

# ---------------------------------------------------------------------------
# Separation & classifier module (W4)
#
# Deterministic K-Means++ in Lab, Ignore White, fabric knockout, and the
# artwork classifier. OpenCV is used only for read-only feature extraction;
# clustering itself is plain C++ so it is reproducible and testable.
# ---------------------------------------------------------------------------
add_library(prepress_separation STATIC
    src/separation/artwork_classifier.cpp
    src/separation/kmeans.cpp
    src/separation/screen_optimizer.cpp
    src/separation/separation_engine.cpp
)
target_include_directories(prepress_separation
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(prepress_separation
    PUBLIC prepress_color
    PRIVATE opencv_core opencv_imgproc
)
target_compile_definitions(prepress_separation PRIVATE
    _SILENCE_CXX20_U8PATH_DEPRECATION_WARNING
)
if(MSVC)
    target_compile_options(prepress_separation PRIVATE
        /W4 /permissive- /EHsc /utf-8
    )
else()
    target_compile_options(prepress_separation PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

target_link_libraries(prepress_core PRIVATE prepress_separation)

# ---------------------------------------------------------------------------
# Mask editing module (W5)
#
# Canonical Ink=255 base masks, sparse 256x256 delta tiles, brush/eraser and
# tile-diff undo/redo. No third-party dependency: this module is pure C++.
# ---------------------------------------------------------------------------
add_library(prepress_mask STATIC
    src/mask/brush_engine.cpp
    src/mask/delta_mask_layer.cpp
    src/mask/plate_store.cpp
    src/mask/undo_stack.cpp
)
target_include_directories(prepress_mask
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
if(MSVC)
    target_compile_options(prepress_mask PRIVATE
        /W4 /permissive- /EHsc /utf-8
    )
else()
    target_compile_options(prepress_mask PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

target_link_libraries(prepress_core PRIVATE prepress_mask)

# ---------------------------------------------------------------------------
# Raster operations module (W6)
#
# Deterministic thresholding, connected-component despeckle, and morphology on
# canonical Ink=255 masks. OpenCV imgproc only; no new dependency and no ABI.
# ---------------------------------------------------------------------------
add_library(prepress_raster STATIC
    src/raster/raster_ops.cpp
)
target_include_directories(prepress_raster
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(prepress_raster PRIVATE opencv_core opencv_imgproc)
if(MSVC)
    target_compile_options(prepress_raster PRIVATE
        /W4 /permissive- /EHsc /utf-8
    )
else()
    target_compile_options(prepress_raster PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

target_link_libraries(prepress_core PRIVATE prepress_raster)

# ---------------------------------------------------------------------------
# Print geometry module (W7)
#
# Exact mm/px/pt conversions, film presets, printable margins and vector
# registration marks. Pure C++ with no third-party dependency; the only
# polarity flip stays in the future IPdfWriter (W8).
# ---------------------------------------------------------------------------
add_library(prepress_print STATIC
    src/print/print_geometry.cpp
)
target_include_directories(prepress_print
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
if(MSVC)
    target_compile_options(prepress_print PRIVATE
        /W4 /permissive- /EHsc /utf-8
    )
else()
    target_compile_options(prepress_print PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

target_link_libraries(prepress_core PRIVATE prepress_print)

# ---------------------------------------------------------------------------
# PDF film writer module (W8)
#
# IPdfWriter over libharu (zlib). This is the only place where the canonical
# Ink=255 mask is flipped to film polarity, and only through the PDF filter.
# ---------------------------------------------------------------------------
add_library(prepress_pdf STATIC
    src/pdf/film_bitmap.cpp
    src/pdf/libharu_writer.cpp
    src/pdf/preflight.cpp
)
target_include_directories(prepress_pdf
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(prepress_pdf
    PUBLIC prepress_print
    PRIVATE unofficial::libharu::hpdf
)
if(MSVC)
    target_compile_options(prepress_pdf PRIVATE
        /W4 /permissive- /EHsc /utf-8
    )
else()
    target_compile_options(prepress_pdf PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

target_link_libraries(prepress_core PRIVATE prepress_pdf)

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
# The ABI selftest exercises the public C contract; internal module tests link
# the static modules directly so no test-only ABI has to exist.
# ---------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    add_test(NAME prepress_abi_selftest COMMAND prepress_cli --selftest)

    add_executable(prepress_color_tests tests/color_tests.cpp)
    target_include_directories(prepress_color_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(prepress_color_tests PRIVATE prepress_color)
    if(MSVC)
        target_compile_options(prepress_color_tests PRIVATE
            /W4 /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(prepress_color_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME prepress_color_tests COMMAND prepress_color_tests)

    add_executable(prepress_separation_tests tests/separation_tests.cpp)
    target_include_directories(prepress_separation_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(prepress_separation_tests PRIVATE prepress_separation)
    if(MSVC)
        target_compile_options(prepress_separation_tests PRIVATE
            /W4 /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(prepress_separation_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME prepress_separation_tests COMMAND prepress_separation_tests)

    add_executable(prepress_optimizer_tests tests/screen_optimizer_tests.cpp)
    target_include_directories(prepress_optimizer_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(prepress_optimizer_tests PRIVATE prepress_separation)
    if(MSVC)
        target_compile_options(prepress_optimizer_tests PRIVATE
            /W4 /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(prepress_optimizer_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME prepress_optimizer_tests COMMAND prepress_optimizer_tests)

    add_executable(prepress_mask_tests tests/mask_tests.cpp)
    target_include_directories(prepress_mask_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(prepress_mask_tests PRIVATE prepress_mask)
    if(MSVC)
        target_compile_options(prepress_mask_tests PRIVATE
            /W4 /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(prepress_mask_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME prepress_mask_tests COMMAND prepress_mask_tests)

    add_executable(prepress_raster_tests tests/raster_tests.cpp)
    target_include_directories(prepress_raster_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(prepress_raster_tests PRIVATE prepress_raster)
    if(MSVC)
        target_compile_options(prepress_raster_tests PRIVATE
            /W4 /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(prepress_raster_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME prepress_raster_tests COMMAND prepress_raster_tests)

    add_executable(prepress_print_tests tests/print_geometry_tests.cpp)
    target_include_directories(prepress_print_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(prepress_print_tests PRIVATE prepress_print)
    if(MSVC)
        target_compile_options(prepress_print_tests PRIVATE
            /W4 /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(prepress_print_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME prepress_print_tests COMMAND prepress_print_tests)

    add_executable(prepress_pdf_tests tests/pdf_tests.cpp)
    target_include_directories(prepress_pdf_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(prepress_pdf_tests PRIVATE prepress_pdf)
    if(MSVC)
        target_compile_options(prepress_pdf_tests PRIVATE
            /W4 /permissive- /EHsc /utf-8
        )
    else()
        target_compile_options(prepress_pdf_tests PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME prepress_pdf_tests COMMAND prepress_pdf_tests)
endif()
