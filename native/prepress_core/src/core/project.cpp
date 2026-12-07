#include "core/engine_internal.h"

#include "image/image_decoder.h"
#include "image/proxy_builder.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <new>
#include <string>

namespace {

std::atomic<uint64_t> g_next_job_id{1};

constexpr uint32_t kProxyMaxDimension = 1500;

constexpr int32_t kStageDecode = 0;
constexpr int32_t kStageProxy = 1;
constexpr int32_t kStageDone = 2;

void report_progress(PPProgressFn callback, const PPJob_T& job, float progress,
                     int32_t stage, void* user_data) {
    if (callback != nullptr) {
        callback(job.id, progress, stage, user_data);
    }
}

PPStatus check_struct_header(uint32_t struct_size, uint32_t abi_version,
                             size_t expected_size, const char* fn_name) {
    if (abi_version != PP_ABI_VERSION || struct_size < expected_size) {
        pp::set_last_error((std::string(fn_name) +
                            ": struct_size/abi_version mismatch, recompile the caller")
                               .c_str());
        return PP_ERR_ABI_MISMATCH;
    }
    return PP_OK;
}

}  // namespace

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
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || path_utf8 == nullptr || out_job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_import: null argument");
        }
        *out_job = nullptr;

        if (path_utf8[0] == '\0') {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_import: empty path");
        }

        std::filesystem::path path;
        try {
            path = std::filesystem::u8path(path_utf8);
        } catch (const std::filesystem::filesystem_error&) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_import: path is not valid UTF-8");
        }

        PPJob_T& job = project->job;
        job.id = g_next_job_id.fetch_add(1, std::memory_order_relaxed);
        job.cancelled.store(false, std::memory_order_relaxed);
        job.progress.store(0.0F, std::memory_order_relaxed);
        *out_job = &job;

        report_progress(cb, job, 0.05F, kStageDecode, user_data);

        const pp::ImageLimits limits;
        // Reserve headroom for the proxy's premultiplied copy and OpenCV's
        // decoder buffer: half the engine budget may be used by the image.
        const uint64_t decoded_budget =
            project->engine != nullptr ? project->engine->ram_budget_bytes / 2ULL
                                       : 0ULL;

        pp::ImageBuffer image =
            pp::ImageDecoder::decode(path, limits, decoded_budget);
        job.progress.store(0.65F, std::memory_order_relaxed);

        if (job.cancelled.load(std::memory_order_relaxed)) {
            return PP_ERR_CANCELLED;
        }

        report_progress(cb, job, 0.7F, kStageProxy, user_data);
        pp::ImageBuffer proxy =
            pp::ProxyBuilder::build(image, kProxyMaxDimension);
        job.progress.store(0.98F, std::memory_order_relaxed);

        if (job.cancelled.load(std::memory_order_relaxed)) {
            return PP_ERR_CANCELLED;
        }

        project->source_path = path_utf8;
        project->image = std::make_shared<pp::ImageBuffer>(std::move(image));
        project->proxy = std::make_shared<pp::ImageBuffer>(std::move(proxy));

        job.progress.store(1.0F, std::memory_order_relaxed);
        report_progress(cb, job, 1.0F, kStageDone, user_data);
        pp::set_last_error("");
        return PP_OK;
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
        job->cancelled.store(true, std::memory_order_relaxed);
        pp::set_last_error("");
        return PP_OK;
    });
}

void PP_CALL pp_buffer_release(PPPixelBufferHandle buffer) {
    delete buffer;
}

PPStatus PP_CALL pp_project_image_info(PPProjectHandle project,
                                       PPImageInfo* out_info) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_info == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_image_info: null argument");
        }

        const PPStatus header =
            check_struct_header(out_info->struct_size, out_info->abi_version,
                                sizeof(PPImageInfo), "pp_project_image_info");
        if (header != PP_OK) {
            return header;
        }

        if (!project->image) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_image_info: no image imported");
        }

        const pp::ImageBuffer& image = *project->image;
        out_info->width = image.width;
        out_info->height = image.height;
        out_info->source_channels = image.source_channels;
        out_info->bit_depth = image.bit_depth;
        out_info->has_alpha = image.has_alpha ? 1u : 0u;
        out_info->reserved = 0;
        out_info->pixel_bytes = static_cast<uint64_t>(image.pixels.size());
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_get_proxy(PPProjectHandle project,
                                      PPPixelBufferHandle* out_buffer) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_buffer == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_get_proxy: null argument");
        }
        *out_buffer = nullptr;

        if (!project->proxy) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_get_proxy: no image imported");
        }

        auto* buffer = new (std::nothrow) PPPixelBuffer_T();
        if (buffer == nullptr) {
            return pp::fail(PP_ERR_OUT_OF_MEMORY,
                            "pp_project_get_proxy: allocation failed");
        }
        buffer->image = project->proxy;
        *out_buffer = buffer;
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_buffer_get_view(PPPixelBufferHandle buffer,
                                    PPBufferView* out_view) {
    return pp::guard([&]() -> PPStatus {
        if (buffer == nullptr || out_view == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_buffer_get_view: null argument");
        }

        const PPStatus header =
            check_struct_header(out_view->struct_size, out_view->abi_version,
                                sizeof(PPBufferView), "pp_buffer_get_view");
        if (header != PP_OK) {
            return header;
        }

        if (!buffer->image || buffer->image->empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_buffer_get_view: buffer is empty");
        }

        const pp::ImageBuffer& image = *buffer->image;
        const bool is_rgba8 = image.format == pp::ImageFormat::rgba8;
        out_view->width = image.width;
        out_view->height = image.height;
        out_view->stride_bytes = image.width * (is_rgba8 ? 4u : 8u);
        out_view->format = is_rgba8 ? PP_PIXEL_FORMAT_RGBA8
                                    : PP_PIXEL_FORMAT_RGBA16;
        out_view->data = image.pixels.data();
        out_view->data_size = static_cast<uint64_t>(image.pixels.size());
        pp::set_last_error("");
        return PP_OK;
    });
}

}  // extern "C"
