#pragma once

#include "color/color_types.h"
#include "color/icc_profile.h"
#include "image/image_buffer.h"

#include <cstdint>
#include <span>

namespace pp {

/** ICC rendering intent. */
enum class ColorIntent {
    perceptual = 0,
    relativeColorimetric = 1,
    saturation = 2,
    absoluteColorimetric = 3,
};

struct ColorOptions {
    ColorIntent intent = ColorIntent::relativeColorimetric;
    bool black_point_compensation = true;
};

/** 8-bit display sRGB colour (swatches and plate proxies only). */
struct Rgb8Color {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

/**
 * ICC colour conversion through Little CMS 2.
 *
 * All conversions are explicit about the source profile: callers must pass the
 * profile that describes the decoded pixels (sRGB by default, or the embedded
 * profile once extraction lands). Transforms are created per call; lcms2 is
 * thread-safe as long as transforms are not shared between threads.
 */
class ColorManager {
public:
    /**
     * Converts a straight-alpha RGBA8/RGBA16 image to CIE Lab (D50).
     * The source profile must be an RGB profile.
     */
    static LabImage rgba_to_lab(const ImageBuffer& source,
                                const IccProfile& source_profile,
                                const ColorOptions& options = {});

    /**
     * Converts raw CMYK8 pixels to CIE Lab (D50).
     * `cmyk` must contain `width * height * 4` bytes.
     */
    static LabImage cmyk8_to_lab(std::span<const uint8_t> cmyk, uint32_t width,
                                 uint32_t height,
                                 const IccProfile& source_profile,
                                 const ColorOptions& options = {});

    /**
     * Converts one Lab colour to display sRGB. Used for ink swatches and plate
     * proxies; never for film data.
     */
    static Rgb8Color lab_to_srgb8(const LabColor& color,
                                  const ColorOptions& options = {});

    /**
     * Converts a straight-alpha RGBA8/RGBA16 image to linear-light sRGB.
     * Alpha is ignored; the result has three floats per pixel.
     */
    static LinearRgbImage rgba_to_linear_rgb(
        const ImageBuffer& source, const IccProfile& source_profile,
        const ColorOptions& options = {});
};

}  // namespace pp
