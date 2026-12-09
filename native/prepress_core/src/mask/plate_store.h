#pragma once

#include "mask/brush_engine.h"
#include "mask/delta_mask_layer.h"
#include "mask/undo_stack.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace pp {

/**
 * Owns every plate of one project.
 *
 * Each plate is an immutable Ink=255/Empty=0 base mask plus a sparse delta
 * layer and its own undo history. Brush strokes never copy the full-res mask;
 * Undo/Redo replay only the 256x256 tiles the stroke touched.
 */
class PlateStore {
public:
    PlateStore(uint32_t width, uint32_t height, size_t undo_depth = 32);

    /** Adds an immutable base plate; returns its id (0-based, in order). */
    size_t add_plate(std::vector<uint8_t> ink_mask);

    /**
     * Replaces the base mask of `plate`; clears its delta tiles and undo
     * history. Other plates are untouched. Used by the Screen Optimizer after
     * two masks are OR-ed.
     */
    void reset_plate(size_t plate, std::vector<uint8_t> ink_mask);

    /**
     * Inserts `ink_mask` at `index`; ids at and after `index` shift by one.
     * The new plate starts with an empty delta layer and undo history.
     */
    void insert_plate(size_t index, std::vector<uint8_t> ink_mask);

    /** Removes the plate at `plate`; ids after it shift down by one. */
    void erase_plate(size_t plate);

    /**
     * Restores two base masks in one step: `keep_mask` replaces the plate at
     * `keep`, and `merge_mask` is inserted at `insert_index`. Both replacement
     * layers are constructed before the store is touched, so a failed
     * allocation leaves the store unchanged. Used by plate split.
     */
    void restore_plates(size_t keep, std::vector<uint8_t> keep_mask,
                        size_t insert_index, std::vector<uint8_t> merge_mask);

    /** Reserves storage so a later insert_plate does not reallocate. */
    void reserve_plates(size_t count);

    [[nodiscard]] size_t plate_count() const noexcept { return plates_.size(); }
    [[nodiscard]] uint32_t width() const noexcept { return width_; }
    [[nodiscard]] uint32_t height() const noexcept { return height_; }

    [[nodiscard]] const DeltaMaskLayer& layer(size_t plate) const;
    [[nodiscard]] const std::vector<uint8_t>& base_mask(size_t plate) const;
    [[nodiscard]] uint8_t value_at(size_t plate, uint32_t x, uint32_t y) const;
    /** Full-resolution mask with the delta layer applied (Ink=255). */
    [[nodiscard]] std::vector<uint8_t> composite(size_t plate) const;
    [[nodiscard]] size_t dirty_tile_count(size_t plate) const;

    void apply_stroke(size_t plate, std::span<const float> xy_points,
                      float radius, BrushMode mode);

    [[nodiscard]] bool can_undo(size_t plate) const;
    [[nodiscard]] bool can_redo(size_t plate) const;
    [[nodiscard]] size_t undo_depth(size_t plate) const;
    [[nodiscard]] size_t redo_depth(size_t plate) const;
    bool undo(size_t plate);
    bool redo(size_t plate);

private:
    struct Plate {
        DeltaMaskLayer layer;
        UndoStack undo;
    };

    [[nodiscard]] Plate& plate_at(size_t plate);
    [[nodiscard]] const Plate& plate_at(size_t plate) const;
    void apply_changes(DeltaMaskLayer& layer,
                       const std::vector<TileChange>& changes, bool forward);

    uint32_t width_ = 0;
    uint32_t height_ = 0;
    size_t undo_depth_ = 32;
    std::vector<Plate> plates_;
};

}  // namespace pp
