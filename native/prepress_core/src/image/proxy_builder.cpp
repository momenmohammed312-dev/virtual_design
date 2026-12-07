#include "image/proxy_builder.h"

#include "core/error.h"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pp {
namespace {

constexpr uint32_t kMaxProxyDimension = 8192;

[[nodiscard]] cv::Mat wrap_rgba8(const ImageBuffer& source) {
    return cv::Mat(static_cast<int>(source.height),
                   static_cast<int>(source.width), CV_8UC4,
                   const_cast<uint8_t*>(source.pixels.data()));
}

[[nodiscard]] cv::Mat to_rgba8(const ImageBuffer& source) {
    if (source.format == ImageFormat::rgba8) {
        return wrap_rgba8(source);
    }

    const cv::Mat source16(static_cast<int>(source.height),
                           static_cast<int>(source.width), CV_16UC4,
                           const_cast<uint8_t*>(source.pixels.data()));
    cv::Mat source8;
    source16.convertTo(source8, CV_8U, 1.0 / 257.0);
    return source8;
}

void premultiply_in_place(cv::Mat& rgba) {
    for (int y = 0; y < rgba.rows; ++y) {
        uint8_t* row = rgba.ptr<uint8_t>(y);
        for (int x = 0; x < rgba.cols; ++x) {
            uint8_t* pixel = row + static_cast<size_t>(x) * 4U;
            const uint32_t alpha = pixel[3];
            if (alpha == 0) {
                pixel[0] = 0;
                pixel[1] = 0;
                pixel[2] = 0;
            } else if (alpha != 255) {
                pixel[0] = static_cast<uint8_t>((pixel[0] * alpha + 127U) / 255U);
                pixel[1] = static_cast<uint8_t>((pixel[1] * alpha + 127U) / 255U);
                pixel[2] = static_cast<uint8_t>((pixel[2] * alpha + 127U) / 255U);
            }
        }
    }
}

void unpremultiply_in_place(cv::Mat& rgba) {
    for (int y = 0; y < rgba.rows; ++y) {
        uint8_t* row = rgba.ptr<uint8_t>(y);
        for (int x = 0; x < rgba.cols; ++x) {
            uint8_t* pixel = row + static_cast<size_t>(x) * 4U;
            const uint32_t alpha = pixel[3];
            if (alpha == 0) {
                pixel[0] = 0;
                pixel[1] = 0;
                pixel[2] = 0;
            } else if (alpha != 255) {
                pixel[0] = static_cast<uint8_t>(
                    std::min<uint32_t>(255U, (pixel[0] * 255U + alpha / 2U) / alpha));
                pixel[1] = static_cast<uint8_t>(
                    std::min<uint32_t>(255U, (pixel[1] * 255U + alpha / 2U) / alpha));
                pixel[2] = static_cast<uint8_t>(
                    std::min<uint32_t>(255U, (pixel[2] * 255U + alpha / 2U) / alpha));
            }
        }
    }
}

}  // namespace

ImageBuffer ProxyBuilder::build(const ImageBuffer& source,
                                uint32_t max_dimension) {
    if (source.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG, "proxy source is empty");
    }
    if (max_dimension == 0) {
        throw CoreError(PP_ERR_INVALID_ARG, "proxy max dimension must be >= 1");
    }
    if (max_dimension > kMaxProxyDimension) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        "proxy max dimension is above 8192");
    }

    const uint32_t longest =
        std::max(source.width, source.height);
    uint32_t target_width = source.width;
    uint32_t target_height = source.height;
    if (longest > max_dimension) {
        const double scale = static_cast<double>(max_dimension) /
                             static_cast<double>(longest);
        target_width = std::max<uint32_t>(
            1U, static_cast<uint32_t>(static_cast<double>(source.width) * scale));
        target_height = std::max<uint32_t>(
            1U, static_cast<uint32_t>(static_cast<double>(source.height) * scale));
    }

    const cv::Mat source8 = to_rgba8(source);
    cv::Mat resized;

    if (source.has_alpha) {
        // Alpha-weighted area resampling: premultiply, resize, unpremultiply.
        cv::Mat premultiplied = source8.clone();
        premultiply_in_place(premultiplied);
        cv::resize(premultiplied, resized,
                   cv::Size(static_cast<int>(target_width),
                            static_cast<int>(target_height)),
                   0.0, 0.0, cv::INTER_AREA);
        unpremultiply_in_place(resized);
    } else {
        cv::resize(source8, resized,
                   cv::Size(static_cast<int>(target_width),
                            static_cast<int>(target_height)),
                   0.0, 0.0, cv::INTER_AREA);
    }

    ImageBuffer proxy;
    proxy.width = static_cast<uint32_t>(resized.cols);
    proxy.height = static_cast<uint32_t>(resized.rows);
    proxy.source_channels = 4;
    proxy.bit_depth = 8;
    proxy.has_alpha = source.has_alpha;
    proxy.format = ImageFormat::rgba8;
    proxy.pixels.resize(static_cast<size_t>(proxy.width) *
                        static_cast<size_t>(proxy.height) * 4U);

    const size_t row_bytes = static_cast<size_t>(proxy.width) * 4U;
    for (int y = 0; y < resized.rows; ++y) {
        std::memcpy(proxy.pixels.data() + static_cast<size_t>(y) * row_bytes,
                    resized.ptr<uint8_t>(y), row_bytes);
    }
    return proxy;
}

}  // namespace pp
