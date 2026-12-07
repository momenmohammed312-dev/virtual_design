#pragma once

#include "print/print_geometry.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace pp {

/** Film polarity: positive blocks UV in ink areas, negative is inverted. */
enum class FilmPolarity : uint32_t {
    positive = 0,
    negative = 1,
};

/**
 * One plate inside one PDF document.
 *
 * `ink_mask` is full-resolution canonical Ink=255 / Empty=0. The mask is drawn
 * into `placement` (millimetres, page origin top-left), so the caller normally
 * uses PrintGeometry::fit_centered. Metadata strings must be printable ASCII in
 * M1: libharu's built-in fonts cannot shape Arabic. The UI shows localized
 * labels; the film header uses the stable job id and ink code.
 */
struct FilmPlate {
    RectMm placement;
    FilmPolarity polarity = FilmPolarity::positive;

    std::string job_id;
    std::string ink_label;
    uint32_t plate_index = 1;
    uint32_t plate_count = 1;
    double lpi = 0.0;
    double angle_deg = 0.0;

    std::span<const uint8_t> ink_mask;
    uint32_t mask_width = 0;
    uint32_t mask_height = 0;
};

struct PdfDocumentSpec {
    PrintSpec print;
};

/** Writes one film PDF whose pages share a single page geometry. */
class IPdfWriter {
public:
    virtual ~IPdfWriter() = default;

    virtual void write(const std::filesystem::path& output_path,
                       const PdfDocumentSpec& spec,
                       std::span<const FilmPlate> plates) = 0;
};

}  // namespace pp
