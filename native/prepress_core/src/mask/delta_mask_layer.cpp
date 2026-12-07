#include "mask/delta_mask_layer.h"

#include "core/error.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace pp {
namespace {

constexpr size_t kTileBytes =
    static_cast<size_t>(kMaskTileSize) * kMaskTileSize;

[[nodiscard]] bool is_mask_value(uint8_t value) noexcept {
    return value == 0 || value == 255;
}

}  // namespace

DeltaMaskLayer::DeltaMaskLayer(uint32_t width, uint32_t height,
                               std::vector<uint8_t> base_mask)
    : width_(width), height_(height) {
    if (width == 0 || height == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "DeltaMaskLayer: dimensions must be non-zero");
    }
    const uint64_t pixels =
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
    if (pixels > 0xFFFFFFFFULL) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        "DeltaMaskLayer: mask exceeds 4 G pixels");
    }
    if (base_mask.size() != static_cast<size_t>(pixels)) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "DeltaMaskLayer: base mask size does not match "
                        "width * height");
    }
    for (const uint8_t value : base_mask) {
        if (!is_mask_value(value)) {
            throw CoreError(PP_ERR_INVALID_ARG,
                            "DeltaMaskLayer: mask values must be 0 or 255");
        }
    }

    tiles_x_ = (width + kMaskTileSize - 1U) / kMaskTileSize;
    tiles_y_ = (height + kMaskTileSize - 1U) / kMaskTileSize;
    base_ = std::move(base_mask);
}

uint64_t DeltaMaskLayer::make_tile_id(uint32_t tile_x,
                                      uint32_t tile_y) noexcept {
    return (static_cast<uint64_t>(tile_y) << 32) |
           static_cast<uint64_t>(tile_x);
}

uint64_t DeltaMaskLayer::tile_id(uint32_t tile_x, uint32_t tile_y) const {
    if (tile_x >= tiles_x_ || tile_y >= tiles_y_) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "DeltaMaskLayer: tile coordinates are out of range");
    }
    return make_tile_id(tile_x, tile_y);
}

bool DeltaMaskLayer::has_tile(uint64_t tile) const {
    return tiles_.find(tile) != tiles_.end();
}

size_t DeltaMaskLayer::base_offset(uint64_t tile, size_t tile_offset) const {
    const uint32_t tile_x = static_cast<uint32_t>(tile & 0xFFFFFFFFULL);
    const uint32_t tile_y = static_cast<uint32_t>(tile >> 32);
    const uint32_t x = tile_x * kMaskTileSize +
                       static_cast<uint32_t>(tile_offset % kMaskTileSize);
    const uint32_t y = tile_y * kMaskTileSize +
                       static_cast<uint32_t>(tile_offset / kMaskTileSize);
    if (x >= width_ || y >= height_) {
        return base_.size();
    }
    return static_cast<size_t>(y) * width_ + x;
}

uint8_t DeltaMaskLayer::value_at(uint32_t x, uint32_t y) const {
    if (x >= width_ || y >= height_) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "DeltaMaskLayer: pixel is out of range");
    }
    const uint64_t tile = make_tile_id(x / kMaskTileSize, y / kMaskTileSize);
    const auto found = tiles_.find(tile);
    if (found == tiles_.end()) {
        return base_[static_cast<size_t>(y) * width_ + x];
    }
    const size_t offset =
        static_cast<size_t>(y % kMaskTileSize) * kMaskTileSize +
        (x % kMaskTileSize);
    return found->second[offset];
}

std::vector<uint8_t> DeltaMaskLayer::composite() const {
    std::vector<uint8_t> output = base_;
    for (const auto& [tile, bytes] : tiles_) {
        const uint32_t tile_x = static_cast<uint32_t>(tile & 0xFFFFFFFFULL);
        const uint32_t tile_y = static_cast<uint32_t>(tile >> 32);
        for (uint32_t local_y = 0; local_y < kMaskTileSize; ++local_y) {
            const uint32_t y = tile_y * kMaskTileSize + local_y;
            if (y >= height_) {
                break;
            }
            for (uint32_t local_x = 0; local_x < kMaskTileSize; ++local_x) {
                const uint32_t x = tile_x * kMaskTileSize + local_x;
                if (x >= width_) {
                    break;
                }
                const size_t source =
                    static_cast<size_t>(local_y) * kMaskTileSize + local_x;
                output[static_cast<size_t>(y) * width_ + x] = bytes[source];
            }
        }
    }
    return output;
}

std::vector<uint8_t> DeltaMaskLayer::tile_copy(uint64_t tile) const {
    const auto found = tiles_.find(tile);
    if (found != tiles_.end()) {
        return found->second;
    }

    std::vector<uint8_t> bytes(kTileBytes, 0);
    for (size_t offset = 0; offset < kTileBytes; ++offset) {
        const size_t index = base_offset(tile, offset);
        if (index < base_.size()) {
            bytes[offset] = base_[index];
        }
    }
    return bytes;
}

bool DeltaMaskLayer::matches_base(
    uint64_t tile, const std::vector<uint8_t>& bytes) const {
    if (bytes.size() != kTileBytes) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "DeltaMaskLayer: tile must be 256x256 bytes");
    }
    for (size_t offset = 0; offset < kTileBytes; ++offset) {
        const size_t index = base_offset(tile, offset);
        const uint8_t base_value =
            index < base_.size() ? base_[index] : 0;
        if (bytes[offset] != base_value) {
            return false;
        }
    }
    return true;
}

void DeltaMaskLayer::set_tile(uint64_t tile, std::vector<uint8_t> bytes) {
    if (bytes.size() != kTileBytes) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "DeltaMaskLayer: tile must be 256x256 bytes");
    }
    for (const uint8_t value : bytes) {
        if (!is_mask_value(value)) {
            throw CoreError(PP_ERR_INVALID_ARG,
                            "DeltaMaskLayer: tile values must be 0 or 255");
        }
    }
    if (matches_base(tile, bytes)) {
        tiles_.erase(tile);
        return;
    }
    tiles_[tile] = std::move(bytes);
}

void DeltaMaskLayer::erase_tile(uint64_t tile) {
    tiles_.erase(tile);
}

}  // namespace pp
