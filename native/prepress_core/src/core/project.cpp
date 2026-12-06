#include "core/engine_internal.h"

#include <new>

extern "C" {

PPStatus PP_CALL pp_project_create(PPEngineHandle engine,
                                   PPProjectHandle* out_project) {
    return pp::guard([&]() -> PPStatus {
        if (engine == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_create: engine is null");
        }
        if (out_project == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_create: out_project is null");
        }
        *out_project = nullptr;

        auto* project = new (std::nothrow) PPProject_T();
        if (project == nullptr) {
            return pp::fail(PP_ERR_OUT_OF_MEMORY, "pp_project_create: allocation failed");
        }

        project->engine = engine;
        *out_project = project;
        pp::set_last_error("");
        return PP_OK;
    });
}

void PP_CALL pp_project_destroy(PPProjectHandle project) {
    delete project;
}

PPStatus PP_CALL pp_project_import(PPProjectHandle project,
                                   const char* path_utf8,
                                   PPProgressFn cb, void* user_data,
                                   PPJobHandle* out_job) {
    (void)cb;
    (void)user_data;
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || path_utf8 == nullptr || out_job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_import: null argument");
        }
        *out_job = nullptr;
        return pp::fail(PP_ERR_NOT_IMPLEMENTED,
                        "pp_project_import is not implemented in the M1 scaffold");
    });
}

PPStatus PP_CALL pp_project_separate(PPProjectHandle project,
                                     const char* params_json,
                                     PPProgressFn cb, void* user_data,
                                     PPJobHandle* out_job) {
    (void)cb;
    (void)user_data;
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || params_json == nullptr || out_job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_separate: null argument");
        }
        *out_job = nullptr;
        return pp::fail(PP_ERR_NOT_IMPLEMENTED,
                        "pp_project_separate is not implemented in the M1 scaffold");
    });
}

PPStatus PP_CALL pp_plate_apply_stroke(PPProjectHandle project,
                                       uint32_t plate_id,
                                       const float* xy_points,
                                       uint32_t point_count,
                                       float radius, int32_t mode) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || xy_points == nullptr || point_count == 0u) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_plate_apply_stroke: null/empty argument");
        }
        if (!(radius > 0.0f)) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_plate_apply_stroke: radius must be > 0");
        }
        (void)plate_id;
        (void)mode;
        return pp::fail(PP_ERR_NOT_IMPLEMENTED,
                        "pp_plate_apply_stroke is not implemented in the M1 scaffold");
    });
}

PPStatus PP_CALL pp_project_export_pdf(PPProjectHandle project,
                                       const char* out_pdf_utf8,
                                       const char* spec_json,
                                       PPProgressFn cb, void* user_data,
                                       PPJobHandle* out_job) {
    (void)cb;
    (void)user_data;
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_pdf_utf8 == nullptr || spec_json == nullptr ||
            out_job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_export_pdf: null argument");
        }
        *out_job = nullptr;
        return pp::fail(PP_ERR_NOT_IMPLEMENTED,
                        "pp_project_export_pdf is not implemented in the M1 scaffold");
    });
}

PPStatus PP_CALL pp_job_cancel(PPJobHandle job) {
    return pp::guard([&]() -> PPStatus {
        if (job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_job_cancel: job is null");
        }
        return pp::fail(PP_ERR_NOT_IMPLEMENTED,
                        "pp_job_cancel is not implemented in the M1 scaffold");
    });
}

void PP_CALL pp_buffer_release(PPPixelBufferHandle buffer) {
    // No buffers are produced by the M1 scaffold yet. Once pixel buffers are
    // allocated by the core, this function becomes the single release point.
    (void)buffer;
}

}  // extern "C"
