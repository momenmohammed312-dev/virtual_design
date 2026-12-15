/*
 * W4 separation and classifier tests.
 *
 * Links the internal separation module directly (no C ABI, no Flutter). All
 * fixtures are synthetic and deterministic; colours go through the W3 sRGB
 * profile so the Lab values match production.
 */

#include "color/color_manager.h"
#include "color/delta_e2000.h"
#include "core/error.h"
#include "separation/artwork_classifier.h"
#include "separation/kmeans.h"
#include "separation/separation_engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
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
        std::printf("[PASS] %s (%.4f)\n", label, actual);
    } else {
        std::printf("[FAIL] %s (expected %.4f +/- %.4f, got %.4f)\n", label,
                    expected, tolerance, actual);
        ++g_failures;
    }
}

struct Rgba {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;
};

pp::ImageBuffer make_image(uint32_t width, uint32_t height, Rgba fill) {
    pp::ImageBuffer image;
    image.width = width;
    image.height = height;
    image.source_channels = 4;
    image.bit_depth = 8;
    image.has_alpha = true;
    image.format = pp::ImageFormat::rgba8;
    image.pixels.resize(static_cast<size_t>(width) * height * 4U);
    for (size_t i = 0; i < image.pixels.size(); i += 4) {
        image.pixels[i] = fill.r;
        image.pixels[i + 1] = fill.g;
        image.pixels[i + 2] = fill.b;
        image.pixels[i + 3] = fill.a;
    }
    return image;
}

void set_pixel(pp::ImageBuffer& image, uint32_t x, uint32_t y, Rgba color) {
    const size_t index =
        (static_cast<size_t>(y) * image.width + x) * 4U;
    image.pixels[index] = color.r;
    image.pixels[index + 1] = color.g;
    image.pixels[index + 2] = color.b;
    image.pixels[index + 3] = color.a;
}

void fill_rect(pp::ImageBuffer& image, uint32_t x0, uint32_t y0, uint32_t x1,
               uint32_t y1, Rgba color) {
    for (uint32_t y = y0; y < y1; ++y) {
        for (uint32_t x = x0; x < x1; ++x) {
            set_pixel(image, x, y, color);
        }
    }
}

pp::LabImage to_lab(const pp::ImageBuffer& image) {
    return pp::ColorManager::rgba_to_lab(image, pp::IccProfile::srgb());
}

std::vector<uint8_t> alpha_of(const pp::ImageBuffer& image) {
    std::vector<uint8_t> alpha(
        static_cast<size_t>(image.width) * image.height, 0);
    for (size_t i = 0; i < alpha.size(); ++i) {
        alpha[i] = image.pixels[i * 4U + 3U];
    }
    return alpha;
}

pp::LabColor lab_of(uint8_t red, uint8_t green, uint8_t blue) {
    const pp::ImageBuffer pixel = make_image(1, 1, Rgba{red, green, blue, 255});
    return to_lab(pixel).at(0, 0);
}

int label_at(const pp::SeparationResult& result, uint32_t x, uint32_t y) {
    return static_cast<int>(result.labels[result.index(x, y)]);
}

pp::ImageBuffer make_three_color_strip() {
    pp::ImageBuffer image = make_image(90, 30, Rgba{255, 255, 255, 255});
    fill_rect(image, 0, 0, 30, 30, Rgba{255, 0, 0, 255});
    fill_rect(image, 30, 0, 60, 30, Rgba{0, 255, 0, 255});
    fill_rect(image, 60, 0, 90, 30, Rgba{0, 0, 255, 255});
    return image;
}

pp::LabImage make_noise_lab() {
    pp::LabImage lab;
    lab.width = 40;
    lab.height = 40;
    lab.pixels.resize(static_cast<size_t>(lab.width) * lab.height * 3U);
    uint32_t state = 0x12345678U;
    const auto next = [&]() {
        state = state * 1664525U + 1013904223U;
        return state;
    };
    for (uint32_t y = 0; y < lab.height; ++y) {
        for (uint32_t x = 0; x < lab.width; ++x) {
            const size_t index = lab.index(x, y);
            lab.pixels[index] = 25.0F + static_cast<float>(next() % 6000) / 100.0F;
            lab.pixels[index + 1] =
                -40.0F + static_cast<float>(next() % 8000) / 100.0F;
            lab.pixels[index + 2] =
                -40.0F + static_cast<float>(next() % 8000) / 100.0F;
        }
    }
    return lab;
}

void test_kmeans_recovers_three_colors() {
    const pp::LabImage lab = to_lab(make_three_color_strip());
    pp::SeparationOptions options;
    options.max_colors = 3;
    options.ignore_white = false;
    options.merge_delta_e = 0.0;
    const pp::SeparationResult result =
        pp::SeparationEngine::separate(lab, {}, options);

    check(result.plate_count() == 3, "three exact colours produce three plates");
    check(result.pixel_counts.size() == 3, "pixel counts match the palette");
    if (result.plate_count() == 3) {
        check(result.pixel_counts[0] == 900 && result.pixel_counts[1] == 900 &&
                  result.pixel_counts[2] == 900,
              "each exact colour owns 900 pixels");
        check(result.centers[0].l < result.centers[1].l &&
                  result.centers[1].l < result.centers[2].l,
              "plates are sorted dark to light by L*");

        const pp::LabColor red = lab_of(255, 0, 0);
        const pp::LabColor green = lab_of(0, 255, 0);
        const pp::LabColor blue = lab_of(0, 0, 255);
        const int red_label = label_at(result, 5, 5);
        const int green_label = label_at(result, 35, 5);
        const int blue_label = label_at(result, 65, 5);
        check(pp::delta_e2000(result.centers[static_cast<size_t>(red_label)],
                              red) < 0.5,
              "red cluster centre matches sRGB red");
        check(pp::delta_e2000(result.centers[static_cast<size_t>(green_label)],
                              green) < 0.5,
              "green cluster centre matches sRGB green");
        check(pp::delta_e2000(result.centers[static_cast<size_t>(blue_label)],
                              blue) < 0.5,
              "blue cluster centre matches sRGB blue");
    }
}

void test_determinism() {
    const pp::LabImage lab = make_noise_lab();
    pp::SeparationOptions options;
    options.max_colors = 5;
    options.seed = 42;
    options.ignore_white = false;
    const pp::SeparationResult first =
        pp::SeparationEngine::separate(lab, {}, options);
    const pp::SeparationResult second =
        pp::SeparationEngine::separate(lab, {}, options);

    check(first.labels == second.labels, "same seed reproduces the label map");
    check(first.centers.size() == second.centers.size(),
          "same seed reproduces the palette size");
    bool centers_equal = first.centers.size() == second.centers.size();
    for (size_t i = 0; centers_equal && i < first.centers.size(); ++i) {
        centers_equal = first.centers[i].l == second.centers[i].l &&
                        first.centers[i].a == second.centers[i].a &&
                        first.centers[i].b == second.centers[i].b;
    }
    check(centers_equal, "same seed reproduces centres bit-for-bit");
    check(first.iterations == second.iterations,
          "same seed reproduces the iteration count");
}

void test_ignore_white() {
    pp::ImageBuffer image = make_image(100, 100, Rgba{255, 255, 255, 255});
    fill_rect(image, 0, 60, 100, 100, Rgba{255, 0, 0, 255});
    const pp::LabImage lab = to_lab(image);

    pp::SeparationOptions options;
    options.max_colors = 2;
    options.ignore_white = true;
    const pp::SeparationResult ignored =
        pp::SeparationEngine::separate(lab, {}, options);
    check(ignored.plate_count() == 1, "ignore white leaves a single ink plate");
    check(ignored.pixel_counts[0] == 4000, "ignore white keeps 4000 red pixels");
    check(ignored.background_pixels == 6000,
          "ignore white reports 6000 substrate pixels");
    check(label_at(ignored, 50, 10) == -1, "white pixel has no ink label");

    options.ignore_white = false;
    const pp::SeparationResult kept =
        pp::SeparationEngine::separate(lab, {}, options);
    check(kept.plate_count() == 2, "without ignore white both colours are plates");
    check(kept.background_pixels == 0,
          "without ignore white nothing is background");
}

void test_alpha_exclusion() {
    pp::ImageBuffer image = make_image(100, 100, Rgba{255, 0, 0, 255});
    fill_rect(image, 50, 0, 100, 100, Rgba{0, 0, 255, 0});
    const pp::LabImage lab = to_lab(image);
    const std::vector<uint8_t> alpha = alpha_of(image);

    pp::SeparationOptions options;
    options.max_colors = 2;
    options.ignore_white = false;
    const pp::SeparationResult result =
        pp::SeparationEngine::separate(lab, alpha, options);

    check(result.plate_count() == 1, "transparent pixels do not form a plate");
    check(result.pixel_counts[0] == 5000, "only opaque pixels own ink");
    check(label_at(result, 20, 20) >= 0, "opaque red pixel has an ink label");
    check(label_at(result, 80, 80) == -1, "transparent pixel has no ink label");
    check(result.background_pixels == 5000,
          "transparent pixels count as background");
}

void test_merge_delta_e() {
    pp::ImageBuffer image = make_image(100, 20, Rgba{255, 0, 0, 255});
    fill_rect(image, 50, 0, 100, 20, Rgba{250, 8, 8, 255});
    const pp::LabImage lab = to_lab(image);

    pp::SeparationOptions options;
    options.max_colors = 2;
    options.ignore_white = false;
    options.min_coverage_percent = 0.1;

    options.merge_delta_e = 0.0;
    const pp::SeparationResult split =
        pp::SeparationEngine::separate(lab, {}, options);
    check(split.plate_count() == 2, "near-reds stay separate without merging");

    options.merge_delta_e = 10.0;
    const pp::SeparationResult merged =
        pp::SeparationEngine::separate(lab, {}, options);
    check(merged.plate_count() == 1, "CIEDE2000 merging joins near-reds");
    check(merged.pixel_counts[0] == 2000, "merged centre keeps every pixel");
}

void test_min_coverage() {
    pp::ImageBuffer image = make_image(100, 100, Rgba{255, 0, 0, 255});
    fill_rect(image, 45, 45, 55, 55, Rgba{0, 0, 255, 255});
    const pp::LabImage lab = to_lab(image);

    pp::SeparationOptions options;
    options.max_colors = 2;
    options.ignore_white = false;

    options.min_coverage_percent = 5.0;
    const pp::SeparationResult dropped =
        pp::SeparationEngine::separate(lab, {}, options);
    check(dropped.plate_count() == 1,
          "sub-5% cluster is reassigned to the nearest plate");
    check(dropped.pixel_counts[0] == 10000,
          "reassigned pixels stay in the surviving plate");

    options.min_coverage_percent = 0.1;
    const pp::SeparationResult kept =
        pp::SeparationEngine::separate(lab, {}, options);
    check(kept.plate_count() == 2, "1% cluster survives the 0.1% floor");
    const auto red_count =
        static_cast<uint64_t>(std::count(kept.labels.begin(),
                                         kept.labels.end(),
                                         static_cast<int16_t>(0)));
    const auto blue_count =
        static_cast<uint64_t>(std::count(kept.labels.begin(),
                                         kept.labels.end(),
                                         static_cast<int16_t>(1)));
    check((red_count == 9900 && blue_count == 100) ||
              (red_count == 100 && blue_count == 9900),
          "cluster pixel counts are exact");
    check(std::min(red_count, blue_count) == 100 &&
              std::max(red_count, blue_count) == 9900,
          "cluster counts keep the 99% / 1% split");
}

void test_fabric_knockout() {
    pp::ImageBuffer image = make_image(100, 100, Rgba{40, 40, 40, 255});
    fill_rect(image, 20, 20, 60, 70, Rgba{230, 20, 30, 255});
    const pp::LabImage lab = to_lab(image);

    pp::SeparationOptions options;
    options.max_colors = 2;
    options.ignore_white = false;
    options.knockout_fabric = true;
    options.fabric_color = lab_of(40, 40, 40);
    options.knockout_delta_e = 6.0;
    const pp::SeparationResult result =
        pp::SeparationEngine::separate(lab, {}, options);

    check(result.plate_count() == 1, "fabric knockout leaves only the design");
    check(result.pixel_counts[0] == 2000, "design keeps its 2000 pixels");
    check(result.background_pixels == 8000,
          "fabric pixels become background");
    check(label_at(result, 0, 0) == -1, "fabric pixel has no ink label");
    check(label_at(result, 25, 25) >= 0, "design pixel keeps an ink label");

    const std::vector<uint8_t> mask = result.plate_mask(0);
    check(mask.size() == 10000, "plate mask covers every pixel");
    check(mask[0] == 0, "plate mask uses Empty=0 for fabric");
    check(mask[result.index(25, 25)] == 255,
          "plate mask uses Ink=255 for the design");

    bool out_of_range = false;
    try {
        (void)result.plate_mask(1);
    } catch (const pp::CoreError& error) {
        out_of_range = error.status() == PP_ERR_INVALID_ARG;
    }
    check(out_of_range, "plate mask rejects an out-of-range plate index");
}

pp::ImageBuffer make_flat_art() {
    pp::ImageBuffer image = make_image(256, 256, Rgba{255, 255, 255, 255});
    fill_rect(image, 20, 20, 90, 90, Rgba{220, 30, 30, 255});
    fill_rect(image, 140, 20, 210, 90, Rgba{30, 170, 60, 255});
    fill_rect(image, 20, 140, 90, 210, Rgba{30, 60, 180, 255});
    fill_rect(image, 140, 140, 210, 210, Rgba{240, 200, 30, 255});
    return image;
}

pp::ImageBuffer make_line_art() {
    pp::ImageBuffer image = make_image(256, 256, Rgba{255, 255, 255, 255});
    for (uint32_t y = 0; y < 256; ++y) {
        for (uint32_t x = 0; x < 256; ++x) {
            if (x % 32 < 4 || y % 32 < 4) {
                set_pixel(image, x, y, Rgba{0, 0, 0, 255});
            }
        }
    }
    return image;
}

pp::ImageBuffer make_gradient() {
    pp::ImageBuffer image = make_image(256, 256, Rgba{0, 0, 0, 255});
    for (uint32_t x = 0; x < 256; ++x) {
        const auto value = static_cast<uint8_t>(x);
        for (uint32_t y = 0; y < 256; ++y) {
            set_pixel(image, x, y, Rgba{value, value, value, 255});
        }
    }
    return image;
}

pp::ImageBuffer make_hybrid() {
    pp::ImageBuffer image = make_gradient();
    constexpr int center = 128;
    constexpr int radius = 55;
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            const int dx = x - center;
            const int dy = y - center;
            if (dx * dx + dy * dy <= radius * radius) {
                set_pixel(image, static_cast<uint32_t>(x),
                          static_cast<uint32_t>(y),
                          Rgba{220, 20, 30, 255});
            }
        }
    }
    return image;
}

void print_classification(const char* fixture,
                          const pp::ClassificationResult& result) {
    const pp::ClassificationMetrics& m = result.metrics;
    std::printf(
        "       %s -> %s conf=%.3f | entropy=%.2f unique=%.3f maxbin=%.3f "
        "sat=%.1f edge=%.3f bimodal=%.2f mid=%.2f\n",
        fixture, pp::artwork_type_name(result.type), result.confidence,
        m.entropy, m.unique_norm, m.max_bin_fraction, m.sat_mean,
        m.edge_density, m.bimodal, m.mid_px);
}

void expect_type(const char* fixture, const pp::ImageBuffer& image,
                 pp::ArtworkType expected) {
    const pp::ClassificationResult result =
        pp::ArtworkClassifier::classify(image);
    print_classification(fixture, result);
    if (result.type != expected) {
        std::printf("       expected %s\n", pp::artwork_type_name(expected));
        ++g_failures;
        return;
    }
    check(true, fixture);
}

void test_classifier() {
    expect_type("flat spot artwork", make_flat_art(),
                pp::ArtworkType::flat_spot);
    expect_type("line art", make_line_art(), pp::ArtworkType::line_art);
    expect_type("tonal gradient", make_gradient(),
                pp::ArtworkType::tonal_halftone);
    expect_type("hybrid artwork", make_hybrid(), pp::ArtworkType::hybrid);

    const pp::ClassificationResult first =
        pp::ArtworkClassifier::classify(make_hybrid());
    const pp::ClassificationResult second =
        pp::ArtworkClassifier::classify(make_hybrid());
    check(first.type == second.type, "classifier is deterministic (type)");
    check(first.scores == second.scores,
          "classifier is deterministic (scores)");
    double score_sum = 0.0;
    for (const double score : first.scores) {
        score_sum += score;
    }
    check_near(score_sum, 1.0, 1.0e-9, "classifier scores are normalized");
    check(first.confidence >= 0.0 && first.confidence <= 1.0,
          "classifier confidence is in [0, 1]");
}

void test_region_voting_removes_specks() {
    // One red region with a 2x2 blue speck inside: the containing cell
    // votes red, so the speck's own plate disappears after compaction.
    pp::ImageBuffer image = make_image(40, 40, Rgba{255, 0, 0, 255});
    fill_rect(image, 18, 18, 20, 20, Rgba{0, 0, 255, 255});
    const pp::LabImage lab = to_lab(image);

    pp::SeparationOptions options;
    options.max_colors = 4;
    options.merge_delta_e = 0.0;
    options.min_coverage_percent = 0.0;
    const pp::SeparationResult voted =
        pp::SeparationEngine::separate(lab, {}, options);
    check(voted.plate_count() == 1,
          "region voting removes the isolated blue speck");
    check(label_at(voted, 19, 19) == 0,
          "speck pixel joins the majority plate");

    options.region_voting = false;
    const pp::SeparationResult control =
        pp::SeparationEngine::separate(lab, {}, options);
    check(control.plate_count() == 2,
          "without voting the speck keeps its own plate");
}

void test_smart_background_knockout() {
    // Wide-range soft gradient background (black to mid grey, tiny steps)
    // around a black-outlined red square: the sharp outline is an edge
    // wall, so the smart flood removes the whole gradient as substrate
    // while the enclosed square survives, whatever its colours.
    pp::ImageBuffer image = make_image(60, 60, Rgba{0, 0, 0, 255});
    for (uint32_t y = 0; y < 60; ++y) {
        for (uint32_t x = 0; x < 60; ++x) {
            const uint8_t value = static_cast<uint8_t>(x * 2);
            set_pixel(image, x, y, Rgba{value, value, value, 255});
        }
    }
    fill_rect(image, 18, 18, 42, 42, Rgba{0, 0, 0, 255});
    fill_rect(image, 20, 20, 40, 40, Rgba{255, 0, 0, 255});
    const pp::LabImage lab = to_lab(image);

    const std::vector<uint8_t> mask =
        pp::SeparationEngine::smart_background_mask(lab, {}, 18.0);
    check(mask.size() == static_cast<size_t>(60 * 60),
          "smart mask covers the whole image");
    check(!mask.empty() && mask[0] == 1,
          "smart mask marks the gradient corner as background");
    check(!mask.empty() && mask[30 * 60 + 30] == 0,
          "smart mask keeps the enclosed square as subject");

    pp::SeparationOptions options;
    options.max_colors = 4;
    options.smart_bg_knockout = true;
    const pp::SeparationResult result =
        pp::SeparationEngine::separate(lab, {}, options);
    check(label_at(result, 0, 0) == -1,
          "smart knockout substrates the dark gradient");
    check(label_at(result, 55, 30) == -1,
          "smart knockout substrates the mid-grey gradient");
    check(label_at(result, 30, 30) >= 0,
          "smart knockout keeps the enclosed subject inked");
}

void test_selection_keep_mask() {
    // Left half red, right half blue. A keep-mask over the left half only
    // must substrate the whole right half and drop the blue plate.
    pp::ImageBuffer image = make_image(40, 40, Rgba{255, 0, 0, 255});
    fill_rect(image, 20, 0, 40, 40, Rgba{0, 0, 255, 255});
    const pp::LabImage lab = to_lab(image);

    pp::SeparationOptions options;
    options.max_colors = 4;
    options.merge_delta_e = 0.0;
    options.min_coverage_percent = 0.0;
    options.selection.assign(40 * 40, 0);
    for (uint32_t y = 0; y < 40; ++y) {
        for (uint32_t x = 0; x < 20; ++x) {
            options.selection[y * 40 + x] = 1;
        }
    }
    const pp::SeparationResult selected =
        pp::SeparationEngine::separate(lab, {}, options);
    check(selected.plate_count() == 1,
          "selection drops the unselected colour plate");
    check(label_at(selected, 5, 20) >= 0,
          "selected pixel keeps its ink label");
    check(label_at(selected, 35, 20) == -1,
          "unselected pixel becomes substrate");

    options.selection.clear();
    const pp::SeparationResult control =
        pp::SeparationEngine::separate(lab, {}, options);
    check(control.plate_count() == 2,
          "without a selection both colours keep their plates");
}

void test_invalid_inputs() {
    bool threw = false;
    try {
        const pp::LabImage empty;
        (void)pp::SeparationEngine::separate(empty, {}, {});
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "separation rejects an empty Lab image");

    const pp::LabImage lab = make_noise_lab();
    threw = false;
    try {
        const std::vector<uint8_t> wrong_alpha(10, 255);
        (void)pp::SeparationEngine::separate(lab, wrong_alpha, {});
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "separation rejects a mismatched alpha buffer");

    threw = false;
    try {
        pp::SeparationOptions options;
        options.max_colors = 0;
        (void)pp::SeparationEngine::separate(lab, {}, options);
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "separation rejects max_colors == 0");

    threw = false;
    try {
        (void)pp::kmeans_plus_plus({}, 2, {});
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "K-Means++ rejects an empty sample set");

    threw = false;
    try {
        const pp::ImageBuffer empty;
        (void)pp::ArtworkClassifier::classify(empty);
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "classifier rejects an empty image");
}

}  // namespace

int main() {
    std::printf("PrepressCore W4 separation tests\n");
    test_kmeans_recovers_three_colors();
    test_determinism();
    test_ignore_white();
    test_alpha_exclusion();
    test_merge_delta_e();
    test_min_coverage();
    test_region_voting_removes_specks();
    test_smart_background_knockout();
    test_selection_keep_mask();
    test_fabric_knockout();
    test_classifier();
    test_invalid_inputs();

    if (g_failures == 0) {
        std::printf("\nSEPARATION TESTS PASSED\n");
        return 0;
    }
    std::printf("\nSEPARATION TESTS FAILED: %d check(s)\n", g_failures);
    return 1;
}
