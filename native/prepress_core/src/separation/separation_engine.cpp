#include "separation/separation_engine.h"

#include "color/delta_e2000.h"
#include "core/error.h"
#include "separation/kmeans.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace pp {
namespace {

constexpr uint32_t kMaxColors = 64;
constexpr double kInfinity = std::numeric_limits<double>::infinity();

[[nodiscard]] double chroma(const LabColor& color) noexcept {
    return std::hypot(color.a, color.b);
}

[[nodiscard]] bool is_near_white(const LabColor& color,
                                 const SeparationOptions& options) noexcept {
    return color.l >= options.white_lightness &&
           chroma(color) <= options.white_chroma;
}

/** Substrate test honouring `invert_substrate` (near-black when inverted). */
[[nodiscard]] bool is_substrate(const LabColor& color,
                                const SeparationOptions& options) noexcept {
    if (options.invert_substrate) {
        return color.l <= (100.0 - options.white_lightness) &&
               chroma(color) <= options.white_chroma;
    }
    return is_near_white(color, options);
}

[[nodiscard]] double squared_distance(const LabColor& first,
                                      const LabColor& second) noexcept {
    const double dl = first.l - second.l;
    const double da = first.a - second.a;
    const double db = first.b - second.b;
    return dl * dl + da * da + db * db;
}

[[nodiscard]] size_t nearest_center(const LabColor& sample,
                                    const std::vector<LabColor>& centers) noexcept {
    size_t best = 0;
    double best_distance = kInfinity;
    for (size_t i = 0; i < centers.size(); ++i) {
        const double distance = squared_distance(sample, centers[i]);
        if (distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    return best;
}

/** Merges centers closer than `merge_delta_e`, weighted by sample count. */
void merge_close_centers(std::vector<LabColor>& centers,
                         std::vector<uint64_t>& counts,
                         double merge_delta_e) {
    while (centers.size() > 1) {
        size_t first = 0;
        size_t second = 1;
        double smallest = delta_e2000(centers[0], centers[1]);
        for (size_t i = 0; i < centers.size(); ++i) {
            for (size_t j = i + 1; j < centers.size(); ++j) {
                const double distance = delta_e2000(centers[i], centers[j]);
                if (distance < smallest) {
                    smallest = distance;
                    first = i;
                    second = j;
                }
            }
        }
        if (smallest >= merge_delta_e) {
            break;
        }

        const uint64_t first_count = std::max<uint64_t>(counts[first], 1);
        const uint64_t second_count = std::max<uint64_t>(counts[second], 1);
        const double total = static_cast<double>(first_count + second_count);
        const double first_weight = static_cast<double>(first_count) / total;
        const double second_weight = static_cast<double>(second_count) / total;

        LabColor merged{centers[first].l * first_weight +
                            centers[second].l * second_weight,
                        centers[first].a * first_weight +
                            centers[second].a * second_weight,
                        centers[first].b * first_weight +
                            centers[second].b * second_weight};

        centers[first] = merged;
        counts[first] = first_count + second_count;
        centers.erase(centers.begin() + static_cast<std::ptrdiff_t>(second));
        counts.erase(counts.begin() + static_cast<std::ptrdiff_t>(second));
    }
}

/** Drops zero-count centers and renumbers labels accordingly. */
void compact_clusters(std::vector<LabColor>& centers,
                      std::vector<uint64_t>& counts,
                      std::vector<int16_t>& labels) {
    std::vector<size_t> remap(centers.size(), 0);
    std::vector<LabColor> kept_centers;
    std::vector<uint64_t> kept_counts;
    kept_centers.reserve(centers.size());
    kept_counts.reserve(counts.size());

    for (size_t i = 0; i < centers.size(); ++i) {
        if (counts[i] == 0) {
            remap[i] = std::numeric_limits<size_t>::max();
            continue;
        }
        remap[i] = kept_centers.size();
        kept_centers.push_back(centers[i]);
        kept_counts.push_back(counts[i]);
    }

    for (int16_t& label : labels) {
        if (label < 0) {
            continue;
        }
        const size_t mapped = remap[static_cast<size_t>(label)];
        label = mapped == std::numeric_limits<size_t>::max()
                    ? static_cast<int16_t>(-1)
                    : static_cast<int16_t>(mapped);
    }

    centers = std::move(kept_centers);
    counts = std::move(kept_counts);
}

}  // namespace

std::vector<uint8_t> SeparationResult::plate_mask(size_t plate) const {
    if (plate >= centers.size()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "SeparationResult::plate_mask: plate index out of range");
    }
    std::vector<uint8_t> mask(labels.size(), 0);
    for (size_t i = 0; i < labels.size(); ++i) {
        if (labels[i] == static_cast<int16_t>(plate)) {
            mask[i] = 255;
        }
    }
    return mask;
}

std::vector<uint8_t> SeparationEngine::smart_background_mask(
    const LabImage& lab, std::span<const uint8_t> alpha,
    double edge_threshold) {
    std::vector<uint8_t> mask;
    if (lab.empty() || edge_threshold <= 0.0) {
        return mask;
    }
    const size_t pixel_count = static_cast<size_t>(lab.width) * lab.height;
    if (!alpha.empty() && alpha.size() != pixel_count) {
        return mask;
    }
    const bool has_alpha = !alpha.empty();
    const auto is_visible = [&](size_t index) {
        return !has_alpha || alpha[index] != 0;
    };
    const auto color_at = [&](size_t index) {
        const float* pixel = lab.pixels.data() + index * 3U;
        return LabColor{pixel[0], pixel[1], pixel[2]};
    };
    const double threshold_sq = edge_threshold * edge_threshold;
    const auto is_sharp_step = [&](size_t first, size_t second) {
        return squared_distance(color_at(first), color_at(second)) >
               threshold_sq;
    };

    // Edge walls: both pixels of every sharp adjacent step, dilated by one
    // pixel (4-neighbourhood) so a diagonal contact cannot leak the flood.
    std::vector<uint8_t> wall(pixel_count, 0);
    for (uint32_t y = 0; y < lab.height; ++y) {
        const size_t row = static_cast<size_t>(y) * lab.width;
        for (uint32_t x = 0; x < lab.width; ++x) {
            const size_t index = row + x;
            if (x + 1 < lab.width && is_sharp_step(index, index + 1)) {
                wall[index] = 1;
                wall[index + 1] = 1;
            }
            if (y + 1 < lab.height &&
                is_sharp_step(index, index + lab.width)) {
                wall[index] = 1;
                wall[index + lab.width] = 1;
            }
        }
    }
    // Dilate twice (radius 2): upscaled outlines can have 1-2 px weak
    // spots where the per-pixel step dips below the threshold.
    std::vector<uint8_t> dilated = wall;
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<uint8_t> next = dilated;
        for (uint32_t y = 0; y < lab.height; ++y) {
            const size_t row = static_cast<size_t>(y) * lab.width;
            for (uint32_t x = 0; x < lab.width; ++x) {
                const size_t index = row + x;
                if (!dilated[index]) {
                    continue;
                }
                if (x > 0) {
                    next[index - 1] = 1;
                }
                if (x + 1 < lab.width) {
                    next[index + 1] = 1;
                }
                if (y > 0) {
                    next[index - lab.width] = 1;
                }
                if (y + 1 < lab.height) {
                    next[index + lab.width] = 1;
                }
            }
        }
        dilated = std::move(next);
    }

    // Flood the open background from the border through non-wall pixels.
    std::vector<uint8_t> reached(pixel_count, 0);
    std::vector<size_t> stack;
    const auto try_seed = [&](size_t index) {
        if (!reached[index] && is_visible(index) && !dilated[index]) {
            reached[index] = 1;
            stack.push_back(index);
        }
    };
    for (uint32_t x = 0; x < lab.width; ++x) {
        try_seed(x);
        try_seed(static_cast<size_t>(lab.height - 1) * lab.width + x);
    }
    for (uint32_t y = 0; y < lab.height; ++y) {
        try_seed(static_cast<size_t>(y) * lab.width);
        try_seed(static_cast<size_t>(y) * lab.width + (lab.width - 1));
    }
    while (!stack.empty()) {
        const size_t index = stack.back();
        stack.pop_back();
        const uint32_t x = static_cast<uint32_t>(index % lab.width);
        const uint32_t y =
            static_cast<uint32_t>(index / lab.width);
        const size_t neighbors[4] = {
            y > 0 ? index - lab.width : pixel_count,
            y + 1 < lab.height ? index + lab.width : pixel_count,
            x > 0 ? index - 1 : pixel_count,
            x + 1 < lab.width ? index + 1 : pixel_count,
        };
        for (const size_t neighbor : neighbors) {
            if (neighbor < pixel_count && !reached[neighbor] &&
                is_visible(neighbor) && !dilated[neighbor]) {
                reached[neighbor] = 1;
                stack.push_back(neighbor);
            }
        }
    }

    // Subject = enclosed non-wall interior plus the wall layer touching it.
    std::vector<uint8_t> foreground(pixel_count, 0);
    uint64_t visible_count = 0;
    uint64_t foreground_count = 0;
    for (size_t i = 0; i < pixel_count; ++i) {
        if (!is_visible(i)) {
            continue;
        }
        ++visible_count;
        if (!dilated[i] && !reached[i]) {
            foreground[i] = 1;
            ++foreground_count;
        }
    }
    if (foreground_count == 0) {
        return mask;
    }
    for (uint32_t y = 0; y < lab.height; ++y) {
        const size_t row = static_cast<size_t>(y) * lab.width;
        for (uint32_t x = 0; x < lab.width; ++x) {
            const size_t index = row + x;
            if (!is_visible(index) || foreground[index] || reached[index] ||
                !dilated[index]) {
                continue;
            }
            const bool touches_interior =
                (x > 0 && foreground[index - 1]) ||
                (x + 1 < lab.width && foreground[index + 1]) ||
                (y > 0 && foreground[index - lab.width]) ||
                (y + 1 < lab.height && foreground[index + lab.width]);
            if (touches_interior) {
                foreground[index] = 1;
                ++foreground_count;
            }
        }
    }
    // Component filter: enclosed background pockets (smoke sealed between
    // its own internal edges) also survive the flood. Keep the largest
    // component (the subject) plus sizeable components fully contained
    // in the subject's bounding box — eyes, blue patches separated by
    // their own sharp colour steps — and drop outside pockets.
    {
        std::vector<int32_t> labels(pixel_count, -1);
        struct Box {
            uint32_t min_x = 0;
            uint32_t min_y = 0;
            uint32_t max_x = 0;
            uint32_t max_y = 0;
            uint64_t area = 0;
        };
        std::vector<Box> boxes;
        std::vector<size_t> comp_stack;
        for (uint32_t y = 0; y < lab.height; ++y) {
            const size_t row = static_cast<size_t>(y) * lab.width;
            for (uint32_t x = 0; x < lab.width; ++x) {
                const size_t start = row + x;
                if (!foreground[start] || labels[start] >= 0) {
                    continue;
                }
                const int32_t id = static_cast<int32_t>(boxes.size());
                Box box{x, y, x, y, 0};
                labels[start] = id;
                comp_stack.push_back(start);
                while (!comp_stack.empty()) {
                    const size_t index = comp_stack.back();
                    comp_stack.pop_back();
                    ++box.area;
                    const uint32_t cx =
                        static_cast<uint32_t>(index % lab.width);
                    const uint32_t cy =
                        static_cast<uint32_t>(index / lab.width);
                    box.min_x = std::min(box.min_x, cx);
                    box.max_x = std::max(box.max_x, cx);
                    box.min_y = std::min(box.min_y, cy);
                    box.max_y = std::max(box.max_y, cy);
                    const size_t neighbors[4] = {
                        cy > 0 ? index - lab.width : pixel_count,
                        cy + 1 < lab.height ? index + lab.width
                                            : pixel_count,
                        cx > 0 ? index - 1 : pixel_count,
                        cx + 1 < lab.width ? index + 1 : pixel_count,
                    };
                    for (const size_t neighbor : neighbors) {
                        if (neighbor < pixel_count &&
                            foreground[neighbor] && labels[neighbor] < 0) {
                            labels[neighbor] = id;
                            comp_stack.push_back(neighbor);
                        }
                    }
                }
                boxes.push_back(box);
            }
        }
        if (!boxes.empty()) {
            size_t largest = 0;
            for (size_t i = 1; i < boxes.size(); ++i) {
                if (boxes[i].area > boxes[largest].area) {
                    largest = i;
                }
            }
            const Box& main_box = boxes[largest];
            const uint64_t min_area =
                std::max<uint64_t>(50, pixel_count / 2000);
            std::vector<uint8_t> keep(boxes.size(), 0);
            keep[largest] = 1;
            for (size_t i = 0; i < boxes.size(); ++i) {
                const Box& box = boxes[i];
                const bool contained =
                    box.min_x >= main_box.min_x &&
                    box.max_x <= main_box.max_x &&
                    box.min_y >= main_box.min_y &&
                    box.max_y <= main_box.max_y;
                keep[i] = (box.area >= min_area && contained) ? 1 : 0;
            }
            keep[largest] = 1;
            foreground_count = 0;
            for (size_t i = 0; i < pixel_count; ++i) {
                if (foreground[i] && !keep[static_cast<size_t>(labels[i])]) {
                    foreground[i] = 0;
                }
                if (foreground[i]) {
                    ++foreground_count;
                }
            }
        }
    }
    // Leak guard: an (almost) everything-subject mask means the walls did
    // not enclose a subject; fall back to no smart mask.
    if (visible_count == 0 ||
        foreground_count > (visible_count * 95) / 100 ||
        foreground_count < visible_count / 100) {
        return mask;
    }
    mask.assign(pixel_count, 0);
    for (size_t i = 0; i < pixel_count; ++i) {
        mask[i] = (is_visible(i) && !foreground[i]) ? 1 : 0;
    }
    return mask;
}

SeparationResult SeparationEngine::separate(
    const LabImage& lab, std::span<const uint8_t> alpha,
    const SeparationOptions& options) {
    if (lab.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "SeparationEngine::separate: Lab image is empty");
    }
    const size_t pixel_count = static_cast<size_t>(lab.width) * lab.height;
    if (!alpha.empty() && alpha.size() != pixel_count) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "SeparationEngine::separate: alpha size does not match "
                        "width * height");
    }
    if (!options.selection.empty() &&
        options.selection.size() != pixel_count) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "SeparationEngine::separate: selection size does not "
                        "match width * height");
    }
    if (options.max_colors == 0 || options.max_colors > kMaxColors) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "SeparationEngine::separate: max_colors must be 1..64");
    }

    const bool has_alpha = !alpha.empty();
    const auto is_visible = [&](size_t index) {
        return !has_alpha || alpha[index] != 0;
    };
    const auto color_at = [&](size_t index) {
        const float* pixel = lab.pixels.data() + index * 3U;
        return LabColor{pixel[0], pixel[1], pixel[2]};
    };

    SeparationResult result;
    result.width = lab.width;
    result.height = lab.height;
    result.labels.assign(pixel_count, -1);

    // Background isolation: smart edge-barrier knockout when requested,
    // otherwise the corner-seeded flood within tolerance of the visible
    // corner colour; enclosed same-colour regions survive either way.
    std::vector<uint8_t> bg_mask;
    if (options.smart_bg_knockout && lab.width > 0 && lab.height > 0) {
        bg_mask = smart_background_mask(lab, alpha,
                                        options.bg_edge_threshold);
    }
    if (bg_mask.empty() && options.bg_tolerance > 0.0 && lab.width > 0 &&
        lab.height > 0) {
        double sum_l = 0.0;
        double sum_a = 0.0;
        double sum_b = 0.0;
        uint32_t corner_count = 0;
        const size_t corner_indexes[4] = {
            0,
            static_cast<size_t>(lab.width - 1),
            static_cast<size_t>(lab.height - 1) * lab.width,
            pixel_count - 1,
        };
        for (const size_t corner : corner_indexes) {
            if (is_visible(corner)) {
                const LabColor color = color_at(corner);
                sum_l += color.l;
                sum_a += color.a;
                sum_b += color.b;
                ++corner_count;
            }
        }
        if (corner_count > 0) {
            const LabColor average{
                static_cast<float>(sum_l / corner_count),
                static_cast<float>(sum_a / corner_count),
                static_cast<float>(sum_b / corner_count),
            };
            const auto within_tolerance = [&](size_t index) {
                const LabColor color = color_at(index);
                const double dl = color.l - average.l;
                const double da = color.a - average.a;
                const double db = color.b - average.b;
                return std::sqrt(dl * dl + da * da + db * db) <=
                       options.bg_tolerance;
            };
            bg_mask.assign(pixel_count, 0);
            std::vector<size_t> stack;
            const auto try_seed = [&](size_t index) {
                if (!bg_mask[index] && is_visible(index) &&
                    within_tolerance(index)) {
                    bg_mask[index] = 1;
                    stack.push_back(index);
                }
            };
            for (uint32_t x = 0; x < lab.width; ++x) {
                try_seed(x);
                try_seed(static_cast<size_t>(lab.height - 1) * lab.width + x);
            }
            for (uint32_t y = 0; y < lab.height; ++y) {
                try_seed(static_cast<size_t>(y) * lab.width);
                try_seed(static_cast<size_t>(y) * lab.width + (lab.width - 1));
            }
            while (!stack.empty()) {
                const size_t index = stack.back();
                stack.pop_back();
                const uint32_t x =
                    static_cast<uint32_t>(index % lab.width);
                const uint32_t y =
                    static_cast<uint32_t>(index / lab.width);
                const size_t neighbors[4] = {
                    y > 0 ? index - lab.width : pixel_count,
                    y + 1 < lab.height ? index + lab.width : pixel_count,
                    x > 0 ? index - 1 : pixel_count,
                    x + 1 < lab.width ? index + 1 : pixel_count,
                };
                for (const size_t neighbor : neighbors) {
                    if (neighbor < pixel_count && !bg_mask[neighbor] &&
                        is_visible(neighbor) && within_tolerance(neighbor)) {
                        bg_mask[neighbor] = 1;
                        stack.push_back(neighbor);
                    }
                }
            }
        }
    }
    const bool has_selection = !options.selection.empty();
    const auto is_substrate_at = [&](size_t index) {
        if (has_selection && options.selection[index] == 0) {
            return true;
        }
        return !bg_mask.empty() ? bg_mask[index] != 0
                                 : is_substrate(color_at(index), options);
    };

    // Pass 1: count pixels that are allowed to vote for the palette.
    uint64_t candidate_count = 0;
    for (size_t i = 0; i < pixel_count; ++i) {
        if (!is_visible(i)) {
            continue;
        }
        if ((options.ignore_white || has_selection) && is_substrate_at(i)) {
            continue;
        }
        ++candidate_count;
    }

    if (candidate_count == 0) {
        result.background_pixels = pixel_count;
        return result;
    }

    // Pass 2: deterministic stride sampling capped at max_samples.
    const uint64_t sample_cap =
        std::max<uint64_t>(options.max_samples, 1);
    const uint64_t stride =
        std::max<uint64_t>(candidate_count / sample_cap, 1);
    std::vector<LabColor> samples;
    samples.reserve(static_cast<size_t>(
        std::min<uint64_t>(candidate_count, sample_cap * 2)));
    uint64_t eligible = 0;
    for (size_t i = 0; i < pixel_count; ++i) {
        if (!is_visible(i)) {
            continue;
        }
        if ((options.ignore_white || has_selection) && is_substrate_at(i)) {
            continue;
        }
        if (eligible % stride == 0) {
            samples.push_back(color_at(i));
        }
        ++eligible;
    }

    const uint32_t k = static_cast<uint32_t>(
        std::min<uint64_t>(options.max_colors, samples.size()));

    KMeansOptions kmeans_options;
    kmeans_options.max_iterations = options.max_iterations;
    kmeans_options.epsilon = options.epsilon;
    kmeans_options.seed = options.seed;
    KMeansResult kmeans = kmeans_plus_plus(samples, k, kmeans_options);

    merge_close_centers(kmeans.centers, kmeans.counts, options.merge_delta_e);

    // Full-resolution assignment; O(K) working memory per pixel.
    std::vector<int16_t> labels(pixel_count, -1);
    std::vector<uint64_t> counts(kmeans.centers.size(), 0);
    for (size_t i = 0; i < pixel_count; ++i) {
        if (!is_visible(i)) {
            continue;
        }
        const size_t label = nearest_center(color_at(i), kmeans.centers);
        labels[i] = static_cast<int16_t>(label);
        counts[label] += 1;
    }

    // Drop clusters below the minimum coverage and reassign their pixels.
    const uint64_t minimum_count = std::max<uint64_t>(
        1, static_cast<uint64_t>(std::ceil(
               static_cast<double>(candidate_count) *
               std::max(options.min_coverage_percent, 0.0) / 100.0)));
    std::vector<LabColor> kept_centers;
    std::vector<uint64_t> kept_counts;
    std::vector<size_t> old_to_kept(kmeans.centers.size(),
                                    std::numeric_limits<size_t>::max());
    for (size_t i = 0; i < kmeans.centers.size(); ++i) {
        if (counts[i] < minimum_count) {
            continue;
        }
        old_to_kept[i] = kept_centers.size();
        kept_centers.push_back(kmeans.centers[i]);
        kept_counts.push_back(counts[i]);
    }

    if (kept_centers.empty()) {
        result.background_pixels = pixel_count;
        result.iterations = kmeans.iterations;
        result.inertia = kmeans.inertia;
        return result;
    }

    if (kept_centers.size() != kmeans.centers.size()) {
        for (size_t i = 0; i < pixel_count; ++i) {
            if (labels[i] < 0) {
                continue;
            }
            const size_t mapped =
                old_to_kept[static_cast<size_t>(labels[i])];
            if (mapped == std::numeric_limits<size_t>::max()) {
                labels[i] = static_cast<int16_t>(
                    nearest_center(color_at(i), kept_centers));
            } else {
                labels[i] = static_cast<int16_t>(mapped);
            }
        }
        std::fill(kept_counts.begin(), kept_counts.end(), 0);
        for (const int16_t label : labels) {
            if (label >= 0) {
                kept_counts[static_cast<size_t>(label)] += 1;
            }
        }
    }

    // Sort dark -> light by true L* (the v2 fix for v1's double conversion).
    std::vector<size_t> order(kept_centers.size());
    for (size_t i = 0; i < order.size(); ++i) {
        order[i] = i;
    }
    std::stable_sort(order.begin(), order.end(), [&](size_t left, size_t right) {
        return kept_centers[left].l < kept_centers[right].l;
    });

    std::vector<LabColor> sorted_centers;
    std::vector<uint64_t> sorted_counts;
    std::vector<int16_t> old_to_sorted(kept_centers.size(), -1);
    sorted_centers.reserve(order.size());
    sorted_counts.reserve(order.size());
    for (size_t new_index = 0; new_index < order.size(); ++new_index) {
        const size_t old_index = order[new_index];
        old_to_sorted[old_index] = static_cast<int16_t>(new_index);
        sorted_centers.push_back(kept_centers[old_index]);
        sorted_counts.push_back(kept_counts[old_index]);
    }
    for (int16_t& label : labels) {
        if (label >= 0) {
            label = old_to_sorted[static_cast<size_t>(label)];
        }
    }

    // Fabric knockout: only the cluster nearest the fabric can contain it.
    if (options.knockout_fabric && !sorted_centers.empty()) {
        size_t fabric_cluster = 0;
        double fabric_distance = kInfinity;
        for (size_t i = 0; i < sorted_centers.size(); ++i) {
            const double distance =
                delta_e2000(sorted_centers[i], options.fabric_color);
            if (distance < fabric_distance) {
                fabric_distance = distance;
                fabric_cluster = i;
            }
        }
        if (fabric_distance <= options.knockout_delta_e) {
            for (size_t i = 0; i < pixel_count; ++i) {
                if (labels[i] != static_cast<int16_t>(fabric_cluster)) {
                    continue;
                }
                if (delta_e2000(color_at(i), options.fabric_color) <=
                    options.knockout_delta_e) {
                    labels[i] = -1;
                    sorted_counts[fabric_cluster] -= 1;
                }
            }
        }
    }

    // Ignore White / selection: substrate (or unselected) pixels never
    // become ink, whatever cluster won.
    if (options.ignore_white || has_selection) {
        for (size_t i = 0; i < pixel_count; ++i) {
            if (labels[i] < 0) {
                continue;
            }
            if (is_substrate_at(i)) {
                sorted_counts[static_cast<size_t>(labels[i])] -= 1;
                labels[i] = -1;
            }
        }
    }

    // Region-aware voting: a small same-label island enclosed by a dominant
    // neighbouring label is absorbed into it, so stray pixels of a foreign
    // colour inside a region cannot leak through. Large regions and mixed
    // boundaries (ring share below the threshold) are untouched.
    if (options.region_voting && !sorted_centers.empty() &&
        lab.width > 0 && lab.height > 0) {
        std::vector<uint8_t> visited(pixel_count, 0);
        std::vector<int32_t> stack;
        std::vector<int32_t> component;
        std::vector<uint64_t> ring_counts(sorted_centers.size(), 0);
        for (size_t start = 0; start < pixel_count; ++start) {
            if (visited[start] != 0 || labels[start] < 0) {
                continue;
            }
            const int16_t island_label = labels[start];
            bool touches_border = false;
            component.clear();
            stack.clear();
            stack.push_back(static_cast<int32_t>(start));
            visited[start] = 1;
            while (!stack.empty()) {
                const int32_t index = stack.back();
                stack.pop_back();
                component.push_back(index);
                const uint32_t x =
                    static_cast<uint32_t>(index) % lab.width;
                const uint32_t y =
                    static_cast<uint32_t>(index) / lab.width;
                if (x == 0 || y == 0 || x + 1 == lab.width ||
                    y + 1 == lab.height) {
                    touches_border = true;
                }
                const int32_t neighbors[4] = {
                    y > 0 ? index - static_cast<int32_t>(lab.width) : -1,
                    y + 1 < lab.height
                        ? index + static_cast<int32_t>(lab.width)
                        : -1,
                    x > 0 ? index - 1 : -1,
                    x + 1 < lab.width ? index + 1 : -1,
                };
                for (const int32_t neighbor : neighbors) {
                    if (neighbor >= 0 &&
                        !visited[static_cast<size_t>(neighbor)] &&
                        labels[static_cast<size_t>(neighbor)] ==
                            island_label) {
                        visited[static_cast<size_t>(neighbor)] = 1;
                        stack.push_back(neighbor);
                    }
                }
            }
            if (component.size() >= options.region_min_cell_px ||
                touches_border) {
                continue;
            }
            std::fill(ring_counts.begin(), ring_counts.end(), 0);
            uint64_t ring_total = 0;
            for (const int32_t index : component) {
                const uint32_t x =
                    static_cast<uint32_t>(index) % lab.width;
                const uint32_t y =
                    static_cast<uint32_t>(index) / lab.width;
                const int32_t neighbors[4] = {
                    y > 0 ? index - static_cast<int32_t>(lab.width) : -1,
                    y + 1 < lab.height
                        ? index + static_cast<int32_t>(lab.width)
                        : -1,
                    x > 0 ? index - 1 : -1,
                    x + 1 < lab.width ? index + 1 : -1,
                };
                for (const int32_t neighbor : neighbors) {
                    if (neighbor >= 0) {
                        const int16_t other =
                            labels[static_cast<size_t>(neighbor)];
                        if (other >= 0 && other != island_label) {
                            ring_counts[static_cast<size_t>(other)] += 1;
                            ++ring_total;
                        }
                    }
                }
            }
            if (ring_total == 0) {
                continue;
            }
            size_t winner = 0;
            for (size_t l = 1; l < ring_counts.size(); ++l) {
                if (ring_counts[l] > ring_counts[winner]) {
                    winner = l;
                }
            }
            const double share = static_cast<double>(ring_counts[winner]) /
                                 static_cast<double>(ring_total);
            if (share < options.region_vote_share) {
                continue;
            }
            for (const int32_t index : component) {
                sorted_counts[static_cast<size_t>(island_label)] -= 1;
                sorted_counts[winner] += 1;
                labels[static_cast<size_t>(index)] =
                    static_cast<int16_t>(winner);
            }
        }
    }

    compact_clusters(sorted_centers, sorted_counts, labels);

    result.labels = std::move(labels);
    result.centers = std::move(sorted_centers);
    result.pixel_counts = std::move(sorted_counts);
    result.iterations = kmeans.iterations;
    result.inertia = kmeans.inertia;
    result.background_pixels = static_cast<uint64_t>(
        std::count(result.labels.begin(), result.labels.end(),
                   static_cast<int16_t>(-1)));
    return result;
}

}  // namespace pp
