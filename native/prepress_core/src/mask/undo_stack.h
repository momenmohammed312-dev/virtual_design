#pragma once

#include "mask/delta_mask_layer.h"

#include <cstddef>
#include <deque>
#include <vector>

namespace pp {

/**
 * Undo/redo of tile diffs only.
 *
 * One push = one user action (a whole brush stroke), even when it touched many
 * 256x256 tiles. The oldest entries are dropped when `max_depth` is exceeded.
 */
class UndoStack {
public:
    explicit UndoStack(size_t max_depth = 32);

    void push(std::vector<TileChange> changes);

    [[nodiscard]] bool can_undo() const noexcept { return !undo_.empty(); }
    [[nodiscard]] bool can_redo() const noexcept { return !redo_.empty(); }
    [[nodiscard]] size_t undo_depth() const noexcept { return undo_.size(); }
    [[nodiscard]] size_t redo_depth() const noexcept { return redo_.size(); }

    /** Returns the changes to restore, or empty when nothing can be undone. */
    std::vector<TileChange> undo();
    /** Returns the changes to re-apply, or empty when nothing can be redone. */
    std::vector<TileChange> redo();

    void clear();

private:
    size_t max_depth_;
    std::deque<std::vector<TileChange>> undo_;
    std::deque<std::vector<TileChange>> redo_;
};

}  // namespace pp
