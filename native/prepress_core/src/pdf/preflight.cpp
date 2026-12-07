#include "pdf/preflight.h"

#include "core/error.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace pp {
namespace {

bool is_printable_ascii(const std::string& value) {
    for (const unsigned char character : value) {
        if (character < 0x20U || character > 0x7EU) {
            return false;
        }
    }
    return true;
}

void add_issue(PreflightReport& report, PreflightSeverity severity,
               std::string code, std::string message) {
    report.issues.push_back(
        PreflightIssue{severity, std::move(code), std::move(message)});
}

bool is_finite(double value) {
    return std::isfinite(value);
}

}  // namespace

bool PreflightReport::has_errors() const noexcept {
    for (const PreflightIssue& issue : issues) {
        if (issue.severity == PreflightSeverity::error) {
            return true;
        }
    }
    return false;
}

PreflightReport PreflightValidator::validate(const PrintSpec& print,
                                              const FilmPlate& plate) {
    PreflightReport report;

    PageGeometry page;
    try {
        page = PrintGeometry::build(print);
    } catch (const CoreError& error) {
        add_issue(report, PreflightSeverity::error, "PAGE_GEOMETRY",
                  error.what());
        return report;
    }

    if (plate.plate_count == 0) {
        add_issue(report, PreflightSeverity::error, "PLATE_INDEX",
                  "plate_count must be at least 1");
    } else if (plate.plate_index == 0 ||
               plate.plate_index > plate.plate_count) {
        add_issue(report, PreflightSeverity::error, "PLATE_INDEX",
                  "plate_index must be between 1 and plate_count");
    }

    if (!is_printable_ascii(plate.job_id) ||
        !is_printable_ascii(plate.ink_label)) {
        add_issue(report, PreflightSeverity::warning, "METADATA_ASCII",
                  "non-ASCII metadata is replaced with '?' in the film header "
                  "(M1 built-in fonts cannot shape Arabic)");
    }
    if (plate.job_id.empty()) {
        add_issue(report, PreflightSeverity::warning, "JOB_ID_EMPTY",
                  "job_id is empty");
    }
    if (plate.ink_label.empty()) {
        add_issue(report, PreflightSeverity::warning, "INK_LABEL_EMPTY",
                  "ink_label is empty");
    }

    if (!is_finite(plate.lpi) || plate.lpi < 0.0) {
        add_issue(report, PreflightSeverity::error, "LPI",
                  "lpi must be finite and non-negative");
    } else if (plate.lpi > 0.0 &&
               static_cast<double>(print.dpi) / plate.lpi < 8.0) {
        add_issue(report, PreflightSeverity::warning, "DPI_LPI_LOW",
                  "dpi / lpi is below 8; halftone dots may be unreliable");
    }

    if (!is_finite(plate.angle_deg)) {
        add_issue(report, PreflightSeverity::error, "ANGLE",
                  "angle_deg must be finite");
    } else if (plate.lpi > 0.0 &&
               (plate.angle_deg < 0.0 || plate.angle_deg >= 360.0)) {
        add_issue(report, PreflightSeverity::warning, "ANGLE_RANGE",
                  "angle_deg is outside [0, 360)");
    }

    if (plate.mask_width == 0 || plate.mask_height == 0) {
        add_issue(report, PreflightSeverity::error, "MASK_SIZE",
                  "mask dimensions must be non-zero");
    } else {
        const uint64_t expected =
            static_cast<uint64_t>(plate.mask_width) * plate.mask_height;
        if (expected > 0xFFFFFFFFULL ||
            plate.ink_mask.size() != static_cast<size_t>(expected)) {
            add_issue(report, PreflightSeverity::error, "MASK_SIZE",
                      "ink_mask size does not match mask_width * mask_height");
        } else {
            uint64_t ink_pixels = 0;
            bool values_ok = true;
            for (const uint8_t value : plate.ink_mask) {
                if (value == 255) {
                    ++ink_pixels;
                } else if (value != 0) {
                    values_ok = false;
                    break;
                }
            }
            if (!values_ok) {
                add_issue(report, PreflightSeverity::error, "MASK_VALUE",
                          "ink_mask values must be 0 or 255");
            } else if (ink_pixels == 0) {
                add_issue(report, PreflightSeverity::error, "EMPTY_PLATE",
                          "the plate contains no ink pixels");
            }
        }
    }

    const RectMm& placement = plate.placement;
    if (!is_finite(placement.x_mm) || !is_finite(placement.y_mm) ||
        !is_finite(placement.width_mm) || !is_finite(placement.height_mm) ||
        placement.width_mm <= 0.0 || placement.height_mm <= 0.0) {
        add_issue(report, PreflightSeverity::error, "PLACEMENT",
                  "placement must be finite with a positive size");
    } else if (placement.x_mm < 0.0 || placement.y_mm < 0.0 ||
               placement.x_mm + placement.width_mm > page.width_mm ||
               placement.y_mm + placement.height_mm > page.height_mm) {
        add_issue(report, PreflightSeverity::error, "PLACEMENT",
                  "placement falls outside the film page");
    } else if (plate.mask_width > 0 && plate.mask_height > 0) {
        const double mask_aspect = static_cast<double>(plate.mask_width) /
                                   static_cast<double>(plate.mask_height);
        const double placement_aspect =
            placement.width_mm / placement.height_mm;
        const double relative = std::abs(mask_aspect - placement_aspect) /
                                std::max(mask_aspect, placement_aspect);
        if (relative > 0.005) {
            add_issue(report, PreflightSeverity::warning,
                      "ASPECT_DISTORTION",
                      "mask aspect differs from the placement by more than "
                      "0.5%");
        }
    }

    return report;
}

}  // namespace pp
