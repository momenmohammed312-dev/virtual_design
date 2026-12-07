#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace pp {

/**
 * Packs a canonical Ink=255 / Empty=0 mask into CCITT-ready 1-bit rows.
 *
 * A set bit starts a black run in libharu's CCITT encoder. The writer then
 * selects BlackIs1 per plate: false for positive film (black runs decode to
 * sample 0, which DeviceGray renders black, i.e. film Ink=0) and true for
 * negative film. The canonical mask is never inverted in place; rows are
 * MSB-first and padded to a byte boundary with zeros.
 */
[[nodiscard]] std::vector<uint8_t> pack_film_bits(
    std::span<const uint8_t> ink_mask, uint32_t width, uint32_t height);

[[nodiscard]] uint32_t film_bitmap_stride(uint32_t width) noexcept;

}  // namespace pp
