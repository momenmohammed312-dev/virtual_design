#include "core/engine_internal.h"

#include "color/color_manager.h"
#include "color/icc_profile.h"
#include "image/image_decoder.h"
#include "image/proxy_builder.h"
#include "mask/plate_store.h"
#include "separation/screen_optimizer.h"
#include "separation/separation_engine.h"

#include <opencv2/imgproc.hpp>
#include "pdf/libharu_writer.h"
#include "pdf/pdf_writer.h"
#include "raster/raster_ops.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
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
constexpr int32_t kStageExportPrepare = 7;
constexpr int32_t kStageExportWrite = 8;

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

/**
 * Flat-object spec for pp_project_export_pdf (RESEARCH-002, D-01).
 *
 * Hand-rolled because the M1 schema is tiny and fixed (numbers, booleans,
 * strings). Avoiding a JSON dependency keeps the vcpkg manifest unchanged.
 * Unknown keys are ignored for forward compatibility; a known key with the
 * wrong type or an out-of-range value fails the export rather than being
 * silently dropped. Nested objects/arrays are deliberately unsupported.
 */
struct ExportSpec {
    pp::PrintSpec print{};
    pp::FilmPolarity polarity = pp::FilmPolarity::positive;
    std::string job_id;
    bool actual_size = false;
    /** Source pixels-per-inch for actual-size placement; 0 = print.dpi. */
    uint32_t source_dpi = 0;
    /** Target ink width in mm (C5); placement derives from it when set. */
    bool has_target_width = false;
    double target_width_mm = 0.0;
    /** Target ink height in mm (C5); mutually exclusive with the width. */
    bool has_target_height = false;
    double target_height_mm = 0.0;
};

enum class SpecValueType { null_value, boolean, number, text };

struct SpecValue {
    SpecValueType type = SpecValueType::null_value;
    bool boolean = false;
    double number = 0.0;
    std::string text;
};

struct SpecParser {
    std::string_view input;
    size_t pos = 0;

    void skip_ws() noexcept {
        while (pos < input.size() &&
               (input[pos] == ' ' || input[pos] == '\t' || input[pos] == '\r' ||
                input[pos] == '\n')) {
            ++pos;
        }
    }

    [[nodiscard]] bool at_end() noexcept {
        skip_ws();
        return pos >= input.size();
    }

    bool consume(char expected) noexcept {
        skip_ws();
        if (pos < input.size() && input[pos] == expected) {
            ++pos;
            return true;
        }
        return false;
    }

    bool parse_hex4(uint32_t& value) noexcept {
        if (pos + 4U > input.size()) {
            return false;
        }
        value = 0;
        for (uint32_t i = 0; i < 4U; ++i) {
            const char c = input[pos + i];
            value <<= 4U;
            if (c >= '0' && c <= '9') {
                value += static_cast<uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                value += static_cast<uint32_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                value += static_cast<uint32_t>(c - 'A' + 10);
            } else {
                return false;
            }
        }
        pos += 4U;
        return true;
    }

    static void append_utf8(std::string& out, uint32_t codepoint) {
        if (codepoint < 0x80U) {
            out.push_back(static_cast<char>(codepoint));
        } else if (codepoint < 0x800U) {
            out.push_back(static_cast<char>(0xC0U | (codepoint >> 6U)));
            out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        } else if (codepoint < 0x10000U) {
            out.push_back(static_cast<char>(0xE0U | (codepoint >> 12U)));
            out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        } else {
            out.push_back(static_cast<char>(0xF0U | (codepoint >> 18U)));
            out.push_back(static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        }
    }

    bool parse_string(std::string& out) {
        if (!consume('"')) {
            return false;
        }
        out.clear();
        while (pos < input.size()) {
            const char c = input[pos++];
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (pos >= input.size()) {
                    return false;
                }
                const char escaped = input[pos++];
                switch (escaped) {
                    case '"':
                        out.push_back('"');
                        break;
                    case '\\':
                        out.push_back('\\');
                        break;
                    case '/':
                        out.push_back('/');
                        break;
                    case 'b':
                        out.push_back('\b');
                        break;
                    case 'f':
                        out.push_back('\f');
                        break;
                    case 'n':
                        out.push_back('\n');
                        break;
                    case 'r':
                        out.push_back('\r');
                        break;
                    case 't':
                        out.push_back('\t');
                        break;
                    case 'u': {
                        uint32_t codepoint = 0;
                        if (!parse_hex4(codepoint)) {
                            return false;
                        }
                        if (codepoint >= 0xD800U && codepoint <= 0xDBFFU &&
                            pos + 1U < input.size() && input[pos] == '\\' &&
                            input[pos + 1U] == 'u') {
                            pos += 2U;
                            uint32_t low = 0;
                            if (!parse_hex4(low)) {
                                return false;
                            }
                            if (low >= 0xDC00U && low <= 0xDFFFU) {
                                codepoint = 0x10000U +
                                            ((codepoint - 0xD800U) << 10U) +
                                            (low - 0xDC00U);
                            } else {
                                append_utf8(out, 0xFFFDU);
                                codepoint = low;
                            }
                        }
                        append_utf8(out, codepoint);
                        break;
                    }
                    default:
                        return false;
                }
                continue;
            }
            if (static_cast<unsigned char>(c) < 0x20U) {
                return false;
            }
            out.push_back(c);
        }
        return false;
    }

    bool parse_number(double& out) {
        const size_t start = pos;
        if (pos < input.size() && input[pos] == '-') {
            ++pos;
        }
        size_t digits = 0;
        while (pos < input.size() && input[pos] >= '0' && input[pos] <= '9') {
            ++pos;
            ++digits;
        }
        if (digits == 0) {
            return false;
        }
        if (pos < input.size() && input[pos] == '.') {
            ++pos;
            size_t fraction_digits = 0;
            while (pos < input.size() && input[pos] >= '0' && input[pos] <= '9') {
                ++pos;
                ++fraction_digits;
            }
            if (fraction_digits == 0) {
                return false;
            }
        }
        if (pos < input.size() && (input[pos] == 'e' || input[pos] == 'E')) {
            ++pos;
            if (pos < input.size() && (input[pos] == '+' || input[pos] == '-')) {
                ++pos;
            }
            size_t exponent_digits = 0;
            while (pos < input.size() && input[pos] >= '0' && input[pos] <= '9') {
                ++pos;
                ++exponent_digits;
            }
            if (exponent_digits == 0) {
                return false;
            }
        }
        const std::string token(input.substr(start, pos - start));
        char* end = nullptr;
        out = std::strtod(token.c_str(), &end);
        return end != nullptr && *end == '\0' && std::isfinite(out);
    }

    bool consume_literal(std::string_view word) noexcept {
        if (input.substr(pos, word.size()) != word) {
            return false;
        }
        pos += word.size();
        return true;
    }

    bool parse_value(SpecValue& value) {
        skip_ws();
        if (pos >= input.size()) {
            return false;
        }
        const char c = input[pos];
        if (c == '"') {
            value.type = SpecValueType::text;
            return parse_string(value.text);
        }
        if (c == 't') {
            if (!consume_literal("true")) {
                return false;
            }
            value.type = SpecValueType::boolean;
            value.boolean = true;
            return true;
        }
        if (c == 'f') {
            if (!consume_literal("false")) {
                return false;
            }
            value.type = SpecValueType::boolean;
            value.boolean = false;
            return true;
        }
        if (c == 'n') {
            if (!consume_literal("null")) {
                return false;
            }
            value.type = SpecValueType::null_value;
            return true;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            value.type = SpecValueType::number;
            return parse_number(value.number);
        }
        return false;
    }

    bool parse_object(std::vector<std::pair<std::string, SpecValue>>& fields) {
        if (!consume('{')) {
            return false;
        }
        if (consume('}')) {
            return true;
        }
        while (true) {
            std::string key;
            if (!parse_string(key)) {
                return false;
            }
            if (!consume(':')) {
                return false;
            }
            SpecValue value;
            if (!parse_value(value)) {
                return false;
            }
            fields.emplace_back(std::move(key), std::move(value));
            if (consume(',')) {
                continue;
            }
            return consume('}');
        }
    }
};

const SpecValue* find_spec_field(
    const std::vector<std::pair<std::string, SpecValue>>& fields,
    const char* key) noexcept {
    for (size_t i = 0; i < fields.size(); ++i) {
        if (fields[i].first == key) {
            return &fields[i].second;
        }
    }
    return nullptr;
}

bool spec_value_as_uint32(const SpecValue& value, uint32_t min_value,
                          uint32_t max_value, uint32_t& out) noexcept {
    if (value.type != SpecValueType::number || !std::isfinite(value.number)) {
        return false;
    }
    const double rounded = std::round(value.number);
    if (std::fabs(value.number - rounded) > 1e-9 ||
        rounded < static_cast<double>(min_value) ||
        rounded > static_cast<double>(max_value)) {
        return false;
    }
    out = static_cast<uint32_t>(rounded);
    return true;
}

PPStatus parse_export_spec(const char* spec_json, ExportSpec& spec) {
    std::string_view text(spec_json);
    while (!text.empty() &&
           (text.front() == ' ' || text.front() == '\t' || text.front() == '\r' ||
            text.front() == '\n')) {
        text.remove_prefix(1);
    }
    while (!text.empty() &&
           (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' ||
            text.back() == '\n')) {
        text.remove_suffix(1);
    }
    if (text.empty()) {
        return PP_OK;
    }

    SpecParser parser{text, 0};
    std::vector<std::pair<std::string, SpecValue>> fields;
    if (!parser.parse_object(fields) || !parser.at_end()) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "pp_project_export_pdf: spec_json must be a flat JSON object");
    }

    const auto number_field = [&fields](const char* key,
                                        double& out) -> bool {
        const SpecValue* value = find_spec_field(fields, key);
        if (value == nullptr) {
            return true;
        }
        if (value->type != SpecValueType::number) {
            return false;
        }
        out = value->number;
        return true;
    };

    double page_width_mm = spec.print.page_width_mm;
    double page_height_mm = spec.print.page_height_mm;
    double margin_mm = spec.print.margin_mm;
    if (!number_field("page_width_mm", page_width_mm) ||
        !std::isfinite(page_width_mm) || page_width_mm <= 0.0 ||
        page_width_mm > pp::kMaxPageDimensionMm) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "pp_project_export_pdf: page_width_mm must be in (0, 2000]");
    }
    if (!number_field("page_height_mm", page_height_mm) ||
        !std::isfinite(page_height_mm) || page_height_mm <= 0.0 ||
        page_height_mm > pp::kMaxPageDimensionMm) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "pp_project_export_pdf: page_height_mm must be in (0, 2000]");
    }
    if (!number_field("margin_mm", margin_mm) || !std::isfinite(margin_mm) ||
        margin_mm < 0.0) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "pp_project_export_pdf: margin_mm must be >= 0");
    }
    spec.print.page_width_mm = page_width_mm;
    spec.print.page_height_mm = page_height_mm;
    spec.print.margin_mm = margin_mm;

    const SpecValue* dpi_value = find_spec_field(fields, "dpi");
    if (dpi_value != nullptr) {
        uint32_t dpi = 0;
        if (!spec_value_as_uint32(*dpi_value, pp::kMinPrintDpi, pp::kMaxPrintDpi,
                                  dpi)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: dpi must be an integer in [72, 1200]");
        }
        spec.print.dpi = dpi;
    }

    const SpecValue* source_dpi_value = find_spec_field(fields, "source_dpi");
    if (source_dpi_value != nullptr) {
        uint32_t source_dpi = 0;
        if (!spec_value_as_uint32(*source_dpi_value, pp::kMinPrintDpi,
                                  pp::kMaxPrintDpi, source_dpi)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: source_dpi must be an integer in [72, 1200]");
        }
        spec.source_dpi = source_dpi;
    }

    const SpecValue* marks_value = find_spec_field(fields, "registration_marks");
    if (marks_value != nullptr) {
        if (marks_value->type != SpecValueType::boolean) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: registration_marks must be a boolean");
        }
        spec.print.registration_marks = marks_value->boolean;
    }

    const SpecValue* mark_style_value = find_spec_field(fields, "mark_style");
    if (mark_style_value != nullptr) {
        uint32_t style = 0;
        if (mark_style_value->type == SpecValueType::text) {
            if (mark_style_value->text == "cross") {
                style = 0;
            } else if (mark_style_value->text == "circle") {
                style = 1;
            } else if (mark_style_value->text == "crossed_circle") {
                style = 2;
            } else {
                return pp::fail(PP_ERR_INVALID_ARG,
                                "pp_project_export_pdf: mark_style must be cross, circle or crossed_circle");
            }
        } else if (!spec_value_as_uint32(*mark_style_value, 0, 2, style)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: mark_style must be 0, 1 or 2");
        }
        spec.print.mark_style = static_cast<pp::MarkStyle>(style);
    }

    const SpecValue* polarity_value = find_spec_field(fields, "polarity");
    if (polarity_value != nullptr) {
        uint32_t polarity = 0;
        if (polarity_value->type == SpecValueType::text) {
            if (polarity_value->text == "positive") {
                polarity = 0;
            } else if (polarity_value->text == "negative") {
                polarity = 1;
            } else {
                return pp::fail(PP_ERR_INVALID_ARG,
                                "pp_project_export_pdf: polarity must be positive or negative");
            }
        } else if (!spec_value_as_uint32(*polarity_value, 0, 1, polarity)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: polarity must be 0 or 1");
        }
        spec.polarity = static_cast<pp::FilmPolarity>(polarity);
    }

    const SpecValue* placement_value = find_spec_field(fields, "placement");
    if (placement_value != nullptr) {
        if (placement_value->type != SpecValueType::text ||
            (placement_value->text != "fit" &&
             placement_value->text != "actual_size")) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: placement must be fit or actual_size");
        }
        spec.actual_size = placement_value->text == "actual_size";
    }

    const SpecValue* target_value = find_spec_field(fields, "target_width_mm");
    if (target_value != nullptr) {
        if (target_value->type != SpecValueType::number ||
            !std::isfinite(target_value->number) ||
            target_value->number <= 0.0 ||
            target_value->number > pp::kMaxPageDimensionMm) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: target_width_mm must be in (0, 2000]");
        }
        spec.has_target_width = true;
        spec.target_width_mm = target_value->number;
    }

    const SpecValue* target_height_value =
        find_spec_field(fields, "target_height_mm");
    if (target_height_value != nullptr) {
        if (target_height_value->type != SpecValueType::number ||
            !std::isfinite(target_height_value->number) ||
            target_height_value->number <= 0.0 ||
            target_height_value->number > pp::kMaxPageDimensionMm) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: target_height_mm must be in (0, 2000]");
        }
        spec.has_target_height = true;
        spec.target_height_mm = target_height_value->number;
    }

    if (spec.has_target_width && spec.has_target_height) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "pp_project_export_pdf: specify only one of "
                        "target_width_mm or target_height_mm");
    }

    const SpecValue* job_id_value = find_spec_field(fields, "job_id");
    if (job_id_value != nullptr) {
        if (job_id_value->type != SpecValueType::text ||
            job_id_value->text.size() > 1024U) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: job_id must be a string of at most 1024 characters");
        }
        spec.job_id = job_id_value->text;
    }

    return PP_OK;
}

/**
 * Optional separation controls (RESEARCH-004 D-01/D-02).
 *
 * `colors` bounds the K-Means palette (1..16; absent = engine default 6).
 * `threshold` is an L* cutoff (0..100) for a single ink plate and requires
 * `colors` == 1. Unknown keys are rejected: silently ignoring a requested
 * option would separate with different plates than the caller asked for.
 */
struct SeparateParams {
    bool has_colors = false;
    uint32_t colors = 0;
    bool has_threshold = false;
    uint32_t threshold = 0;
    bool has_invert = false;
    bool invert = false;
    bool has_bg_tolerance = false;
    uint32_t bg_tolerance = 0;
    bool smart_bg = false;
    bool has_bg_edge = false;
    uint32_t bg_edge = 12;
};

PPStatus parse_separate_params(const char* params_json, SeparateParams& params) {
    std::string_view text(params_json);
    while (!text.empty() &&
           (text.front() == ' ' || text.front() == '\t' || text.front() == '\r' ||
            text.front() == '\n')) {
        text.remove_prefix(1);
    }
    while (!text.empty() &&
           (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' ||
            text.back() == '\n')) {
        text.remove_suffix(1);
    }
    if (text.empty()) {
        return PP_OK;
    }

    SpecParser parser{text, 0};
    std::vector<std::pair<std::string, SpecValue>> fields;
    if (!parser.parse_object(fields) || !parser.at_end()) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "pp_project_separate: params_json must be a flat JSON object");
    }

    for (const auto& [key, value] : fields) {
        if (key == "colors") {
            uint32_t colors = 0;
            if (!spec_value_as_uint32(value, 1, 16, colors)) {
                return pp::fail(
                    PP_ERR_INVALID_ARG,
                    "pp_project_separate: colors must be an integer in [1, 16]");
            }
            params.has_colors = true;
            params.colors = colors;
        } else if (key == "threshold") {
            uint32_t threshold = 0;
            if (!spec_value_as_uint32(value, 0, 100, threshold)) {
                return pp::fail(
                    PP_ERR_INVALID_ARG,
                    "pp_project_separate: threshold must be an integer in [0, 100]");
            }
            params.has_threshold = true;
            params.threshold = threshold;
        } else if (key == "bg_tolerance") {
            uint32_t tolerance = 0;
            if (!spec_value_as_uint32(value, 0, 100, tolerance)) {
                return pp::fail(
                    PP_ERR_INVALID_ARG,
                    "pp_project_separate: bg_tolerance must be an integer in [0, 100]");
            }
            params.has_bg_tolerance = true;
            params.bg_tolerance = tolerance;
        } else if (key == "invert") {
            if (value.type != SpecValueType::boolean) {
                return pp::fail(
                    PP_ERR_INVALID_ARG,
                    "pp_project_separate: invert must be a boolean");
            }
            params.has_invert = true;
            params.invert = value.boolean;
        } else if (key == "smart_bg") {
            if (value.type != SpecValueType::boolean) {
                return pp::fail(
                    PP_ERR_INVALID_ARG,
                    "pp_project_separate: smart_bg must be a boolean");
            }
            params.smart_bg = value.boolean;
        } else if (key == "bg_edge") {
            uint32_t edge = 0;
            if (!spec_value_as_uint32(value, 4, 60, edge)) {
                return pp::fail(
                    PP_ERR_INVALID_ARG,
                    "pp_project_separate: bg_edge must be an integer in [4, 60]");
            }
            params.has_bg_edge = true;
            params.bg_edge = edge;
        } else {
            return pp::fail(PP_ERR_INVALID_ARG,
                            ("pp_project_separate: unknown params_json key '" + key +
                             "'")
                                .c_str());
        }
    }

    if (params.has_threshold && (!params.has_colors || params.colors != 1U)) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "pp_project_separate: threshold requires colors == 1");
    }
    return PP_OK;
}

/**
 * Corner-seeded background mask for the threshold path: border flood fill
 * within [tolerance] Lab distance of the visible corner colour. Empty
 * when tolerance is 0 or no corner is visible.
 */
std::vector<uint8_t> compute_corner_bg_mask(const pp::LabImage& lab,
                                            const std::vector<uint8_t>& alpha,
                                            double tolerance) {
    std::vector<uint8_t> mask;
    const size_t pixel_count = static_cast<size_t>(lab.width) * lab.height;
    if (tolerance <= 0.0 || lab.width == 0 || lab.height == 0) {
        return mask;
    }
    const auto color_at = [&](size_t index) {
        const float* pixel = lab.pixels.data() + index * 3U;
        return pp::LabColor{pixel[0], pixel[1], pixel[2]};
    };
    const auto visible = [&](size_t index) {
        return alpha.empty() || alpha[index] != 0;
    };
    double sum_l = 0.0;
    double sum_a = 0.0;
    double sum_b = 0.0;
    uint32_t corner_count = 0;
    const size_t corner_indexes[4] = {
        0,
        static_cast<size_t>(lab.width - 1),
        static_cast<size_t>(lab.height - 1) * lab.width,
        pixel_count - 1,
    };
    for (const size_t corner : corner_indexes) {
        if (visible(corner)) {
            const pp::LabColor color = color_at(corner);
            sum_l += color.l;
            sum_a += color.a;
            sum_b += color.b;
            ++corner_count;
        }
    }
    if (corner_count == 0) {
        return mask;
    }
    const pp::LabColor average{
        static_cast<float>(sum_l / corner_count),
        static_cast<float>(sum_a / corner_count),
        static_cast<float>(sum_b / corner_count),
    };
    const auto within_tolerance = [&](size_t index) {
        const pp::LabColor color = color_at(index);
        const double dl = color.l - average.l;
        const double da = color.a - average.a;
        const double db = color.b - average.b;
        return std::sqrt(dl * dl + da * da + db * db) <= tolerance;
    };
    mask.assign(pixel_count, 0);
    std::vector<size_t> stack;
    const auto try_seed = [&](size_t index) {
        if (!mask[index] && visible(index) && within_tolerance(index)) {
            mask[index] = 1;
            stack.push_back(index);
        }
    };
    for (uint32_t x = 0; x < lab.width; ++x) {
        try_seed(x);
        try_seed(static_cast<size_t>(lab.height - 1) * lab.width + x);
    }
    for (uint32_t y = 0; y < lab.height; ++y) {
        try_seed(static_cast<size_t>(y) * lab.width);
        try_seed(static_cast<size_t>(y) * lab.width + (lab.width - 1));
    }
    while (!stack.empty()) {
        const size_t index = stack.back();
        stack.pop_back();
        const uint32_t x = static_cast<uint32_t>(index % lab.width);
        const uint32_t y = static_cast<uint32_t>(index / lab.width);
        const size_t neighbors[4] = {
            y > 0 ? index - lab.width : pixel_count,
            y + 1 < lab.height ? index + lab.width : pixel_count,
            x > 0 ? index - 1 : pixel_count,
            x + 1 < lab.width ? index + 1 : pixel_count,
        };
        for (const size_t neighbor : neighbors) {
            if (neighbor < pixel_count && !mask[neighbor] &&
                visible(neighbor) && within_tolerance(neighbor)) {
                mask[neighbor] = 1;
                stack.push_back(neighbor);
            }
        }
    }
    return mask;
}

/**
 * Single-plate threshold separation (Image Trace "Black and White" mode,
 * RESEARCH-004 D-02): ink where the pixel is visible and its L* is at or
 * below [threshold_l_star] (or at/above it when [invert]); the plate centre
 * is the mean Lab of the ink.
 *
 * Edges are smoothed before binarizing: the L* channel is upscaled x4
 * (capped by a pixel budget), Gaussian-smoothed, thresholded, then the ink
 * mask is area-downscaled and re-binarized at 50%, which removes most of
 * the source staircase on curves (reference-prototype recipe).
 */
pp::SeparationResult build_threshold_result(const pp::LabImage& lab,
                                             const std::vector<uint8_t>& alpha,
                                             uint32_t threshold_l_star,
                                             bool invert,
                                             const std::vector<uint8_t>* bg_mask) {
    pp::SeparationResult result;
    result.width = lab.width;
    result.height = lab.height;
    const size_t pixel_count = static_cast<size_t>(lab.width) * lab.height;
    result.labels.assign(pixel_count, -1);

    const bool has_alpha = !alpha.empty();
    const double limit = static_cast<double>(threshold_l_star);

    uint32_t factor = 4;
    while (factor > 1U &&
           static_cast<uint64_t>(lab.width) * factor *
                   (static_cast<uint64_t>(lab.height) * factor) >
               250'000'000ULL) {
        factor /= 2U;
    }

    std::vector<uint8_t> ink_mask(pixel_count, 0);
    if (factor == 1U) {
        for (size_t i = 0; i < pixel_count; ++i) {
            if (has_alpha && alpha[i] == 0) {
                continue;
            }
            const double lightness =
                static_cast<double>(lab.pixels.data()[i * 3U]);
            if (invert ? lightness >= limit : lightness <= limit) {
                ink_mask[i] = 255;
            }
        }
    } else {
        cv::Mat lightness(static_cast<int>(lab.height),
                          static_cast<int>(lab.width), CV_32FC1);
        for (size_t i = 0; i < pixel_count; ++i) {
            lightness.at<float>(static_cast<int>(i / lab.width),
                                static_cast<int>(i % lab.width)) =
                lab.pixels.data()[i * 3U];
        }
        cv::Mat big;
        cv::resize(lightness, big,
                   cv::Size(static_cast<int>(lab.width * factor),
                            static_cast<int>(lab.height * factor)),
                   0, 0, cv::INTER_CUBIC);
        cv::GaussianBlur(big, big, cv::Size(0, 0), 0.45 * factor);

        cv::Mat alpha_big;
        if (has_alpha) {
            cv::Mat alpha_mat(static_cast<int>(lab.height),
                              static_cast<int>(lab.width), CV_8UC1,
                              const_cast<uint8_t*>(alpha.data()));
            cv::resize(alpha_mat, alpha_big, big.size(), 0, 0,
                       cv::INTER_NEAREST);
        }

        cv::Mat ink_big(big.rows, big.cols, CV_8UC1, cv::Scalar(0));
        for (int y = 0; y < big.rows; ++y) {
            const float* row = big.ptr<float>(y);
            uint8_t* ink_row = ink_big.ptr<uint8_t>(y);
            const uint8_t* alpha_row =
                has_alpha ? alpha_big.ptr<uint8_t>(y) : nullptr;
            for (int x = 0; x < big.cols; ++x) {
                if (alpha_row != nullptr && alpha_row[x] == 0) {
                    continue;
                }
                const double value = static_cast<double>(row[x]);
                if (invert ? value >= limit : value <= limit) {
                    ink_row[x] = 255;
                }
            }
        }

        cv::Mat ink_small;
        cv::resize(ink_big, ink_small,
                   cv::Size(static_cast<int>(lab.width),
                            static_cast<int>(lab.height)),
                   0, 0, cv::INTER_AREA);
        for (size_t i = 0; i < pixel_count; ++i) {
            if (ink_small.ptr<uint8_t>(static_cast<int>(i / lab.width))
                               [static_cast<int>(i % lab.width)] > 127) {
                ink_mask[i] = 255;
            }
        }
    }

    double sum_l = 0.0;
    double sum_a = 0.0;
    double sum_b = 0.0;
    uint64_t ink_pixels = 0;
    if (bg_mask != nullptr && bg_mask->size() == pixel_count) {
        for (size_t i = 0; i < pixel_count; ++i) {
            if ((*bg_mask)[i] != 0) {
                ink_mask[i] = 0;
            }
        }
    }
    for (size_t i = 0; i < pixel_count; ++i) {
        if (ink_mask[i] != 255) {
            continue;
        }
        result.labels[i] = 0;
        sum_l += static_cast<double>(lab.pixels.data()[i * 3U]);
        sum_a += static_cast<double>(lab.pixels.data()[i * 3U + 1U]);
        sum_b += static_cast<double>(lab.pixels.data()[i * 3U + 2U]);
        ++ink_pixels;
    }
    result.background_pixels = static_cast<uint64_t>(pixel_count) - ink_pixels;
    if (ink_pixels > 0) {
        const double count = static_cast<double>(ink_pixels);
        result.centers.push_back(pp::LabColor{static_cast<float>(sum_l / count),
                                              static_cast<float>(sum_a / count),
                                              static_cast<float>(sum_b / count)});
        result.pixel_counts.push_back(ink_pixels);
    }
    return result;
}

/** FNV-1a 64 over the composite mask; deterministic across runs and platforms. */
std::string plate_mask_hash_hex(const PPProject_T& project, size_t plate_id) {
    const std::vector<uint8_t> mask = project.plates->composite(plate_id);
    uint64_t hash = 14695981039346656037ULL;
    for (const uint8_t byte : mask) {
        hash ^= static_cast<uint64_t>(byte);
        hash *= 1099511628211ULL;
    }
    static constexpr char kHexDigits[] = "0123456789abcdef";
    std::string hex;
    hex.resize(16);
    for (int i = 15; i >= 0; --i) {
        hex[static_cast<size_t>(i)] = kHexDigits[hash & 0xFULL];
        hash >>= 4U;
    }
    return hex;
}

PPStatus write_command_result(char* out, uint32_t capacity,
                              const std::string& json) {
    if (out == nullptr || json.size() + 1U > capacity) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "command result buffer too small (need at least 256 bytes)");
    }
    std::memcpy(out, json.c_str(), json.size() + 1U);
    return PP_OK;
}

constexpr size_t kCommandUndoCap = 64;

PPStatus run_set_plate_enabled(PPProject_T& project, uint32_t plate_id,
                               bool enabled, bool record_undo,
                               std::string& result_json) {
    if (project.plates == nullptr || plate_id >= project.plate_meta.size()) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "command set_plate_enabled: plate_id out of range");
    }
    PPPlateMeta& meta = project.plate_meta[plate_id];
    const bool previous = meta.enabled != 0;
    if (record_undo && previous != enabled) {
        if (project.command_undo.size() >= kCommandUndoCap) {
            project.command_undo.erase(project.command_undo.begin());
        }
        project.command_undo.push_back(PPCommandUndoEntry{
            std::string("{\"name\":\"set_plate_enabled\",\"plate_id\":") +
                std::to_string(plate_id) + ",\"enabled\":" +
                (previous ? "true" : "false") + "}",
            false, 0, {}});
    }
    meta.enabled = enabled ? 1U : 0U;
    project.suggestions.clear();
    result_json = std::string("{\"name\":\"set_plate_enabled\",\"plate_id\":") +
                  std::to_string(plate_id) + ",\"enabled\":" +
                  (enabled ? "true" : "false") + ",\"mask_hash\":\"" +
                  plate_mask_hash_hex(project, plate_id) + "\"}";
    return PP_OK;
}

/**
 * Shared separation pipeline (Lab -> result -> PlateStore + meta).
 *
 * Used by pp_project_separate and by reseparate commands; the caller owns
 * job setup and any command-undo bookkeeping. On success the stored
 * separation params describe the plates now in the project.
 */
PPStatus run_separation(PPProject_T& project, const SeparateParams& params,
                        PPProgressFn cb, PPJob_T& job, void* user_data) {
    const pp::ImageBuffer& image = *project.image;
    const std::vector<uint8_t> alpha = alpha_channel(image);
    const uint64_t total_pixels =
        static_cast<uint64_t>(image.width) * image.height;

    // Edge-preserving bilateral prefilter (d=5, sigmaColor=25, sigmaSpace=5,
    // the reference-prototype recipe) before Lab conversion: removes
    // upscale/JPEG noise without blurring colour boundaries. Alpha is
    // preserved byte-for-byte; any OpenCV failure falls back to the source.
    pp::ImageBuffer prepared = image;
    if (prepared.format == pp::ImageFormat::rgba8 && prepared.width >= 128 &&
        prepared.height >= 128 && !prepared.pixels.empty()) {
        try {
            std::vector<uint8_t> saved_alpha;
            saved_alpha.reserve(static_cast<size_t>(total_pixels));
            for (size_t i = 3; i < prepared.pixels.size(); i += 4U) {
                saved_alpha.push_back(prepared.pixels[i]);
            }
            cv::Mat rgba(static_cast<int>(prepared.height),
                         static_cast<int>(prepared.width), CV_8UC4,
                         prepared.pixels.data());
            cv::Mat bgr;
            cv::cvtColor(rgba, bgr, cv::COLOR_RGBA2BGR);
            cv::bilateralFilter(bgr, bgr, 5, 25, 5);
            cv::cvtColor(bgr, rgba, cv::COLOR_BGR2RGBA);
            size_t alpha_index = 0;
            for (size_t i = 3;
                 i < prepared.pixels.size() && alpha_index < saved_alpha.size();
                 i += 4U) {
                prepared.pixels[i] = saved_alpha[alpha_index++];
            }
        } catch (const cv::Exception&) {
            prepared = image;
        }
    }

    report_progress(cb, job, 0.05F, kStageSeparateLab, user_data);
    const pp::LabImage lab =
        pp::ColorManager::rgba_to_lab(prepared, pp::IccProfile::srgb());
    job.progress.store(0.35F, std::memory_order_relaxed);
    if (job.cancelled.load(std::memory_order_relaxed)) {
        return PP_ERR_CANCELLED;
    }

    report_progress(cb, job, 0.35F, kStageSeparateCluster, user_data);
    std::vector<uint8_t> bg_mask;
    if (params.smart_bg) {
        bg_mask = pp::SeparationEngine::smart_background_mask(
            lab, alpha, static_cast<double>(params.bg_edge));
    }
    if (bg_mask.empty() && params.has_bg_tolerance &&
        params.bg_tolerance > 0) {
        bg_mask = compute_corner_bg_mask(
            lab, alpha, static_cast<double>(params.bg_tolerance));
    }
    // User selection: outside the keep-region is substrate in both paths.
    if (!project.selection_mask.empty()) {
        const size_t sel_count =
            static_cast<size_t>(image.width) * image.height;
        if (project.selection_mask.size() == sel_count) {
            if (bg_mask.empty()) {
                bg_mask.assign(sel_count, 0);
            }
            for (size_t i = 0; i < sel_count; ++i) {
                if (project.selection_mask[i] == 0) {
                    bg_mask[i] = 1;
                }
            }
        }
    }
    pp::SeparationResult result;
    if (params.has_threshold) {
        result = build_threshold_result(lab, alpha, params.threshold,
                                        params.invert,
                                        bg_mask.empty() ? nullptr : &bg_mask);
    } else {
        pp::SeparationOptions options;
        if (params.has_colors) {
            options.max_colors = params.colors;
        }
        options.invert_substrate = params.invert;
        if (params.has_bg_tolerance) {
            options.bg_tolerance = static_cast<double>(params.bg_tolerance);
        }
        options.smart_bg_knockout = params.smart_bg;
        options.bg_edge_threshold = static_cast<double>(params.bg_edge);
        options.selection = project.selection_mask;
        result = pp::SeparationEngine::separate(lab, alpha, options);
    }
    job.progress.store(0.7F, std::memory_order_relaxed);
    if (job.cancelled.load(std::memory_order_relaxed)) {
        return PP_ERR_CANCELLED;
    }
    if (result.plate_count() > PP_MAX_PLATES) {
        return pp::fail(PP_ERR_LIMIT_EXCEEDED,
                        "separation: more than PP_MAX_PLATES inks");
    }

    report_progress(cb, job, 0.7F, kStageSeparatePlates, user_data);
    auto store = std::make_unique<pp::PlateStore>(image.width, image.height);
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

        const float progress = 0.7F + plate_span * static_cast<float>(i + 1U);
        job.progress.store(progress, std::memory_order_relaxed);
        report_progress(cb, job, progress, kStageSeparatePlates, user_data);
    }

    project.plates = std::move(store);
    project.plate_meta = std::move(meta);
    project.suggestions.clear();
    project.merge_history.clear();
    project.sep_has_colors = params.has_colors;
    project.sep_colors = params.colors;
    project.sep_has_threshold = params.has_threshold;
    project.sep_threshold = params.threshold;
    project.sep_invert = params.invert;
    project.sep_bg_tolerance =
        params.has_bg_tolerance ? static_cast<double>(params.bg_tolerance) : 0.0;
    project.sep_smart_bg = params.smart_bg;
    project.sep_bg_edge = static_cast<double>(params.bg_edge);
    job.progress.store(1.0F, std::memory_order_relaxed);
    report_progress(cb, job, 1.0F, kStageDone, user_data);
    return PP_OK;
}

void push_command_inverse(PPProject_T& project, std::string inverse) {
    if (project.command_undo.size() >= kCommandUndoCap) {
        project.command_undo.erase(project.command_undo.begin());
    }
    project.command_undo.push_back(
        PPCommandUndoEntry{std::move(inverse), false, 0, {}});
}

PPStatus run_reseparate_command(
    PPProject_T& project, const std::string& name,
    const std::vector<std::pair<std::string, SpecValue>>& fields,
    bool record_undo, std::string& result_json) {
    const bool is_threshold = name == "set_threshold";
    for (const auto& entry : fields) {
        const bool allowed = entry.first == "name" || entry.first == "invert" ||
                             entry.first == "bg_tolerance" ||
                             entry.first == "smart_bg" ||
                             entry.first == "bg_edge" ||
                             (is_threshold ? entry.first == "threshold"
                                           : entry.first == "colors");
        if (!allowed) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            ("unknown command key '" + entry.first + "'").c_str());
        }
    }

    SeparateParams next;
    if (is_threshold) {
        const SpecValue* value = find_spec_field(fields, "threshold");
        uint32_t threshold = 0;
        if (value == nullptr ||
            !spec_value_as_uint32(*value, 0, 100, threshold)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "set_threshold: threshold must be an integer in [0, 100]");
        }
        next.has_colors = true;
        next.colors = 1;
        next.has_threshold = true;
        next.threshold = threshold;
    } else {
        const SpecValue* value = find_spec_field(fields, "colors");
        uint32_t colors = 0;
        if (value == nullptr || !spec_value_as_uint32(*value, 0, 16, colors)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "set_color_count: colors must be an integer in [0, 16] (0 = auto)");
        }
        next.has_colors = colors > 0;
        next.colors = colors;
    }

    const SpecValue* invert_value = find_spec_field(fields, "invert");
    if (invert_value != nullptr) {
        if (invert_value->type != SpecValueType::boolean) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "command: invert must be a boolean");
        }
        next.has_invert = true;
        next.invert = invert_value->boolean;
    }

    const SpecValue* bg_value = find_spec_field(fields, "bg_tolerance");
    if (bg_value != nullptr) {
        uint32_t tolerance = 0;
        if (!spec_value_as_uint32(*bg_value, 0, 100, tolerance)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "command: bg_tolerance must be an integer in [0, 100]");
        }
        next.has_bg_tolerance = true;
        next.bg_tolerance = tolerance;
    }

    const SpecValue* smart_value = find_spec_field(fields, "smart_bg");
    if (smart_value != nullptr) {
        if (smart_value->type != SpecValueType::boolean) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "command: smart_bg must be a boolean");
        }
        next.smart_bg = smart_value->boolean;
    } else {
        next.smart_bg = project.sep_smart_bg;
    }

    const SpecValue* edge_value = find_spec_field(fields, "bg_edge");
    if (edge_value != nullptr) {
        uint32_t edge = 0;
        if (!spec_value_as_uint32(*edge_value, 4, 60, edge)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "command: bg_edge must be an integer in [4, 60]");
        }
        next.has_bg_edge = true;
        next.bg_edge = edge;
    } else {
        next.has_bg_edge = project.sep_smart_bg;
        next.bg_edge = static_cast<uint32_t>(project.sep_bg_edge);
    }

    if (!project.image || project.image->empty()) {
        return pp::fail(PP_ERR_INVALID_ARG, "command: no image imported");
    }

    const bool changed = next.has_colors != project.sep_has_colors ||
                         (next.has_colors && next.colors != project.sep_colors) ||
                         next.has_threshold != project.sep_has_threshold ||
                         (next.has_threshold &&
                          next.threshold != project.sep_threshold) ||
                         next.invert != project.sep_invert ||
                         (next.has_bg_tolerance
                              ? static_cast<double>(next.bg_tolerance)
                              : 0.0) != project.sep_bg_tolerance ||
                          next.smart_bg != project.sep_smart_bg ||
                          static_cast<double>(next.bg_edge) !=
                              project.sep_bg_edge;
    const std::string invert_suffix = project.sep_invert ? ",\"invert\":true" : "";
    const std::string smart_suffix =
        project.sep_smart_bg
            ? ",\"smart_bg\":true,\"bg_edge\":" +
                  std::to_string(static_cast<uint32_t>(project.sep_bg_edge))
            : "";
    const std::string bg_suffix =
        project.sep_bg_tolerance > 0.0
            ? ",\"bg_tolerance\":" +
                  std::to_string(static_cast<uint32_t>(project.sep_bg_tolerance))
            : "";
    std::string inverse;
    if (project.sep_has_threshold) {
        inverse = "{\"name\":\"set_threshold\",\"threshold\":" +
                  std::to_string(project.sep_threshold) + invert_suffix +
                  bg_suffix + smart_suffix + "}";
    } else {
        inverse = "{\"name\":\"set_color_count\",\"colors\":" +
                  std::to_string(project.sep_has_colors ? project.sep_colors : 0U) +
                  invert_suffix + bg_suffix + smart_suffix + "}";
    }

    PPJob_T& job = project.job;
    job.id = g_next_job_id.fetch_add(1, std::memory_order_relaxed);
    job.cancelled.store(false, std::memory_order_relaxed);
    job.progress.store(0.0F, std::memory_order_relaxed);
    const PPStatus status = run_separation(project, next, nullptr, job, nullptr);
    if (status != PP_OK) {
        return status;
    }
    if (record_undo && changed) {
        push_command_inverse(project, std::move(inverse));
    }

    const std::string hash =
        project.plate_meta.empty() ? std::string() : plate_mask_hash_hex(project, 0);
    result_json = "{\"name\":\"" + name + "\",\"plate_count\":" +
                  std::to_string(project.plate_meta.size()) + ",\"colors\":" +
                  std::to_string(project.sep_has_colors ? project.sep_colors : 0U) +
                  ",\"threshold\":" +
                  std::to_string(project.sep_has_threshold
                                     ? static_cast<int>(project.sep_threshold)
                                     : -1) +
                  ",\"invert\":" +
                  std::string(project.sep_invert ? "true" : "false") +
                  ",\"bg_tolerance\":" +
                  std::to_string(static_cast<uint32_t>(project.sep_bg_tolerance)) +
                  ",\"smart_bg\":" +
                  std::string(project.sep_smart_bg ? "true" : "false") +
                  ",\"bg_edge\":" +
                  std::to_string(static_cast<uint32_t>(project.sep_bg_edge)) +
                  ",\"mask_hash\":\"" + hash + "\"}";
    return PP_OK;
}

/**
 * Mask cleanup commands (despeckle / morph) over one plate's composite.
 *
 * On change the pre-op mask is snapshot onto the undo stack, so undo
 * restores it bit-exactly (the plate's brush delta layer is cleared by
 * the reset, like every structural plate edit).
 */
PPStatus run_mask_op_command(
    PPProject_T& project, const std::string& name,
    const std::vector<std::pair<std::string, SpecValue>>& fields,
    bool record_undo, std::string& result_json) {
    const bool is_despeckle = name == "despeckle";
    for (const auto& entry : fields) {
        const bool allowed =
            entry.first == "name" || entry.first == "plate_id" ||
            (is_despeckle
                 ? entry.first == "min_area_px"
                 : (entry.first == "op" || entry.first == "kernel_px"));
        if (!allowed) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            ("unknown command key '" + entry.first + "'").c_str());
        }
    }

    const SpecValue* plate_value = find_spec_field(fields, "plate_id");
    uint32_t plate_id = 0;
    if (plate_value == nullptr ||
        !spec_value_as_uint32(*plate_value, 0, 1000000, plate_id)) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "mask op: plate_id must be a non-negative integer");
    }
    if (project.plates == nullptr || plate_id >= project.plate_meta.size()) {
        return pp::fail(PP_ERR_INVALID_ARG, "mask op: plate_id out of range");
    }

    std::vector<uint8_t> before = project.plates->composite(plate_id);
    std::vector<uint8_t> after;
    if (is_despeckle) {
        const SpecValue* value = find_spec_field(fields, "min_area_px");
        uint32_t min_area = 0;
        if (value == nullptr ||
            !spec_value_as_uint32(*value, 1, 250000000, min_area)) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "despeckle: min_area_px must be an integer in [1, 250000000]");
        }
        after = before;
        pp::RasterOps::despeckle(
            std::span<uint8_t>(after.data(), after.size()),
            project.plates->width(), project.plates->height(), min_area);
    } else {
        const SpecValue* op_value = find_spec_field(fields, "op");
        const SpecValue* kernel_value = find_spec_field(fields, "kernel_px");
        uint32_t kernel_px = 0;
        if (op_value == nullptr || op_value->type != SpecValueType::text ||
            kernel_value == nullptr ||
            !spec_value_as_uint32(*kernel_value, 3, 101, kernel_px) ||
            kernel_px % 2U == 0U) {
            return pp::fail(
                PP_ERR_INVALID_ARG,
                "morph requires op (erode|dilate|open|close) and odd kernel_px in [3, 101]");
        }
        pp::MorphOptions options;
        if (op_value->text == "erode") {
            options.op = pp::MorphOp::erode;
        } else if (op_value->text == "dilate") {
            options.op = pp::MorphOp::dilate;
        } else if (op_value->text == "open") {
            options.op = pp::MorphOp::opening;
        } else if (op_value->text == "close") {
            options.op = pp::MorphOp::closing;
        } else {
            return pp::fail(PP_ERR_INVALID_ARG,
                            ("morph: unknown op '" + op_value->text + "'").c_str());
        }
        options.kernel = pp::MorphKernel::ellipse;
        options.kernel_size = kernel_px;
        options.iterations = 1;
        after.assign(before.size(), 0);
        pp::RasterOps::morph(
            std::span<const uint8_t>(before.data(), before.size()),
            project.plates->width(), project.plates->height(), options,
            std::span<uint8_t>(after.data(), after.size()));
    }

    const bool changed = after != before;
    if (record_undo && changed) {
        if (project.command_undo.size() >= kCommandUndoCap) {
            project.command_undo.erase(project.command_undo.begin());
        }
        project.command_undo.push_back(
            PPCommandUndoEntry{"", true, plate_id, before});
    }
    project.plates->reset_plate(plate_id, std::move(after));
    project.suggestions.clear();
    result_json = "{\"name\":\"" + name + "\",\"plate_id\":" +
                  std::to_string(plate_id) + ",\"changed\":" +
                  (changed ? "true" : "false") + ",\"mask_hash\":\"" +
                  plate_mask_hash_hex(project, plate_id) + "\"}";
    return PP_OK;
}

PPStatus run_command_json(PPProject_T& project, const char* command_json,
                          bool record_undo, std::string& result_json) {
    SpecParser parser{std::string_view(command_json), 0};
    std::vector<std::pair<std::string, SpecValue>> fields;
    if (!parser.parse_object(fields) || !parser.at_end()) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "command_json must be a flat JSON object");
    }
    const SpecValue* name_value = find_spec_field(fields, "name");
    if (name_value == nullptr || name_value->type != SpecValueType::text) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "command_json requires a \"name\" string");
    }
    if (name_value->text == "set_color_count" ||
        name_value->text == "set_threshold") {
        return run_reseparate_command(project, name_value->text, fields,
                                      record_undo, result_json);
    }
    if (name_value->text == "despeckle" || name_value->text == "morph") {
        return run_mask_op_command(project, name_value->text, fields,
                                   record_undo, result_json);
    }
    if (name_value->text != "set_plate_enabled") {
        return pp::fail(PP_ERR_INVALID_ARG,
                        ("unknown command '" + name_value->text + "'").c_str());
    }
    for (const auto& entry : fields) {
        if (entry.first != "name" && entry.first != "plate_id" &&
            entry.first != "enabled") {
            return pp::fail(PP_ERR_INVALID_ARG,
                            ("unknown command key '" + entry.first + "'").c_str());
        }
    }
    const SpecValue* plate_value = find_spec_field(fields, "plate_id");
    const SpecValue* enabled_value = find_spec_field(fields, "enabled");
    uint32_t plate_id = 0;
    if (plate_value == nullptr ||
        !spec_value_as_uint32(*plate_value, 0, 1000000, plate_id)) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "set_plate_enabled: plate_id must be a non-negative integer");
    }
    if (enabled_value == nullptr ||
        enabled_value->type != SpecValueType::boolean) {
        return pp::fail(PP_ERR_INVALID_ARG,
                        "set_plate_enabled: enabled must be a boolean");
    }
    return run_set_plate_enabled(project, plate_id, enabled_value->boolean,
                                 record_undo, result_json);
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
        project->command_undo.clear();
        project->sep_has_colors = false;
        project->sep_colors = 0;
        project->sep_has_threshold = false;
        project->sep_threshold = 0;
        project->sep_invert = false;
        project->sep_bg_tolerance = 0.0;
        project->sep_smart_bg = false;
        project->sep_bg_edge = 12.0;
        project->selection_mask.clear();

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

        SeparateParams separate_params;
        const PPStatus parsed_params =
            parse_separate_params(params_json, separate_params);
        if (parsed_params != PP_OK) {
            return parsed_params;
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

        const PPStatus separated =
            run_separation(*project, separate_params, cb, job, user_data);
        if (separated != PP_OK) {
            return separated;
        }
        project->command_undo.clear();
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
        if (mode != 0 && mode != 1) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_plate_apply_stroke: mode must be 0 (paint) or 1 (erase)");
        }
        if (project->plates == nullptr || plate_id >= project->plate_meta.size()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_plate_apply_stroke: plate_id out of range");
        }
        const pp::BrushMode brush_mode =
            mode == 1 ? pp::BrushMode::erase : pp::BrushMode::paint;
        project->plates->apply_stroke(
            plate_id,
            std::span<const float>(xy_points,
                                   static_cast<size_t>(point_count) * 2U),
            radius, brush_mode);
        project->suggestions.clear();
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_undo(PPProjectHandle project,
                                       uint32_t plate_id,
                                       uint32_t* out_performed) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_performed == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_plate_undo: null argument");
        }
        if (project->plates == nullptr || plate_id >= project->plate_meta.size()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_undo: plate_id out of range");
        }
        const bool performed = project->plates->undo(plate_id);
        *out_performed = performed ? 1U : 0U;
        if (performed) {
            project->suggestions.clear();
        }
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_redo(PPProjectHandle project,
                                       uint32_t plate_id,
                                       uint32_t* out_performed) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_performed == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_plate_redo: null argument");
        }
        if (project->plates == nullptr || plate_id >= project->plate_meta.size()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_redo: plate_id out of range");
        }
        const bool performed = project->plates->redo(plate_id);
        *out_performed = performed ? 1U : 0U;
        if (performed) {
            project->suggestions.clear();
        }
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_plate_history(PPProjectHandle project,
                                          uint32_t plate_id,
                                          uint32_t* out_can_undo,
                                          uint32_t* out_can_redo) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_can_undo == nullptr ||
            out_can_redo == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_history: null argument");
        }
        if (project->plates == nullptr || plate_id >= project->plate_meta.size()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_plate_history: plate_id out of range");
        }
        *out_can_undo = project->plates->can_undo(plate_id) ? 1U : 0U;
        *out_can_redo = project->plates->can_redo(plate_id) ? 1U : 0U;
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_selection_click(PPProjectHandle project, float x,
                                             float y,
                                             float edge_threshold) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || project->image == nullptr ||
            project->image->empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_selection_click: no image imported");
        }
        if (!(edge_threshold > 0.0f)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_selection_click: edge_threshold must "
                            "be > 0");
        }
        const pp::ImageBuffer& image = *project->image;
        const int32_t seed_x = static_cast<int32_t>(x);
        const int32_t seed_y = static_cast<int32_t>(y);
        if (seed_x < 0 || seed_y < 0 ||
            seed_x >= static_cast<int32_t>(image.width) ||
            seed_y >= static_cast<int32_t>(image.height)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_selection_click: seed out of range");
        }
        const std::vector<uint8_t> alpha = alpha_channel(image);
        const pp::LabImage lab =
            pp::ColorManager::rgba_to_lab(image, pp::IccProfile::srgb());
        const size_t pixel_count =
            static_cast<size_t>(image.width) * image.height;
        const auto visible = [&](size_t index) {
            return alpha.empty() || alpha[index] != 0;
        };
        const size_t seed =
            static_cast<size_t>(seed_y) * image.width +
            static_cast<size_t>(seed_x);
        if (!visible(seed)) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_selection_click: seed is transparent");
        }
        if (project->selection_mask.size() != pixel_count) {
            project->selection_mask.assign(pixel_count, 0);
        }
        const double threshold_sq =
            static_cast<double>(edge_threshold) * edge_threshold;
        const auto step_sq = [&](size_t first, size_t second) {
            const float* a = lab.pixels.data() + first * 3U;
            const float* b = lab.pixels.data() + second * 3U;
            const double dl = a[0] - b[0];
            const double da = a[1] - b[1];
            const double db = a[2] - b[2];
            return dl * dl + da * da + db * db;
        };
        std::vector<uint8_t> visited(pixel_count, 0);
        std::vector<size_t> stack{seed};
        visited[seed] = 1;
        project->selection_mask[seed] = 1;
        while (!stack.empty()) {
            const size_t index = stack.back();
            stack.pop_back();
            const uint32_t cx = static_cast<uint32_t>(index % image.width);
            const uint32_t cy = static_cast<uint32_t>(index / image.width);
            const size_t neighbors[4] = {
                cy > 0 ? index - image.width : pixel_count,
                cy + 1 < image.height ? index + image.width : pixel_count,
                cx > 0 ? index - 1 : pixel_count,
                cx + 1 < image.width ? index + 1 : pixel_count,
            };
            for (const size_t neighbor : neighbors) {
                if (neighbor < pixel_count && visible(neighbor) &&
                    !visited[neighbor] &&
                    step_sq(index, neighbor) <= threshold_sq) {
                    visited[neighbor] = 1;
                    project->selection_mask[neighbor] = 1;
                    stack.push_back(neighbor);
                }
            }
        }
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_selection_rect(PPProjectHandle project, float x0,
                                           float y0, float x1, float y1) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || project->image == nullptr ||
            project->image->empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_selection_rect: no image imported");
        }
        const pp::ImageBuffer& image = *project->image;
        const int32_t width = static_cast<int32_t>(image.width);
        const int32_t height = static_cast<int32_t>(image.height);
        const auto clamp_coord = [](float value, int32_t limit) {
            const int32_t coord = static_cast<int32_t>(value);
            return std::max<int32_t>(0, std::min<int32_t>(coord, limit - 1));
        };
        int32_t left = clamp_coord(x0, width);
        int32_t right = clamp_coord(x1, width);
        int32_t top = clamp_coord(y0, height);
        int32_t bottom = clamp_coord(y1, height);
        if (right < left) {
            std::swap(left, right);
        }
        if (bottom < top) {
            std::swap(top, bottom);
        }
        const size_t pixel_count =
            static_cast<size_t>(image.width) * image.height;
        project->selection_mask.assign(pixel_count, 0);
        for (int32_t y = top; y <= bottom; ++y) {
            const size_t row = static_cast<size_t>(y) * image.width;
            for (int32_t x = left; x <= right; ++x) {
                project->selection_mask[row + static_cast<size_t>(x)] = 1;
            }
        }
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_selection_clear(PPProjectHandle project) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_selection_clear: null project");
        }
        project->selection_mask.clear();
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_export_pdf(PPProjectHandle project,
                                       const char* out_pdf_utf8,
                                       const char* spec_json,
                                       PPProgressFn cb, void* user_data,
                                       PPJobHandle* out_job) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_pdf_utf8 == nullptr || spec_json == nullptr ||
            out_job == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_export_pdf: null argument");
        }
        *out_job = nullptr;

        if (out_pdf_utf8[0] == '\0') {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: empty output path");
        }

        ExportSpec spec;
        const PPStatus parsed = parse_export_spec(spec_json, spec);
        if (parsed != PP_OK) {
            return parsed;
        }

        if (project->plates == nullptr || project->plate_meta.empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: no plates, run pp_project_separate first");
        }

        std::vector<size_t> enabled;
        enabled.reserve(project->plate_meta.size());
        for (size_t i = 0; i < project->plate_meta.size(); ++i) {
            if (project->plate_meta[i].enabled != 0) {
                enabled.push_back(i);
            }
        }
        if (enabled.empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: no enabled plates");
        }

        std::filesystem::path output_path;
        try {
            output_path = std::filesystem::u8path(out_pdf_utf8);
        } catch (const std::filesystem::filesystem_error&) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: path is not valid UTF-8");
        }
        if (output_path.empty()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: empty output path");
        }

        PPJob_T& job = project->job;
        job.id = g_next_job_id.fetch_add(1, std::memory_order_relaxed);
        job.cancelled.store(false, std::memory_order_relaxed);
        job.progress.store(0.0F, std::memory_order_relaxed);
        *out_job = &job;

        report_progress(cb, job, 0.05F, kStageExportPrepare, user_data);

        const pp::PlateStore& store = *project->plates;
        const uint32_t mask_width = store.width();
        const uint32_t mask_height = store.height();
        if (mask_width == 0 || mask_height == 0) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_export_pdf: plate store has no pixels");
        }

        const pp::PageGeometry page = pp::PrintGeometry::build(spec.print);

        std::string job_id = spec.job_id;
        if (job_id.empty() && !project->source_path.empty()) {
            try {
                const std::u8string stem =
                    std::filesystem::u8path(project->source_path).stem().u8string();
                job_id.assign(reinterpret_cast<const char*>(stem.data()),
                              stem.size());
            } catch (const std::filesystem::filesystem_error&) {
                job_id.clear();
            }
        }

        // Composite masks stay alive until the writer has consumed every
        // span; the writer copies them into packed 1-bit buffers itself.
        std::vector<std::vector<uint8_t>> masks;
        masks.reserve(enabled.size());
        const float plate_span =
            0.55F / static_cast<float>(enabled.size());
        for (size_t k = 0; k < enabled.size(); ++k) {
            if (job.cancelled.load(std::memory_order_relaxed)) {
                return PP_ERR_CANCELLED;
            }
            masks.push_back(store.composite(enabled[k]));
            const float progress = 0.05F + plate_span * static_cast<float>(k + 1U);
            job.progress.store(progress, std::memory_order_relaxed);
            report_progress(cb, job, progress, kStageExportPrepare, user_data);
        }

        pp::RectMm placement;
        if (spec.has_target_width || spec.has_target_height) {
            // C5 dimension contract: scale uniformly so the ink bounding box
            // (union over enabled plates) hits the target width OR height
            // exactly, then re-measure the placed ink before writing.
            int32_t ink_min_x = static_cast<int32_t>(mask_width);
            int32_t ink_max_x = -1;
            int32_t ink_min_y = static_cast<int32_t>(mask_height);
            int32_t ink_max_y = -1;
            for (const std::vector<uint8_t>& mask : masks) {
                for (uint32_t y = 0; y < mask_height; ++y) {
                    const uint8_t* row =
                        mask.data() + static_cast<size_t>(y) * mask_width;
                    for (uint32_t x = 0; x < mask_width; ++x) {
                        if (row[x] == 255) {
                            ink_min_x = std::min(ink_min_x, static_cast<int32_t>(x));
                            ink_max_x = std::max(ink_max_x, static_cast<int32_t>(x));
                            ink_min_y = std::min(ink_min_y, static_cast<int32_t>(y));
                            ink_max_y = std::max(ink_max_y, static_cast<int32_t>(y));
                        }
                    }
                }
            }
            if (ink_max_x < 0) {
                return pp::fail(PP_ERR_INVALID_ARG,
                                "pp_project_export_pdf: no ink in enabled plates");
            }
            const uint32_t source_dpi =
                spec.source_dpi != 0 ? spec.source_dpi : spec.print.dpi;
            const bool by_height = spec.has_target_height;
            const double target_mm =
                by_height ? spec.target_height_mm : spec.target_width_mm;
            const uint32_t ink_px =
                static_cast<uint32_t>(by_height
                                          ? (ink_max_y - ink_min_y + 1)
                                          : (ink_max_x - ink_min_x + 1));
            const double ink_mm =
                pp::PrintGeometry::px_to_mm(ink_px, source_dpi);
            const double scale = target_mm / ink_mm;
            const double width_mm =
                pp::PrintGeometry::px_to_mm(mask_width, source_dpi) * scale;
            const double height_mm =
                pp::PrintGeometry::px_to_mm(mask_height, source_dpi) * scale;
            if (width_mm > page.printable_width_mm ||
                height_mm > page.printable_height_mm) {
                return pp::fail(PP_ERR_INVALID_ARG,
                                "pp_project_export_pdf: target size exceeds the printable area; use a larger page");
            }
            placement.x_mm =
                page.printable_x_mm + (page.printable_width_mm - width_mm) / 2.0;
            placement.y_mm =
                page.printable_y_mm + (page.printable_height_mm - height_mm) / 2.0;
            placement.width_mm = width_mm;
            placement.height_mm = height_mm;

            const double measured_mm =
                static_cast<double>(ink_px) *
                (by_height ? (height_mm / static_cast<double>(mask_height))
                           : (width_mm / static_cast<double>(mask_width)));
            const double tolerance =
                std::max(0.05, 25.4 / static_cast<double>(spec.print.dpi));
            if (std::fabs(measured_mm - target_mm) > tolerance) {
                return pp::fail(
                    PP_ERR_INVALID_ARG,
                    by_height
                        ? "pp_project_export_pdf: measured ink height is outside the ±tolerance for the target height"
                        : "pp_project_export_pdf: measured ink width is outside the ±tolerance for the target width");
            }
        } else if (spec.actual_size) {
            const uint32_t source_dpi =
                spec.source_dpi != 0 ? spec.source_dpi : spec.print.dpi;
            const double width_mm =
                pp::PrintGeometry::px_to_mm(mask_width, source_dpi);
            const double height_mm =
                pp::PrintGeometry::px_to_mm(mask_height, source_dpi);
            if (width_mm > page.printable_width_mm ||
                height_mm > page.printable_height_mm) {
                return pp::fail(PP_ERR_INVALID_ARG,
                                "pp_project_export_pdf: artwork at actual size exceeds the printable area; use placement fit or a larger page");
            }
            placement.x_mm =
                page.printable_x_mm + (page.printable_width_mm - width_mm) / 2.0;
            placement.y_mm =
                page.printable_y_mm + (page.printable_height_mm - height_mm) / 2.0;
            placement.width_mm = width_mm;
            placement.height_mm = height_mm;
        } else {
            placement = pp::PrintGeometry::fit_centered(
                static_cast<double>(mask_width), static_cast<double>(mask_height),
                page);
        }

        std::vector<pp::FilmPlate> plates;
        plates.reserve(enabled.size());
        for (size_t k = 0; k < enabled.size(); ++k) {
            const PPPlateMeta& meta = project->plate_meta[enabled[k]];
            pp::FilmPlate plate;
            plate.placement = placement;
            plate.polarity = spec.polarity;
            plate.job_id = job_id;
            plate.ink_label = meta.ink_name.empty()
                                  ? default_plate_name(meta.plate_id)
                                  : meta.ink_name;
            plate.plate_index = static_cast<uint32_t>(k + 1U);
            plate.plate_count = static_cast<uint32_t>(enabled.size());
            plate.lpi = static_cast<double>(meta.lpi);
            plate.angle_deg = static_cast<double>(meta.angle_deg);
            plate.ink_mask =
                std::span<const uint8_t>(masks[k].data(), masks[k].size());
            plate.mask_width = mask_width;
            plate.mask_height = mask_height;
            plates.push_back(std::move(plate));
        }

        if (job.cancelled.load(std::memory_order_relaxed)) {
            return PP_ERR_CANCELLED;
        }
        job.progress.store(0.65F, std::memory_order_relaxed);
        report_progress(cb, job, 0.65F, kStageExportWrite, user_data);

        const pp::PdfDocumentSpec document{spec.print};
        pp::LibHaruWriter writer;
        writer.write(output_path, document, plates);

        job.progress.store(1.0F, std::memory_order_relaxed);
        report_progress(cb, job, 1.0F, kStageDone, user_data);
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_mask_hash(PPProjectHandle project,
                                      uint32_t plate_id, char* out_hex,
                                      uint32_t out_capacity) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_hex == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_mask_hash: null argument");
        }
        if (out_capacity < 17U) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_mask_hash: output buffer too small (need at least 17 bytes)");
        }
        if (project->plates == nullptr || plate_id >= project->plate_meta.size()) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_mask_hash: plate_id out of range");
        }
        const std::string hex = plate_mask_hash_hex(*project, plate_id);
        std::memcpy(out_hex, hex.c_str(), hex.size() + 1U);
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_execute_command(PPProjectHandle project,
                                            const char* command_json,
                                            char* out_result_json,
                                            uint32_t out_capacity) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || command_json == nullptr ||
            out_result_json == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_execute_command: null argument");
        }
        if (out_capacity < 256U) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_execute_command: result buffer too small (need at least 256 bytes)");
        }
        std::string result;
        const PPStatus status =
            run_command_json(*project, command_json, true, result);
        if (status != PP_OK) {
            return status;
        }
        const PPStatus written =
            write_command_result(out_result_json, out_capacity, result);
        if (written != PP_OK) {
            return written;
        }
        pp::set_last_error("");
        return PP_OK;
    });
}

PPStatus PP_CALL pp_project_command_undo(PPProjectHandle project,
                                         char* out_result_json,
                                         uint32_t out_capacity) {
    return pp::guard([&]() -> PPStatus {
        if (project == nullptr || out_result_json == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_command_undo: null argument");
        }
        if (out_capacity < 256U) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_project_command_undo: result buffer too small (need at least 256 bytes)");
        }
        if (project->command_undo.empty()) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_project_command_undo: nothing to undo");
        }
        const PPCommandUndoEntry entry = project->command_undo.back();
        std::string result;
        if (entry.has_snapshot) {
            if (project->plates == nullptr ||
                entry.snapshot_plate >= project->plate_meta.size()) {
                return pp::fail(PP_ERR_INVALID_ARG,
                                "pp_project_command_undo: snapshot plate out of range");
            }
            project->plates->reset_plate(entry.snapshot_plate,
                                         entry.snapshot_mask);
            result = "{\"name\":\"restore_plate\",\"plate_id\":" +
                     std::to_string(entry.snapshot_plate) + ",\"mask_hash\":\"" +
                     plate_mask_hash_hex(*project, entry.snapshot_plate) + "\"}";
        } else {
            const PPStatus status =
                run_command_json(*project, entry.json.c_str(), false, result);
            if (status != PP_OK) {
                return status;
            }
        }
        project->command_undo.pop_back();
        const PPStatus written =
            write_command_result(out_result_json, out_capacity, result);
        if (written != PP_OK) {
            return written;
        }
        pp::set_last_error("");
        return PP_OK;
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

