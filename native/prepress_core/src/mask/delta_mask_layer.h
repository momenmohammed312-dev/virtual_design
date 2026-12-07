#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace pp {

/** Brush tiles are 256x256 in every mask layer (blueprint contract). */
constexpr uint32_t kMaskTileSize = 256;

/** One reversible tile edit produced by a brush stroke. */
struct TileChange {
    uint64_t tile_id = 0;
    bool had_before = false;
    std::vector<uint8_t> before;
    bool has_after = false;
    std::vector<uint8_t> after;
};

/**
 * Base mask plus sparse 256x256 override tiles.
 *
 * The base mask is immutable after construction. Tiles are allocated lazily
 * on the first stroke pixel they receive, and dropped again as soon as their
 * contents match the base, so erasing back to the original state frees the
 * memory. Values are canonical Ink=255 / Empty=0 only.
 */
class DeltaMaskLayer {
public:
    DeltaMaskLayer(uint32_t width, uint32_t height,
                   std::vector<uint8_t> base_mask);

    [[nodiscard]] uint32_t width() const noexcept { return width_; }
    [[nodiscard]] uint32_t height() const noexcept { return height_; }
    [[nodiscard]] uint32_t tiles_x() const noexcept { return tiles_x_; }
    [[nodiscard]] uint32_t tiles_y() const noexcept { return tiles_y_; }
    [[nodiscard]] size_t tile_count() const noexcept { return tiles_.size(); }

    [[nodiscard]] const std::vector<uint8_t>& base() const noexcept {
        return base_;
    }

    [[nodiscard]] uint64_t tile_id(uint32_t tile_x, uint32_t tile_y) const;
    [[nodiscard]] static uint64_t make_tile_id(uint32_t tile_x,
                                               uint32_t tile_y) noexcept;
    [[nodiscard]] bool has_tile(uint64_t tile_id) const;

    [[nodiscard]] uint8_t value_at(uint32_t x, uint32_t y) const;
    [[nodiscard]] std::vector<uint8_t> composite() const;

    /** Returns the tile bytes (stored override or a copy of the base tile). */
    [[nodiscard]] std::vector<uint8_t> tile_copy(uint64_t tile_id) const;

    /** True when `bytes` has exactly the base content for that tile. */
    [[nodiscard]] bool matches_base(uint64_t tile_id,
                                    const std::vector<uint8_t>& bytes) const;

    void set_tile(uint64_t tile_id, std::vector<uint8_t> bytes);
    void erase_tile(uint64_t tile_id);

private:
    [[nodiscard]] size_t base_offset(uint64_t tile_id, size_t tile_offset) const;

    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint32_t tiles_x_ = 0;
    uint32_t tiles_y_ = 0;
    std::vector<uint8_t> base_;
    std::map<uint64_t, std::vector<uint8_t>> tiles_;
};

}  // namespace pp
