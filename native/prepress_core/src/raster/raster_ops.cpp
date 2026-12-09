#include "raster/raster_ops.h"

#include "core/error.h"

#include <opencv2/imgproc.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

namespace pp {
namespace {

constexpr uint64_t kMaxRasterPixels = 250'000'000ULL;

void require_geometry(uint32_t width, uint32_t height, size_t count) {
    if (width == 0 || height == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "RasterOps: dimensions must be non-zero");
    }
    if (width > static_cast<uint32_t>(std::numeric_limits<int>::max()) ||
        height > static_cast<uint32_t>(std::numeric_limits<int>::max())) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        "RasterOps: dimensions exceed the OpenCV limit");
    }
    const uint64_t pixels = static_cast<uint64_t>(width) * height;
    if (pixels > kMaxRasterPixels) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        "RasterOps: image exceeds the raster pixel budget");
    }
    if (count != static_cast<size_t>(pixels)) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "RasterOps: buffer size does not match dimensions");
    }
}

void require_binary(std::span<const uint8_t> data) {
    for (const uint8_t value : data) {
        if (value != 0 && value != 255) {
            throw CoreError(
                PP_ERR_INVALID_ARG,
                "RasterOps: mask must contain only Ink=255 or Empty=0");
        }
    }
}

cv::Mat wrap_gray(std::span<const uint8_t> data, uint32_t width,
                  uint32_t height) {
    return cv::Mat(static_cast<int>(height), static_cast<int>(width), CV_8UC1,
                   const_cast<uint8_t*>(data.data()));
}

cv::Mat erode_once(const cv::Mat& source, const cv::Mat& kernel,
                   int iterations) {
    cv::Mat destination;
    cv::erode(source, destination, kernel, cv::Point(-1, -1), iterations,
              cv::BORDER_CONSTANT, cv::Scalar(255));
    return destination;
}

cv::Mat dilate_once(const cv::Mat& source, const cv::Mat& kernel,
                    int iterations) {
    cv::Mat destination;
    cv::dilate(source, destination, kernel, cv::Point(-1, -1), iterations,
               cv::BORDER_CONSTANT, cv::Scalar(0));
    return destination;
}

int to_opencv_kernel(MorphKernel kernel) {
    switch (kernel) {
        case MorphKernel::rect:
            return cv::MORPH_RECT;
        case MorphKernel::ellipse:
            return cv::MORPH_ELLIPSE;
        case MorphKernel::cross:
            return cv::MORPH_CROSS;
    }
    throw CoreError(PP_ERR_INVALID_ARG, "RasterOps: unknown kernel");
}

}  // namespace

void RasterOps::threshold(std::span<const uint8_t> grayscale, uint32_t width,
                          uint32_t height, const ThresholdOptions& options,
                          std::span<uint8_t> out_ink) {
    require_geometry(width, height, grayscale.size());
    require_geometry(width, height, out_ink.size());

    const int threshold_type =
        options.invert ? cv::THRESH_BINARY : cv::THRESH_BINARY_INV;
    cv::Mat source = wrap_gray(grayscale, width, height);
    cv::Mat destination;

    switch (options.mode) {
        case ThresholdMode::fixed:
            cv::threshold(source, destination, static_cast<double>(options.value),
                          255.0, threshold_type);
            break;
        case ThresholdMode::adaptive_gaussian:
            if (options.block_size < 3 || options.block_size > 255 ||
                (options.block_size % 2U) == 0U) {
                throw CoreError(
                    PP_ERR_INVALID_ARG,
                    "RasterOps: adaptive block_size must be odd in [3, 255]");
            }
            if (!std::isfinite(options.c)) {
                throw CoreError(PP_ERR_INVALID_ARG,
                                "RasterOps: adaptive c must be finite");
            }
            cv::adaptiveThreshold(source, destination, 255.0,
                                  cv::ADAPTIVE_THRESH_GAUSSIAN_C,
                                  threshold_type,
                                  static_cast<int>(options.block_size),
                                  options.c);
            break;
        default:
            throw CoreError(PP_ERR_INVALID_ARG,
                            "RasterOps: unknown threshold mode");
    }

    std::memcpy(out_ink.data(), destination.data, out_ink.size());
}

uint32_t RasterOps::despeckle(std::span<uint8_t> ink_mask, uint32_t width,
                              uint32_t height, uint32_t min_area_px) {
    require_geometry(width, height, ink_mask.size());
    require_binary(ink_mask);
    if (min_area_px == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "RasterOps: min_area_px must be at least 1");
    }
    if (min_area_px == 1) {
        return 0;
    }

    cv::Mat mask = wrap_gray(ink_mask, width, height);
    cv::Mat labels;
    cv::Mat stats;
    cv::Mat centroids;
    const int component_count = cv::connectedComponentsWithStats(
        mask, labels, stats, centroids, 8, CV_32S);
    if (component_count <= 1) {
        return 0;
    }

    std::vector<uint8_t> keep(static_cast<size_t>(component_count), 1U);
    uint32_t removed = 0;
    for (int label = 1; label < component_count; ++label) {
        const int area = stats.at<int>(label, cv::CC_STAT_AREA);
        if (static_cast<uint32_t>(area) < min_area_px) {
            keep[static_cast<size_t>(label)] = 0U;
            ++removed;
        }
    }
    if (removed == 0) {
        return 0;
    }

    const int* label_data = labels.ptr<int>();
    uint8_t* mask_data = mask.ptr<uint8_t>();
    const size_t pixel_count = ink_mask.size();
    for (size_t index = 0; index < pixel_count; ++index) {
        if (keep[static_cast<size_t>(label_data[index])] == 0U) {
            mask_data[index] = 0U;
        }
    }
    return removed;
}

void RasterOps::morph(std::span<const uint8_t> ink_mask, uint32_t width,
                      uint32_t height, const MorphOptions& options,
                      std::span<uint8_t> out_ink) {
    require_geometry(width, height, ink_mask.size());
    require_geometry(width, height, out_ink.size());
    require_binary(ink_mask);

    if (options.kernel_size < 3 || options.kernel_size > 101 ||
        (options.kernel_size % 2U) == 0U) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "RasterOps: kernel_size must be odd in [3, 101]");
    }
    if (options.iterations < 1 || options.iterations > 16) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "RasterOps: iterations must be in [1, 16]");
    }

    const cv::Mat kernel = cv::getStructuringElement(
        to_opencv_kernel(options.kernel),
        cv::Size(static_cast<int>(options.kernel_size),
                 static_cast<int>(options.kernel_size)));
    const cv::Mat source = wrap_gray(ink_mask, width, height);
    const int iterations = static_cast<int>(options.iterations);

    cv::Mat destination;
    switch (options.op) {
        case MorphOp::erode:
            destination = erode_once(source, kernel, iterations);
            break;
        case MorphOp::dilate:
            destination = dilate_once(source, kernel, iterations);
            break;
        case MorphOp::opening: {
            const cv::Mat eroded = erode_once(source, kernel, iterations);
            destination = dilate_once(eroded, kernel, iterations);
            break;
        }
        case MorphOp::closing: {
            const cv::Mat dilated = dilate_once(source, kernel, iterations);
            destination = erode_once(dilated, kernel, iterations);
            break;
        }
        default:
            throw CoreError(PP_ERR_INVALID_ARG,
                            "RasterOps: unknown morphology operation");
    }

    std::memcpy(out_ink.data(), destination.data, out_ink.size());
}

}  // namespace pp
