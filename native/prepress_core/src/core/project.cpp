#include "core/engine_internal.h"

#include "color/color_manager.h"
#include "color/icc_profile.h"
#include "image/image_decoder.h"
#include "image/proxy_builder.h"
#include "mask/plate_store.h"
#include "separation/screen_optimizer.h"
#include "separation/separation_engine.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::atomic<uint64_t> g_next_job_id{1};

constexpr uint32_t kProxyMaxDimension = 1500;

constexpr int32_t kStageDecode = 0;
constexpr int32_t kStageProxy = 1;
constexpr int32_t kStageDone = 2;
constexpr int32_t kStageSeparateLab = 3;
constexpr int32_t kStageSeparateCluster = 4;
constexpr int32_t kStageSeparatePlates = 5;
constexpr int32_t kStageOptimize = 6;

constexpr float kMinLpi = 10.0F;
constexpr float kMaxLpi = 300.0F;

/** Maximum number of merges that pp_project_plate_split can undo. */
constexpr size_t kMergeHistoryDepth = 4;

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

/**
 * ABI v2 reserves `params_json`; only an empty string or "{}" is accepted.
 * Rejecting unknown payloads is safer than silently ignoring requested options.
 */
bool is_reserved_params(const char* params) {
    if (params == nullptr) {
        return false;
    }
    std::string_view text(params);
    while (!text.empty() &&
           (text.front() == ' ' || text.front() == '\t' ||
            text.front() == '\r' || text.front() == '\n')) {
        text.remove_prefix(1);
    }
    while (!text.empty() &&
           (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' ||
            text.back() == '\n')) {
        text.remove_suffix(1);
    }
    return text.empty() || text == "{}";
}

/** Returns one byte per pixel (255 = visible) or an empty vector when opaque. */
std::vector<uint8_t> alpha_channel(const pp::ImageBuffer& image) {
    if (!image.has_alpha) {
        return {};
    }
    const size_t pixel_count =
        static_cast<size_t>(image.width) * static_cast<size_t>(image.height);
    std::vector<uint8_t> alpha(pixel_count, 255);
    if (image.format == pp::ImageFormat::rgba8) {
        for (size_t i = 0; i < pixel_count; ++i) {
            alpha[i] = image.pixels[i * 4U + 3U];
        }
        return alpha;
    }
    for (size_t i = 0; i < pixel_count; ++i) {
        uint16_t value = 0;
        std::memcpy(&value, image.pixels.data() + i * 8U + 6U, sizeof(value));
        alpha[i] = value == 0 ? 0 : 255;
    }
    return alpha;
}

uint32_t coverage_permille(uint64_t ink_pixels, uint64_t total_pixels) {
    if (total_pixels == 0) {
        return 0;
    }
    const uint64_t value =
        (ink_pixels * 1000ULL + total_pixels / 2ULL) / total_pixels;
    return static_cast<uint32_t>(std::min<uint64_t>(value, 1000ULL));
}

std::string default_plate_name(size_t index) {
    return "Spot " + std::to_string(index + 1U);
}

uint32_t pack_rgb(const pp::Rgb8Color& color) noexcept {
    return (static_cast<uint32_t>(color.r) << 16U) |
           (static_cast<uint32_t>(color.g) << 8U) |
           static_cast<uint32_t>(color.b);
}

/**
 * Area-averaged RGBA8 preview of one plate, capped at 1500 px per side.
 * Ink pixels are blended toward `ink_rgb` over white; the stored mask is not
 * modified.
 */
pp::ImageBuffer build_plate_proxy(const pp::PlateStore& store, size_t plate,
                                  uint32_t ink_rgb) {
    const uint32_t src_w = store.width();
    const uint32_t src_h = store.height();
    const double scale =
        std::min(1.0, static_cast<double>(kProxyMaxDimension) /
                          static_cast<double>(std::max(src_w, src_h)));
    const uint32_t dst_w = std::max(
        1U, static_cast<uint32_t>(std::lround(static_cast<double>(src_w) * scale)));
    const uint32_t dst_h = std::max(
        1U, static_cast<uint32_t>(std::lround(static_cast<double>(src_h) * scale)));

    const std::vector<uint8_t> mask = store.composite(plate);

    pp::ImageBuffer out;
    out.width = dst_w;
    out.height = dst_h;
    out.source_channels = 4;
    out.bit_depth = 8;
    out.has_alpha = true;
    out.format = pp::ImageFormat::rgba8;
    out.pixels.resize(static_cast<size_t>(dst_w) * static_cast<size_t>(dst_h) *
                      4U);

    const uint32_t ink_r = (ink_rgb >> 16U) & 0xFFU;
    const uint32_t ink_g = (ink_rgb >> 8U) & 0xFFU;
    const uint32_t ink_b = ink_rgb & 0xFFU;

    for (uint32_t y = 0; y < dst_h; ++y) {
        const uint32_t y0 = static_cast<uint32_t>(
            (static_cast<uint64_t>(y) * src_h) / dst_h);
        const uint32_t y1 = std::max(
            y0 + 1U,
            static_cast<uint32_t>((static_cast<uint64_t>(y + 1U) * src_h) / dst_h));
        for (uint32_t x = 0; x < dst_w; ++x) {
            const uint32_t x0 = static_cast<uint32_t>(
                (static_cast<uint64_t>(x) * src_w) / dst_w);
            const uint32_t x1 = std::max(
                x0 + 1U, static_cast<uint32_t>(
                             (static_cast<uint64_t>(x + 1U) * src_w) / dst_w));

            uint64_t sum = 0;
            uint64_t samples = 0;
            for (uint32_t sy = y0; sy < y1; ++sy) {
                const uint8_t* row =
                    mask.data() + static_cast<size_t>(sy) * src_w;
                for (uint32_t sx = x0; sx < x1; ++sx) {
                    sum += row[sx];
                    ++samples;
                }
            }
            const uint32_t ink =
                static_cast<uint32_t>(sum / std::max<uint64_t>(1U, samples));
            const uint32_t paper = 255U - ink;
            uint8_t* pixel =
                out.pixels.data() +
                (static_cast<size_t>(y) * dst_w + x) * 4U;
            pixel[0] = static_cast<uint8_t>((ink_r * ink + 255U * paper + 127U) /
                                            255U);
            pixel[1] = static_cast<uint8_t>((ink_g * ink + 255U * paper + 127U) /
                                            255U);
            pixel[2] = static_cast<uint8_t>((ink_b * ink + 255U * paper + 127U) /
                                            255U);
            pixel[3] = 255U;
        }
    }
    return out;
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
        // Keep one slot of headroom so a merge record push cannot fail after
        // the masks have already been changed.
        try {
            project->merge_history.reserve(kMergeHistoryDepth + 1);
        } catch (const std::bad_alloc&) {
            delete project;
            return pp::fail(PP_ERR_OUT_OF_MEMORY,
                            "pp_project_create: allocation failed");
        }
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

        // Plates from a previous document are invalid for the new dimensions.
        project->plates.reset();
        project->plate_meta.clear();
        project->suggestions.clear();
        project->merge_history.clear();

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
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || params_json == nullptr || out_job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_separate: null argument");
        }
        *out_job = nullptr;

        if (!is_reserved_params(params_json)) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_separate: params_json is reserved in ABI v2, pass \"{}\"");
        }
        if (!project->image || project->image->empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_separate: no image imported");
        }

        PPJob_T& job = project->job;
        job.id = g_next_job_id.fetch_add(1, std::memory_order_relaxed);
        job.cancelled.store(false, std::memory_order_relaxed);
        job.progress.store(0.0F, std::memory_order_relaxed);
        *out_job = &job;

        const pp::ImageBuffer& image = *project->image;
        const std::vector<uint8_t> alpha = alpha_channel(image);
        const uint64_t total_pixels =
            static_cast<uint64_t>(image.width) * image.height;

        report_progress(cb, job, 0.05F, kStageSeparateLab, user_data);
        const pp::LabImage lab =
            pp::ColorManager::rgba_to_lab(image, pp::IccProfile::srgb());
        job.progress.store(0.35F, std::memory_order_relaxed);
        if (job.cancelled.load(std::memory_order_relaxed)) {
            return PP_ERR_CANCELLED;
        }

        report_progress(cb, job, 0.35F, kStageSeparateCluster, user_data);
        const pp::SeparationOptions options;
        const pp::SeparationResult result =
            pp::SeparationEngine::separate(lab, alpha, options);
        job.progress.store(0.7F, std::memory_order_relaxed);
        if (job.cancelled.load(std::memory_order_relaxed)) {
            return PP_ERR_CANCELLED;
        }
        if (result.plate_count() > PP_MAX_PLATES) {
            return pp::fail(PP_ERR_LIMIT_EXCEEDED,
                            "pp_project_separate: more than PP_MAX_PLATES inks");
        }

        report_progress(cb, job, 0.7F, kStageSeparatePlates, user_data);
        auto store =
            std::make_unique<pp::PlateStore>(image.width, image.height);
        std::vector<PPPlateMeta> meta;
        meta.reserve(result.plate_count());
        const float plate_span =
            result.plate_count() == 0
                ? 0.0F
                : 0.28F / static_cast<float>(result.plate_count());

        for (size_t i = 0; i < result.plate_count(); ++i) {
            if (job.cancelled.load(std::memory_order_relaxed)) {
                return PP_ERR_CANCELLED;
            }
            std::vector<uint8_t> mask = result.plate_mask(i);
            const uint64_t ink_pixels = static_cast<uint64_t>(
                std::count(mask.begin(), mask.end(), static_cast<uint8_t>(255)));
            store->add_plate(std::move(mask));

            PPPlateMeta entry;
            entry.plate_id = static_cast<uint32_t>(i);
            entry.ink_name = default_plate_name(i);
            entry.ink_kind = PP_PLATE_KIND_SPOT;
            entry.ink_rgb =
                pack_rgb(pp::ColorManager::lab_to_srgb8(result.centers[i]));
            entry.ink_lab = result.centers[i];
            entry.coverage_permille = coverage_permille(ink_pixels, total_pixels);
            meta.push_back(std::move(entry));

            const float progress =
                0.7F + plate_span * static_cast<float>(i + 1U);
            job.progress.store(progress, std::memory_order_relaxed);
            report_progress(cb, job, progress, kStageSeparatePlates, user_data);
        }

        project->plates = std::move(store);
        project->plate_meta = std::move(meta);
        project->suggestions.clear();
        project->merge_history.clear();
        job.progress.store(1.0F, std::memory_order_relaxed);
        report_progress(cb, job, 1.0F, kStageDone, user_data);
        pp::set_last_error("");
        return PP_OK;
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

PPStatus PP_CALL pp_project_plate_count(PPProjectHandle project,
                                        uint32_t* out_count) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_count == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_count: null argument");
        }
        *out_count = static_cast<uint32_t>(project->plate_meta.size());
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_info(PPProjectHandle project,
                                       uint32_t plate_id,
                                       PPPlateInfo* out_info) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_info == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_info: null argument");
        }

        const PPStatus header = check_struct_header(
            out_info->struct_size, out_info->abi_version, sizeof(PPPlateInfo),
            "pp_project_plate_info");
        if (header != PP_OK) {
            return header;
        }
        if (project->plates == nullptr ||
            plate_id >= project->plate_meta.size()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_info: plate_id is out of range");
        }

        const PPPlateMeta& meta = project->plate_meta[plate_id];
        out_info->plate_id = meta.plate_id;
        std::memset(out_info->ink_name, 0, sizeof(out_info->ink_name));
        const size_t copy_length =
            std::min(meta.ink_name.size(), sizeof(out_info->ink_name) - 1U);
        std::memcpy(out_info->ink_name, meta.ink_name.data(), copy_length);
        out_info->ink_kind = meta.ink_kind;
        out_info->ink_rgb = meta.ink_rgb;
        out_info->enabled = meta.enabled;
        out_info->lpi = meta.lpi;
        out_info->angle_deg = meta.angle_deg;
        out_info->dot_shape = meta.dot_shape;
        out_info->coverage_permille = meta.coverage_permille;
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_set_options(
    PPProjectHandle project, uint32_t plate_id,
    const PPPlateOptions* options) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || options == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_set_options: null argument");
        }

        const PPStatus header = check_struct_header(
            options->struct_size, options->abi_version, sizeof(PPPlateOptions),
            "pp_project_plate_set_options");
        if (header != PP_OK) {
            return header;
        }
        if (project->plates == nullptr ||
            plate_id >= project->plate_meta.size()) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_set_options: plate_id is out of range");
        }
        if (options->enabled > 1U) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_set_options: enabled must be 0 or 1");
        }
        if (!(options->lpi == 0.0F ||
              (options->lpi >= kMinLpi && options->lpi <= kMaxLpi))) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_set_options: lpi must be 0 or within 10..300");
        }
        if (!(options->angle_deg >= 0.0F && options->angle_deg < 360.0F)) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_set_options: angle_deg must be within [0,360)");
        }

        PPPlateMeta& meta = project->plate_meta[plate_id];
        if ((meta.enabled != 0) != (options->enabled != 0)) {
            // The optimizer only considers enabled plates.
            project->suggestions.clear();
        }
        meta.enabled = options->enabled;
        meta.lpi = options->lpi;
        meta.angle_deg = options->angle_deg;
        meta.dot_shape = options->dot_shape;
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_proxy(PPProjectHandle project,
                                        uint32_t plate_id,
                                        PPPixelBufferHandle* out_buffer) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_buffer == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_proxy: null argument");
        }
        *out_buffer = nullptr;
        if (project->plates == nullptr ||
            plate_id >= project->plate_meta.size()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_proxy: plate_id is out of range");
        }

        const PPPlateMeta& meta = project->plate_meta[plate_id];
        pp::ImageBuffer proxy =
            build_plate_proxy(*project->plates, plate_id, meta.ink_rgb);
        auto image = std::make_shared<pp::ImageBuffer>(std::move(proxy));

        auto* buffer = new (std::nothrow) PPPixelBuffer_T();
        if (buffer == nullptr) {
            return pp::fail(PP_ERR_OUT_OF_MEMORY,
                            "pp_project_plate_proxy: allocation failed");
        }
        buffer->image = std::move(image);
        *out_buffer = buffer;
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_optimize(
    PPProjectHandle project, const PPPlateOptimizeOptions* options,
    PPProgressFn cb, void* user_data, PPJobHandle* out_job) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_optimize: null argument");
        }
        *out_job = nullptr;
        if (project->plates == nullptr || project->plate_meta.empty()) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_optimize: separate the image first");
        }

        pp::OptimizeOptions optimize;
        if (options != nullptr) {
            const PPStatus header = check_struct_header(
                options->struct_size, options->abi_version,
                sizeof(PPPlateOptimizeOptions),
                "pp_project_plate_optimize");
            if (header != PP_OK) {
                return header;
            }
            switch (options->mode) {
                case PP_PLATE_OPTIMIZE_NEAREST:
                    optimize.mode = pp::OptimizeMode::nearest;
                    break;
                case PP_PLATE_OPTIMIZE_TARGET_COUNT:
                    optimize.mode = pp::OptimizeMode::target_count;
                    break;
                case PP_PLATE_OPTIMIZE_CLOSE_PAIRS:
                    optimize.mode = pp::OptimizeMode::close_pairs;
                    break;
                default:
                    return pp::fail(
                        PP_ERR_INVALID_ARG,
                        "pp_project_plate_optimize: unknown mode");
            }
            optimize.target_count = options->target_count;
            optimize.max_delta_e = options->max_delta_e;
        }

        PPJob_T& job = project->job;
        job.id = g_next_job_id.fetch_add(1, std::memory_order_relaxed);
        job.cancelled.store(false, std::memory_order_relaxed);
        job.progress.store(0.0F, std::memory_order_relaxed);
        *out_job = &job;

        report_progress(cb, job, 0.1F, kStageOptimize, user_data);
        if (job.cancelled.load(std::memory_order_relaxed)) {
            return PP_ERR_CANCELLED;
        }

        std::vector<pp::OptimizeEntry> entries;
        entries.reserve(project->plate_meta.size());
        for (const PPPlateMeta& meta : project->plate_meta) {
            pp::OptimizeEntry entry;
            entry.plate_id = meta.plate_id;
            entry.lab = meta.ink_lab;
            entry.coverage_permille = meta.coverage_permille;
            entry.enabled = meta.enabled != 0;
            entries.push_back(entry);
        }

        const pp::OptimizePlan plan = pp::plan_optimizer(entries, optimize);
        if (job.cancelled.load(std::memory_order_relaxed)) {
            return PP_ERR_CANCELLED;
        }

        project->suggestions = plan.steps;
        job.progress.store(1.0F, std::memory_order_relaxed);
        report_progress(cb, job, 1.0F, kStageDone, user_data);
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_suggestion_count(
    PPProjectHandle project, uint32_t* out_count) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_count == nullptr) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_suggestion_count: null argument");
        }
        *out_count = static_cast<uint32_t>(project->suggestions.size());
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_suggestion(
    PPProjectHandle project, uint32_t index,
    PPPlateMergeSuggestion* out_suggestion) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_suggestion == nullptr) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_suggestion: null argument");
        }

        const PPStatus header = check_struct_header(
            out_suggestion->struct_size, out_suggestion->abi_version,
            sizeof(PPPlateMergeSuggestion), "pp_project_plate_suggestion");
        if (header != PP_OK) {
            return header;
        }
        if (index >= project->suggestions.size()) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_suggestion: index is out of range");
        }

        const pp::MergeStep& step = project->suggestions[index];
        out_suggestion->keep_plate_id = step.keep_plate_id;
        out_suggestion->merge_plate_id = step.merge_plate_id;
        out_suggestion->delta_e = step.delta_e;
        out_suggestion->merged_coverage_permille =
            step.merged_coverage_permille;
        out_suggestion->reserved = 0;
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_merge(PPProjectHandle project,
                                        uint32_t keep_plate_id,
                                        uint32_t merge_plate_id) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_merge: project is null");
        }
        if (keep_plate_id == merge_plate_id) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_merge: keep and merge ids must differ");
        }
        if (project->plates == nullptr || project->plate_meta.size() < 2U) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_merge: fewer than two plates");
        }
        const size_t count = project->plate_meta.size();
        if (keep_plate_id >= count || merge_plate_id >= count) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_merge: plate_id is out of range");
        }
        if (project->plates->plate_count() != count) {
            return pp::fail(PP_ERR_INTERNAL,
                            "pp_project_plate_merge: plate store mismatch");
        }

        const size_t keep = keep_plate_id;
        const size_t merge = merge_plate_id;

        std::vector<uint8_t> keep_mask = project->plates->composite(keep);
        std::vector<uint8_t> merge_mask = project->plates->composite(merge);
        if (keep_mask.size() != merge_mask.size()) {
            return pp::fail(PP_ERR_INTERNAL,
                            "pp_project_plate_merge: mask size mismatch");
        }

        std::vector<uint8_t> union_mask(keep_mask.size(), 0);
        for (size_t i = 0; i < union_mask.size(); ++i) {
            union_mask[i] = std::max(keep_mask[i], merge_mask[i]);
        }
        const uint64_t ink_pixels = static_cast<uint64_t>(std::count(
            union_mask.begin(), union_mask.end(), static_cast<uint8_t>(255)));
        const uint64_t total_pixels =
            static_cast<uint64_t>(project->plates->width()) *
            static_cast<uint64_t>(project->plates->height());
        const uint32_t coverage = coverage_permille(ink_pixels, total_pixels);

        PPMergeRecord record;
        record.keep_index_before = static_cast<uint32_t>(keep);
        record.merge_index_before = static_cast<uint32_t>(merge);
        record.absorbed_meta = project->plate_meta[merge];
        record.keep_mask_before = std::move(keep_mask);
        record.merge_mask_before = std::move(merge_mask);

        // Mutate the store first: if layer construction throws, no record
        // exists and the project is unchanged.
        project->plates->reset_plate(keep, std::move(union_mask));
        project->plates->erase_plate(merge);

        project->plate_meta[keep].coverage_permille = coverage;
        project->plate_meta.erase(
            project->plate_meta.begin() + static_cast<std::ptrdiff_t>(merge));
        for (size_t i = 0; i < project->plate_meta.size(); ++i) {
            project->plate_meta[i].plate_id = static_cast<uint32_t>(i);
        }

        // Capacity was reserved by pp_project_create, so push cannot allocate.
        project->merge_history.push_back(std::move(record));
        if (project->merge_history.size() > kMergeHistoryDepth) {
            project->merge_history.erase(project->merge_history.begin());
        }
        project->suggestions.clear();
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_split(PPProjectHandle project,
                                        uint32_t plate_id) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_split: project is null");
        }
        if (project->plates == nullptr || project->plate_meta.empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_split: no plates");
        }
        if (project->merge_history.empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_split: no merge to split");
        }
        if (project->plates->plate_count() != project->plate_meta.size()) {
            return pp::fail(PP_ERR_INTERNAL,
                            "pp_project_plate_split: plate store mismatch");
        }

        const PPMergeRecord& record = project->merge_history.back();
        const size_t keep_current =
            static_cast<size_t>(record.keep_index_before) -
            (record.merge_index_before < record.keep_index_before ? 1U : 0U);
        if (plate_id != keep_current) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_split: plate_id is not the last merged plate");
        }
        if (project->plates->plate_count() >= PP_MAX_PLATES) {
            return pp::fail(PP_ERR_LIMIT_EXCEEDED,
                            "pp_project_plate_split: plate limit reached");
        }

        // Copy before mutating so a failed allocation leaves the project as-is.
        std::vector<uint8_t> keep_mask = record.keep_mask_before;
        std::vector<uint8_t> merge_mask = record.merge_mask_before;
        PPPlateMeta restored = record.absorbed_meta;

        const uint64_t total_pixels =
            static_cast<uint64_t>(project->plates->width()) *
            static_cast<uint64_t>(project->plates->height());
        const uint64_t keep_pixels = static_cast<uint64_t>(std::count(
            keep_mask.begin(), keep_mask.end(), static_cast<uint8_t>(255)));
        const uint32_t keep_coverage = coverage_permille(keep_pixels, total_pixels);

        // Reserve both containers before either is mutated so a failed
        // allocation leaves the project unchanged.
        project->plate_meta.reserve(PP_MAX_PLATES);
        project->plates->reserve_plates(project->plates->plate_count() + 1U);
        project->plates->restore_plates(
            keep_current, std::move(keep_mask),
            static_cast<size_t>(record.merge_index_before),
            std::move(merge_mask));

        project->plate_meta[keep_current].coverage_permille = keep_coverage;
        project->plate_meta.insert(
            project->plate_meta.begin() +
                static_cast<std::ptrdiff_t>(record.merge_index_before),
            std::move(restored));
        for (size_t i = 0; i < project->plate_meta.size(); ++i) {
            project->plate_meta[i].plate_id = static_cast<uint32_t>(i);
        }

        project->merge_history.pop_back();
        project->suggestions.clear();
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_merge_history_count(
    PPProjectHandle project, uint32_t* out_count) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_count == nullptr) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "pp_project_plate_merge_history_count: null argument");
        }
        *out_count = static_cast<uint32_t>(project->merge_history.size());
        pp::set_last_error("");
        return PP_OK;
    });
}

}  // extern "C"

