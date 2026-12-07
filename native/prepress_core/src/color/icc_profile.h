#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace pp {

/**
 * RAII owner of a Little CMS profile handle.
 *
 * Profiles opened from memory keep their own copy of the bytes because lcms2
 * reads lazily from the supplied block. Move-only: transforms must not outlive
 * the profile object they were created from unless they were fully baked.
 */
class IccProfile {
public:
    IccProfile() noexcept = default;
    ~IccProfile();

    IccProfile(IccProfile&& other) noexcept;
    IccProfile& operator=(IccProfile&& other) noexcept;

    IccProfile(const IccProfile&) = delete;
    IccProfile& operator=(const IccProfile&) = delete;

    /** Loads an ICC v2/v4 profile from disk (UTF-8/Unicode path safe). */
    static IccProfile from_file(const std::filesystem::path& path);

    /** Opens a profile from a memory block; the bytes are copied. */
    static IccProfile from_memory(const void* data, size_t size);

    /** Built-in sRGB (IEC 61966-2-1) profile, D65. */
    static IccProfile srgb();

    /** CIE Lab v4 profile with the D50 ICC reference white. */
    static IccProfile lab_d50();

    /** sRGB primaries with a linear transfer function (working space). */
    static IccProfile linear_srgb();

    [[nodiscard]] bool valid() const noexcept { return handle_ != nullptr; }

    /** Opaque `cmsHPROFILE` for the colour manager. */
    [[nodiscard]] void* handle() const noexcept { return handle_; }

    [[nodiscard]] std::string description() const;
    [[nodiscard]] uint32_t color_space() const noexcept;
    [[nodiscard]] bool is_rgb() const noexcept;
    [[nodiscard]] bool is_cmyk() const noexcept;
    [[nodiscard]] bool is_lab() const noexcept;

private:
    explicit IccProfile(void* handle) noexcept : handle_(handle) {}

    void* handle_ = nullptr;
    std::vector<uint8_t> storage_;
};

/** Last lcms2 diagnostic recorded on the calling thread. */
[[nodiscard]] std::string last_lcms_error();

}  // namespace pp
