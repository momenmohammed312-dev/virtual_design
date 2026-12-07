#pragma once

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace pp {

/** Exact unit definitions: 1 inch = 25.4 mm = 72 PostScript points. */
inline constexpr double kMmPerInch = 25.4;
inline constexpr double kPtPerInch = 72.0;

/** Film presets used by M1 print shops. */
inline constexpr double kA4WidthMm = 210.0;
inline constexpr double kA4HeightMm = 297.0;
inline constexpr double kA3WidthMm = 297.0;
inline constexpr double kA3HeightMm = 420.0;
inline constexpr double kA3PlusWidthMm = 329.0;
inline constexpr double kA3PlusHeightMm = 483.0;

/** Safety limits: beyond these the engine budget no longer holds. */
inline constexpr double kMaxPageDimensionMm = 2000.0;
inline constexpr uint32_t kMinPrintDpi = 72;
inline constexpr uint32_t kMaxPrintDpi = 1200;
inline constexpr uint64_t kMaxPagePixels = 250'000'000ULL;

/** Registration mark shape. Values are stable for a future ABI struct. */
enum class MarkStyle : uint32_t {
    cross = 0,
    circle = 1,
    crossed_circle = 2,
};

/** A vector line segment in millimetres, page origin at top-left. */
struct MarkSegment {
    double x0_mm = 0.0;
    double y0_mm = 0.0;
    double x1_mm = 0.0;
    double y1_mm = 0.0;

    [[nodiscard]] bool operator==(const MarkSegment&) const = default;
};

/** A stroked registration ring in millimetres. */
struct MarkRing {
    double center_x_mm = 0.0;
    double center_y_mm = 0.0;
    double radius_mm = 0.0;

    [[nodiscard]] bool operator==(const MarkRing&) const = default;
};

struct MarkCenter {
    double x_mm = 0.0;
    double y_mm = 0.0;

    [[nodiscard]] bool operator==(const MarkCenter&) const = default;
};

/** Vector registration geometry; sizes are in millimetres. */
struct RegistrationGeometry {
    std::vector<MarkCenter> centers;
    std::vector<MarkSegment> segments;
    std::vector<MarkRing> rings;

    [[nodiscard]] bool empty() const noexcept {
        return centers.empty() && segments.empty() && rings.empty();
    }
};

struct RectMm {
    double x_mm = 0.0;
    double y_mm = 0.0;
    double width_mm = 0.0;
    double height_mm = 0.0;

    [[nodiscard]] bool operator==(const RectMm&) const = default;
};

/** Everything the writer needs to place one plate on one film page. */
struct PrintSpec {
    double page_width_mm = kA4WidthMm;
    double page_height_mm = kA4HeightMm;
    uint32_t dpi = 300;

    /** Uniform safe margin around the artwork; registration marks live here. */
    double margin_mm = 10.0;

    bool registration_marks = true;
    MarkStyle mark_style = MarkStyle::cross;
    /** Distance from each page edge to the nearest mark centre. */
    double mark_inset_mm = 5.0;
    double mark_length_mm = 6.0;
    double mark_line_width_mm = 0.25;
    double mark_circle_diameter_mm = 8.0;
};

/** Computed page geometry. Millimetre values are the source of truth. */
struct PageGeometry {
    double width_mm = 0.0;
    double height_mm = 0.0;
    double width_pt = 0.0;
    double height_pt = 0.0;
    uint32_t width_px = 0;
    uint32_t height_px = 0;

    double printable_x_mm = 0.0;
    double printable_y_mm = 0.0;
    double printable_width_mm = 0.0;
    double printable_height_mm = 0.0;
    uint32_t printable_x_px = 0;
    uint32_t printable_y_px = 0;
    uint32_t printable_width_px = 0;
    uint32_t printable_height_px = 0;

    RegistrationGeometry marks;
};

/**
 * Physical prepress geometry for M1 film output.
 *
 * All conversions are single-step (no early rounding): the millimetre value is
 * authoritative, pixels are rounded once at the boundary, points stay exact.
 * Registration marks are pure vector geometry in millimetres and are always
 * kept outside the printable artwork rectangle.
 */
class PrintGeometry {
public:
    static PageGeometry build(const PrintSpec& spec);

    static double mm_to_pt(double millimetres);
    static double pt_to_mm(double points);
    static uint32_t mm_to_px(double millimetres, uint32_t dpi);
    static double px_to_mm(uint32_t pixels, uint32_t dpi);

    /** Aspect-preserving fit, centred inside the printable rectangle. */
    static RectMm fit_centered(double content_width_mm,
                               double content_height_mm,
                               const PageGeometry& page);
};

}  // namespace pp
