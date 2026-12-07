#include "print/print_geometry.h"

#include "core/error.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

namespace pp {
namespace {

constexpr double kEpsilon = 1.0e-9;

[[nodiscard]] bool is_finite(double value) noexcept {
    return std::isfinite(value);
}

void require(bool condition, const char* message) {
    if (!condition) {
        throw CoreError(PP_ERR_INVALID_ARG, message);
    }
}

void require_dpi(uint32_t dpi) {
    require(dpi >= kMinPrintDpi && dpi <= kMaxPrintDpi,
            "PrintGeometry: dpi is outside the supported range");
}

[[nodiscard]] bool wants_cross(MarkStyle style) noexcept {
    return style == MarkStyle::cross || style == MarkStyle::crossed_circle;
}

[[nodiscard]] bool wants_ring(MarkStyle style) noexcept {
    return style == MarkStyle::circle || style == MarkStyle::crossed_circle;
}

void validate_marks(const PrintSpec& spec) {
    require(spec.mark_style == MarkStyle::cross ||
                spec.mark_style == MarkStyle::circle ||
                spec.mark_style == MarkStyle::crossed_circle,
            "PrintGeometry: unknown registration mark style");
    require(is_finite(spec.mark_inset_mm) && spec.mark_inset_mm > 0.0,
            "PrintGeometry: mark inset must be finite and positive");
    require(is_finite(spec.mark_line_width_mm) && spec.mark_line_width_mm > 0.0,
            "PrintGeometry: mark line width must be finite and positive");
    require(spec.mark_inset_mm <
                std::min(spec.page_width_mm, spec.page_height_mm) / 2.0,
            "PrintGeometry: mark inset is too large for the page");
    require(spec.margin_mm > 0.0,
            "PrintGeometry: registration marks need a positive margin");

    double extent = spec.mark_line_width_mm / 2.0;
    if (wants_cross(spec.mark_style)) {
        require(is_finite(spec.mark_length_mm) && spec.mark_length_mm > 0.0,
                "PrintGeometry: cross length must be finite and positive");
        extent = std::max(extent,
                          spec.mark_length_mm / 2.0 +
                              spec.mark_line_width_mm / 2.0);
    }
    if (wants_ring(spec.mark_style)) {
        require(is_finite(spec.mark_circle_diameter_mm) &&
                    spec.mark_circle_diameter_mm > 0.0,
                "PrintGeometry: circle diameter must be finite and positive");
        extent = std::max(extent,
                          spec.mark_circle_diameter_mm / 2.0 +
                              spec.mark_line_width_mm / 2.0);
    }

    require(spec.mark_inset_mm - extent >= -kEpsilon,
            "PrintGeometry: registration mark falls outside the page");
    require(spec.mark_inset_mm + extent <= spec.margin_mm + kEpsilon,
            "PrintGeometry: registration mark overlaps the printable area");
}

RegistrationGeometry build_marks(const PrintSpec& spec) {
    RegistrationGeometry marks;
    const std::array<MarkCenter, 4> centers = {
        MarkCenter{spec.mark_inset_mm, spec.mark_inset_mm},
        MarkCenter{spec.page_width_mm - spec.mark_inset_mm,
                   spec.mark_inset_mm},
        MarkCenter{spec.mark_inset_mm,
                   spec.page_height_mm - spec.mark_inset_mm},
        MarkCenter{spec.page_width_mm - spec.mark_inset_mm,
                   spec.page_height_mm - spec.mark_inset_mm},
    };
    marks.centers.assign(centers.begin(), centers.end());

    const double half_length = spec.mark_length_mm / 2.0;
    for (const MarkCenter& center : centers) {
        if (wants_cross(spec.mark_style)) {
            marks.segments.push_back(MarkSegment{
                center.x_mm - half_length, center.y_mm,
                center.x_mm + half_length, center.y_mm});
            marks.segments.push_back(MarkSegment{
                center.x_mm, center.y_mm - half_length, center.x_mm,
                center.y_mm + half_length});
        }
        if (wants_ring(spec.mark_style)) {
            marks.rings.push_back(MarkRing{
                center.x_mm, center.y_mm,
                spec.mark_circle_diameter_mm / 2.0});
        }
    }
    return marks;
}

[[nodiscard]] uint32_t checked_px(double millimetres, uint32_t dpi,
                                  const char* message) {
    const double pixels =
        millimetres * static_cast<double>(dpi) / kMmPerInch;
    if (!is_finite(pixels) ||
        pixels > static_cast<double>(std::numeric_limits<uint32_t>::max())) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED, message);
    }
    return static_cast<uint32_t>(std::llround(pixels));
}

}  // namespace

PageGeometry PrintGeometry::build(const PrintSpec& spec) {
    require(is_finite(spec.page_width_mm) && is_finite(spec.page_height_mm),
            "PrintGeometry: page size must be finite");
    require(spec.page_width_mm >= 1.0 && spec.page_height_mm >= 1.0,
            "PrintGeometry: page size must be at least 1 mm");
    require(spec.page_width_mm <= kMaxPageDimensionMm &&
                spec.page_height_mm <= kMaxPageDimensionMm,
            "PrintGeometry: page size exceeds the 2000 mm limit");
    require_dpi(spec.dpi);
    require(is_finite(spec.margin_mm) && spec.margin_mm >= 0.0,
            "PrintGeometry: margin must be finite and non-negative");

    const double printable_width = spec.page_width_mm - 2.0 * spec.margin_mm;
    const double printable_height =
        spec.page_height_mm - 2.0 * spec.margin_mm;
    require(printable_width >= 1.0 && printable_height >= 1.0,
            "PrintGeometry: margins leave no printable area");
    require(!spec.registration_marks || spec.margin_mm > 0.0,
            "PrintGeometry: registration marks require a positive margin");

    if (spec.registration_marks) {
        validate_marks(spec);
    }

    PageGeometry page;
    page.width_mm = spec.page_width_mm;
    page.height_mm = spec.page_height_mm;
    page.width_pt = mm_to_pt(spec.page_width_mm);
    page.height_pt = mm_to_pt(spec.page_height_mm);
    page.width_px = checked_px(spec.page_width_mm, spec.dpi,
                               "PrintGeometry: page width overflows pixels");
    page.height_px = checked_px(spec.page_height_mm, spec.dpi,
                                "PrintGeometry: page height overflows pixels");

    const uint64_t pixel_count =
        static_cast<uint64_t>(page.width_px) * page.height_px;
    if (pixel_count > kMaxPagePixels) {
        throw CoreError(
            PP_ERR_LIMIT_EXCEEDED,
            "PrintGeometry: page exceeds the 250 megapixel safety limit");
    }

    page.printable_x_mm = spec.margin_mm;
    page.printable_y_mm = spec.margin_mm;
    page.printable_width_mm = printable_width;
    page.printable_height_mm = printable_height;

    page.printable_x_px =
        checked_px(spec.margin_mm, spec.dpi,
                   "PrintGeometry: printable origin overflows pixels");
    page.printable_y_px = page.printable_x_px;
    const uint32_t right_px =
        checked_px(spec.page_width_mm - spec.margin_mm, spec.dpi,
                   "PrintGeometry: printable right edge overflows pixels");
    const uint32_t bottom_px =
        checked_px(spec.page_height_mm - spec.margin_mm, spec.dpi,
                   "PrintGeometry: printable bottom edge overflows pixels");
    page.printable_width_px = right_px - page.printable_x_px;
    page.printable_height_px = bottom_px - page.printable_y_px;
    if (page.printable_width_px == 0 || page.printable_height_px == 0) {
        throw CoreError(
            PP_ERR_INVALID_ARG,
            "PrintGeometry: printable area is smaller than one pixel");
    }

    if (spec.registration_marks) {
        page.marks = build_marks(spec);
    }
    return page;
}

double PrintGeometry::mm_to_pt(double millimetres) {
    require(is_finite(millimetres), "PrintGeometry: mm value must be finite");
    return millimetres * (kPtPerInch / kMmPerInch);
}

double PrintGeometry::pt_to_mm(double points) {
    require(is_finite(points), "PrintGeometry: point value must be finite");
    return points * (kMmPerInch / kPtPerInch);
}

uint32_t PrintGeometry::mm_to_px(double millimetres, uint32_t dpi) {
    require(is_finite(millimetres) && millimetres >= 0.0,
            "PrintGeometry: mm value must be finite and non-negative");
    require_dpi(dpi);
    return checked_px(millimetres, dpi,
                      "PrintGeometry: pixel value overflows 32 bits");
}

double PrintGeometry::px_to_mm(uint32_t pixels, uint32_t dpi) {
    require_dpi(dpi);
    return static_cast<double>(pixels) * kMmPerInch /
           static_cast<double>(dpi);
}

RectMm PrintGeometry::fit_centered(double content_width_mm,
                                   double content_height_mm,
                                   const PageGeometry& page) {
    require(is_finite(content_width_mm) && content_width_mm > 0.0 &&
                is_finite(content_height_mm) && content_height_mm > 0.0,
            "PrintGeometry: content size must be finite and positive");
    require(page.printable_width_mm > 0.0 && page.printable_height_mm > 0.0,
            "PrintGeometry: page has no printable area");

    const double scale = std::min(
        page.printable_width_mm / content_width_mm,
        page.printable_height_mm / content_height_mm);
    const double width = content_width_mm * scale;
    const double height = content_height_mm * scale;

    RectMm rect;
    rect.width_mm = width;
    rect.height_mm = height;
    rect.x_mm = page.printable_x_mm +
                (page.printable_width_mm - width) / 2.0;
    rect.y_mm = page.printable_y_mm +
                (page.printable_height_mm - height) / 2.0;
    return rect;
}

}  // namespace pp
