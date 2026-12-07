#include "separation/kmeans.h"

#include "core/error.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace pp {
namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();

/**
 * SplitMix64. The constants are part of the algorithm, so the stream is
 * specified by this code and identical across compilers and platforms.
 */
class SplitMix64 {
public:
    explicit SplitMix64(uint64_t seed) noexcept : state_(seed) {}

    [[nodiscard]] uint64_t next_u64() noexcept {
        state_ += 0x9E3779B97F4A7C15ULL;
        uint64_t value = state_;
        value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
        value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
        return value ^ (value >> 31);
    }

    /** Uniform double in [0, 1) with 53 bits of precision. */
    [[nodiscard]] double next_double() noexcept {
        return static_cast<double>(next_u64() >> 11) *
               (1.0 / 9007199254740992.0);
    }

    [[nodiscard]] uint64_t next_bounded(uint64_t bound) noexcept {
        return bound == 0 ? 0 : next_u64() % bound;
    }

private:
    uint64_t state_;
};

[[nodiscard]] double squared_distance(const LabColor& first,
                                      const LabColor& second) noexcept {
    const double dl = first.l - second.l;
    const double da = first.a - second.a;
    const double db = first.b - second.b;
    return dl * dl + da * da + db * db;
}

[[nodiscard]] size_t nearest_center(const LabColor& sample,
                                    const std::vector<LabColor>& centers,
                                    double& out_distance) noexcept {
    size_t best = 0;
    double best_distance = kInfinity;
    for (size_t i = 0; i < centers.size(); ++i) {
        const double distance = squared_distance(sample, centers[i]);
        if (distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    out_distance = best_distance;
    return best;
}

std::vector<LabColor> initialize_kmeans_plus_plus(
    std::span<const LabColor> samples, size_t k, SplitMix64& rng) {
    std::vector<LabColor> centers;
    centers.reserve(k);
    centers.push_back(samples[rng.next_bounded(samples.size())]);

    std::vector<double> distances(samples.size(), kInfinity);

    while (centers.size() < k) {
        const LabColor& latest = centers.back();
        double total = 0.0;
        for (size_t i = 0; i < samples.size(); ++i) {
            const double distance = squared_distance(samples[i], latest);
            distances[i] = std::min(distances[i], distance);
            total += distances[i];
        }

        size_t chosen = rng.next_bounded(samples.size());
        if (total > 0.0) {
            const double target = rng.next_double() * total;
            double cumulative = 0.0;
            for (size_t i = 0; i < distances.size(); ++i) {
                cumulative += distances[i];
                if (cumulative > target) {
                    chosen = i;
                    break;
                }
            }
        }
        centers.push_back(samples[chosen]);
    }

    return centers;
}

}  // namespace

KMeansResult kmeans_plus_plus(std::span<const LabColor> samples, uint32_t k,
                              const KMeansOptions& options) {
    if (samples.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "kmeans_plus_plus: sample set is empty");
    }
    if (k == 0) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "kmeans_plus_plus: k must be greater than zero");
    }

    const size_t cluster_count =
        std::min<size_t>(k, samples.size());
    SplitMix64 rng(options.seed);

    std::vector<LabColor> centers =
        initialize_kmeans_plus_plus(samples, cluster_count, rng);

    std::vector<size_t> assignment(samples.size(), 0);
    std::vector<double> point_distance(samples.size(), 0.0);
    std::vector<LabColor> sums(cluster_count);
    std::vector<uint64_t> counts(cluster_count, 0);

    uint32_t iteration = 0;
    for (; iteration < options.max_iterations; ++iteration) {
        std::fill(sums.begin(), sums.end(), LabColor{});
        std::fill(counts.begin(), counts.end(), 0);

        for (size_t i = 0; i < samples.size(); ++i) {
            double distance = 0.0;
            const size_t label = nearest_center(samples[i], centers, distance);
            assignment[i] = label;
            point_distance[i] = distance;

            sums[label].l += samples[i].l;
            sums[label].a += samples[i].a;
            sums[label].b += samples[i].b;
            counts[label] += 1;
        }

        // Reseed empty clusters to the farthest sample before averaging.
        bool reseeded = false;
        for (size_t cluster = 0; cluster < cluster_count; ++cluster) {
            if (counts[cluster] != 0) {
                continue;
            }
            size_t farthest = 0;
            double farthest_distance = -1.0;
            for (size_t i = 0; i < samples.size(); ++i) {
                if (point_distance[i] > farthest_distance) {
                    farthest_distance = point_distance[i];
                    farthest = i;
                }
            }
            centers[cluster] = samples[farthest];
            counts[cluster] = 1;
            sums[cluster] = samples[farthest];
            reseeded = true;
        }

        double largest_shift = 0.0;
        for (size_t cluster = 0; cluster < cluster_count; ++cluster) {
            if (counts[cluster] == 0) {
                continue;
            }
            const double inverse = 1.0 / static_cast<double>(counts[cluster]);
            const LabColor updated{sums[cluster].l * inverse,
                                   sums[cluster].a * inverse,
                                   sums[cluster].b * inverse};
            largest_shift =
                std::max(largest_shift, squared_distance(updated, centers[cluster]));
            centers[cluster] = updated;
        }

        if (reseeded) {
            continue;
        }
        if (largest_shift <= options.epsilon * options.epsilon) {
            ++iteration;
            break;
        }
    }

    KMeansResult result;
    result.centers = std::move(centers);
    result.counts.assign(cluster_count, 0);
    result.iterations = std::min(iteration, options.max_iterations);

    for (size_t i = 0; i < samples.size(); ++i) {
        double distance = 0.0;
        const size_t label = nearest_center(samples[i], result.centers, distance);
        result.counts[label] += 1;
        result.inertia += distance;
    }

    return result;
}

}  // namespace pp
