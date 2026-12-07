#include "separation/artwork_classifier.h"

#include "core/error.h"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace pp {
namespace {

constexpr int kAnalysisSize = 384;
constexpr int kUniqueSize = 64;
constexpr int kUniqueBins = 32 * 32 * 32;
constexpr double kPi = 3.14159265358979323846;

[[nodiscard]] double ramp(double value, double low, double high) noexcept {
    if (high <= low) {
        return value >= high ? 1.0 : 0.0;
    }
    return std::clamp((value - low) / (high - low), 0.0, 1.0);
}

[[nodiscard]] double inverse_ramp(double value, double low,
                                  double high) noexcept {
    return 1.0 - ramp(value, low, high);
}

[[nodiscard]] cv::Mat downscale_rgba8(const ImageBuffer& image) {
    const double scale = std::min(
        1.0, static_cast<double>(kAnalysisSize) /
                 static_cast<double>(std::max(image.width, image.height)));
    const cv::Size target(
        std::max(1, static_cast<int>(
                        std::lround(static_cast<double>(image.width) * scale))),
        std::max(1, static_cast<int>(
                        std::lround(static_cast<double>(image.height) * scale))));

    cv::Mat source;
    if (image.format == ImageFormat::rgba16) {
        const cv::Mat wrapped(static_cast<int>(image.height),
                              static_cast<int>(image.width), CV_16UC4,
                              const_cast<uint8_t*>(image.pixels.data()),
                              static_cast<size_t>(image.stride_bytes()));
        cv::Mat resized;
        cv::resize(wrapped, resized, target, 0.0, 0.0, cv::INTER_AREA);

        cv::Mat converted(target, CV_8UC4);
        for (int y = 0; y < converted.rows; ++y) {
            const cv::Vec4w* src = resized.ptr<cv::Vec4w>(y);
            cv::Vec4b* dst = converted.ptr<cv::Vec4b>(y);
            for (int x = 0; x < converted.cols; ++x) {
                for (int channel = 0; channel < 4; ++channel) {
                    dst[x][channel] =
                        static_cast<uint8_t>(src[x][channel] >> 8);
                }
            }
        }
        return converted;
    }

    source = cv::Mat(static_cast<int>(image.height),
                     static_cast<int>(image.width), CV_8UC4,
                     const_cast<uint8_t*>(image.pixels.data()),
                     static_cast<size_t>(image.stride_bytes()));
    cv::Mat resized;
    cv::resize(source, resized, target, 0.0, 0.0, cv::INTER_AREA);
    return resized;
}

/** Composites straight-alpha RGBA over white and returns BGR. */
[[nodiscard]] cv::Mat flatten_over_white(const cv::Mat& rgba) {
    cv::Mat bgr(rgba.size(), CV_8UC3);
    for (int y = 0; y < rgba.rows; ++y) {
        const cv::Vec4b* src = rgba.ptr<cv::Vec4b>(y);
        cv::Vec3b* dst = bgr.ptr<cv::Vec3b>(y);
        for (int x = 0; x < rgba.cols; ++x) {
            const int alpha = src[x][3];
            const int inverse = 255 - alpha;
            for (int channel = 0; channel < 3; ++channel) {
                dst[x][2 - channel] = static_cast<uint8_t>(
                    (src[x][channel] * alpha + 255 * inverse + 127) / 255);
            }
        }
    }
    return bgr;
}

[[nodiscard]] double population_std(std::vector<double> values) {
    if (values.empty()) {
        return 0.0;
    }
    double mean = 0.0;
    for (const double value : values) {
        mean += value;
    }
    mean /= static_cast<double>(values.size());
    double variance = 0.0;
    for (const double value : values) {
        const double delta = value - mean;
        variance += delta * delta;
    }
    variance /= static_cast<double>(values.size());
    return std::sqrt(variance);
}

}  // namespace

const char* artwork_type_name(ArtworkType type) noexcept {
    switch (type) {
        case ArtworkType::flat_spot:
            return "flat_spot";
        case ArtworkType::line_art:
            return "line_art";
        case ArtworkType::tonal_halftone:
            return "tonal_halftone";
        case ArtworkType::hybrid:
            return "hybrid";
    }
    return "unknown";
}

ClassificationResult ArtworkClassifier::classify(const ImageBuffer& image) {
    if (image.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "ArtworkClassifier::classify: image is empty");
    }
    if (image.format != ImageFormat::rgba8 &&
        image.format != ImageFormat::rgba16) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "ArtworkClassifier::classify: unsupported pixel format");
    }

    const cv::Mat bgr = flatten_over_white(downscale_rgba8(image));
    const double pixel_count =
        static_cast<double>(bgr.cols) * static_cast<double>(bgr.rows);

    cv::Mat gray;
    cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);

    cv::Mat blurred;
    cv::GaussianBlur(gray, blurred, cv::Size(3, 3), 0.8);

    cv::Mat edges;
    cv::Canny(blurred, edges, 50.0, 150.0);
    const double edge_density =
        static_cast<double>(cv::countNonZero(edges)) / pixel_count;

    cv::Mat sobel_x;
    cv::Mat sobel_y;
    cv::Sobel(gray, sobel_x, CV_32F, 1, 0, 3);
    cv::Sobel(gray, sobel_y, CV_32F, 0, 1, 3);

    std::vector<double> bins(18, 0.0);
    double edge_pixels = 0.0;
    for (int y = 0; y < gray.rows; ++y) {
        const float* dx = sobel_x.ptr<float>(y);
        const float* dy = sobel_y.ptr<float>(y);
        const uint8_t* edge = edges.ptr<uint8_t>(y);
        for (int x = 0; x < gray.cols; ++x) {
            if (edge[x] == 0) {
                continue;
            }
            const double angle = std::atan2(static_cast<double>(dy[x]),
                                            static_cast<double>(dx[x]));
            int bin = static_cast<int>(
                std::floor((angle + kPi) / (2.0 * kPi) * 18.0));
            bin = std::clamp(bin, 0, 17);
            bins[static_cast<size_t>(bin)] += 1.0;
            edge_pixels += 1.0;
        }
    }
    if (edge_pixels > 0.0) {
        for (double& value : bins) {
            value /= edge_pixels;
        }
    }
    const double gradient_spread = population_std(bins);

    std::vector<cv::Mat> bgr_channels;
    cv::split(bgr, bgr_channels);
    double color_variance = 0.0;
    for (const cv::Mat& channel : bgr_channels) {
        cv::Scalar mean;
        cv::Scalar deviation;
        cv::meanStdDev(channel, mean, deviation);
        color_variance += deviation[0] / 3.0;
    }

    cv::Mat lab;
    cv::cvtColor(bgr, lab, cv::COLOR_BGR2Lab);
    std::vector<cv::Mat> lab_channels;
    cv::split(lab, lab_channels);

    double chroma_sum = 0.0;
    double chroma_square_sum = 0.0;
    for (int y = 0; y < lab.rows; ++y) {
        const uint8_t* a_row = lab_channels[1].ptr<uint8_t>(y);
        const uint8_t* b_row = lab_channels[2].ptr<uint8_t>(y);
        for (int x = 0; x < lab.cols; ++x) {
            const double a = static_cast<double>(a_row[x]) - 128.0;
            const double b = static_cast<double>(b_row[x]) - 128.0;
            const double value = std::hypot(a, b);
            chroma_sum += value;
            chroma_square_sum += value * value;
        }
    }
    const double sat_mean = chroma_sum / pixel_count;
    const double sat_variance =
        std::max(0.0, chroma_square_sum / pixel_count - sat_mean * sat_mean);
    const double sat_std = std::sqrt(sat_variance);

    int histogram_size = 256;
    float histogram_range[] = {0.0F, 256.0F};
    const float* histogram_ranges[] = {histogram_range};
    cv::Mat histogram;
    cv::calcHist(&gray, 1, nullptr, cv::noArray(), histogram, 1,
                 &histogram_size, histogram_ranges);

    double entropy = 0.0;
    for (int i = 0; i < histogram_size; ++i) {
        const double probability =
            static_cast<double>(histogram.at<float>(i)) / pixel_count;
        if (probability > 0.0) {
            entropy -= probability * std::log2(probability);
        }
    }

    cv::Mat dark_mask;
    cv::Mat light_mask;
    cv::compare(gray, 63, dark_mask, cv::CMP_LE);
    cv::compare(gray, 192, light_mask, cv::CMP_GT);
    const double dark_fraction =
        static_cast<double>(cv::countNonZero(dark_mask)) / pixel_count;
    const double light_fraction =
        static_cast<double>(cv::countNonZero(light_mask)) / pixel_count;
    const double bimodal = dark_fraction + light_fraction;
    const double mid_px = std::max(0.0, 1.0 - bimodal);

    cv::Mat tiny;
    cv::resize(bgr, tiny, cv::Size(kUniqueSize, kUniqueSize), 0.0, 0.0,
               cv::INTER_AREA);
    std::array<uint16_t, kUniqueBins> bin_counts{};
    size_t unique_count = 0;
    for (int y = 0; y < tiny.rows; ++y) {
        const cv::Vec3b* row = tiny.ptr<cv::Vec3b>(y);
        for (int x = 0; x < tiny.cols; ++x) {
            const int blue = row[x][0] >> 3;
            const int green = row[x][1] >> 3;
            const int red = row[x][2] >> 3;
            const size_t bin = static_cast<size_t>(
                (red << 10) | (green << 5) | blue);
            if (bin_counts[bin] == 0) {
                ++unique_count;
            }
            bin_counts[bin] = static_cast<uint16_t>(bin_counts[bin] + 1);
        }
    }
    uint16_t largest_bin = 0;
    for (const uint16_t count : bin_counts) {
        largest_bin = std::max(largest_bin, count);
    }
    const double sampled_pixels =
        static_cast<double>(tiny.rows) * static_cast<double>(tiny.cols);
    const double unique_norm =
        std::min(1.0, static_cast<double>(unique_count) / 1024.0);
    const double max_bin_fraction =
        sampled_pixels > 0.0
            ? static_cast<double>(largest_bin) / sampled_pixels
            : 0.0;

    ClassificationResult result;
    result.metrics.edge_density = edge_density;
    result.metrics.gradient_spread = gradient_spread;
    result.metrics.color_variance = color_variance;
    result.metrics.sat_mean = sat_mean;
    result.metrics.sat_std = sat_std;
    result.metrics.entropy = entropy;
    result.metrics.bimodal = bimodal;
    result.metrics.mid_px = mid_px;
    result.metrics.unique_norm = unique_norm;
    result.metrics.max_bin_fraction = max_bin_fraction;

    const double flat =
        0.28 * inverse_ramp(unique_norm, 0.004, 0.08) +
        0.22 * inverse_ramp(entropy, 1.5, 5.0) +
        0.20 * ramp(sat_mean, 8.0, 45.0) +
        0.15 * inverse_ramp(mid_px, 0.10, 0.55) +
        0.15 * ramp(bimodal, 0.20, 0.90);

    const double line =
        0.30 * ramp(bimodal, 0.55, 0.98) +
        0.25 * inverse_ramp(sat_mean, 0.0, 20.0) +
        0.20 * inverse_ramp(entropy, 1.5, 5.0) +
        0.15 * inverse_ramp(unique_norm, 0.004, 0.08) +
        0.10 * ramp(edge_density, 0.005, 0.06);

    const double tonal =
        0.40 * ramp(entropy, 5.2, 7.6) +
        0.30 * ramp(unique_norm, 0.01, 0.08) +
        0.20 * ramp(mid_px, 0.35, 0.85) +
        0.10 * ramp(sat_std, 4.0, 30.0);

    const double hybrid =
        2.5 * ramp(max_bin_fraction, 0.05, 0.25) *
        ramp(entropy, 4.8, 6.8);

    const std::array<double, 4> raw = {flat, line, tonal, hybrid};
    const double total = flat + line + tonal + hybrid;
    for (size_t i = 0; i < raw.size(); ++i) {
        result.scores[i] = total > 0.0 ? raw[i] / total : 0.0;
    }

    size_t best = 0;
    for (size_t i = 1; i < raw.size(); ++i) {
        if (raw[i] > raw[best]) {
            best = i;
        }
    }
    size_t second = best == 0 ? 1 : 0;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (i != best && raw[i] > raw[second]) {
            second = i;
        }
    }

    result.type = static_cast<ArtworkType>(best);
    result.confidence = total > 0.0 ? (raw[best] - raw[second]) / total : 0.0;
    return result;
}

}  // namespace pp
