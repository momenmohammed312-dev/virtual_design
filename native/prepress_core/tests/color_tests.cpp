/*
 * W3 colour-management tests.
 *
 * Runs without Flutter or the C ABI DLL: it links the internal colour module
 * and lcms2 directly. CIEDE2000 vectors come from Sharma, Wu, and Dalal (2005).
 */

#include "color/color_manager.h"
#include "color/delta_e2000.h"
#include "core/error.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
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
        std::printf("[PASS] %s (%.5f)\n", label, actual);
    } else {
        std::printf("[FAIL] %s (expected %.5f +/- %.5f, got %.5f)\n", label,
                    expected, tolerance, actual);
        ++g_failures;
    }
}

pp::ImageBuffer make_rgba8(
    std::initializer_list<std::array<uint8_t, 4>> pixels) {
    pp::ImageBuffer image;
    image.width = static_cast<uint32_t>(pixels.size());
    image.height = 1;
    image.source_channels = 4;
    image.bit_depth = 8;
    image.has_alpha = true;
    image.format = pp::ImageFormat::rgba8;
    for (const auto& pixel : pixels) {
        image.pixels.insert(image.pixels.end(), pixel.begin(), pixel.end());
    }
    return image;
}

pp::ImageBuffer make_rgba16(
    std::initializer_list<std::array<uint16_t, 4>> pixels) {
    pp::ImageBuffer image;
    image.width = static_cast<uint32_t>(pixels.size());
    image.height = 1;
    image.source_channels = 4;
    image.bit_depth = 16;
    image.has_alpha = true;
    image.format = pp::ImageFormat::rgba16;
    for (const auto& pixel : pixels) {
        for (uint16_t channel : pixel) {
            const uint16_t value = channel;
            const auto* bytes = reinterpret_cast<const uint8_t*>(&value);
            image.pixels.insert(image.pixels.end(), bytes, bytes + 2);
        }
    }
    return image;
}

pp::LabColor transform_one(const pp::ImageBuffer& image) {
    const pp::LabImage lab =
        pp::ColorManager::rgba_to_lab(image, pp::IccProfile::srgb());
    return lab.at(0, 0);
}

void test_delta_e2000() {
    struct Case {
        pp::LabColor first;
        pp::LabColor second;
        double expected;
    };

    const Case cases[] = {
        {{50.0000, 2.6772, -79.7751}, {50.0000, 0.0000, -82.7485}, 2.0425},
        {{50.0000, 3.1571, -77.2803}, {50.0000, 0.0000, -82.7485}, 2.8615},
        {{50.0000, -1.3802, -84.2814}, {50.0000, 0.0000, -82.7485}, 1.0000},
        {{50.0000, 2.4900, -0.0010}, {50.0000, -2.4900, 0.0009}, 7.1792},
        {{50.0000, -0.0010, 2.4900}, {50.0000, 0.0009, -2.4900}, 4.8045},
        {{50.0000, 2.5000, 0.0000}, {50.0000, 0.0000, -2.5000}, 4.3065},
        {{50.0000, 2.5000, 0.0000}, {73.0000, 25.0000, -18.0000}, 27.1492},
        {{50.0000, 2.5000, 0.0000}, {58.0000, 24.0000, 15.0000}, 19.4535},
        {{60.2574, -34.0099, 36.2677}, {60.4626, -34.1751, 39.4387}, 1.2644},
        {{2.0776, 0.0795, -1.1350}, {0.9033, -0.0636, -0.5514}, 0.9082},
    };

    for (const Case& item : cases) {
        check_near(pp::delta_e2000(item.first, item.second), item.expected,
                   1.0e-4, "CIEDE2000 reference pair");
        check_near(pp::delta_e2000(item.second, item.first), item.expected,
                   1.0e-4, "CIEDE2000 is symmetric");
    }
}

void test_srgb_to_lab() {
    const pp::ImageBuffer image = make_rgba8({
        {255, 255, 255, 255},
        {0, 0, 0, 255},
        {255, 0, 0, 255},
        {128, 128, 128, 255},
    });
    const pp::LabImage lab =
        pp::ColorManager::rgba_to_lab(image, pp::IccProfile::srgb());

    check(lab.width == 4 && lab.height == 1, "sRGB to Lab keeps dimensions");

    const pp::LabColor white = lab.at(0, 0);
    check_near(white.l, 100.0, 0.2, "white maps to L* 100");
    check_near(white.a, 0.0, 0.5, "white is neutral on a*");
    check_near(white.b, 0.0, 0.5, "white is neutral on b*");

    const pp::LabColor black = lab.at(1, 0);
    check_near(black.l, 0.0, 0.2, "black maps to L* 0");

    const pp::LabColor red = lab.at(2, 0);
    check(red.l > 50.0 && red.l < 58.0, "sRGB red L* is in range");
    check(red.a > 70.0, "sRGB red a* is positive");
    check(red.b > 60.0, "sRGB red b* is positive");

    const pp::LabColor gray = lab.at(3, 0);
    check_near(gray.l, 53.585, 1.0, "sRGB 128 grey L*");
    check(std::abs(gray.a) < 1.0 && std::abs(gray.b) < 1.0,
          "sRGB grey is neutral");
}

void test_rgba16_to_lab() {
    const pp::ImageBuffer image = make_rgba16({
        {65535, 65535, 65535, 65535},
        {32768, 32768, 32768, 65535},
    });
    const pp::LabImage lab =
        pp::ColorManager::rgba_to_lab(image, pp::IccProfile::srgb());

    check_near(lab.at(0, 0).l, 100.0, 0.2, "16-bit white maps to L* 100");

    const pp::LabColor gray16 = lab.at(1, 0);
    const pp::LabColor gray8 = transform_one(make_rgba8({{128, 128, 128, 255}}));
    check_near(gray16.l, gray8.l, 0.2, "16-bit mid grey matches 8-bit mid grey");
}

void test_linear_srgb() {
    const pp::ImageBuffer image = make_rgba8({
        {255, 255, 255, 255},
        {128, 128, 128, 255},
        {255, 0, 0, 255},
    });
    const pp::LinearRgbImage linear =
        pp::ColorManager::rgba_to_linear_rgb(image, pp::IccProfile::srgb());

    check(linear.width == 3 && linear.height == 1,
          "linear sRGB keeps dimensions");
    check_near(linear.pixels[0], 1.0, 0.002, "white decodes to 1.0");
    check_near(linear.pixels[3], 0.2158, 0.005, "sRGB 128 decodes to 0.2158");
    check_near(linear.pixels[6], 1.0, 0.002, "linear red R is 1.0");
    check_near(linear.pixels[7], 0.0, 0.002, "linear red G is 0.0");
    check_near(linear.pixels[8], 0.0, 0.002, "linear red B is 0.0");
}

void test_profile_files() {
    const std::filesystem::path srgb_file =
        "C:\\Windows\\System32\\spool\\drivers\\color\\sRGB Color Space Profile.icm";

    if (std::filesystem::exists(srgb_file)) {
        const pp::IccProfile profile = pp::IccProfile::from_file(srgb_file);
        check(profile.valid(), "system sRGB profile loads");
        check(profile.is_rgb(), "system sRGB profile reports RGB");
        check(!profile.description().empty(),
              "system sRGB profile has a description");

        const pp::ImageBuffer red = make_rgba8({{255, 0, 0, 255}});
        const pp::LabImage from_file =
            pp::ColorManager::rgba_to_lab(red, profile);
        const pp::LabColor reference = transform_one(red);
        check_near(from_file.at(0, 0).l, reference.l, 0.5,
                   "file sRGB matches built-in sRGB (L*)");
        check_near(from_file.at(0, 0).a, reference.a, 0.5,
                   "file sRGB matches built-in sRGB (a*)");
        check_near(from_file.at(0, 0).b, reference.b, 0.5,
                   "file sRGB matches built-in sRGB (b*)");
    } else {
        std::printf("[SKIP] system sRGB ICC profile is not installed\n");
    }

    const std::filesystem::path cmyk_file =
        "C:\\Windows\\System32\\spool\\drivers\\color\\RSWOP.icm";
    if (std::filesystem::exists(cmyk_file)) {
        const pp::IccProfile profile = pp::IccProfile::from_file(cmyk_file);
        check(profile.is_cmyk(), "RSWOP profile reports CMYK");

        const std::vector<uint8_t> patches = {
            0, 0, 0, 0,      // paper
            0, 0, 0, 255,    // black
            255, 0, 0, 0,    // cyan
            0, 255, 0, 0,    // magenta
        };
        const pp::LabImage lab =
            pp::ColorManager::cmyk8_to_lab(patches, 4, 1, profile);
        check(lab.width == 4 && lab.height == 1, "CMYK to Lab keeps dimensions");

        const pp::LabColor paper = lab.at(0, 0);
        const pp::LabColor black = lab.at(1, 0);
        check(paper.l > 85.0, "CMYK paper is light");
        check(black.l < 35.0, "CMYK black is dark");
        check(pp::delta_e2000(paper, black) > 40.0,
              "CMYK paper and black are far apart");

        const pp::LabColor cyan = lab.at(2, 0);
        const pp::LabColor magenta = lab.at(3, 0);
        check(pp::delta_e2000(cyan, magenta) > 20.0,
              "CMYK cyan and magenta are distinct");
    } else {
        std::printf("[SKIP] RSWOP CMYK profile is not installed\n");
    }
}

void test_invalid_inputs() {
    bool threw = false;
    try {
        static const uint8_t garbage[128] = {};
        (void)pp::IccProfile::from_memory(garbage, sizeof(garbage));
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "garbage ICC bytes are rejected");

    threw = false;
    try {
        const pp::ImageBuffer image = make_rgba8({{255, 0, 0, 255}});
        (void)pp::ColorManager::rgba_to_lab(image, pp::IccProfile::lab_d50());
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "Lab profile is rejected for RGBA pixels");

    threw = false;
    try {
        const pp::ImageBuffer empty;
        (void)pp::ColorManager::rgba_to_lab(empty, pp::IccProfile::srgb());
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "empty image is rejected");

    threw = false;
    try {
        const std::vector<uint8_t> short_buffer(3, 0);
        (void)pp::ColorManager::cmyk8_to_lab(short_buffer, 1, 1,
                                             pp::IccProfile::srgb());
    } catch (const pp::CoreError& error) {
        threw = error.status() == PP_ERR_INVALID_ARG;
    }
    check(threw, "CMYK buffer size is validated");
}

}  // namespace

int main() {
    std::printf("PrepressCore W3 colour tests\n");
    test_delta_e2000();
    test_srgb_to_lab();
    test_rgba16_to_lab();
    test_linear_srgb();
    test_profile_files();
    test_invalid_inputs();

    if (g_failures == 0) {
        std::printf("\nCOLOUR TESTS PASSED\n");
        return 0;
    }
    std::printf("\nCOLOUR TESTS FAILED: %d check(s)\n", g_failures);
    return 1;
}
