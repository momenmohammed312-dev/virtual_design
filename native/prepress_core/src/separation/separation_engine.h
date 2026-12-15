#pragma once

#include "color/color_types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace pp {

/**
 * Deterministic colour separation options.
 *
 * Defaults mirror the v1 reference (K-Means in Lab, fixed seed 42, minimum
 * cluster coverage 0.1%) with the v2 fixes: CIEDE2000 merging, an explicit
 * white-ink policy, and fabric knockout.
 */
struct SeparationOptions {
    uint32_t max_colors = 6;
    uint32_t max_iterations = 50;
    double epsilon = 0.5;
    uint64_t seed = 42;

    /** Pixels near white are treated as substrate, not ink. */
    bool ignore_white = true;
    /**
     * Treat near-black pixels as substrate instead of near-white (light
     * design on a dark background). The near-black test mirrors the white
     * one at the opposite end of L*.
     */
    bool invert_substrate = false;
    /**
     * Corner-seeded background isolation: when > 0, pixels reachable from
     * the image border within this Lab distance of the corner colour are
     * substrate (background isolation), replacing the near-white test.
     */
    double bg_tolerance = 0.0;
    /**
     * Smart background knockout: edge-barrier flood (see
     * `smart_background_mask`) instead of the corner-colour tolerance.
     * Isolates an enclosed subject from any background texture, however
     * wide its colour range, as long as the subject outline is a sharp
     * edge. Takes precedence over `bg_tolerance` when both are set.
     */
    bool smart_bg_knockout = false;
    /** Adjacent-pixel Lab step above which a pixel pair is an edge wall. */
    double bg_edge_threshold = 12.0;

    /**
     * User selection keep-mask (1 = keep, 0 = outside selection), sized
     * `width * height`; empty means no selection. Pixels outside the
     * selection are substrate regardless of `ignore_white`.
     */
    std::vector<uint8_t> selection;
    /** Near-white test: L* >= white_lightness and chroma <= white_chroma. */
    double white_lightness = 93.0;
    double white_chroma = 6.0;

    /** Merge two centers when CIEDE2000 is below this threshold. */
    double merge_delta_e = 2.0;
    /** Drop clusters below this percentage of foreground pixels (v1: 0.1). */
    double min_coverage_percent = 0.1;

    /** Deterministic cap on the pixels used to fit the palette. */
    uint32_t max_samples = 262144;

    /** Pixels close to the fabric colour print no ink (shirt shows through). */
    bool knockout_fabric = false;
    LabColor fabric_color{};
    double knockout_delta_e = 6.0;

    /**
     * Island absorption after assignment (anti-leak): a small same-label
     * island (< `region_min_cell_px`) surrounded by a dominant neighbouring
     * island (< `region_min_cell_px`) surrounded by a dominant neighbouring
     * label (>= `region_vote_share` of its ring) is absorbed into it.
     * Islands touching the image border are never absorbed. Large regions
     * and split boundaries are untouched.
     */
    bool region_voting = true;
    double region_vote_share = 0.75;
    uint32_t region_min_cell_px = 50;
};

/**
 * Full-resolution separation result.
 *
 * `labels` is the source of truth: -1 means "no ink" (substrate, transparent,
 * or fabric knockout); 0..N-1 index `centers`, sorted from darkest to
 * lightest by L*. Plate masks are generated on demand so a 17 MP project with
 * 8 colours does not keep 139 MB of masks alive.
 */
struct SeparationResult {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<int16_t> labels;
    std::vector<LabColor> centers;
    std::vector<uint64_t> pixel_counts;
    uint64_t background_pixels = 0;
    uint32_t iterations = 0;
    double inertia = 0.0;

    [[nodiscard]] bool empty() const noexcept {
        return width == 0 || height == 0 || labels.empty();
    }

    [[nodiscard]] size_t index(uint32_t x, uint32_t y) const noexcept {
        return static_cast<size_t>(y) * width + x;
    }

    /** Returns `width * height` bytes with canonical Ink=255 / Empty=0. */
    [[nodiscard]] std::vector<uint8_t> plate_mask(size_t plate) const;

    /** Number of ink plates (background excluded). */
    [[nodiscard]] size_t plate_count() const noexcept { return centers.size(); }
};

/**
 * Deterministic K-Means++ separation in CIE Lab.
 *
 * `alpha` is optional (empty = fully opaque); non-zero means visible. The
 * source image is never modified. Throws CoreError on invalid inputs.
 */
class SeparationEngine {
public:
    /**
     * Edge-barrier background mask (1 = background/substrate).
     *
     * Pixels whose strongest adjacent Lab step exceeds [edge_threshold]
     * form walls (dilated by one pixel); a flood from the image border
     * through non-wall pixels marks the open background. Whatever stays
     * enclosed behind the walls — plus the first wall layer around it —
     * is the subject. Returns an empty mask when nothing is enclosed or
     * the subject would cover almost everything (leak guard).
     */
    static std::vector<uint8_t> smart_background_mask(
        const LabImage& lab, std::span<const uint8_t> alpha,
        double edge_threshold);

    static SeparationResult separate(
        const LabImage& lab, std::span<const uint8_t> alpha,
        const SeparationOptions& options = {});
};

}  // namespace pp
