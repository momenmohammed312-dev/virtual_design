#pragma once

#include "prepress_c_api.h"

#include "core/error.h"
#include "image/image_buffer.h"
#include "mask/plate_store.h"
#include "separation/screen_optimizer.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/**
 * Internal engine state. The C header only exposes an opaque pointer.
 * Keep this definition private to the native target.
 */
struct PPEngine_T {
    uint32_t max_threads = 1;
    uint64_t ram_budget_bytes = 0;
};

/**
 * Minimal synchronous job. W2 import completes before returning; the handle is
 * owned by the project and stays valid until pp_project_destroy.
 */
struct PPJob_T {
    uint64_t id = 0;
    std::atomic<bool> cancelled{false};
    std::atomic<float> progress{0.0F};
};

/** Metadata for one plate; mirrors PPPlateInfo minus the version header. */
struct PPPlateMeta {
    uint32_t plate_id = 0;
    std::string ink_name;
    uint32_t ink_kind = PP_PLATE_KIND_SPOT;
    uint32_t ink_rgb = 0;
    uint32_t enabled = 1;
    float lpi = 0.0F;
    float angle_deg = 0.0F;
    uint32_t dot_shape = 0;
    uint32_t coverage_permille = 0;
    /** Representative Lab colour; internal only, used by the optimizer. */
    pp::LabColor ink_lab{};
};

/**
 * One reversible Screen Optimizer merge. The masks are the pre-merge
 * composites, so split restores both plates exactly (brush edits made after
 * the merge are intentionally discarded).
 */
struct PPMergeRecord {
    uint32_t keep_index_before = 0;
    uint32_t merge_index_before = 0;
    PPPlateMeta absorbed_meta;
    std::vector<uint8_t> keep_mask_before;
    std::vector<uint8_t> merge_mask_before;
};

/**
 * One reversible command. Either an inverse JSON command to replay, or a
 * full-mask snapshot to restore (mask cleanup ops), never both.
 */
struct PPCommandUndoEntry {
    std::string json;
    bool has_snapshot = false;
    uint32_t snapshot_plate = 0;
    std::vector<uint8_t> snapshot_mask;
};

struct PPProject_T {
    PPEngine_T* engine = nullptr;
    PPJob_T job;
    std::string source_path;
    std::shared_ptr<pp::ImageBuffer> image;
    std::shared_ptr<pp::ImageBuffer> proxy;

    /** Full-resolution Ink=255 masks; replaced by every separation. */
    std::unique_ptr<pp::PlateStore> plates;
    std::vector<PPPlateMeta> plate_meta;

    /** Suggestions from the last pp_project_plate_optimize call. */
    std::vector<pp::MergeStep> suggestions;

    /** LIFO merge history, oldest first; bounded by kMergeHistoryDepth. */
    std::vector<PPMergeRecord> merge_history;

    /**
     * Inverse commands for pp_project_execute_command (C1 slice), oldest
     * first and capped; each entry is a JSON command that undoes the last
     * recorded command exactly.
     */
    std::vector<PPCommandUndoEntry> command_undo;

    /** Separation params that produced the current plates (undo source). */
    bool sep_has_colors = false;
    uint32_t sep_colors = 0;
    bool sep_has_threshold = false;
    uint32_t sep_threshold = 0;
    bool sep_invert = false;
    double sep_bg_tolerance = 0.0;
    bool sep_smart_bg = false;
    double sep_bg_edge = 12.0;

    /** User selection keep-mask (1 = keep); empty = no selection. */
    std::vector<uint8_t> selection_mask;
};

/**
 * A reference-counted view over an image buffer. The project owns the storage;
 * a view handle only keeps it alive, so the proxy is never copied.
 */
struct PPPixelBuffer_T {
    std::shared_ptr<const pp::ImageBuffer> image;
};

namespace pp {

/** Stores a thread-local error message. Never throws. */
void set_last_error(const char* message) noexcept;

/** Sets the error message and returns the status for concise call sites. */
PPStatus fail(PPStatus status, const char* message) noexcept;

/**
 * Runs a C ABI body and converts any escaped exception into a PPStatus.
 * The callable must return PPStatus.
 */
template <typename Fn>
PPStatus guard(Fn&& fn) noexcept {
    try {
        return std::forward<Fn>(fn)();
    } catch (const CoreError& error) {
        set_last_error(error.what());
        return error.status();
    } catch (const std::bad_alloc&) {
        set_last_error("out of memory");
        return PP_ERR_OUT_OF_MEMORY;
    } catch (...) {
        set_last_error("unhandled C++ exception crossed the C ABI boundary");
        return PP_ERR_INTERNAL;
    }
}

}  // namespace pp
