#include "separation/screen_optimizer.h"

#include "color/delta_e2000.h"
#include "core/error.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace pp {
namespace {

struct Node {
    uint32_t plate_id = 0;
    LabColor lab{};
    uint32_t coverage = 0;
};

/**
 * Expected union of two independent ink coverages, in permille.
 * c = c1 + c2 - c1*c2/1000, clamped to 1000.
 */
[[nodiscard]] uint32_t coverage_union(uint32_t first, uint32_t second) noexcept {
    const uint64_t product = static_cast<uint64_t>(first) * second;
    const uint64_t value = static_cast<uint64_t>(first) + second -
                           (product + 500ULL) / 1000ULL;
    return static_cast<uint32_t>(std::min<uint64_t>(value, 1000ULL));
}

struct Pair {
    size_t first = 0;
    size_t second = 0;
    double delta_e = std::numeric_limits<double>::infinity();
};

/** Closest enabled pair; first in index order wins an exact tie. */
[[nodiscard]] Pair closest_pair(const std::vector<Node>& nodes) {
    Pair best;
    for (size_t i = 0; i < nodes.size(); ++i) {
        for (size_t j = i + 1; j < nodes.size(); ++j) {
            const double delta = delta_e2000(nodes[i].lab, nodes[j].lab);
            if (delta < best.delta_e) {
                best = Pair{i, j, delta};
            }
        }
    }
    return best;
}

/** Higher coverage keeps; an exact tie keeps the lower plate id. */
[[nodiscard]] bool keep_is_first(const Node& first,
                                 const Node& second) noexcept {
    if (first.coverage != second.coverage) {
        return first.coverage > second.coverage;
    }
    return first.plate_id < second.plate_id;
}

}  // namespace

OptimizePlan plan_optimizer(std::span<const OptimizeEntry> entries,
                            const OptimizeOptions& options) {
    if (options.mode != OptimizeMode::nearest &&
        options.mode != OptimizeMode::target_count &&
        options.mode != OptimizeMode::close_pairs) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "plan_optimizer: unknown optimizer mode");
    }
    if (!std::isfinite(options.max_delta_e) || options.max_delta_e <= 0.0) {
        throw CoreError(
            PP_ERR_INVALID_ARG,
            "plan_optimizer: max_delta_e must be finite and greater than 0");
    }
    if (options.mode == OptimizeMode::target_count &&
        options.target_count == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "plan_optimizer: target_count must be at least 1");
    }

    std::vector<Node> nodes;
    nodes.reserve(entries.size());
    for (const OptimizeEntry& entry : entries) {
        if (!entry.enabled) {
            continue;
        }
        nodes.push_back(
            Node{entry.plate_id, entry.lab, entry.coverage_permille});
    }

    OptimizePlan plan;
    if (nodes.size() < 2) {
        return plan;
    }

    while (nodes.size() >= 2) {
        const Pair best = closest_pair(nodes);
        if (!std::isfinite(best.delta_e)) {
            break;
        }

        bool merge = false;
        switch (options.mode) {
            case OptimizeMode::nearest:
            case OptimizeMode::close_pairs:
                merge = best.delta_e <= options.max_delta_e;
                break;
            case OptimizeMode::target_count:
                merge = nodes.size() > options.target_count;
                break;
        }
        if (!merge) {
            break;
        }

        const bool first_wins =
            keep_is_first(nodes[best.first], nodes[best.second]);
        const size_t keep_index = first_wins ? best.first : best.second;
        const size_t merge_index = first_wins ? best.second : best.first;

        MergeStep step;
        step.keep_plate_id = nodes[keep_index].plate_id;
        step.merge_plate_id = nodes[merge_index].plate_id;
        step.delta_e = best.delta_e;
        step.merged_coverage_permille =
            coverage_union(nodes[keep_index].coverage,
                           nodes[merge_index].coverage);
        plan.steps.push_back(step);

        nodes[keep_index].coverage = step.merged_coverage_permille;
        nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(merge_index));

        if (options.mode == OptimizeMode::nearest) {
            break;
        }
    }

    return plan;
}

}  // namespace pp
