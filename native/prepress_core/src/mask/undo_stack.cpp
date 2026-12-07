#include "mask/undo_stack.h"

#include "core/error.h"

#include <cstddef>
#include <utility>
#include <vector>

namespace pp {

UndoStack::UndoStack(size_t max_depth) : max_depth_(max_depth) {
    if (max_depth_ == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "UndoStack: max_depth must be greater than zero");
    }
}

void UndoStack::push(std::vector<TileChange> changes) {
    if (changes.empty()) {
        return;
    }
    undo_.push_back(std::move(changes));
    while (undo_.size() > max_depth_) {
        undo_.pop_front();
    }
    redo_.clear();
}

std::vector<TileChange> UndoStack::undo() {
    if (undo_.empty()) {
        return {};
    }
    std::vector<TileChange> changes = std::move(undo_.back());
    undo_.pop_back();
    redo_.push_back(changes);
    return changes;
}

std::vector<TileChange> UndoStack::redo() {
    if (redo_.empty()) {
        return {};
    }
    std::vector<TileChange> changes = std::move(redo_.back());
    redo_.pop_back();
    undo_.push_back(changes);
    return changes;
}

void UndoStack::clear() {
    undo_.clear();
    redo_.clear();
}

}  // namespace pp
