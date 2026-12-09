#pragma once

#include <cstdint>
#include <span>

namespace pp {

/** Fixed threshold or Gaussian-adaptive threshold. */
enum class ThresholdMode : uint32_t {
    fixed = 0,
    adaptive_gaussian = 1,
};

/**
 * Threshold options for RasterOps::threshold.
 *
 * The input is 8-bit grayscale; the output is a canonical binary mask where
 * Ink=255. By default ink is the dark side of the threshold
 * (`gray <= value` for fixed, `gray <= local_mean - c` for adaptive), which is
 * the positive-film convention. Set `invert` for bright ink.
 */
struct ThresholdOptions {
    ThresholdMode mode = ThresholdMode::fixed;
    uint8_t value = 128;      /**< Fixed threshold, 0..255. */
    uint32_t block_size = 31; /**< Adaptive window: odd, 3..255. */
    double c = 5.0;           /**< Adaptive constant; must be finite. */
    bool invert = false;      /**< true = ink is the bright side. */
};

/** Morphological primitive. */
enum class MorphOp : uint32_t {
    erode = 0,
    dilate = 1,
    opening = 2,
    closing = 3,
};

/** Structuring-element shape. */
enum class MorphKernel : uint32_t {
    rect = 0,
    ellipse = 1,
    cross = 2,
};

/** Morphology options for RasterOps::morph. */
struct MorphOptions {
    MorphOp op = MorphOp::opening;
    MorphKernel kernel = MorphKernel::ellipse;
    uint32_t kernel_size = 3; /**< Odd, 3..101. */
    uint32_t iterations = 1;  /**< 1..16. */
};

/**
 * Deterministic raster operations on canonical binary masks (Ink=255).
 *
 * Every function validates its inputs and throws CoreError(PP_ERR_INVALID_ARG)
 * on bad dimensions, spans, non-binary masks, or out-of-range options. All
 * concurrency is left to the caller; these functions do not spawn threads.
 */
class RasterOps {
public:
    /**
     * Thresholds 8-bit grayscale into a binary ink mask.
     *
     * `grayscale` and `out_ink` may overlap (in-place is allowed). The output
     * contains only 0 or 255.
     */
    static void threshold(std::span<const uint8_t> grayscale, uint32_t width,
                          uint32_t height, const ThresholdOptions& options,
                          std::span<uint8_t> out_ink);

    /**
     * Removes connected ink components whose area is below `min_area_px`.
     *
     * Uses 8-connected components and never fills holes. The mask is edited in
     * place; returns the number of removed components. `min_area_px` must be
     * at least 1 (1 is a no-op because every component has area >= 1).
     */
    static uint32_t despeckle(std::span<uint8_t> ink_mask, uint32_t width,
                              uint32_t height, uint32_t min_area_px);

    /**
     * Applies erode/dilate/opening/closing to a binary mask.
     *
     * Borders are handled as ink for erosion (no shrinking at the page edge)
     * and as empty for dilation (no growing outside the page). `ink_mask` and
     * `out_ink` may overlap.
     */
    static void morph(std::span<const uint8_t> ink_mask, uint32_t width,
                      uint32_t height, const MorphOptions& options,
                      std::span<uint8_t> out_ink);
};

}  // namespace pp
