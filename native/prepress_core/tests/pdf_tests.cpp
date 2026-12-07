/*
 * W8 film PDF tests.
 *
 * Covers 1-bit packing (MSB-first, row padding), preflight rules, a real
 * libharu PDF with exact A4 MediaBox, positive/negative film polarity, two
 * plates in one document, and a Unicode output path.
 */

#include "core/error.h"
#include "pdf/film_bitmap.h"
#include "pdf/libharu_writer.h"
#include "pdf/preflight.h"
#include "print/print_geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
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

std::vector<uint8_t> filled_mask(uint32_t width, uint32_t height,
                                 uint8_t value) {
    return std::vector<uint8_t>(
        static_cast<size_t>(width) * static_cast<size_t>(height), value);
}

std::vector<uint8_t> rect_mask(uint32_t width, uint32_t height, uint32_t x0,
                               uint32_t y0, uint32_t x1, uint32_t y1) {
    std::vector<uint8_t> mask =
        filled_mask(width, height, 0);
    for (uint32_t y = y0; y < y1; ++y) {
        for (uint32_t x = x0; x < x1; ++x) {
            mask[static_cast<size_t>(y) * width + x] = 255;
        }
    }
    return mask;
}

std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(input),
                                std::istreambuf_iterator<char>());
}

bool contains(const std::vector<uint8_t>& data, const std::string& needle) {
    return std::search(data.begin(), data.end(), needle.begin(), needle.end()) !=
           data.end();
}

bool media_box_matches(const std::vector<uint8_t>& data, double width_pt,
                       double height_pt) {
    const std::string prefix = "/MediaBox [";
    const auto found =
        std::search(data.begin(), data.end(), prefix.begin(), prefix.end());
    if (found == data.end()) {
        return false;
    }
    const size_t start =
        static_cast<size_t>(found - data.begin()) + prefix.size();
    const auto closing =
        std::find(data.begin() + static_cast<std::ptrdiff_t>(start),
                  data.end(), static_cast<uint8_t>(']'));
    if (closing == data.end()) {
        return false;
    }
    const std::string inner(
        data.begin() + static_cast<std::ptrdiff_t>(start), closing);
    std::istringstream stream(inner);
    double x0 = 0.0;
    double y0 = 0.0;
    double x1 = 0.0;
    double y1 = 0.0;
    if (!(stream >> x0 >> y0 >> x1 >> y1)) {
        return false;
    }
    constexpr double kTolerance = 0.01;
    return std::abs(x0) <= kTolerance && std::abs(y0) <= kTolerance &&
           std::abs(x1 - width_pt) <= kTolerance &&
           std::abs(y1 - height_pt) <= kTolerance;
}

size_t count_occurrences(const std::vector<uint8_t>& data,
                         const std::string& needle) {
    size_t count = 0;
    auto position = data.begin();
    while (position != data.end()) {
        position = std::search(position, data.end(), needle.begin(),
                               needle.end());
        if (position == data.end()) {
            break;
        }
        ++count;
        position += needle.size();
    }
    return count;
}

struct TempPdf {
    std::filesystem::path path;

    explicit TempPdf(std::filesystem::path value) : path(std::move(value)) {
        std::error_code error;
        std::filesystem::remove(path, error);
    }

    ~TempPdf() {
        std::error_code error;
        std::filesystem::remove(path, error);
    }

    TempPdf(const TempPdf&) = delete;
    TempPdf& operator=(const TempPdf&) = delete;
};

pp::PageGeometry make_a4_page() {
    pp::PrintSpec spec;
    spec.page_width_mm = pp::kA4WidthMm;
    spec.page_height_mm = pp::kA4HeightMm;
    spec.dpi = 300;
    return pp::PrintGeometry::build(spec);
}

pp::FilmPlate make_plate(std::span<const uint8_t> mask, uint32_t width,
                         uint32_t height, const pp::PageGeometry& page) {
    pp::FilmPlate plate;
    plate.placement = pp::PrintGeometry::fit_centered(
        static_cast<double>(width), static_cast<double>(height), page);
    plate.job_id = "VD-0001";
    plate.ink_label = "Black";
    plate.plate_index = 1;
    plate.plate_count = 1;
    plate.lpi = 0.0;
    plate.angle_deg = 0.0;
    plate.ink_mask = mask;
    plate.mask_width = width;
    plate.mask_height = height;
    return plate;
}

bool has_code(const pp::PreflightReport& report, const char* code) {
    for (const pp::PreflightIssue& issue : report.issues) {
        if (issue.code == code) {
            return true;
        }
    }
    return false;
}

bool has_error_code(const pp::PreflightReport& report, const char* code) {
    for (const pp::PreflightIssue& issue : report.issues) {
        if (issue.code == code &&
            issue.severity == pp::PreflightSeverity::error) {
            return true;
        }
    }
    return false;
}

void test_film_bitmap() {
    const std::array<uint8_t, 8> alternating = {255, 0, 255, 0,
                                                255, 0, 255, 0};
    const std::vector<uint8_t> first =
        pp::pack_film_bits(alternating, 8, 1);
    check(first.size() == 1 && first[0] == 0xAA,
          "8 alternating pixels pack to 0xAA (ink is bit 1)");

    const std::array<uint8_t, 12> two_rows = {255, 255, 255, 0, 0, 0,
                                              0,   255, 0,   255, 0, 255};
    const std::vector<uint8_t> padded = pp::pack_film_bits(two_rows, 6, 2);
    check(padded.size() == 2, "two 6-pixel rows use one byte per row");
    check(padded[0] == 0xE0, "row padding bits are zero (first row)");
    check(padded[1] == 0x54, "second row packs MSB-first");

    const std::vector<uint8_t> ten = filled_mask(10, 1, 255);
    const std::vector<uint8_t> two_bytes = pp::pack_film_bits(ten, 10, 1);
    check(two_bytes.size() == 2 && two_bytes[0] == 0xFF &&
              two_bytes[1] == 0xC0,
          "10-pixel row pads the final byte with zeros");

    std::vector<uint8_t> one_column;
    for (uint32_t y = 0; y < 8; ++y) {
        one_column.push_back(y % 2 == 0 ? 255 : 0);
    }
    const std::vector<uint8_t> rows = pp::pack_film_bits(one_column, 1, 8);
    check(rows.size() == 8, "1x8 bitmap uses one byte per row");
    check(rows[0] == 0x80 && rows[1] == 0x00 && rows[7] == 0x00,
          "1x8 rows use the MSB position only");

    check(pp::film_bitmap_stride(0) == 0 && pp::film_bitmap_stride(1) == 1 &&
              pp::film_bitmap_stride(8) == 1 &&
              pp::film_bitmap_stride(9) == 2 &&
              pp::film_bitmap_stride(16) == 2 &&
              pp::film_bitmap_stride(17) == 3,
          "row stride is ceil(width / 8)");

    const auto expect_invalid = [](const auto& action, const char* label) {
        bool threw = false;
        try {
            action();
        } catch (const pp::CoreError& error) {
            threw = error.status() == PP_ERR_INVALID_ARG ||
                    error.status() == PP_ERR_LIMIT_EXCEEDED;
        }
        check(threw, label);
    };

    expect_invalid(
        [&] {
            const std::vector<uint8_t> short_mask(7, 0);
            (void)pp::pack_film_bits(short_mask, 8, 1);
        },
        "packer rejects a size mismatch");
    expect_invalid(
        [&] {
            const std::vector<uint8_t> bad = {128};
            (void)pp::pack_film_bits(bad, 1, 1);
        },
        "packer rejects non-canonical mask values");
    expect_invalid(
        [&] {
            const std::vector<uint8_t> none;
            (void)pp::pack_film_bits(none, 0, 1);
        },
        "packer rejects zero width");
}

void test_preflight() {
    const pp::PageGeometry page = make_a4_page();
    const std::vector<uint8_t> mask = rect_mask(100, 80, 20, 20, 40, 60);

    pp::FilmPlate valid = make_plate(mask, 100, 80, page);
    const pp::PreflightReport clean =
        pp::PreflightValidator::validate(pp::PrintSpec{}, valid);
    check(clean.issues.empty() && clean.ok(),
          "valid plate passes preflight without issues");

    pp::FilmPlate empty = valid;
    const std::vector<uint8_t> blank = filled_mask(100, 80, 0);
    empty.ink_mask = blank;
    check(has_error_code(pp::PreflightValidator::validate(pp::PrintSpec{}, empty),
                         "EMPTY_PLATE"),
          "blank plate is an export error");

    pp::FilmPlate wrong_size = valid;
    const std::vector<uint8_t> short_mask(99U * 80U, 255);
    wrong_size.ink_mask = short_mask;
    check(has_error_code(
              pp::PreflightValidator::validate(pp::PrintSpec{}, wrong_size),
              "MASK_SIZE"),
          "mask size mismatch is an export error");

    pp::FilmPlate bad_value = valid;
    std::vector<uint8_t> invalid_mask = mask;
    invalid_mask[0] = 128;
    bad_value.ink_mask = invalid_mask;
    check(has_error_code(
              pp::PreflightValidator::validate(pp::PrintSpec{}, bad_value),
              "MASK_VALUE"),
          "non-canonical mask value is an export error");

    pp::FilmPlate bad_index = valid;
    bad_index.plate_index = 0;
    check(has_error_code(
              pp::PreflightValidator::validate(pp::PrintSpec{}, bad_index),
              "PLATE_INDEX"),
          "plate index zero is an export error");
    bad_index.plate_index = 2;
    check(has_error_code(
              pp::PreflightValidator::validate(pp::PrintSpec{}, bad_index),
              "PLATE_INDEX"),
          "plate index above plate_count is an export error");

    pp::FilmPlate bad_label = valid;
    bad_label.job_id = "\xD9\x85";
    const pp::PreflightReport label_issue =
        pp::PreflightValidator::validate(pp::PrintSpec{}, bad_label);
    check(has_code(label_issue, "METADATA_ASCII") && label_issue.ok(),
          "non-ASCII metadata is a warning and sanitized in the header");

    pp::FilmPlate low_lpi = valid;
    low_lpi.lpi = 45.0;
    const pp::PreflightReport low_report =
        pp::PreflightValidator::validate(pp::PrintSpec{}, low_lpi);
    check(has_code(low_report, "DPI_LPI_LOW") && low_report.ok(),
          "dpi / lpi below 8 is a warning, not a blocker");

    pp::FilmPlate bad_lpi = valid;
    bad_lpi.lpi = -1.0;
    check(has_error_code(
              pp::PreflightValidator::validate(pp::PrintSpec{}, bad_lpi),
              "LPI"),
          "negative LPI is an export error");

    pp::FilmPlate bad_angle = valid;
    bad_angle.lpi = 45.0;
    bad_angle.angle_deg = std::numeric_limits<double>::quiet_NaN();
    check(has_error_code(
              pp::PreflightValidator::validate(pp::PrintSpec{}, bad_angle),
              "ANGLE"),
          "NaN angle is an export error");
    bad_angle.angle_deg = 400.0;
    const pp::PreflightReport angle_report =
        pp::PreflightValidator::validate(pp::PrintSpec{}, bad_angle);
    check(has_code(angle_report, "ANGLE_RANGE") && angle_report.ok(),
          "angle outside [0, 360) is a warning");

    pp::FilmPlate outside = valid;
    outside.placement.x_mm = 200.0;
    outside.placement.width_mm = 20.0;
    check(has_error_code(
              pp::PreflightValidator::validate(pp::PrintSpec{}, outside),
              "PLACEMENT"),
          "placement outside the page is an export error");

    const std::vector<uint8_t> stretched_mask =
        rect_mask(100, 50, 20, 10, 40, 30);
    pp::FilmPlate stretched = make_plate(stretched_mask, 100, 50, page);
    stretched.placement.width_mm = 100.0;
    stretched.placement.height_mm = 80.0;
    const pp::PreflightReport stretch_report =
        pp::PreflightValidator::validate(pp::PrintSpec{}, stretched);
    check(has_code(stretch_report, "ASPECT_DISTORTION") &&
              stretch_report.ok(),
          "aspect mismatch is a warning");

    pp::PrintSpec bad_print;
    bad_print.dpi = 0;
    check(has_error_code(pp::PreflightValidator::validate(bad_print, valid),
                         "PAGE_GEOMETRY"),
          "invalid print geometry blocks preflight");

    pp::FilmPlate empty_labels = valid;
    empty_labels.job_id.clear();
    empty_labels.ink_label.clear();
    const pp::PreflightReport label_report =
        pp::PreflightValidator::validate(pp::PrintSpec{}, empty_labels);
    check(has_code(label_report, "JOB_ID_EMPTY") &&
              has_code(label_report, "INK_LABEL_EMPTY") && label_report.ok(),
          "empty labels are warnings");
}

void test_write_single_plate() {
    const pp::PageGeometry page = make_a4_page();
    const std::vector<uint8_t> mask = rect_mask(32, 32, 8, 8, 24, 24);
    const pp::FilmPlate plate = make_plate(mask, 32, 32, page);

    TempPdf output(std::filesystem::temp_directory_path() /
                   L"vd_w8_single_plate.pdf");
    pp::PdfDocumentSpec spec;
    spec.print.page_width_mm = pp::kA4WidthMm;
    spec.print.page_height_mm = pp::kA4HeightMm;
    spec.print.dpi = 300;
    pp::LibHaruWriter writer;
    const std::array<pp::FilmPlate, 1> plates = {plate};
    writer.write(output.path, spec, plates);

    check(std::filesystem::exists(output.path), "single-plate PDF is created");
    const std::vector<uint8_t> bytes = read_file(output.path);
    check(bytes.size() > 1000, "single-plate PDF is non-trivial");
    check(contains(bytes, "%PDF-"), "file starts with a PDF header");
    check(media_box_matches(bytes, page.width_pt, page.height_pt),
          "MediaBox is the exact A4 size in points");
    check(contains(bytes, "/Width 32") && contains(bytes, "/Height 32"),
          "image dictionary keeps the 32x32 mask size");
    check(contains(bytes, "/BitsPerComponent 1"),
          "image is 1 bit per component");
    check(contains(bytes, "/DeviceGray"), "image is DeviceGray");
    check(contains(bytes, "/BlackIs1 false"),
          "positive film keeps black-is-1 false");
    check(contains(bytes, "/Count 1"), "PDF contains one page");
}

void test_write_two_plates_and_polarity() {
    const pp::PageGeometry page = make_a4_page();
    const std::vector<uint8_t> mask = rect_mask(16, 16, 4, 4, 12, 12);

    pp::FilmPlate positive = make_plate(mask, 16, 16, page);
    positive.plate_index = 1;
    positive.plate_count = 2;

    pp::FilmPlate negative = positive;
    negative.plate_index = 2;
    negative.polarity = pp::FilmPolarity::negative;
    negative.ink_label = "Spot";

    TempPdf output(std::filesystem::temp_directory_path() /
                   L"vd_w8_two_plates.pdf");
    pp::PdfDocumentSpec spec;
    spec.print.page_width_mm = pp::kA4WidthMm;
    spec.print.page_height_mm = pp::kA4HeightMm;
    spec.print.dpi = 300;
    pp::LibHaruWriter writer;
    const std::array<pp::FilmPlate, 2> plates = {positive, negative};
    writer.write(output.path, spec, plates);

    const std::vector<uint8_t> bytes = read_file(output.path);
    check(contains(bytes, "/Count 2"), "two plates produce two PDF pages");
    check(count_occurrences(bytes, "/BlackIs1") == 2,
          "each plate declares its own BlackIs1 filter flag");
    check(contains(bytes, "/BlackIs1 false") && contains(bytes, "/BlackIs1 true"),
          "positive and negative films use opposite polarity flags");
}

void test_unicode_path() {
    const pp::PageGeometry page = make_a4_page();
    const std::vector<uint8_t> mask = rect_mask(16, 16, 4, 4, 12, 12);
    const pp::FilmPlate plate = make_plate(mask, 16, 16, page);

    TempPdf output(std::filesystem::temp_directory_path() /
                   L"فيلم-اختبار.pdf");
    pp::PdfDocumentSpec spec;
    spec.print.page_width_mm = pp::kA4WidthMm;
    spec.print.page_height_mm = pp::kA4HeightMm;
    spec.print.dpi = 300;
    pp::LibHaruWriter writer;
    const std::array<pp::FilmPlate, 1> plates = {plate};
    writer.write(output.path, spec, plates);

    check(std::filesystem::exists(output.path) &&
              contains(read_file(output.path), "%PDF-"),
          "Unicode output paths are written correctly");
}

void test_invalid_writes() {
    const pp::PageGeometry page = make_a4_page();
    const std::vector<uint8_t> mask = rect_mask(16, 16, 4, 4, 12, 12);
    const pp::FilmPlate plate = make_plate(mask, 16, 16, page);

    const auto expect_status = [](const auto& action, PPStatus expected,
                                  const char* label) {
        bool matched = false;
        try {
            action();
        } catch (const pp::CoreError& error) {
            matched = error.status() == expected;
        }
        check(matched, label);
    };

    pp::PdfDocumentSpec spec;
    spec.print.page_width_mm = pp::kA4WidthMm;
    spec.print.page_height_mm = pp::kA4HeightMm;
    spec.print.dpi = 300;
    pp::LibHaruWriter writer;

    const TempPdf output(std::filesystem::temp_directory_path() /
                         L"vd_w8_invalid.pdf");
    expect_status(
        [&] { writer.write(output.path, spec, {}); }, PP_ERR_INVALID_ARG,
        "writer rejects an empty plate list");
    expect_status(
        [&] {
            writer.write(std::filesystem::path{}, spec,
                         std::array<pp::FilmPlate, 1>{plate});
        },
        PP_ERR_INVALID_ARG, "writer rejects an empty output path");

    const std::vector<uint8_t> blank = filled_mask(16, 16, 0);
    pp::FilmPlate empty = plate;
    empty.ink_mask = blank;
    expect_status(
        [&] {
            writer.write(output.path, spec,
                         std::array<pp::FilmPlate, 1>{empty});
        },
        PP_ERR_INVALID_ARG, "writer blocks a blank plate");

    pp::FilmPlate bad_label = plate;
    bad_label.job_id = "\xD9\x85";
    TempPdf unicode_metadata(std::filesystem::temp_directory_path() /
                             L"vd_w8_unicode_metadata.pdf");
    writer.write(unicode_metadata.path, spec,
                 std::array<pp::FilmPlate, 1>{bad_label});
    check(std::filesystem::exists(unicode_metadata.path) &&
              contains(read_file(unicode_metadata.path), "%PDF-"),
          "non-ASCII metadata exports with a sanitized ASCII header");

    const std::filesystem::path missing_directory =
        std::filesystem::temp_directory_path() / L"vd_w8_missing_dir";
    std::error_code ignored;
    std::filesystem::remove_all(missing_directory, ignored);
    expect_status(
        [&] {
            writer.write(missing_directory / L"film.pdf", spec,
                         std::array<pp::FilmPlate, 1>{plate});
        },
        PP_ERR_INTERNAL, "writer reports a missing output directory");
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("PrepressCore W8 film PDF tests\n");
    std::printf("-- film bitmap --\n");
    test_film_bitmap();
    std::printf("-- preflight --\n");
    test_preflight();
    std::printf("-- write single plate --\n");
    test_write_single_plate();
    std::printf("-- write two plates --\n");
    test_write_two_plates_and_polarity();
    std::printf("-- unicode path --\n");
    test_unicode_path();
    std::printf("-- invalid writes --\n");
    test_invalid_writes();

    if (g_failures == 0) {
        std::printf("\nFILM PDF TESTS PASSED\n");
        return 0;
    }
    std::printf("\nFILM PDF TESTS FAILED: %d check(s)\n", g_failures);
    return 1;
}
