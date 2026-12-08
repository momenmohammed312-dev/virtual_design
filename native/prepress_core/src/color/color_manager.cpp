#include "color/color_manager.h"

#include "core/error.h"

#include <lcms2.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace pp {
namespace {

/** Owns a `cmsHTRANSFORM` for the duration of one conversion. */
class Transform {
public:
    explicit Transform(cmsHTRANSFORM handle) noexcept : handle_(handle) {}
    ~Transform() {
        if (handle_ != nullptr) {
            cmsDeleteTransform(handle_);
        }
    }

    Transform(const Transform&) = delete;
    Transform& operator=(const Transform&) = delete;

    [[nodiscard]] cmsHTRANSFORM get() const noexcept { return handle_; }

private:
    cmsHTRANSFORM handle_ = nullptr;
};

[[nodiscard]] cmsUInt32Number to_lcms_intent(ColorIntent intent) noexcept {
    switch (intent) {
        case ColorIntent::perceptual:
            return INTENT_PERCEPTUAL;
        case ColorIntent::relativeColorimetric:
            return INTENT_RELATIVE_COLORIMETRIC;
        case ColorIntent::saturation:
            return INTENT_SATURATION;
        case ColorIntent::absoluteColorimetric:
            return INTENT_ABSOLUTE_COLORIMETRIC;
    }
    return INTENT_RELATIVE_COLORIMETRIC;
}

[[nodiscard]] cmsUInt32Number transform_flags(
    const ColorOptions& options) noexcept {
    cmsUInt32Number flags = cmsFLAGS_NOCACHE;
    if (options.black_point_compensation) {
        flags |= cmsFLAGS_BLACKPOINTCOMPENSATION;
    }
    return flags;
}

[[nodiscard]] Transform make_transform(const IccProfile& source,
                                       cmsUInt32Number input_format,
                                       const IccProfile& destination,
                                       cmsUInt32Number output_format,
                                       const ColorOptions& options) {
    if (!source.valid() || !destination.valid()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "colour transform requires two valid ICC profiles");
    }

    cmsHTRANSFORM handle = cmsCreateTransformTHR(
        nullptr, source.handle(), input_format, destination.handle(),
        output_format, to_lcms_intent(options.intent), transform_flags(options));
    if (handle == nullptr) {
        std::string message = "lcms2 could not create the ICC transform";
        const std::string detail = last_lcms_error();
        if (!detail.empty()) {
            message += ": ";
            message += detail;
        }
        throw CoreError(PP_ERR_INVALID_ARG, message);
    }
    return Transform(handle);
}

void require_rgb_profile(const IccProfile& profile, const char* operation) {
    if (!profile.is_rgb()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        std::string(operation) +
                            " requires an RGB ICC profile for RGBA pixels");
    }
}

void require_cmyk_profile(const IccProfile& profile, const char* operation) {
    if (!profile.is_cmyk()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        std::string(operation) +
                            " requires a CMYK ICC profile for CMYK pixels");
    }
}

void require_dimensions(uint32_t width, uint32_t height,
                        const char* operation) {
    if (width == 0 || height == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        std::string(operation) + ": image has zero dimensions");
    }
}

}  // namespace

LabImage ColorManager::rgba_to_lab(const ImageBuffer& source,
                                   const IccProfile& source_profile,
                                   const ColorOptions& options) {
    if (source.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG, "rgba_to_lab: image is empty");
    }
    if (source.format != ImageFormat::rgba8 &&
        source.format != ImageFormat::rgba16) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "rgba_to_lab: unsupported pixel format");
    }
    require_rgb_profile(source_profile, "rgba_to_lab");

    const IccProfile destination = IccProfile::lab_d50();
    const cmsUInt32Number input_format =
        source.format == ImageFormat::rgba16 ? TYPE_RGBA_16 : TYPE_RGBA_8;
    const Transform transform = make_transform(
        source_profile, input_format, destination, TYPE_Lab_FLT, options);

    LabImage lab;
    lab.width = source.width;
    lab.height = source.height;
    lab.pixels.resize(static_cast<size_t>(source.width) *
                      static_cast<size_t>(source.height) * 3U);

    cmsDoTransform(transform.get(), source.pixels.data(), lab.pixels.data(),
                   static_cast<cmsUInt32Number>(source.width * source.height));
    return lab;
}

LabImage ColorManager::cmyk8_to_lab(std::span<const uint8_t> cmyk,
                                    uint32_t width, uint32_t height,
                                    const IccProfile& source_profile,
                                    const ColorOptions& options) {
    require_dimensions(width, height, "cmyk8_to_lab");
    const size_t expected = static_cast<size_t>(width) *
                            static_cast<size_t>(height) * 4U;
    if (cmyk.size() != expected) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "cmyk8_to_lab: buffer size does not match width*height*4");
    }
    require_cmyk_profile(source_profile, "cmyk8_to_lab");

    const IccProfile destination = IccProfile::lab_d50();
    const Transform transform = make_transform(source_profile, TYPE_CMYK_8,
                                               destination, TYPE_Lab_FLT,
                                               options);

    LabImage lab;
    lab.width = width;
    lab.height = height;
    lab.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) *
                      3U);

    cmsDoTransform(transform.get(), cmyk.data(), lab.pixels.data(),
                   static_cast<cmsUInt32Number>(width * height));
    return lab;
}

Rgb8Color ColorManager::lab_to_srgb8(const LabColor& color,
                                     const ColorOptions& options) {
    const IccProfile source = IccProfile::lab_d50();
    const IccProfile destination = IccProfile::srgb();
    const Transform transform = make_transform(source, TYPE_Lab_DBL,
                                               destination, TYPE_RGB_8,
                                               options);
    const double lab[3] = {color.l, color.a, color.b};
    uint8_t rgb[3] = {0, 0, 0};
    cmsDoTransform(transform.get(), lab, rgb, 1);
    return Rgb8Color{rgb[0], rgb[1], rgb[2]};
}

LinearRgbImage ColorManager::rgba_to_linear_rgb(
    const ImageBuffer& source, const IccProfile& source_profile,
    const ColorOptions& options) {
    if (source.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "rgba_to_linear_rgb: image is empty");
    }
    if (source.format != ImageFormat::rgba8 &&
        source.format != ImageFormat::rgba16) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "rgba_to_linear_rgb: unsupported pixel format");
    }
    require_rgb_profile(source_profile, "rgba_to_linear_rgb");

    const IccProfile destination = IccProfile::linear_srgb();
    const cmsUInt32Number input_format =
        source.format == ImageFormat::rgba16 ? TYPE_RGBA_16 : TYPE_RGBA_8;
    const Transform transform = make_transform(
        source_profile, input_format, destination, TYPE_RGB_FLT, options);

    LinearRgbImage linear;
    linear.width = source.width;
    linear.height = source.height;
    linear.pixels.resize(static_cast<size_t>(source.width) *
                         static_cast<size_t>(source.height) * 3U);

    cmsDoTransform(transform.get(), source.pixels.data(), linear.pixels.data(),
                   static_cast<cmsUInt32Number>(source.width * source.height));
    return linear;
}

}  // namespace pp
