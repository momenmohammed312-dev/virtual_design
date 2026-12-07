#pragma once

#include "mask/delta_mask_layer.h"

#include <cstdint>
#include <span>
#include <vector>

namespace pp {

/** Brush mode values are stable: 0 = paint (Ink=255), 1 = erase (0). */
enum class BrushMode : int32_t {
    paint = 0,
    erase = 1,
};

/**
 * Rasterises brush strokes into a delta mask layer.
 *
 * Points are (x, y) pixel pairs. A single pair paints a dot; each following
 * pair extends the stroke as a capsule. Only tiles touched by the stroke are
 * copied, modified, and stored; nothing else is allocated.
 */
class BrushEngine {
public:
    static std::vector<TileChange> apply_stroke(
        DeltaMaskLayer& layer, std::span<const float> xy_points, float radius,
        BrushMode mode);
};

}  // namespace pp
