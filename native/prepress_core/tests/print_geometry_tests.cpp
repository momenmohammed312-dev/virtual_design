/*
 * W7 print geometry tests.
 *
 * Verifies exact mm/px/pt conversions, A4/A3/A3+ page sizes, the printable
 * rectangle, aspect-preserving centring, and vector registration marks that
 * never enter the artwork area.
 */

#include "core/error.h"
#include "print/print_geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

namespace {

int g_failures = 0;

void check(bool condition, const char* label) {
    if (condition) {
        std::printf("[PASS] %s\n", label);
    } else {
        std::printf("[FAIL] %s\n", label);
        ++g_failures;
    }
}

void check_near(double actual, double expected, double tolerance,
                const char* label) {
    if (std::abs(actual - expected) <= tolerance) {
        std::printf("[PASS] %s (%.6f)\n", label, actual);
    } else {
        std::printf("[FAIL] %s (expected %.6f +/- %.6f, got %.6f)\n", label,
                    expected, tolerance, actual);
        ++g_failures;
    }
}

bool near(double actual, double expected, double tolerance = 1.0e-9) {
    return std::abs(actual - expected) <= tolerance;
}

void expect_invalid(const auto& action, const char* label) {
    bool threw = false;
    try {
        action();
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG ||
                error.status() == PP_ERR_LIMIT_EXCEEDED;
    }
    check(threw, label);
}

pp::PrintSpec spec_for(double width_mm, double height_mm, uint32_t dpi) {
    pp::PrintSpec spec;
    spec.page_width_mm = width_mm;
    spec.page_height_mm = height_mm;
    spec.dpi = dpi;
    spec.registration_marks = false;
    return spec;
}

void test_unit_conversions() {
    check_near(pp::PrintGeometry::mm_to_pt(25.4), 72.0, 1.0e-12,
               "25.4 mm is exactly 72 pt");
    check_near(pp::PrintGeometry::pt_to_mm(72.0), 25.4, 1.0e-12,
               "72 pt is exactly 25.4 mm");
    check_near(pp::PrintGeometry::mm_to_pt(210.0), 595.2755905511812, 1.0e-9,
               "A4 width in points");
    check_near(pp::PrintGeometry::mm_to_pt(297.0), 841.8897637795277, 1.0e-9,
               "A4 height in points");

    check(pp::PrintGeometry::mm_to_px(210.0, 300) == 2480,
          "A4 width at 300 DPI is 2480 px");
    check(pp::PrintGeometry::mm_to_px(297.0, 300) == 3508,
          "A4 height at 300 DPI is 3508 px");
    check(pp::PrintGeometry::mm_to_px(210.0, 600) == 4961,
          "A4 width at 600 DPI is 4961 px");
    check(pp::PrintGeometry::mm_to_px(297.0, 600) == 7016,
          "A4 height at 600 DPI is 7016 px");
    check_near(pp::PrintGeometry::px_to_mm(2480, 300), 209.97333333333333,
               1.0e-9, "2480 px at 300 DPI is 209.973 mm");

    bool round_trips = true;
    for (const uint32_t dpi : {150U, 300U, 600U}) {
        for (uint32_t px = 0; px <= 5000; ++px) {
            const double millimetres = pp::PrintGeometry::px_to_mm(px, dpi);
            if (pp::PrintGeometry::mm_to_px(millimetres, dpi) != px) {
                round_trips = false;
                break;
            }
        }
    }
    check(round_trips, "px -> mm -> px round-trips exactly up to 5000 px");

    bool pt_round_trips = true;
    for (int i = 0; i <= 2000; ++i) {
        const double millimetres = static_cast<double>(i) / 10.0;
        const double points = pp::PrintGeometry::mm_to_pt(millimetres);
        if (!near(pp::PrintGeometry::pt_to_mm(points), millimetres, 1.0e-9)) {
            pt_round_trips = false;
            break;
        }
    }
    check(pt_round_trips, "mm -> pt -> mm round-trips to 1e-9");

    expect_invalid([] { (void)pp::PrintGeometry::mm_to_px(10.0, 0); },
                   "mm_to_px rejects dpi 0");
    expect_invalid([] { (void)pp::PrintGeometry::mm_to_px(10.0, 1201); },
                   "mm_to_px rejects dpi above 1200");
    expect_invalid(
        [] {
            (void)pp::PrintGeometry::mm_to_px(
                std::numeric_limits<double>::quiet_NaN(), 300);
        },
        "mm_to_px rejects NaN");
    expect_invalid(
        [] {
            (void)pp::PrintGeometry::mm_to_px(-1.0, 300);
        },
        "mm_to_px rejects negative millimetres");
    expect_invalid([] { (void)pp::PrintGeometry::px_to_mm(10, 0); },
                   "px_to_mm rejects dpi 0");
    expect_invalid(
        [] {
            (void)pp::PrintGeometry::mm_to_pt(
                std::numeric_limits<double>::infinity());
        },
        "mm_to_pt rejects infinity");
}

void test_page_presets() {
    const pp::PageGeometry a4 =
        pp::PrintGeometry::build(spec_for(pp::kA4WidthMm, pp::kA4HeightMm, 300));
    check(a4.width_px == 2480 && a4.height_px == 3508,
          "A4 at 300 DPI is 2480x3508 px");
    check_near(a4.width_pt, 595.2755905511812, 1.0e-9, "A4 width_pt");
    check_near(a4.height_pt, 841.8897637795277, 1.0e-9, "A4 height_pt");

    const pp::PageGeometry a3 =
        pp::PrintGeometry::build(spec_for(pp::kA3WidthMm, pp::kA3HeightMm, 300));
    check(a3.width_px == 3508 && a3.height_px == 4961,
          "A3 at 300 DPI is 3508x4961 px");

    const pp::PageGeometry a3_plus = pp::PrintGeometry::build(
        spec_for(pp::kA3PlusWidthMm, pp::kA3PlusHeightMm, 300));
    check(a3_plus.width_px == 3886 && a3_plus.height_px == 5705,
          "A3+ at 300 DPI is 3886x5705 px");
    check_near(a3_plus.width_mm, 329.0, 1.0e-12, "A3+ keeps 329 mm width");
    check_near(a3_plus.height_mm, 483.0, 1.0e-12, "A3+ keeps 483 mm height");

    check(a4.printable_x_px == 118 && a4.printable_y_px == 118,
          "10 mm margin is 118 px at 300 DPI");
    check_near(a4.printable_width_mm, 190.0, 1.0e-12,
               "A4 printable width is 190 mm");
    check_near(a4.printable_height_mm, 277.0, 1.0e-12,
               "A4 printable height is 277 mm");
    check(a4.printable_width_px == 2244,
          "A4 printable width is 2244 px at 300 DPI");
    check(a4.printable_height_px == 3272,
          "A4 printable height is 3272 px at 300 DPI");
    check(a4.printable_x_px + a4.printable_width_px ==
              pp::PrintGeometry::mm_to_px(200.0, 300),
          "printable right edge matches the millimetre rectangle");
    check(a4.printable_y_px + a4.printable_height_px ==
              pp::PrintGeometry::mm_to_px(287.0, 300),
          "printable bottom edge matches the millimetre rectangle");

    const pp::PageGeometry zero_margin = [&] {
        pp::PrintSpec spec = spec_for(pp::kA4WidthMm, pp::kA4HeightMm, 300);
        spec.margin_mm = 0.0;
        return pp::PrintGeometry::build(spec);
    }();
    check_near(zero_margin.printable_width_mm, 210.0, 1.0e-12,
               "zero margin returns the full page width");
}

void test_fit_centered() {
    pp::PrintSpec spec;
    spec.page_width_mm = pp::kA4WidthMm;
    spec.page_height_mm = pp::kA4HeightMm;
    spec.dpi = 300;
    spec.registration_marks = false;
    const pp::PageGeometry page = pp::PrintGeometry::build(spec);

    const pp::RectMm square =
        pp::PrintGeometry::fit_centered(100.0, 100.0, page);
    check_near(square.width_mm, 190.0, 1.0e-9, "square content fits width");
    check_near(square.height_mm, 190.0, 1.0e-9, "square content keeps aspect");
    check_near(square.x_mm, 10.0, 1.0e-9, "square content is centred on x");
    check_near(square.y_mm, 53.5, 1.0e-9, "square content is centred on y");

    const pp::RectMm wide =
        pp::PrintGeometry::fit_centered(400.0, 200.0, page);
    check_near(wide.width_mm, 190.0, 1.0e-9, "wide content fits width");
    check_near(wide.height_mm, 95.0, 1.0e-9, "wide content keeps 2:1 aspect");
    check_near(wide.x_mm, 10.0, 1.0e-9, "wide content starts at the margin");
    check_near(wide.y_mm, 101.0, 1.0e-9, "wide content is vertically centred");

    const pp::RectMm tall =
        pp::PrintGeometry::fit_centered(50.0, 500.0, page);
    check_near(tall.width_mm, 27.7, 1.0e-9, "tall content fits height");
    check_near(tall.height_mm, 277.0, 1.0e-9, "tall content fills height");
    check_near(tall.x_mm, 91.15, 1.0e-9, "tall content is horizontally centred");
    check_near(tall.y_mm, 10.0, 1.0e-9, "tall content starts at the margin");

    check_near(square.width_mm / square.height_mm, 1.0, 1.0e-12,
               "fit keeps the square aspect ratio");
    check_near(wide.width_mm / wide.height_mm, 2.0, 1.0e-12,
               "fit keeps the wide aspect ratio");
    check_near(tall.width_mm / tall.height_mm, 0.1, 1.0e-12,
               "fit keeps the tall aspect ratio");

    expect_invalid(
        [&] { (void)pp::PrintGeometry::fit_centered(0.0, 10.0, page); },
        "fit rejects zero content width");
    expect_invalid(
        [&] { (void)pp::PrintGeometry::fit_centered(-5.0, 10.0, page); },
        "fit rejects negative content height");
    expect_invalid(
        [&] {
            (void)pp::PrintGeometry::fit_centered(
                std::numeric_limits<double>::quiet_NaN(), 10.0, page);
        },
        "fit rejects NaN content");
}

void test_registration_marks() {
    pp::PrintSpec spec;
    spec.page_width_mm = pp::kA3WidthMm;
    spec.page_height_mm = pp::kA3HeightMm;
    spec.dpi = 300;
    const pp::PageGeometry cross = pp::PrintGeometry::build(spec);

    check(cross.marks.centers.size() == 4,
          "four registration mark centres are generated");
    check(cross.marks.segments.size() == 8,
          "cross style emits two segments per mark");
    check(cross.marks.rings.empty(), "cross style emits no rings");
    check(cross.marks.centers[0] == (pp::MarkCenter{5.0, 5.0}),
          "top-left mark sits at the inset");
    check(cross.marks.centers[1] == (pp::MarkCenter{292.0, 5.0}),
          "top-right mark sits at the inset");
    check(cross.marks.centers[2] == (pp::MarkCenter{5.0, 415.0}),
          "bottom-left mark sits at the inset");
    check(cross.marks.centers[3] == (pp::MarkCenter{292.0, 415.0}),
          "bottom-right mark sits at the inset");

    bool segments_ok = true;
    for (const pp::MarkSegment& segment : cross.marks.segments) {
        segments_ok = segments_ok && segment.x0_mm >= 0.0 &&
                      segment.x1_mm <= spec.page_width_mm &&
                      segment.y0_mm >= 0.0 &&
                      segment.y1_mm <= spec.page_height_mm;
    }
    check(segments_ok, "cross segments stay inside the page");

    bool outside_artwork = true;
    for (const pp::MarkSegment& segment : cross.marks.segments) {
        const double min_x = std::min(segment.x0_mm, segment.x1_mm);
        const double max_x = std::max(segment.x0_mm, segment.x1_mm);
        const double min_y = std::min(segment.y0_mm, segment.y1_mm);
        const double max_y = std::max(segment.y0_mm, segment.y1_mm);
        const bool in_margin = max_x <= spec.margin_mm + 1.0e-9 ||
                               min_x >= spec.page_width_mm -
                                              spec.margin_mm - 1.0e-9 ||
                               max_y <= spec.margin_mm + 1.0e-9 ||
                               min_y >= spec.page_height_mm -
                                              spec.margin_mm - 1.0e-9;
        outside_artwork = outside_artwork && in_margin;
    }
    check(outside_artwork,
          "cross segments never enter the printable artwork area");

    spec.mark_style = pp::MarkStyle::circle;
    const pp::PageGeometry rings = pp::PrintGeometry::build(spec);
    check(rings.marks.segments.empty(), "circle style emits no segments");
    check(rings.marks.rings.size() == 4, "circle style emits four rings");
    bool rings_ok = true;
    for (const pp::MarkRing& ring : rings.marks.rings) {
        rings_ok = rings_ok && near(ring.radius_mm, 4.0) &&
                   ring.center_x_mm - ring.radius_mm >= 0.0 &&
                   ring.center_x_mm + ring.radius_mm <= spec.page_width_mm &&
                   ring.center_y_mm - ring.radius_mm >= 0.0 &&
                   ring.center_y_mm + ring.radius_mm <= spec.page_height_mm;
    }
    check(rings_ok, "rings have a 4 mm radius and stay inside the page");

    spec.mark_style = pp::MarkStyle::crossed_circle;
    const pp::PageGeometry both = pp::PrintGeometry::build(spec);
    check(both.marks.segments.size() == 8 && both.marks.rings.size() == 4,
          "crossed_circle emits both segments and rings");

    spec.registration_marks = false;
    const pp::PageGeometry none = pp::PrintGeometry::build(spec);
    check(none.marks.empty(), "disabled registration marks produce no geometry");

    const pp::PageGeometry again = pp::PrintGeometry::build(spec);
    check(again.marks.empty() && again.width_px == none.width_px,
          "geometry is deterministic for the same spec");

    spec.registration_marks = true;
    const pp::PageGeometry first = pp::PrintGeometry::build(spec);
    const pp::PageGeometry second = pp::PrintGeometry::build(spec);
    check(first.marks.centers == second.marks.centers &&
              first.marks.segments == second.marks.segments &&
              first.marks.rings == second.marks.rings,
          "registration geometry is deterministic");
}

void test_validation() {
    expect_invalid([] { (void)pp::PrintGeometry::build(spec_for(0.0, 297.0, 300)); },
                   "zero page width is rejected");
    expect_invalid([] { (void)pp::PrintGeometry::build(spec_for(210.0, 0.0, 300)); },
                   "zero page height is rejected");
    expect_invalid(
        [] { (void)pp::PrintGeometry::build(spec_for(0.5, 297.0, 300)); },
        "page below 1 mm is rejected");
    expect_invalid([] {
        (void)pp::PrintGeometry::build(
            spec_for(pp::kMaxPageDimensionMm + 1.0, 297.0, 300));
    }, "page above 2000 mm is rejected");
    expect_invalid([] {
        (void)pp::PrintGeometry::build(spec_for(210.0, 297.0, 71));
    }, "dpi below 72 is rejected");
    expect_invalid([] {
        (void)pp::PrintGeometry::build(spec_for(210.0, 297.0, 1201));
    }, "dpi above 1200 is rejected");

    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.margin_mm = -1.0;
        (void)pp::PrintGeometry::build(spec);
    }, "negative margin is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.margin_mm = 105.0;
        (void)pp::PrintGeometry::build(spec);
    }, "margin that consumes the page is rejected");

    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.registration_marks = true;
        spec.mark_inset_mm = 0.0;
        (void)pp::PrintGeometry::build(spec);
    }, "zero mark inset is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.registration_marks = true;
        spec.mark_length_mm = 0.0;
        (void)pp::PrintGeometry::build(spec);
    }, "zero cross length is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.registration_marks = true;
        spec.mark_line_width_mm = 0.0;
        (void)pp::PrintGeometry::build(spec);
    }, "zero mark line width is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.registration_marks = true;
        spec.mark_style = pp::MarkStyle::circle;
        spec.mark_circle_diameter_mm = 0.0;
        (void)pp::PrintGeometry::build(spec);
    }, "zero circle diameter is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.registration_marks = true;
        spec.mark_length_mm = 30.0;
        (void)pp::PrintGeometry::build(spec);
    }, "mark larger than the margin is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.registration_marks = true;
        spec.mark_inset_mm = 4.0;
        spec.mark_length_mm = 10.0;
        (void)pp::PrintGeometry::build(spec);
    }, "mark that would fall off the page is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.registration_marks = true;
        spec.mark_style = static_cast<pp::MarkStyle>(7);
        (void)pp::PrintGeometry::build(spec);
    }, "unknown mark style is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(210.0, 297.0, 300);
        spec.page_width_mm = std::numeric_limits<double>::quiet_NaN();
        (void)pp::PrintGeometry::build(spec);
    }, "NaN page width is rejected");
    expect_invalid([] {
        pp::PrintSpec spec = spec_for(2000.0, 2000.0, 1200);
        (void)pp::PrintGeometry::build(spec);
    }, "pages above 250 megapixels are rejected");
}

}  // namespace

int main() {
    std::printf("PrepressCore W7 print geometry tests\n");
    test_unit_conversions();
    test_page_presets();
    test_fit_centered();
    test_registration_marks();
    test_validation();

    if (g_failures == 0) {
        std::printf("\nPRINT GEOMETRY TESTS PASSED\n");
        return 0;
    }
    std::printf("\nPRINT GEOMETRY TESTS FAILED: %d check(s)\n", g_failures);
    return 1;
}
