#pragma once

#include "color/color_types.h"

namespace pp {

/**
 * CIEDE2000 colour difference (ΔE₀₀) with kL = kC = kH = 1.
 *
 * Implements the formula from Sharma, Wu, and Dalal (2005), including the
 * hue-average wrap-around and the rotation term. Both inputs are CIE Lab
 * relative to the same reference white.
 */
[[nodiscard]] double delta_e2000(const LabColor& first,
                                 const LabColor& second) noexcept;

}  // namespace pp
