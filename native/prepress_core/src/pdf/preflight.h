#pragma once

#include "pdf/pdf_writer.h"

#include <string>
#include <vector>

namespace pp {

enum class PreflightSeverity : uint32_t {
    warning = 0,
    error = 1,
};

struct PreflightIssue {
    PreflightSeverity severity = PreflightSeverity::warning;
    std::string code;
    std::string message;
};

struct PreflightReport {
    std::vector<PreflightIssue> issues;

    [[nodiscard]] bool has_errors() const noexcept;
    [[nodiscard]] bool ok() const noexcept { return !has_errors(); }
};

/**
 * Read-only checks run before a film is written.
 *
 * Errors block export (wrong mask size, empty plate, invalid placement, bad
 * plate index). Warnings allow export (low DPI/LPI ratio, aspect distortion,
 * missing labels, non-ASCII metadata replaced in the header).
 */
class PreflightValidator {
public:
    static PreflightReport validate(const PrintSpec& print,
                                    const FilmPlate& plate);
};

}  // namespace pp
