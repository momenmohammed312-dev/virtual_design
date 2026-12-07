#pragma once

#include "pdf/pdf_writer.h"

namespace pp {

/** libharu implementation of IPdfWriter (zlib license). */
class LibHaruWriter final : public IPdfWriter {
public:
    void write(const std::filesystem::path& output_path,
               const PdfDocumentSpec& spec,
               std::span<const FilmPlate> plates) override;
};

}  // namespace pp
