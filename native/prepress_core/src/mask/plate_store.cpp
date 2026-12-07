#include "mask/plate_store.h"

#include "core/error.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace pp {

PlateStore::PlateStore(uint32_t width, uint32_t height, size_t undo_depth)
    : width_(width), height_(height), undo_depth_(undo_depth) {
    if (width_ == 0 || height_ == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "PlateStore: dimensions must be non-zero");
    }
}

size_t PlateStore::add_plate(std::vector<uint8_t> ink_mask) {
    plates_.push_back(Plate{DeltaMaskLayer(width_, height_, std::move(ink_mask)),
                            UndoStack(undo_depth_)});
    return plates_.size() - 1;
}

PlateStore::Plate& PlateStore::plate_at(size_t plate) {
    if (plate >= plates_.size()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "PlateStore: plate id is out of range");
    }
    return plates_[plate];
}

const PlateStore::Plate& PlateStore::plate_at(size_t plate) const {
    if (plate >= plates_.size()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "PlateStore: plate id is out of range");
    }
    return plates_[plate];
}

const DeltaMaskLayer& PlateStore::layer(size_t plate) const {
    return plate_at(plate).layer;
}

const std::vector<uint8_t>& PlateStore::base_mask(size_t plate) const {
    return plate_at(plate).layer.base();
}

uint8_t PlateStore::value_at(size_t plate, uint32_t x, uint32_t y) const {
    return plate_at(plate).layer.value_at(x, y);
}

std::vector<uint8_t> PlateStore::composite(size_t plate) const {
    return plate_at(plate).layer.composite();
}

size_t PlateStore::dirty_tile_count(size_t plate) const {
    return plate_at(plate).layer.tile_count();
}

void PlateStore::apply_stroke(size_t plate, std::span<const float> xy_points,
                              float radius, BrushMode mode) {
    Plate& target = plate_at(plate);
    std::vector<TileChange> changes =
        BrushEngine::apply_stroke(target.layer, xy_points, radius, mode);
    if (!changes.empty()) {
        target.undo.push(std::move(changes));
    }
}

bool PlateStore::can_undo(size_t plate) const {
    return plate_at(plate).undo.can_undo();
}

bool PlateStore::can_redo(size_t plate) const {
    return plate_at(plate).undo.can_redo();
}

size_t PlateStore::undo_depth(size_t plate) const {
    return plate_at(plate).undo.undo_depth();
}

size_t PlateStore::redo_depth(size_t plate) const {
    return plate_at(plate).undo.redo_depth();
}

void PlateStore::apply_changes(DeltaMaskLayer& layer,
                               const std::vector<TileChange>& changes,
                               bool forward) {
    for (const TileChange& change : changes) {
        const bool has_state = forward ? change.has_after : change.had_before;
        if (!has_state) {
            layer.erase_tile(change.tile_id);
            continue;
        }
        layer.set_tile(change.tile_id,
                       forward ? change.after : change.before);
    }
}

bool PlateStore::undo(size_t plate) {
    Plate& target = plate_at(plate);
    std::vector<TileChange> changes = target.undo.undo();
    if (changes.empty()) {
        return false;
    }
    apply_changes(target.layer, changes, false);
    return true;
}

bool PlateStore::redo(size_t plate) {
    Plate& target = plate_at(plate);
    std::vector<TileChange> changes = target.undo.redo();
    if (changes.empty()) {
        return false;
    }
    apply_changes(target.layer, changes, true);
    return true;
}

}  // namespace pp
