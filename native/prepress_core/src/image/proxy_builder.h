#pragma once

#include "image/image_buffer.h"

#include <cstdint>

namespace pp {

/**
 * Builds the RGBA8 preview sent to Dart.
 *
 * The proxy is always 8-bit, keeps the source aspect ratio, never upscales,
 * and preserves straight alpha. Alpha-aware area resampling avoids dark halos
 * around transparent edges.
 */
class ProxyBuilder {
public:
    static ImageBuffer build(const ImageBuffer& source, uint32_t max_dimension);
};

}  // namespace pp
