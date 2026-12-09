#pragma once

#include "color/color_types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace pp {

/** Screen-Count Optimizer mode; mirrors PPPlateOptimizeMode. */
enum class OptimizeMode : uint32_t {
    nearest = 0,
    target_count = 1,
    close_pairs = 2,
};

struct OptimizeOptions {
    OptimizeMode mode = OptimizeMode::close_pairs;

    /** Final plate count for `target_count`; ignored by the other modes. */
    uint32_t target_count = 0;

    /** CIEDE2000 threshold; only pairs at or below it are merged. */
    double max_delta_e = 6.0;
};

/** One plate as the optimizer sees it; masks stay in PlateStore. */
struct OptimizeEntry {
    uint32_t plate_id = 0;
    LabColor lab{};
    uint32_t coverage_permille = 0;
    bool enabled = true;
};

/**
 * One suggested merge. `merge_plate_id` is absorbed into `keep_plate_id`;
 * the kept plate keeps its name, colour and screen metadata.
 */
struct MergeStep {
    uint32_t keep_plate_id = 0;
    uint32_t merge_plate_id = 0;
    double delta_e = 0.0;
    uint32_t merged_coverage_permille = 0;
};

struct OptimizePlan {
    std::vector<MergeStep> steps;
};

/**
 * Computes a deterministic merge plan for the Screen-Count Optimizer.
 *
 * The optimizer never touches masks: it simulates merges on representative
 * Lab colours and coverage. Disabled plates are ignored. The keep candidate is
 * the plate with higher coverage; ties keep the lower plate id. Merged
 * coverage is the expected union of two independent inks:
 *   c = c1 + c2 - c1*c2/1000
 *
 * Modes:
 *  - nearest: one merge, only when the closest pair is within max_delta_e.
 *  - close_pairs: repeatedly merge the closest pair while within max_delta_e.
 *  - target_count: merge the closest pair until `target_count` plates remain.
 *
 * CIEDE2000 is computed in Lab, matching the separation engine. Ties between
 * equally close pairs keep the first in plate-id order. Throws
 * CoreError(PP_ERR_INVALID_ARG) for invalid options.
 */
[[nodiscard]] OptimizePlan plan_optimizer(
    std::span<const OptimizeEntry> entries, const OptimizeOptions& options);

}  // namespace pp
