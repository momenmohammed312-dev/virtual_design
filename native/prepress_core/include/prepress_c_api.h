/*
 * PrepressCore — Stable C ABI v2
 *
 * Contract rules:
 *  - No C++ exceptions may cross this boundary.
 *  - Handles are opaque; Dart never sees internal layouts.
 *  - Canonical mask polarity inside the core is Ink=255 / Empty=0.
 *    The only allowed flip to film polarity (Ink=0) is inside IPdfWriter.
 *  - Every function returns PPStatus except lifecycle/version helpers.
 *
 * This header is the single source of truth for the Dart FFI boundary.
 * Do not add C++ types, STL containers, or OpenCV includes here.
 */
#ifndef PREPRESS_C_API_H
#define PREPRESS_C_API_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(PP_CORE_BUILD)
#    define PP_API __declspec(dllexport)
#  else
#    define PP_API __declspec(dllimport)
#  endif
#  define PP_CALL __cdecl
#else
#  define PP_API __attribute__((visibility("default")))
#  define PP_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

/** Binary ABI version. Bump only for breaking changes. */
#define PP_ABI_VERSION 2u

typedef struct PPEngine_T* PPEngineHandle;
typedef struct PPProject_T* PPProjectHandle;
typedef struct PPJob_T* PPJobHandle;
typedef struct PPPixelBuffer_T* PPPixelBufferHandle;

typedef enum PPStatus {
    PP_OK = 0,
    PP_ERR_INVALID_ARG = 1,
    PP_ERR_ABI_MISMATCH = 2,
    PP_ERR_OUT_OF_MEMORY = 3,
    PP_ERR_DECODE_FAILED = 4,
    PP_ERR_LIMIT_EXCEEDED = 5,
    PP_ERR_CANCELLED = 6,
    PP_ERR_NOT_IMPLEMENTED = 7,
    PP_ERR_INTERNAL = 99
} PPStatus;

/**
 * Progress callback. May be invoked from a worker thread.
 * `user_data` is passed through untouched.
 */
typedef void (PP_CALL *PPProgressFn)(uint64_t job_id, float progress,
                                     int32_t stage, void* user_data);

/* ---- Result structs ---------------------------------------------------- */

/** Pixel layout of a PPPixelBuffer_T view. */
typedef enum PPPixelFormat {
    PP_PIXEL_FORMAT_RGBA8 = 0,
    PP_PIXEL_FORMAT_RGBA16 = 1
} PPPixelFormat;

/**
 * Describes the decoded source image held by a project.
 *
 * Versioned struct: the caller sets `struct_size` to sizeof(PPImageInfo) and
 * `abi_version` to PP_ABI_VERSION before the call. The callee rejects anything
 * it does not understand with PP_ERR_ABI_MISMATCH.
 */
typedef struct PPImageInfo {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t width;
    uint32_t height;
    uint32_t source_channels; /**< Channels in the source file (1..4). */
    uint32_t bit_depth;       /**< 8 or 16. */
    uint32_t has_alpha;       /**< 1 when the source carries an alpha channel. */
    uint32_t reserved;        /**< Always 0. */
    uint64_t pixel_bytes;     /**< Size of the decoded RGBA buffer in bytes. */
} PPImageInfo;

/**
 * Borrowed view of a pixel buffer.
 *
 * Versioned struct: the caller sets `struct_size` and `abi_version` before the
 * call. `data` stays valid only while the PPBufferHandle is alive; copy it
 * before calling pp_buffer_release.
 */
typedef struct PPBufferView {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t width;
    uint32_t height;
    uint32_t stride_bytes; /**< Row stride in bytes. */
    uint32_t format;       /**< PPPixelFormat value. */
    const uint8_t* data;   /**< Borrowed pixel pointer, not NUL terminated. */
    uint64_t data_size;    /**< Total buffer size in bytes. */
} PPBufferView;

/* ---- Plate results ----------------------------------------------------- */

/** Hard ceiling on the number of plates one project may expose. */
#define PP_MAX_PLATES 32u

/** How a plate is produced. */
typedef enum PPPlateKind {
    PP_PLATE_KIND_PROCESS = 0,
    PP_PLATE_KIND_SPOT = 1
} PPPlateKind;

/**
 * Describes one plate (separation) of a project.
 *
 * Versioned struct: the caller sets `struct_size` to sizeof(PPPlateInfo) and
 * `abi_version` to PP_ABI_VERSION. `plate_id` is the 0-based index and stays
 * valid until the next pp_project_separate call.
 *
 * Polarity is intentionally absent: every mask in the core is Ink=255 and the
 * only flip to film polarity (Ink=0) happens inside IPdfWriter.
 */
typedef struct PPPlateInfo {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t plate_id;
    char ink_name[64];          /**< NUL-terminated UTF-8 display name. */
    uint32_t ink_kind;          /**< PPPlateKind value. */
    uint32_t ink_rgb;           /**< 0x00RRGGBB, display only, never in film. */
    uint32_t enabled;           /**< 1 = printed, 0 = skipped on export. */
    float lpi;                  /**< 0 = unset, otherwise 10..300 lines/inch. */
    float angle_deg;            /**< 0 <= angle < 360. */
    uint32_t dot_shape;         /**< 0 = default; shape ids arrive in M2. */
    uint32_t coverage_permille; /**< Ink coverage, 0..1000. */
} PPPlateInfo;

/**
 * Editable plate options. Does not re-run separation.
 *
 * Versioned struct: the caller sets `struct_size` and `abi_version`.
 * `dot_shape` is stored as metadata; actual halftone rendering is M2.
 */
typedef struct PPPlateOptions {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t enabled;  /**< 1 = printed, 0 = skipped on export. */
    float lpi;         /**< 0 = unset, otherwise 10..300. */
    float angle_deg;   /**< 0 <= angle < 360. */
    uint32_t dot_shape;
} PPPlateOptions;

/** Screen-Count Optimizer mode. */
typedef enum PPPlateOptimizeMode {
    PP_PLATE_OPTIMIZE_NEAREST = 0,      /**< At most one merge. */
    PP_PLATE_OPTIMIZE_TARGET_COUNT = 1, /**< Merge until target_count remain. */
    PP_PLATE_OPTIMIZE_CLOSE_PAIRS = 2   /**< Merge every pair within max_delta_e. */
} PPPlateOptimizeMode;

/**
 * Options for pp_project_plate_optimize.
 *
 * Versioned struct: set `struct_size` and `abi_version`. Pass a NULL pointer
 * to use defaults (close_pairs, max_delta_e = 6.0). `max_delta_e` must be
 * finite and greater than 0; `target_count` only applies to TARGET_COUNT.
 */
typedef struct PPPlateOptimizeOptions {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t mode;         /**< PPPlateOptimizeMode value. */
    uint32_t target_count; /**< Final count for TARGET_COUNT, else ignored. */
    double max_delta_e;    /**< CIEDE2000 threshold. */
} PPPlateOptimizeOptions;

/**
 * One suggested merge: `merge_plate_id` is absorbed into `keep_plate_id`.
 *
 * The kept plate keeps its name, colour and screen options. Both ids refer to
 * the plate list at the time of the optimize call; any merge, split, import or
 * separation invalidates the suggestion list.
 */
typedef struct PPPlateMergeSuggestion {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t keep_plate_id;
    uint32_t merge_plate_id;
    double delta_e;                    /**< CIEDE2000 between the two inks. */
    uint32_t merged_coverage_permille; /**< Union estimate, 0..1000. */
    uint32_t reserved;                 /**< Must be 0. */
} PPPlateMergeSuggestion;

/* ---- Version / error -------------------------------------------------- */

/** Returns PP_ABI_VERSION compiled into the DLL. */
PP_API uint32_t PP_CALL pp_abi_version(void);

/** Returns a static version string, e.g. "0.1.0-dev.0". */
PP_API const char* PP_CALL pp_version_string(void);

/**
 * Returns the last error message for the calling thread.
 * The pointer is valid until the next PP_* call on the same thread.
 * Returns an empty string when no error is recorded.
 */
PP_API const char* PP_CALL pp_last_error(void);

/* ---- Engine lifecycle ------------------------------------------------- */

/**
 * Creates the core engine.
 * @param max_threads        >= 1; the M1 baseline uses logical_cores - 1 (3).
 * @param ram_budget_bytes   >= 256 MiB; 0 is rejected as invalid.
 * @param out_engine         must not be NULL; receives the handle on success.
 */
PP_API PPStatus PP_CALL pp_engine_create(uint32_t max_threads,
                                         uint64_t ram_budget_bytes,
                                         PPEngineHandle* out_engine);

PP_API void PP_CALL pp_engine_destroy(PPEngineHandle engine);

/* ---- Project lifecycle ------------------------------------------------ */

/**
 * Creates an empty project owned by `engine`.
 * The project does not own the engine; destroy the project first.
 */
PP_API PPStatus PP_CALL pp_project_create(PPEngineHandle engine,
                                          PPProjectHandle* out_project);

PP_API void PP_CALL pp_project_destroy(PPProjectHandle project);

/* ---- M1 operations ---------------------------------------------------- */

PP_API PPStatus PP_CALL pp_project_import(PPProjectHandle project,
                                          const char* path_utf8,
                                          PPProgressFn cb, void* user_data,
                                          PPJobHandle* out_job);

/**
 * Separates the imported image into plates with deterministic K-Means in Lab.
 *
 * `params_json` is a flat JSON object; pass "{}" (or an empty string) for
 * the engine defaults (up to 6 colours). Optional keys: `colors` (integer
 * 1..16, palette upper bound), `threshold` (integer 0..100, an L* cutoff
 * for a single ink plate; requires `colors` == 1), and `invert` (boolean;
 * near-black becomes substrate for light-on-dark artwork, and the
 * threshold comparison flips), and `bg_tolerance` (integer 0..100; corner-seeded
 * background isolation flood fill). Unknown keys or out-of-range values are
 * rejected with PP_ERR_INVALID_ARG. Cancellation is
 * cooperative; the job handle is owned by the project. On success the
 * previous plates are replaced.
 */
PP_API PPStatus PP_CALL pp_project_separate(PPProjectHandle project,
                                            const char* params_json,
                                            PPProgressFn cb, void* user_data,
                                            PPJobHandle* out_job);

/**
 * Applies one brush stroke to a plate's delta layer.
 *
 * `xy_points` holds `point_count` (x, y) pairs in full-resolution mask
 * pixels; `radius` is in pixels; `mode` is 0 = paint (Ink) or 1 = erase.
 * Only touched 256x256 tiles are copied. The stroke is undoable through
 * pp_project_plate_undo.
 */
PP_API PPStatus PP_CALL pp_plate_apply_stroke(PPProjectHandle project,
                                              uint32_t plate_id,
                                              const float* xy_points,
                                              uint32_t point_count,
                                              float radius, int32_t mode);

/**
 * Undoes/redoes the latest brush stroke on a plate; `out_performed`
 * receives 1 when a stroke was actually undone/redone, else 0.
 */
PP_API PPStatus PP_CALL pp_project_plate_undo(PPProjectHandle project,
                                              uint32_t plate_id,
                                              uint32_t* out_performed);
PP_API PPStatus PP_CALL pp_project_plate_redo(PPProjectHandle project,
                                              uint32_t plate_id,
                                              uint32_t* out_performed);

/**
 * User selection (keep-region) for the next separation: pixels outside
 * the selection become substrate. `pp_project_selection_click` adds the
 * gradient-connected region around the seed pixel (full-resolution
 * coordinates, additive); `pp_project_selection_rect` replaces the
 * selection with the rectangle (inclusive bounds, clamped to the image);
 * `pp_project_selection_clear` removes it. Selection is cleared on import
 * and survives re-separations/commands until cleared.
 */
PP_API PPStatus PP_CALL pp_project_selection_click(PPProjectHandle project,
                                                   float x, float y,
                                                   float edge_threshold);
PP_API PPStatus PP_CALL pp_project_selection_rect(PPProjectHandle project,
                                                  float x0, float y0,
                                                  float x1, float y1);
PP_API PPStatus PP_CALL pp_project_selection_clear(PPProjectHandle project);

/** Reports whether `plate_id` currently has undo/redo strokes available. */
PP_API PPStatus PP_CALL pp_project_plate_history(PPProjectHandle project,
                                                 uint32_t plate_id,
                                                 uint32_t* out_can_undo,
                                                 uint32_t* out_can_redo);

/**
 * Writes one film PDF (one 1-bit DeviceGray page per enabled plate).
 *
 * `spec_json` is a flat JSON object; every field is optional and falls back
 * to the C++ `PrintSpec` defaults: `page_width_mm`, `page_height_mm`,
 * `dpi`, `margin_mm`, `registration_marks`, `mark_style`
 * ("cross"|"circle"|"crossed_circle" or 0|1|2), `polarity`
 * ("positive"|"negative" or 0|1), `job_id`, `placement`
 * ("fit" default, aspect-preserving inside the printable area, or
 * "actual_size" at `source_dpi` pixels per inch), and `source_dpi`.
 * Unknown keys are ignored; a known key with the wrong type or range is
 * rejected with PP_ERR_INVALID_ARG. Export fails when the project has no
 * plates or no enabled plate. Cancellation is cooperative between plates.
 */
PP_API PPStatus PP_CALL pp_project_export_pdf(PPProjectHandle project,
                                              const char* out_pdf_utf8,
                                              const char* spec_json,
                                              PPProgressFn cb, void* user_data,
                                              PPJobHandle* out_job);

/**
 * Writes the 16-character lowercase hex FNV-1a hash of a plate's composite
 * mask (delta layer applied) into `out_hex`. `out_capacity` must be at
 * least 17. The hash is the before/after witness for command undo (C1).
 */
PP_API PPStatus PP_CALL pp_project_mask_hash(PPProjectHandle project,
                                             uint32_t plate_id, char* out_hex,
                                             uint32_t out_capacity);

/**
 * Executes one typed command (flat JSON) on the project. Supported names:
 * `set_plate_enabled` {"plate_id":N,"enabled":bool},
 * `set_color_count` {"colors":0..16} (0 = engine default),
 * `set_threshold` {"threshold":0..100} (single-ink L* cutoff), and the
 * mask cleanup ops `despeckle` {"plate_id":N,"min_area_px":M} and
 * `morph` {"plate_id":N,"op":"erode|dilate|open|close","kernel_px":odd}
 * whose undo entries are full-mask snapshots.
 * Sends a small result JSON into `out_result_json` (capacity must be at
 * least 256) and records the inverse command for pp_project_command_undo.
 * Unknown commands, keys, or out-of-range values fail with
 * PP_ERR_INVALID_ARG.
 */
PP_API PPStatus PP_CALL pp_project_execute_command(PPProjectHandle project,
                                                   const char* command_json,
                                                   char* out_result_json,
                                                   uint32_t out_capacity);

/**
 * Undoes the most recent recorded command and writes its result JSON into
 * `out_result_json` (capacity must be at least 256). Fails with
 * PP_ERR_INVALID_ARG when the undo history is empty.
 */
PP_API PPStatus PP_CALL pp_project_command_undo(PPProjectHandle project,
                                                char* out_result_json,
                                                uint32_t out_capacity);

PP_API PPStatus PP_CALL pp_job_cancel(PPJobHandle job);

/* ---- Image results ----------------------------------------------------- */

/**
 * Fills `out_info` with the decoded source image metadata.
 * Returns PP_ERR_INVALID_ARG when the project has no imported image.
 */
PP_API PPStatus PP_CALL pp_project_image_info(PPProjectHandle project,
                                              PPImageInfo* out_info);

/**
 * Returns a reference-counted RGBA8 view of the project proxy (max 1500 px).
 * The caller owns one reference and must call pp_buffer_release.
 */
PP_API PPStatus PP_CALL pp_project_get_proxy(PPProjectHandle project,
                                             PPPixelBufferHandle* out_buffer);

/**
 * Fills `out_view` with a borrowed pointer into the buffer's pixels.
 * Copy the data before releasing the buffer handle.
 */
PP_API PPStatus PP_CALL pp_buffer_get_view(PPPixelBufferHandle buffer,
                                           PPBufferView* out_view);

/** Releases one reference to a pixel buffer. Passing NULL is a no-op. */
PP_API void PP_CALL pp_buffer_release(PPPixelBufferHandle buffer);

/* ---- Plate results ----------------------------------------------------- */

/**
 * Returns the number of plates produced by the last separation.
 * Returns 0 (and PP_OK) when the project has no plates yet.
 */
PP_API PPStatus PP_CALL pp_project_plate_count(PPProjectHandle project,
                                               uint32_t* out_count);

/**
 * Fills `out_info` for one plate.
 * Returns PP_ERR_INVALID_ARG when `plate_id` is out of range.
 */
PP_API PPStatus PP_CALL pp_project_plate_info(PPProjectHandle project,
                                              uint32_t plate_id,
                                              PPPlateInfo* out_info);

/**
 * Updates enable/LPI/angle/dot-shape metadata without re-separating.
 * Rejects out-of-range values with PP_ERR_INVALID_ARG.
 */
PP_API PPStatus PP_CALL pp_project_plate_set_options(
    PPProjectHandle project, uint32_t plate_id,
    const PPPlateOptions* options);

/**
 * Renders a display-only RGBA8 proxy of one plate (max 1500 px per side).
 * Ink is blended with white using `ink_rgb`; the internal Ink=255 mask is
 * untouched. The caller owns one reference and must call pp_buffer_release.
 */
PP_API PPStatus PP_CALL pp_project_plate_proxy(PPProjectHandle project,
                                               uint32_t plate_id,
                                               PPPixelBufferHandle* out_buffer);

/**
 * Computes Screen Optimizer merge suggestions without touching any mask.
 *
 * Only enabled plates are considered. The plan is deterministic: the closest
 * pair is merged first, and the plate with higher coverage is kept (an exact
 * tie keeps the lower plate id). The optimizer is bounded by PP_MAX_PLATES, so
 * it finishes promptly; the job handle still allows an early cancel and
 * reports 0..1 progress. The previous suggestion list is replaced on success.
 */
PP_API PPStatus PP_CALL pp_project_plate_optimize(
    PPProjectHandle project, const PPPlateOptimizeOptions* options,
    PPProgressFn cb, void* user_data, PPJobHandle* out_job);

/**
 * Number of suggestions from the last successful optimize call.
 * Returns 0 before the first call and after any plate edit.
 */
PP_API PPStatus PP_CALL pp_project_plate_suggestion_count(
    PPProjectHandle project, uint32_t* out_count);

/**
 * Fills `out_suggestion` for one optimizer suggestion.
 * Returns PP_ERR_INVALID_ARG when `index` is out of range.
 */
PP_API PPStatus PP_CALL pp_project_plate_suggestion(
    PPProjectHandle project, uint32_t index,
    PPPlateMergeSuggestion* out_suggestion);

/**
 * Merges two plates: the masks are OR-ed (Ink=255 wins), the kept plate keeps
 * its metadata, and coverage is recomputed from the union. Plate ids are
 * 0-based indices, so ids after the removed plate shift down by one.
 * Invalidates optimizer suggestions.
 *
 * The merge can be undone with pp_project_plate_split; up to the last four
 * merges are remembered (LIFO). Pass any two valid, distinct plate ids.
 */
PP_API PPStatus PP_CALL pp_project_plate_merge(PPProjectHandle project,
                                               uint32_t keep_plate_id,
                                               uint32_t merge_plate_id);

/**
 * Restores the most recent merge. `plate_id` must be the current id of the
 * plate that kept the merge, otherwise the call is rejected.
 *
 * Both masks, metadata and plate order are restored exactly. Brush edits made
 * to the merged plate after the merge are discarded with the merge state.
 */
PP_API PPStatus PP_CALL pp_project_plate_split(PPProjectHandle project,
                                               uint32_t plate_id);

/** Number of merges that can still be split (0..4). */
PP_API PPStatus PP_CALL pp_project_plate_merge_history_count(
    PPProjectHandle project, uint32_t* out_count);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* PREPRESS_C_API_H */
