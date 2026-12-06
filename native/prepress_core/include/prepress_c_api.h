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

/* ---- M1 operations (scaffold stubs until their work package lands) ---- */

PP_API PPStatus PP_CALL pp_project_import(PPProjectHandle project,
                                          const char* path_utf8,
                                          PPProgressFn cb, void* user_data,
                                          PPJobHandle* out_job);

PP_API PPStatus PP_CALL pp_project_separate(PPProjectHandle project,
                                            const char* params_json,
                                            PPProgressFn cb, void* user_data,
                                            PPJobHandle* out_job);

PP_API PPStatus PP_CALL pp_plate_apply_stroke(PPProjectHandle project,
                                              uint32_t plate_id,
                                              const float* xy_points,
                                              uint32_t point_count,
                                              float radius, int32_t mode);

PP_API PPStatus PP_CALL pp_project_export_pdf(PPProjectHandle project,
                                              const char* out_pdf_utf8,
                                              const char* spec_json,
                                              PPProgressFn cb, void* user_data,
                                              PPJobHandle* out_job);

PP_API PPStatus PP_CALL pp_job_cancel(PPJobHandle job);

PP_API void PP_CALL pp_buffer_release(PPPixelBufferHandle buffer);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* PREPRESS_C_API_H */
