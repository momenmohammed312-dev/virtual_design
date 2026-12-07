#pragma once

#include "color/color_types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace pp {

/** Deterministic K-Means++ options. */
struct KMeansOptions {
    uint32_t max_iterations = 50;
    /** Convergence threshold on the largest center shift, in Lab units. */
    double epsilon = 0.5;
    /** Fixed seed: the same samples + seed + options must always match. */
    uint64_t seed = 42;
};

struct KMeansResult {
    std::vector<LabColor> centers;
    /** Sample count per center (before any full-image assignment). */
    std::vector<uint64_t> counts;
    double inertia = 0.0;
    uint32_t iterations = 0;
};

/**
 * Deterministic K-Means++ over Lab samples.
 *
 * Uses SplitMix64 (specified in code, not `std::random`), squared Euclidean
 * distance in Lab, empty-cluster reseeding to the farthest sample, and a
 * lowest-index tie-break. No OpenCV and no thread-local state: callers get
 * bit-identical centers for identical inputs.
 *
 * `k` is clamped to the sample count. Throws CoreError on empty input.
 */
[[nodiscard]] KMeansResult kmeans_plus_plus(
    std::span<const LabColor> samples, uint32_t k,
    const KMeansOptions& options = {});

}  // namespace pp
