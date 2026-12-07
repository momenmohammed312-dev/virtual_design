#pragma once

#include <cstdint>
#include <vector>

namespace pp {

/** Pixel layout of a decoded image buffer. */
enum class ImageFormat : uint32_t {
    rgba8 = 1,
    rgba16 = 2,
};

/**
 * Full-resolution image owned by C++.
 *
 * Contract:
 *  - Channel order is RGBA (not OpenCV's BGRA).
 *  - Alpha is straight (not premultiplied).
 *  - Rows are tightly packed; stride_bytes() == width * 4 * bytes_per_channel.
 */
struct ImageBuffer {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t source_channels = 0;
    uint32_t bit_depth = 0;
    bool has_alpha = false;
    ImageFormat format = ImageFormat::rgba8;
    std::vector<uint8_t> pixels;

    [[nodiscard]] bool empty() const noexcept {
        return width == 0 || height == 0 || pixels.empty();
    }

    [[nodiscard]] uint32_t bytes_per_channel() const noexcept {
        return format == ImageFormat::rgba16 ? 2U : 1U;
    }

    [[nodiscard]] uint64_t stride_bytes() const noexcept {
        return static_cast<uint64_t>(width) * 4U * bytes_per_channel();
    }

    [[nodiscard]] uint64_t byte_size() const noexcept {
        return stride_bytes() * height;
    }
};

/** Dimensions and source metadata, without the pixel storage. */
struct ImageInfo {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t source_channels = 0;
    uint32_t bit_depth = 0;
    bool has_alpha = false;
};

/**
 * Header-first safety limits. Defaults follow the v2 blueprint: reject files
 * above 25,000 px per side or 300 MP before decoding.
 */
struct ImageLimits {
    uint32_t min_dimension = 1;
    uint32_t max_dimension = 25'000;
    uint64_t max_pixels = 300'000'000;
    uint64_t max_file_bytes = 512ULL * 1024ULL * 1024ULL;
};

}  // namespace pp
