#include "pdf/libharu_writer.h"

#include "core/error.h"
#include "pdf/film_bitmap.h"
#include "pdf/preflight.h"

#include <hpdf.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace pp {
namespace {

struct HaruErrorState {
    HPDF_STATUS first = 0;
    HPDF_STATUS detail = 0;
};

void HPDF_STDCALL haru_error_handler(HPDF_STATUS error_no,
                                     HPDF_STATUS detail_no,
                                     void* user_data) {
    auto* state = static_cast<HaruErrorState*>(user_data);
    if (state != nullptr && state->first == 0) {
        state->first = error_no;
        state->detail = detail_no;
    }
}

class HaruDocument {
public:
    explicit HaruDocument(HaruErrorState* state)
        : doc_(HPDF_New(&haru_error_handler, state)) {}

    ~HaruDocument() {
        if (doc_ != nullptr) {
            HPDF_Free(doc_);
        }
    }

    HaruDocument(const HaruDocument&) = delete;
    HaruDocument& operator=(const HaruDocument&) = delete;

    [[nodiscard]] HPDF_Doc get() const noexcept { return doc_; }
    [[nodiscard]] bool valid() const noexcept { return doc_ != nullptr; }

private:
    HPDF_Doc doc_ = nullptr;
};

[[noreturn]] void throw_haru(const HaruErrorState& state, const char* step,
                             HPDF_STATUS fallback = 0) {
    const HPDF_STATUS code = state.first != 0 ? state.first : fallback;
    const HPDF_STATUS detail = state.first != 0 ? state.detail : 0;
    char message[192];
    std::snprintf(message, sizeof(message),
                  "LibHaruWriter: %s failed (code 0x%08lX, detail %lu)", step,
                  static_cast<unsigned long>(code),
                  static_cast<unsigned long>(detail));
    throw CoreError(PP_ERR_INTERNAL, message);
}

/**
 * libharu's error handler only records the first error so a failure never
 * unwinds through its C frames. Every call is therefore checked explicitly and
 * aborts the export immediately; continuing after an error is what corrupts the
 * save path.
 */
void ensure_ok(HPDF_STATUS status, const HaruErrorState& state,
               const char* step) {
    if (status != HPDF_OK) {
        throw_haru(state, step, status);
    }
}

[[nodiscard]] double to_pdf_y(double y_mm, double page_height_pt) {
    return page_height_pt - y_mm * kPtPerInch / kMmPerInch;
}

std::string ascii_for_header(const std::string& value) {
    std::string result = value;
    for (char& character : result) {
        const unsigned char code = static_cast<unsigned char>(character);
        if (code < 0x20U || code > 0x7EU) {
            character = '?';
        }
    }
    return result;
}

std::string format_label(const FilmPlate& plate) {
    std::string label = "Job " + ascii_for_header(plate.job_id) + " | Plate " +
                        std::to_string(plate.plate_index) + "/" +
                        std::to_string(plate.plate_count) + " | Ink " +
                        ascii_for_header(plate.ink_label);
    char buffer[64];
    if (plate.lpi > 0.0) {
        std::snprintf(buffer, sizeof(buffer), " | LPI %.1f", plate.lpi);
        label += buffer;
    }
    if (plate.angle_deg != 0.0) {
        std::snprintf(buffer, sizeof(buffer), " | Angle %.1f deg",
                      plate.angle_deg);
        label += buffer;
    }
    return label;
}

void draw_registration_marks(HPDF_Page page, const PrintSpec& print,
                             const PageGeometry& geometry,
                             double page_height_pt,
                             const HaruErrorState& state) {
    if (geometry.marks.empty()) {
        return;
    }

    ensure_ok(HPDF_Page_SetGrayStroke(page, 0.0F), state, "mark stroke");
    ensure_ok(HPDF_Page_SetLineWidth(
                  page, static_cast<HPDF_REAL>(
                            PrintGeometry::mm_to_pt(print.mark_line_width_mm))),
              state, "mark line width");
    ensure_ok(HPDF_Page_SetLineCap(page, HPDF_ROUND_END), state,
              "mark line cap");

    for (const MarkSegment& segment : geometry.marks.segments) {
        ensure_ok(
            HPDF_Page_MoveTo(
                page, static_cast<HPDF_REAL>(
                          PrintGeometry::mm_to_pt(segment.x0_mm)),
                static_cast<HPDF_REAL>(
                    to_pdf_y(segment.y0_mm, page_height_pt))),
            state, "mark move");
        ensure_ok(
            HPDF_Page_LineTo(
                page, static_cast<HPDF_REAL>(
                          PrintGeometry::mm_to_pt(segment.x1_mm)),
                static_cast<HPDF_REAL>(
                    to_pdf_y(segment.y1_mm, page_height_pt))),
            state, "mark line");
        ensure_ok(HPDF_Page_Stroke(page), state, "mark stroke path");
    }

    for (const MarkRing& ring : geometry.marks.rings) {
        ensure_ok(
            HPDF_Page_Circle(
                page,
                static_cast<HPDF_REAL>(
                    PrintGeometry::mm_to_pt(ring.center_x_mm)),
                static_cast<HPDF_REAL>(
                    to_pdf_y(ring.center_y_mm, page_height_pt)),
                static_cast<HPDF_REAL>(
                    PrintGeometry::mm_to_pt(ring.radius_mm))),
            state, "mark circle");
        ensure_ok(HPDF_Page_Stroke(page), state, "mark ring stroke");
    }
}

void draw_header_text(HPDF_Doc doc, HPDF_Page page, const FilmPlate& plate,
                      const PrintSpec& print, double page_height_pt,
                      const HaruErrorState& state) {
    if (print.margin_mm < 4.0) {
        return;
    }
    HPDF_Font font = HPDF_GetFont(doc, "Helvetica", nullptr);
    if (font == nullptr) {
        throw_haru(state, "HPDF_GetFont");
    }
    const std::string label = format_label(plate);

    ensure_ok(HPDF_Page_SetGrayFill(page, 0.0F), state, "header fill");
    ensure_ok(HPDF_Page_BeginText(page), state, "header begin text");
    ensure_ok(HPDF_Page_SetFontAndSize(page, font, 6.5F), state,
              "header font");
    ensure_ok(
        HPDF_Page_TextOut(
            page,
            static_cast<HPDF_REAL>(PrintGeometry::mm_to_pt(print.margin_mm)),
            static_cast<HPDF_REAL>(to_pdf_y(3.0, page_height_pt)),
            label.c_str()),
        state, "header text");
    ensure_ok(HPDF_Page_EndText(page), state, "header end text");
}

}  // namespace

void LibHaruWriter::write(const std::filesystem::path& output_path,
                          const PdfDocumentSpec& spec,
                          std::span<const FilmPlate> plates) {
    if (output_path.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "LibHaruWriter: output path is empty");
    }
    if (plates.empty()) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "LibHaruWriter: at least one plate is required");
    }

    const PageGeometry page = PrintGeometry::build(spec.print);
    for (const FilmPlate& plate : plates) {
        const PreflightReport report =
            PreflightValidator::validate(spec.print, plate);
        if (report.has_errors()) {
            for (const PreflightIssue& issue : report.issues) {
                if (issue.severity == PreflightSeverity::error) {
                    throw CoreError(PP_ERR_INVALID_ARG,
                                    "LibHaruWriter preflight [" + issue.code +
                                        "]: " + issue.message);
                }
            }
        }
    }

    // libharu CCITT-encodes each buffer during the call, so packing all plates
    // up front is for clarity and to fail before the document is touched.
    std::vector<std::vector<uint8_t>> packed_plates;
    packed_plates.reserve(plates.size());
    for (const FilmPlate& plate : plates) {
        packed_plates.push_back(pack_film_bits(
            plate.ink_mask, plate.mask_width, plate.mask_height));
    }

    HaruErrorState error_state;
    HaruDocument document(&error_state);
    if (!document.valid()) {
        throw CoreError(PP_ERR_INTERNAL,
                        "LibHaruWriter: cannot create the PDF document");
    }
    HPDF_Doc doc = document.get();

    ensure_ok(HPDF_SetCompressionMode(doc, HPDF_COMP_ALL), error_state,
              "HPDF_SetCompressionMode");
    ensure_ok(HPDF_SetInfoAttr(doc, HPDF_INFO_CREATOR, "Virtual Design"),
              error_state, "HPDF_SetInfoAttr creator");
    ensure_ok(HPDF_SetInfoAttr(doc, HPDF_INFO_TITLE, "Virtual Design Film"),
              error_state, "HPDF_SetInfoAttr title");

    for (size_t index = 0; index < plates.size(); ++index) {
        const FilmPlate& plate = plates[index];
        HPDF_Page pdf_page = HPDF_AddPage(doc);
        if (pdf_page == nullptr) {
            throw_haru(error_state, "HPDF_AddPage");
        }
        ensure_ok(HPDF_Page_SetWidth(
                      pdf_page, static_cast<HPDF_REAL>(page.width_pt)),
                  error_state, "HPDF_Page_SetWidth");
        ensure_ok(HPDF_Page_SetHeight(
                      pdf_page, static_cast<HPDF_REAL>(page.height_pt)),
                  error_state, "HPDF_Page_SetHeight");

        draw_registration_marks(pdf_page, spec.print, page, page.height_pt,
                                error_state);

        const std::vector<uint8_t>& packed = packed_plates[index];
        const uint32_t stride = film_bitmap_stride(plate.mask_width);
        // Positive film: libharu encodes bit 1 as a black run, and
        // BlackIs1=false decodes black runs to sample 0. DeviceGray renders
        // sample 0 as black, so ink stays opaque and the film-side value is
        // Ink=0. Negative film flips the decode and clears the ink.
        const HPDF_BOOL black_is_one =
            plate.polarity == FilmPolarity::negative ? HPDF_TRUE : HPDF_FALSE;

        HPDF_Image image = HPDF_Image_LoadRaw1BitImageFromMem(
            doc, packed.data(), plate.mask_width, plate.mask_height, stride,
            black_is_one, HPDF_TRUE);
        if (image == nullptr) {
            throw_haru(error_state, "HPDF_Image_LoadRaw1BitImageFromMem");
        }

        const double x_pt = PrintGeometry::mm_to_pt(plate.placement.x_mm);
        const double y_pt = to_pdf_y(
            plate.placement.y_mm + plate.placement.height_mm, page.height_pt);
        ensure_ok(
            HPDF_Page_DrawImage(
                pdf_page, image, static_cast<HPDF_REAL>(x_pt),
                static_cast<HPDF_REAL>(y_pt),
                static_cast<HPDF_REAL>(
                    PrintGeometry::mm_to_pt(plate.placement.width_mm)),
                static_cast<HPDF_REAL>(
                    PrintGeometry::mm_to_pt(plate.placement.height_mm))),
            error_state, "HPDF_Page_DrawImage");

        draw_header_text(doc, pdf_page, plate, spec.print, page.height_pt,
                         error_state);
    }

    ensure_ok(HPDF_SaveToStream(doc), error_state, "HPDF_SaveToStream");
    const HPDF_UINT32 size = HPDF_GetStreamSize(doc);
    if (size == 0) {
        throw CoreError(PP_ERR_INTERNAL,
                        "LibHaruWriter: libharu produced an empty stream");
    }
    ensure_ok(HPDF_ResetStream(doc), error_state, "HPDF_ResetStream");

    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    HPDF_UINT32 read_size = size;
    if (HPDF_ReadFromStream(doc, buffer.data(), &read_size) != HPDF_OK ||
        read_size != size) {
        throw_haru(error_state, "HPDF_ReadFromStream");
    }

    std::ofstream output(output_path,
                         std::ios::binary | std::ios::trunc);
    if (!output) {
        throw CoreError(PP_ERR_INTERNAL,
                        "LibHaruWriter: cannot open the output file");
    }
    output.write(reinterpret_cast<const char*>(buffer.data()),
                 static_cast<std::streamsize>(buffer.size()));
    output.close();
    if (!output) {
        throw CoreError(PP_ERR_INTERNAL,
                        "LibHaruWriter: failed to write the output file");
    }

    if (error_state.first != 0) {
        throw_haru(error_state, "PDF generation");
    }
}

}  // namespace pp
