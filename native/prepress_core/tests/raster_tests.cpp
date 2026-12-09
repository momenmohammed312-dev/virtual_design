/*
 * W6 Raster Ops tests.
 *
 * Covers fixed/adaptive thresholding, despeckle by connected-component area,
 * morphology (erode/dilate/open/close), canonical Ink=255 output, border
 * handling, option validation, in-place operation, and safety limits.
 * Links the internal raster module directly (no C ABI).
 */

#include "core/error.h"
#include "raster/raster_ops.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

template <typename Fn>
void expect_status(PPStatus expected, Fn&& fn, const char* label) {
    bool matched = false;
    try {
        fn();
    } catch (const pp::CoreError& error) {
        matched = error.status() == expected;
    }
    check(matched, label);
}

size_t count_value(const std::vector<uint8_t>& data, uint8_t value) {
    size_t count = 0;
    for (const uint8_t item : data) {
        if (item == value) {
            ++count;
        }
    }
    return count;
}

bool only_binary(const std::vector<uint8_t>& data) {
    for (const uint8_t item : data) {
        if (item != 0 && item != 255) {
            return false;
        }
    }
    return true;
}

std::vector<uint8_t> filled(size_t width, size_t height, uint8_t value) {
    return std::vector<uint8_t>(width * height, value);
}

void set_pixel(std::vector<uint8_t>& data, size_t width, size_t x, size_t y,
               uint8_t value = 255) {
    data[y * width + x] = value;
}

void fill_rect(std::vector<uint8_t>& data, size_t width, size_t x0, size_t y0,
               size_t size, uint8_t value = 255) {
    for (size_t y = y0; y < y0 + size; ++y) {
        for (size_t x = x0; x < x0 + size; ++x) {
            data[y * width + x] = value;
        }
    }
}

void test_fixed_threshold() {
    const std::vector<uint8_t> gray{0, 127, 128, 255};
    std::vector<uint8_t> out(gray.size(), 0);

    pp::ThresholdOptions options;
    options.mode = pp::ThresholdMode::fixed;
    options.value = 128;
    pp::RasterOps::threshold(gray, 2, 2, options, out);
    check(out == std::vector<uint8_t>({255, 255, 255, 0}),
          "fixed threshold treats gray <= value as ink");
    check(only_binary(out), "fixed threshold output is binary");

    options.invert = true;
    pp::RasterOps::threshold(gray, 2, 2, options, out);
    check(out == std::vector<uint8_t>({0, 0, 0, 255}),
          "inverted fixed threshold treats bright pixels as ink");

    options.invert = false;
    options.value = 0;
    pp::RasterOps::threshold(gray, 2, 2, options, out);
    check(out == std::vector<uint8_t>({255, 0, 0, 0}),
          "threshold 0 keeps only pure black");

    options.value = 255;
    pp::RasterOps::threshold(gray, 2, 2, options, out);
    check(out == std::vector<uint8_t>({255, 255, 255, 255}),
          "threshold 255 keeps every pixel");
}

void test_adaptive_threshold() {
    constexpr uint32_t kSize = 16;
    std::vector<uint8_t> gray(kSize * kSize);
    for (uint32_t y = 0; y < kSize; ++y) {
        for (uint32_t x = 0; x < kSize; ++x) {
            gray[y * kSize + x] = static_cast<uint8_t>(x * 16U);
        }
    }
    std::vector<uint8_t> first(gray.size(), 0);
    std::vector<uint8_t> second(gray.size(), 0);

    pp::ThresholdOptions options;
    options.mode = pp::ThresholdMode::adaptive_gaussian;
    options.block_size = 5;
    options.c = 3.0;
    pp::RasterOps::threshold(gray, kSize, kSize, options, first);
    pp::RasterOps::threshold(gray, kSize, kSize, options, second);

    check(first == second, "adaptive threshold is deterministic");
    check(only_binary(first), "adaptive threshold output is binary");
    check(count_value(first, 255) > 0 && count_value(first, 0) > 0,
          "adaptive threshold splits the gradient into ink and empty");

    options.block_size = 2;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::threshold(gray, kSize, kSize, options,
                                               first);
                  },
                  "even adaptive block_size is rejected");

    options.block_size = 1;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::threshold(gray, kSize, kSize, options,
                                               first);
                  },
                  "adaptive block_size below 3 is rejected");

    options.block_size = 257;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::threshold(gray, kSize, kSize, options,
                                               first);
                  },
                  "adaptive block_size above 255 is rejected");

    options.block_size = 5;
    options.c = std::numeric_limits<double>::quiet_NaN();
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::threshold(gray, kSize, kSize, options,
                                               first);
                  },
                  "non-finite adaptive c is rejected");
}

void test_despeckle() {
    constexpr uint32_t kSize = 9;
    std::vector<uint8_t> mask = filled(kSize, kSize, 0);
    set_pixel(mask, kSize, 1, 1);
    fill_rect(mask, kSize, 4, 4, 3);

    const uint32_t removed =
        pp::RasterOps::despeckle(mask, kSize, kSize, 2);
    check(removed == 1, "despeckle removes the isolated pixel");
    check(mask[1 * kSize + 1] == 0, "removed pixel becomes Empty=0");
    check(mask[4 * kSize + 4] == 255, "the larger block keeps its ink");
    check(count_value(mask, 255) == 9, "despeckle keeps exactly the block");
    check(only_binary(mask), "despeckle output is binary");

    std::vector<uint8_t> untouched = filled(kSize, kSize, 0);
    set_pixel(untouched, kSize, 1, 1);
    check(pp::RasterOps::despeckle(untouched, kSize, kSize, 1) == 0,
          "min_area 1 is a no-op");
    check(untouched[1 * kSize + 1] == 255,
          "no-op despeckle keeps the pixel");

    std::vector<uint8_t> medium = filled(kSize, kSize, 0);
    set_pixel(medium, kSize, 1, 1);
    fill_rect(medium, kSize, 4, 4, 3);
    check(pp::RasterOps::despeckle(medium, kSize, kSize, 10) == 2,
          "min_area above both components removes both");
    check(count_value(medium, 255) == 0,
          "removing both components leaves an empty mask");

    std::vector<uint8_t> exact = filled(kSize, kSize, 0);
    set_pixel(exact, kSize, 1, 1);
    fill_rect(exact, kSize, 4, 4, 3);
    check(pp::RasterOps::despeckle(exact, kSize, kSize, 9) == 1,
          "area equal to min_area is kept");
    check(count_value(exact, 255) == 9, "kept block still has nine pixels");

    std::vector<uint8_t> invalid = filled(4, 4, 0);
    invalid[0] = 128;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] { pp::RasterOps::despeckle(invalid, 4, 4, 2); },
                  "non-binary despeckle input is rejected");

    std::vector<uint8_t> empty = filled(4, 4, 0);
    expect_status(PP_ERR_INVALID_ARG,
                  [&] { pp::RasterOps::despeckle(empty, 4, 4, 0); },
                  "min_area zero is rejected");
}

void test_morphology() {
    constexpr uint32_t kSize = 9;
    pp::MorphOptions options;
    options.kernel = pp::MorphKernel::rect;
    options.kernel_size = 3;
    options.iterations = 1;

    std::vector<uint8_t> dot = filled(kSize, kSize, 0);
    set_pixel(dot, kSize, 4, 4);
    std::vector<uint8_t> out(dot.size(), 0);
    options.op = pp::MorphOp::dilate;
    pp::RasterOps::morph(dot, kSize, kSize, options, out);
    check(count_value(out, 255) == 9, "3x3 rect dilation makes a 3x3 square");
    check(out[4 * kSize + 4] == 255, "dilation keeps the source pixel");

    std::vector<uint8_t> block = filled(kSize, kSize, 0);
    fill_rect(block, kSize, 2, 2, 5);
    options.op = pp::MorphOp::erode;
    pp::RasterOps::morph(block, kSize, kSize, options, out);
    check(count_value(out, 255) == 9, "3x3 erosion shrinks a 5x5 block to 3x3");

    std::vector<uint8_t> edge = filled(kSize, kSize, 0);
    fill_rect(edge, kSize, 0, 0, 5);
    pp::RasterOps::morph(edge, kSize, kSize, options, out);
    check(count_value(out, 255) == 16,
          "erosion treats outside the page as ink at the corner");
    check(out[0] == 255, "page-corner pixel survives erosion");

    std::vector<uint8_t> interior = filled(kSize, kSize, 0);
    fill_rect(interior, kSize, 3, 3, 3);
    pp::RasterOps::morph(interior, kSize, kSize, options, out);
    check(count_value(out, 255) == 1,
          "erosion shrinks an interior 3x3 block to one pixel");

    std::vector<uint8_t> speckled = filled(kSize, kSize, 0);
    set_pixel(speckled, kSize, 1, 1);
    fill_rect(speckled, kSize, 4, 4, 3);
    options.op = pp::MorphOp::opening;
    pp::RasterOps::morph(speckled, kSize, kSize, options, out);
    check(count_value(out, 255) == 9, "opening removes the isolated pixel");
    check(out[4 * kSize + 4] == 255, "opening keeps the larger block");

    std::vector<uint8_t> holed = filled(kSize, kSize, 0);
    fill_rect(holed, kSize, 2, 2, 5);
    set_pixel(holed, kSize, 4, 4, 0);
    options.op = pp::MorphOp::closing;
    pp::RasterOps::morph(holed, kSize, kSize, options, out);
    check(out[4 * kSize + 4] == 255, "closing fills the single-pixel hole");
    check(count_value(out, 255) == 25, "closing restores the 5x5 block");

    options.op = pp::MorphOp::dilate;
    options.kernel = pp::MorphKernel::ellipse;
    pp::RasterOps::morph(dot, kSize, kSize, options, out);
    check(count_value(out, 255) == 5,
          "3x3 ellipse dilation makes a plus shape");

    options.kernel = pp::MorphKernel::cross;
    pp::RasterOps::morph(dot, kSize, kSize, options, out);
    check(count_value(out, 255) == 5, "3x3 cross dilation makes a plus shape");

    options.kernel = pp::MorphKernel::rect;
    options.iterations = 2;
    pp::RasterOps::morph(dot, kSize, kSize, options, out);
    check(count_value(out, 255) == 25, "two dilation iterations grow to 5x5");

    options.iterations = 1;
    std::vector<uint8_t> in_place = dot;
    pp::RasterOps::morph(in_place, kSize, kSize, options, in_place);
    check(count_value(in_place, 255) == 9, "morph supports in-place buffers");
    check(only_binary(in_place), "morph output is binary");

    std::vector<uint8_t> non_binary = filled(5, 5, 0);
    non_binary[0] = 128;
    std::vector<uint8_t> small = filled(5, 5, 0);
    std::vector<uint8_t> small_out(small.size(), 0);
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::morph(non_binary, 5, 5, options,
                                           small_out);
                  },
                  "non-binary morph input is rejected");

    options.kernel_size = 4;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::morph(small, 5, 5, options, small_out);
                  },
                  "even kernel_size is rejected");

    options.kernel_size = 1;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::morph(small, 5, 5, options, small_out);
                  },
                  "kernel_size below 3 is rejected");

    options.kernel_size = 103;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::morph(small, 5, 5, options, small_out);
                  },
                  "kernel_size above 101 is rejected");

    options.kernel_size = 3;
    options.iterations = 0;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::morph(small, 5, 5, options, small_out);
                  },
                  "zero iterations are rejected");

    options.iterations = 17;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::morph(small, 5, 5, options, small_out);
                  },
                  "iterations above 16 are rejected");
}

void test_geometry_and_limits() {
    const std::vector<uint8_t> gray(4, 128);
    std::vector<uint8_t> out(4, 0);
    pp::ThresholdOptions threshold_options;

    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::threshold(gray, 0, 2, threshold_options,
                                               out);
                  },
                  "zero width is rejected");

    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::threshold(gray, 2, 0, threshold_options,
                                               out);
                  },
                  "zero height is rejected");

    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::threshold(gray, 3, 2, threshold_options,
                                               out);
                  },
                  "span size mismatch is rejected");

    std::vector<uint8_t> binary(4, 0);
    pp::MorphOptions morph_options;
    expect_status(PP_ERR_INVALID_ARG,
                  [&] {
                      pp::RasterOps::morph(binary, 3, 2, morph_options, out);
                  },
                  "morph span size mismatch is rejected");

    std::vector<uint8_t> empty;
    expect_status(PP_ERR_LIMIT_EXCEEDED,
                  [&] {
                      pp::RasterOps::threshold(empty, 20000, 20000,
                                               threshold_options, empty);
                  },
                  "raster pixel budget is enforced");

    expect_status(PP_ERR_LIMIT_EXCEEDED,
                  [&] {
                      pp::RasterOps::threshold(
                          empty, std::numeric_limits<uint32_t>::max(), 2,
                          threshold_options, empty);
                  },
                  "dimensions beyond the OpenCV limit are rejected");
}

}  // namespace

int main() {
    std::printf("-- fixed threshold --\n");
    test_fixed_threshold();
    std::printf("-- adaptive threshold --\n");
    test_adaptive_threshold();
    std::printf("-- despeckle --\n");
    test_despeckle();
    std::printf("-- morphology --\n");
    test_morphology();
    std::printf("-- geometry and limits --\n");
    test_geometry_and_limits();

    if (g_failures == 0) {
        std::printf("RASTER TESTS PASSED\n");
        return EXIT_SUCCESS;
    }
    std::printf("RASTER TESTS FAILED: %d failure(s)\n", g_failures);
    return EXIT_FAILURE;
}
