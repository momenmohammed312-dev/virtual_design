#pragma once

#include "image/image_buffer.h"

#include <array>
#include <cstdint>

namespace pp {

/** Artwork intent used to pick the M1 pipeline. */
enum class ArtworkType : uint32_t {
    flat_spot = 0,
    line_art = 1,
    tonal_halftone = 2,
    hybrid = 3,
};

[[nodiscard]] const char* artwork_type_name(ArtworkType type) noexcept;

/** Deterministic image features measured on at most 384x384 pixels. */
struct ClassificationMetrics {
    double edge_density = 0.0;
    double gradient_spread = 0.0;
    double color_variance = 0.0;
    double sat_mean = 0.0;
    double sat_std = 0.0;
    double entropy = 0.0;
    double bimodal = 0.0;
    double mid_px = 0.0;
    double unique_norm = 0.0;
    /** Largest share of one 5-bit-per-channel colour bin (flat-region signal). */
    double max_bin_fraction = 0.0;
};

struct ClassificationResult {
    ArtworkType type = ArtworkType::flat_spot;
    /** Gap between the winner and the runner-up, in [0, 1]. */
    double confidence = 0.0;
    ClassificationMetrics metrics;
    /** Normalized scores in flat_spot, line_art, tonal_halftone, hybrid order. */
    std::array<double, 4> scores{};
};

/**
 * Deterministic artwork classifier (replaces the Qwen/TFLite hint path).
 *
 * Reads only: no binarization, no mutation. Transparent pixels are composited
 * over white so alpha does not skew the histogram. Runs on a <=384x384 copy.
 */
class ArtworkClassifier {
public:
    static ClassificationResult classify(const ImageBuffer& image);
};

}  // namespace pp
