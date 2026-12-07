#include "color/icc_profile.h"

#include "core/error.h"

#include <lcms2.h>

#include <fstream>
#include <limits>
#include <mutex>
#include <string>
#include <utility>

namespace pp {
namespace {

thread_local std::string g_lcms_error;

constexpr uint64_t kMaxProfileBytes = 64ULL * 1024ULL * 1024ULL;

void lcms_error_handler(cmsContext /*context*/, cmsUInt32Number /*code*/,
                        const char* text) {
    if (text != nullptr) {
        g_lcms_error = text;
    }
}

void ensure_error_handler() {
    static std::once_flag once;
    std::call_once(once, []() { cmsSetLogErrorHandler(lcms_error_handler); });
}

}  // namespace

std::string last_lcms_error() {
    return g_lcms_error;
}

IccProfile::~IccProfile() {
    if (handle_ != nullptr) {
        cmsCloseProfile(handle_);
        handle_ = nullptr;
    }
}

IccProfile::IccProfile(IccProfile&& other) noexcept
    : handle_(std::exchange(other.handle_, nullptr)),
      storage_(std::move(other.storage_)) {}

IccProfile& IccProfile::operator=(IccProfile&& other) noexcept {
    if (this != &other) {
        if (handle_ != nullptr) {
            cmsCloseProfile(handle_);
        }
        handle_ = std::exchange(other.handle_, nullptr);
        storage_ = std::move(other.storage_);
    }
    return *this;
}

IccProfile IccProfile::from_file(const std::filesystem::path& path) {
    std::error_code error;
    const uint64_t size = std::filesystem::file_size(path, error);
    if (error) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "cannot read ICC profile size: " + error.message());
    }
    if (size == 0 || size > kMaxProfileBytes) {
        throw CoreError(PP_ERR_LIMIT_EXCEEDED,
                        "ICC profile size is out of range");
    }

    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw CoreError(PP_ERR_INVALID_ARG, "cannot open ICC profile");
    }

    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    stream.read(reinterpret_cast<char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
    if (!stream) {
        throw CoreError(PP_ERR_INVALID_ARG, "short read while loading ICC profile");
    }

    return from_memory(bytes.data(), bytes.size());
}

IccProfile IccProfile::from_memory(const void* data, size_t size) {
    if (data == nullptr || size < 128 || size > kMaxProfileBytes) {
        throw CoreError(PP_ERR_INVALID_ARG,
                        "ICC profile memory block is empty or out of range");
    }

    ensure_error_handler();
    g_lcms_error.clear();

    std::vector<uint8_t> storage(static_cast<const uint8_t*>(data),
                                 static_cast<const uint8_t*>(data) + size);
    cmsHPROFILE handle =
        cmsOpenProfileFromMemTHR(nullptr, storage.data(),
                                 static_cast<cmsUInt32Number>(storage.size()));
    if (handle == nullptr) {
        std::string message = "invalid ICC profile bytes";
        if (!g_lcms_error.empty()) {
            message += " (";
            message += g_lcms_error;
            message += ')';
        }
        throw CoreError(PP_ERR_INVALID_ARG, message);
    }

    IccProfile profile(handle);
    profile.storage_ = std::move(storage);
    return profile;
}

IccProfile IccProfile::srgb() {
    ensure_error_handler();
    cmsHPROFILE handle = cmsCreate_sRGBProfileTHR(nullptr);
    if (handle == nullptr) {
        throw CoreError(PP_ERR_INTERNAL, "lcms2 could not create the sRGB profile");
    }
    return IccProfile(handle);
}

IccProfile IccProfile::lab_d50() {
    ensure_error_handler();
    cmsHPROFILE handle = cmsCreateLab4ProfileTHR(nullptr, nullptr);
    if (handle == nullptr) {
        throw CoreError(PP_ERR_INTERNAL, "lcms2 could not create the Lab profile");
    }
    return IccProfile(handle);
}

IccProfile IccProfile::linear_srgb() {
    ensure_error_handler();

    const cmsCIExyY white = {0.3127, 0.3290, 1.0};  // D65
    const cmsCIExyYTRIPLE primaries = {
        {0.6400, 0.3300, 1.0},  // red
        {0.3000, 0.6000, 1.0},  // green
        {0.1500, 0.0600, 1.0},  // blue
    };

    cmsToneCurve* curves[3] = {
        cmsBuildGamma(nullptr, 1.0),
        cmsBuildGamma(nullptr, 1.0),
        cmsBuildGamma(nullptr, 1.0),
    };
    if (curves[0] == nullptr || curves[1] == nullptr || curves[2] == nullptr) {
        for (cmsToneCurve* curve : curves) {
            if (curve != nullptr) {
                cmsFreeToneCurve(curve);
            }
        }
        throw CoreError(PP_ERR_INTERNAL,
                        "lcms2 could not build the linear sRGB curves");
    }

    cmsHPROFILE handle =
        cmsCreateRGBProfileTHR(nullptr, &white, &primaries, curves);
    for (cmsToneCurve* curve : curves) {
        cmsFreeToneCurve(curve);
    }
    if (handle == nullptr) {
        throw CoreError(PP_ERR_INTERNAL,
                        "lcms2 could not create the linear sRGB profile");
    }
    return IccProfile(handle);
}

std::string IccProfile::description() const {
    if (handle_ == nullptr) {
        return {};
    }
    char buffer[256] = {};
    cmsGetProfileInfoASCII(handle_, cmsInfoDescription, "en", "US", buffer,
                           static_cast<cmsUInt32Number>(sizeof(buffer)));
    return std::string(buffer);
}

uint32_t IccProfile::color_space() const noexcept {
    return handle_ == nullptr ? 0U
                              : static_cast<uint32_t>(cmsGetColorSpace(handle_));
}

bool IccProfile::is_rgb() const noexcept {
    return handle_ != nullptr && cmsGetColorSpace(handle_) == cmsSigRgbData;
}

bool IccProfile::is_cmyk() const noexcept {
    return handle_ != nullptr && cmsGetColorSpace(handle_) == cmsSigCmykData;
}

bool IccProfile::is_lab() const noexcept {
    return handle_ != nullptr && cmsGetColorSpace(handle_) == cmsSigLabData;
}

}  // namespace pp
