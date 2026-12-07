#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace pp {

/**
 * CIE Lab colour (D50 reference white, as used by the ICC PCS).
 *
 * L is 0..100, a and b are roughly -128..127. Values are doubles because
 * CIEDE2000 is sensitive to precision in the hue term.
 */
struct LabColor {
    double l = 0.0;
    double a = 0.0;
    double b = 0.0;
};

/**
 * Full-resolution Lab image owned by C++.
 *
 * Layout: 3 floats per pixel (L, a, b), rows tightly packed. The buffer is
 * never sent to Dart; separation and classification consume it in-process.
 */
struct LabImage {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<float> pixels;

    [[nodiscard]] bool empty() const noexcept {
        return width == 0 || height == 0 || pixels.empty();
    }

    [[nodiscard]] size_t index(uint32_t x, uint32_t y) const noexcept {
        return (static_cast<size_t>(y) * width + x) * 3U;
    }

    [[nodiscard]] LabColor at(uint32_t x, uint32_t y) const noexcept {
        const size_t i = index(x, y);
        return LabColor{pixels[i], pixels[i + 1], pixels[i + 2]};
    }
};

/**
 * Linear-light sRGB image owned by C++.
 *
 * Layout: 3 floats per pixel (R, G, B) in 0..1. No transfer function and no
 * premultiplied alpha; callers that need blending must handle alpha.
 */
struct LinearRgbImage {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<float> pixels;

    [[nodiscard]] bool empty() const noexcept {
        return width == 0 || height == 0 || pixels.empty();
    }
};

}  // namespace pp
