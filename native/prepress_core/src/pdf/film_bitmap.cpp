#include "pdf/film_bitmap.h"

#include "core/error.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace pp {

uint32_t film_bitmap_stride(uint32_t width) noexcept {
    return (width + 7U) / 8U;
}

std::vector<uint8_t> pack_film_bits(std::span<const uint8_t> ink_mask,
                                    uint32_t width, uint32_t height) {
    if (width == 0 || height == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "pack_film_bits: width and height must be non-zero");
    }
    const uint64_t expected =
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
    if (expected > 0xFFFFFFFFULL) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        "pack_film_bits: mask exceeds 4 G pixels");
    }
    if (ink_mask.size() != static_cast<size_t>(expected)) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "pack_film_bits: mask size does not match "
                        "width * height");
    }

    const uint32_t stride = film_bitmap_stride(width);
    std::vector<uint8_t> packed(
        static_cast<size_t>(stride) * static_cast<size_t>(height), 0);

    for (uint32_t y = 0; y < height; ++y) {
        const size_t source_row = static_cast<size_t>(y) * width;
        const size_t target_row = static_cast<size_t>(y) * stride;
        for (uint32_t x = 0; x < width; ++x) {
            const uint8_t value = ink_mask[source_row + x];
            if (value != 0 && value != 255) {
                throw CoreError(PP_ERR_INVALID_ARG,
                                "pack_film_bits: mask values must be 0 or 255");
            }
            if (value == 255) {
                packed[target_row + x / 8U] |= static_cast<uint8_t>(
                    0x80U >> (x % 8U));
            }
        }
    }
    return packed;
}

}  // namespace pp
