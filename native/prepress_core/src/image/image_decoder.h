#pragma once

#include "image/image_buffer.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace pp {

/** Metadata parsed from the file header before any pixel allocation. */
struct ImageHeader {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t bit_depth = 0;
    uint32_t channels = 0;
    bool has_alpha = false;
    std::string format;
};

/**
 * Header-first image importer for PNG / JPEG / TIFF / BMP.
 *
 * decode() reads at most ImageLimits::max_file_bytes into memory, parses the
 * container header, validates the limits, and only then asks OpenCV to decode.
 * The result is always RGBA with straight alpha (8- or 16-bit).
 */
class ImageDecoder {
public:
    static ImageHeader read_header(const std::filesystem::path& path,
                                   const ImageLimits& limits);

    static ImageBuffer decode(const std::filesystem::path& path,
                              const ImageLimits& limits,
                              uint64_t max_decoded_bytes);
};

}  // namespace pp
