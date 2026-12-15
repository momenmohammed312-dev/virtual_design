/*
 * prepress_cli — ABI selftest harness for PrepressCore.
 *
 * This executable exercises the C ABI contract, the lifecycle, and the W2
 * image import path. It links prepress_core (which statically links OpenCV in
 * the vcpkg build), but the harness itself only calls PP_* symbols.
 *
 * Usage:
 *   prepress_cli --selftest
 */

#include "prepress_c_api.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

struct ProgressState {
    int calls = 0;
    float last_progress = 0.0F;
    int32_t last_stage = -1;
};

void PP_CALL on_progress(uint64_t /*job_id*/, float progress, int32_t stage,
                         void* user_data) {
    auto* state = static_cast<ProgressState*>(user_data);
    if (state != nullptr) {
        ++state->calls;
        state->last_progress = progress;
        state->last_stage = stage;
    }
}

void check(bool condition, const char* label) {
    if (condition) {
        std::printf("[PASS] %s\n", label);
    } else {
        std::printf("[FAIL] %s\n", label);
        ++g_failures;
    }
}

void check_status(PPStatus actual, PPStatus expected, const char* label) {
    if (actual == expected) {
        std::printf("[PASS] %s\n", label);
    } else {
        std::printf("[FAIL] %s (expected %d, got %d, last_error='%s')\n",
                    label,
                    static_cast<int>(expected),
                    static_cast<int>(actual),
                    pp_last_error());
        ++g_failures;
    }
}

std::string read_file_text(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>());
}

bool write_bytes(const std::filesystem::path& path,
                 const std::vector<uint8_t>& bytes) {
    std::ofstream stream(path, std::ios::binary);
    if (!stream) {
        return false;
    }
    stream.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(stream);
}

// A 4x4 RGBA PNG: red, green, transparent, half-transparent blue, white.
constexpr uint8_t kTestPng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04,
    0x08, 0x06, 0x00, 0x00, 0x00, 0xA9, 0xF1, 0x9E, 0x7E, 0x00, 0x00, 0x00,
    0x01, 0x73, 0x52, 0x47, 0x42, 0x00, 0xAE, 0xCE, 0x1C, 0xE9, 0x00, 0x00,
    0x00, 0x04, 0x67, 0x41, 0x4D, 0x41, 0x00, 0x00, 0xB1, 0x8F, 0x0B, 0xFC,
    0x61, 0x05, 0x00, 0x00, 0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00,
    0x0E, 0xC3, 0x00, 0x00, 0x0E, 0xC3, 0x01, 0xC7, 0x6F, 0xA8, 0x64, 0x00,
    0x00, 0x00, 0x1B, 0x49, 0x44, 0x41, 0x54, 0x18, 0x57, 0x63, 0xF8, 0xCF,
    0x00, 0x44, 0x20, 0x08, 0x42, 0x0C, 0xFF, 0x1B, 0x18, 0xFE, 0xA3, 0x01,
    0x42, 0x02, 0xFF, 0xFF, 0x03, 0x00, 0x47, 0x6B, 0x36, 0x4B, 0x58, 0x87,
    0xEB, 0x75, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42,
    0x60, 0x82};

// A PNG header that claims 30000 px width; it must be rejected before decode.
constexpr uint8_t kOversizedPngHeader[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x75, 0x30, 0x00, 0x00, 0x00, 0x04,
    0x08, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};

// A minimal 4x4 24-bit BMP: white rows with a red top-left pixel (bottom-up).
constexpr uint8_t kTestBmp[] = {
    0x42, 0x4D, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00,
    0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x00,
    0x00, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// JPEG SOI + SOF0 claiming 30000x4; rejected before decode.
constexpr uint8_t kOversizedJpegHeader[] = {
    0xFF, 0xD8, 0xFF, 0xC0, 0x00, 0x11, 0x08, 0x00, 0x04, 0x75, 0x30, 0x03,
    0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xFF, 0xD9};

// Little-endian TIFF IFD claiming 30000x4; rejected before decode.
constexpr uint8_t kOversizedTiffHeader[] = {
    0x49, 0x49, 0x2A, 0x00, 0x08, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x01,
    0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x30, 0x75, 0x00, 0x00, 0x01, 0x01,
    0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00};

// BMP header claiming 30000x4; rejected before decode.
constexpr uint8_t kOversizedBmpHeader[] = {
    0x42, 0x4D, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00,
    0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x30, 0x75, 0x00, 0x00, 0x04, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

}  // namespace

int main(int argc, char** argv) {
    bool selftest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--selftest") == 0) {
            selftest = true;
        }
    }

    if (!selftest) {
        std::printf("prepress_cli %s (ABI v%u)\n",
                    pp_version_string(),
                    static_cast<unsigned>(pp_abi_version()));
        std::printf("usage: prepress_cli --selftest\n");
        return 2;
    }

    std::printf("PrepressCore selftest - DLL %s, ABI v%u\n",
                pp_version_string(),
                static_cast<unsigned>(pp_abi_version()));

    check(pp_abi_version() == PP_ABI_VERSION, "pp_abi_version matches header");
    check(pp_version_string() != nullptr && pp_version_string()[0] != '\0',
          "pp_version_string is non-empty");

    PPEngineHandle engine = nullptr;
    check_status(pp_engine_create(3, 1ull << 30, nullptr), PP_ERR_INVALID_ARG,
                 "pp_engine_create rejects null out pointer");
    check_status(pp_engine_create(0, 1ull << 30, &engine), PP_ERR_INVALID_ARG,
                 "pp_engine_create rejects max_threads == 0");
    check_status(pp_engine_create(3, 1024, &engine), PP_ERR_INVALID_ARG,
                 "pp_engine_create rejects a tiny RAM budget");
    check_status(pp_engine_create(3, 1ull << 30, &engine), PP_OK,
                 "pp_engine_create succeeds with 3 threads / 1 GiB");
    check(engine != nullptr, "engine handle is not null");
    check(pp_last_error() != nullptr && pp_last_error()[0] == '\0',
          "pp_last_error is cleared after success");

    PPProjectHandle project = nullptr;
    check_status(pp_project_create(nullptr, &project), PP_ERR_INVALID_ARG,
                 "pp_project_create rejects null engine");
    check_status(pp_project_create(engine, nullptr), PP_ERR_INVALID_ARG,
                 "pp_project_create rejects null out pointer");
    check_status(pp_project_create(engine, &project), PP_OK,
                 "pp_project_create succeeds");
    check(project != nullptr, "project handle is not null");

    PPImageInfo empty_info{};
    empty_info.struct_size = sizeof(PPImageInfo);
    empty_info.abi_version = PP_ABI_VERSION;
    check_status(pp_project_image_info(project, &empty_info),
                 PP_ERR_INVALID_ARG,
                 "pp_project_image_info rejects a project without an image");

    PPJobHandle job = nullptr;
    check_status(pp_project_import(nullptr, "x.png", nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG, "pp_project_import rejects null project");
    check_status(pp_project_import(project, nullptr, nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG, "pp_project_import rejects null path");
    check_status(pp_project_import(project, "x.png", nullptr, nullptr, nullptr),
                 PP_ERR_INVALID_ARG, "pp_project_import rejects null out_job");
    check_status(pp_project_import(project, "vd_missing_file.png", nullptr,
                                   nullptr, &job),
                 PP_ERR_DECODE_FAILED,
                 "pp_project_import rejects a missing file");

    const std::filesystem::path temp_dir =
        std::filesystem::temp_directory_path();
    const std::filesystem::path png_path = temp_dir / "vd_selftest_4x4.png";
    const std::filesystem::path bmp_path = temp_dir / "vd_selftest_4x4.bmp";
    const std::filesystem::path oversized_path =
        temp_dir / "vd_selftest_oversized.png";
    const std::filesystem::path oversized_jpeg_path =
        temp_dir / "vd_selftest_oversized.jpg";
    const std::filesystem::path oversized_tiff_path =
        temp_dir / "vd_selftest_oversized.tif";
    const std::filesystem::path oversized_bmp_path =
        temp_dir / "vd_selftest_oversized.bmp";

    const std::vector<uint8_t> png_bytes(std::begin(kTestPng),
                                         std::end(kTestPng));
    const std::vector<uint8_t> bmp_bytes(std::begin(kTestBmp),
                                         std::end(kTestBmp));
    const std::vector<uint8_t> oversized_bytes(std::begin(kOversizedPngHeader),
                                               std::end(kOversizedPngHeader));
    const std::vector<uint8_t> oversized_jpeg_bytes(
        std::begin(kOversizedJpegHeader), std::end(kOversizedJpegHeader));
    const std::vector<uint8_t> oversized_tiff_bytes(
        std::begin(kOversizedTiffHeader), std::end(kOversizedTiffHeader));
    const std::vector<uint8_t> oversized_bmp_bytes(
        std::begin(kOversizedBmpHeader), std::end(kOversizedBmpHeader));
    check(write_bytes(png_path, png_bytes), "write the W2 PNG fixture");
    check(write_bytes(bmp_path, bmp_bytes), "write the W2 BMP fixture");
    check(write_bytes(oversized_path, oversized_bytes),
          "write the oversized PNG fixture");
    check(write_bytes(oversized_jpeg_path, oversized_jpeg_bytes),
          "write the oversized JPEG fixture");
    check(write_bytes(oversized_tiff_path, oversized_tiff_bytes),
          "write the oversized TIFF fixture");
    check(write_bytes(oversized_bmp_path, oversized_bmp_bytes),
          "write the oversized BMP fixture");

    ProgressState progress;
    const std::string png_path_utf8 = png_path.string();
    check_status(pp_project_import(project, png_path_utf8.c_str(), on_progress,
                                   &progress, &job),
                 PP_OK, "pp_project_import decodes a 4x4 PNG");
    check(job != nullptr, "pp_project_import returns a job handle");
    check(progress.calls >= 3, "pp_project_import reports progress");
    check(progress.last_progress >= 0.99F, "progress reaches 100%");
    check(progress.last_stage == 2, "progress reports the done stage");
    check_status(pp_job_cancel(job), PP_OK, "pp_job_cancel succeeds on a job");

    PPImageInfo info{};
    info.struct_size = sizeof(PPImageInfo);
    info.abi_version = PP_ABI_VERSION;
    check_status(pp_project_image_info(project, &info), PP_OK,
                 "pp_project_image_info succeeds after import");
    check(info.width == 4 && info.height == 4, "image info reports 4x4");
    check(info.bit_depth == 8, "image info reports 8-bit depth");
    check(info.has_alpha == 1, "image info reports the alpha channel");
    check(info.pixel_bytes == 4u * 4u * 4u, "image info reports RGBA8 size");

    PPPixelBufferHandle proxy = nullptr;
    check_status(pp_project_get_proxy(project, &proxy), PP_OK,
                 "pp_project_get_proxy returns a buffer");
    check(proxy != nullptr, "proxy handle is not null");

    PPBufferView view{};
    view.struct_size = sizeof(PPBufferView);
    view.abi_version = PP_ABI_VERSION;
    check_status(pp_buffer_get_view(proxy, &view), PP_OK,
                 "pp_buffer_get_view succeeds");
    check(view.width == 4 && view.height == 4, "proxy view is 4x4");
    check(view.stride_bytes == 16, "proxy stride is 16 bytes");
    check(view.format == PP_PIXEL_FORMAT_RGBA8, "proxy is RGBA8");
    check(view.data != nullptr && view.data_size == 64, "proxy data is 64 bytes");
    check(view.data != nullptr && view.data[0] == 255 && view.data[1] == 0 &&
              view.data[2] == 0 && view.data[3] == 255,
          "proxy keeps straight red at pixel 0");
    check(view.data != nullptr && view.data[8] == 0 && view.data[11] == 0,
          "proxy resolves the transparent pixel to zero");

    pp_buffer_release(proxy);

    const std::string bmp_path_utf8 = bmp_path.string();
    check_status(pp_project_import(project, bmp_path_utf8.c_str(), nullptr,
                                   nullptr, &job),
                 PP_OK, "pp_project_import decodes a 4x4 BMP");
    PPImageInfo bmp_info{};
    bmp_info.struct_size = sizeof(PPImageInfo);
    bmp_info.abi_version = PP_ABI_VERSION;
    check_status(pp_project_image_info(project, &bmp_info), PP_OK,
                 "pp_project_image_info succeeds after BMP import");
    check(bmp_info.width == 4 && bmp_info.height == 4,
          "BMP image info reports 4x4");
    check(bmp_info.has_alpha == 0, "BMP image info reports no alpha");

    PPPixelBufferHandle bmp_proxy = nullptr;
    check_status(pp_project_get_proxy(project, &bmp_proxy), PP_OK,
                 "pp_project_get_proxy works for the BMP");
    PPBufferView bmp_view{};
    bmp_view.struct_size = sizeof(PPBufferView);
    bmp_view.abi_version = PP_ABI_VERSION;
    check_status(pp_buffer_get_view(bmp_proxy, &bmp_view), PP_OK,
                 "pp_buffer_get_view works for the BMP");
    check(bmp_view.data != nullptr && bmp_view.data[0] == 255 &&
              bmp_view.data[1] == 0 && bmp_view.data[2] == 0 &&
              bmp_view.data[3] == 255,
          "BMP proxy keeps straight red at pixel 0");
    pp_buffer_release(bmp_proxy);

    PPImageInfo bad_header{};
    bad_header.abi_version = PP_ABI_VERSION;
    check_status(pp_project_image_info(project, &bad_header),
                 PP_ERR_ABI_MISMATCH,
                 "pp_project_image_info rejects a stale struct_size");

    const std::string oversized_path_utf8 = oversized_path.string();
    check_status(pp_project_import(project, oversized_path_utf8.c_str(),
                                   nullptr, nullptr, &job),
                 PP_ERR_LIMIT_EXCEEDED,
                 "pp_project_import rejects an oversized PNG before decode");

    const std::string oversized_jpeg_path_utf8 = oversized_jpeg_path.string();
    check_status(pp_project_import(project, oversized_jpeg_path_utf8.c_str(),
                                   nullptr, nullptr, &job),
                 PP_ERR_LIMIT_EXCEEDED,
                 "pp_project_import rejects an oversized JPEG before decode");

    const std::string oversized_tiff_path_utf8 = oversized_tiff_path.string();
    check_status(pp_project_import(project, oversized_tiff_path_utf8.c_str(),
                                   nullptr, nullptr, &job),
                 PP_ERR_LIMIT_EXCEEDED,
                 "pp_project_import rejects an oversized TIFF before decode");

    const std::string oversized_bmp_path_utf8 = oversized_bmp_path.string();
    check_status(pp_project_import(project, oversized_bmp_path_utf8.c_str(),
                                   nullptr, nullptr, &job),
                 PP_ERR_LIMIT_EXCEEDED,
                 "pp_project_import rejects an oversized BMP before decode");

    PPProjectHandle empty_project = nullptr;
    check_status(pp_project_create(engine, &empty_project), PP_OK,
                 "create a second empty project for plate checks");
    uint32_t empty_count = 99;
    check_status(pp_project_plate_count(empty_project, &empty_count), PP_OK,
                 "pp_project_plate_count works on an empty project");
    check(empty_count == 0, "an empty project reports zero plates");
    pp_project_destroy(empty_project);

    uint32_t plate_count = 999;
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "pp_project_plate_count succeeds after import");
    check(plate_count == 0, "plate count is zero before separation");
    check_status(pp_project_plate_count(project, nullptr), PP_ERR_INVALID_ARG,
                 "pp_project_plate_count rejects a null out_count");

    check_status(pp_project_separate(project, "{\"max_colors\":4}", nullptr,
                                     nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_separate rejects malformed params_json");

    ProgressState separate_progress;
    check_status(pp_project_separate(project, "{}", on_progress,
                                     &separate_progress, &job),
                 PP_OK, "pp_project_separate separates the imported image");
    check(job != nullptr, "pp_project_separate returns a job handle");
    check(separate_progress.calls >= 3, "separation reports progress");
    check(separate_progress.last_progress >= 0.99F,
          "separation progress reaches 100%");
    check(separate_progress.last_stage == 2,
          "separation reports the done stage");

    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "pp_project_plate_count succeeds after separation");
    check(plate_count >= 1 && plate_count <= PP_MAX_PLATES,
          "separation produced a bounded number of plates");

    // Optional params_json schema (RESEARCH-004): colors + threshold mode.
    check_status(pp_project_separate(project, "{\"colors\":1}", nullptr,
                                     nullptr, &job),
                 PP_OK, "pp_project_separate accepts colors=1");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after colors=1 separation");
    check(plate_count == 1, "colors=1 produces exactly one plate");
    check_status(pp_project_separate(project,
                                     "{\"colors\":1,\"threshold\":90}", nullptr,
                                     nullptr, &job),
                 PP_OK, "pp_project_separate accepts threshold mode");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after threshold separation");
    check(plate_count == 1, "threshold mode produces exactly one plate");
    check_status(pp_project_separate(project, "{\"colors\":0}", nullptr,
                                     nullptr, &job),
                 PP_ERR_INVALID_ARG, "pp_project_separate rejects colors=0");
    check_status(pp_project_separate(project, "{\"colors\":17}", nullptr,
                                     nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_separate rejects colors above 16");
    check_status(pp_project_separate(project, "{\"bogus\":1}", nullptr,
                                     nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_separate rejects unknown params keys");
    check_status(pp_project_separate(project, "{\"threshold\":50}", nullptr,
                                     nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_separate rejects threshold without colors=1");
    // Restore the default separation for the plate checks below.
    check_status(pp_project_separate(project, "{}", nullptr, nullptr, &job),
                 PP_OK, "pp_project_separate accepts {} after param checks");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after restoring the default separation");

    // C1 command layer slice: mask hash + typed command + undo.
    char hash_buf[256] = {};
    char result_buf[256] = {};
    check_status(
        pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)), PP_OK,
        "pp_project_mask_hash returns a hash");
    check(std::strlen(hash_buf) == 16, "mask hash is 16 hex characters");
    const std::string command_hash_before(hash_buf);
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"set_plate_enabled\",\"plate_id\":0,"
                     "\"enabled\":false}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "pp_project_execute_command disables a plate");
    check(std::strstr(result_buf, "\"enabled\":false") != nullptr,
          "command result reports the new state");
    PPPlateInfo commanded{};
    commanded.struct_size = sizeof(PPPlateInfo);
    commanded.abi_version = PP_ABI_VERSION;
    check_status(pp_project_plate_info(project, 0, &commanded), PP_OK,
                 "plate info after command disable");
    check(commanded.enabled == 0, "command disabled plate 0");
    check_status(
        pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)), PP_OK,
        "mask hash after command disable");
    check(command_hash_before == hash_buf,
          "enable toggle does not change the mask hash");
    check_status(pp_project_execute_command(project, "{\"name\":\"bogus\"}",
                                            result_buf, sizeof(result_buf)),
                 PP_ERR_INVALID_ARG,
                 "execute_command rejects an unknown command");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "pp_project_command_undo reverts the command");
    check_status(pp_project_plate_info(project, 0, &commanded), PP_OK,
                 "plate info after command undo");
    check(commanded.enabled == 1, "undo re-enabled plate 0");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_ERR_INVALID_ARG,
                 "command_undo rejects an empty history");
    check_status(pp_project_mask_hash(project, plate_count, hash_buf,
                                      sizeof(hash_buf)),
                 PP_ERR_INVALID_ARG,
                 "mask_hash rejects an out-of-range plate");

    // Reseparate commands: color cap + threshold, undo restores the palette.
    const uint32_t count_before_reseparate = plate_count;
    check_status(pp_project_execute_command(
                     project, "{\"name\":\"set_color_count\",\"colors\":1}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command set_color_count=1");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after set_color_count");
    check(plate_count == 1, "set_color_count=1 leaves one plate");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo restores the previous separation");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after reseparate undo");
    check(plate_count == count_before_reseparate,
          "undo restored the previous plate count");
    check_status(pp_project_execute_command(
                     project, "{\"name\":\"set_threshold\",\"threshold\":90}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command set_threshold");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after set_threshold");
    check(plate_count == 1, "set_threshold leaves one plate");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo restores the separation before threshold");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after threshold undo");
    check(plate_count == count_before_reseparate,
          "threshold undo restored the previous plate count");
    check_status(pp_project_execute_command(
                     project, "{\"name\":\"set_color_count\",\"colors\":99}",
                     result_buf, sizeof(result_buf)),
                 PP_ERR_INVALID_ARG,
                 "set_color_count rejects colors above 16");

    // Inverted substrate: light pixels become ink (light-on-dark artwork).
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"set_threshold\",\"threshold\":50,"
                     "\"invert\":true}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command inverted set_threshold");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after inverted threshold");
    check(plate_count == 1, "inverted threshold leaves one plate");
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"set_color_count\",\"colors\":2,"
                     "\"invert\":true}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command inverted set_color_count");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after inverted colors");
    check(plate_count >= 1 && plate_count <= 2,
          "inverted colors stays within the cap");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo inverted colors to inverted threshold");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after first inverted undo");
    check(plate_count == 1, "undo returned to the inverted threshold plate");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo inverted threshold to the default separation");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after second inverted undo");
    check(plate_count == count_before_reseparate,
          "inverted undos restored the previous plate count");

    // Background isolation (corner flood): executor command + undo.
    const uint32_t count_before_bg = plate_count;
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"set_color_count\",\"colors\":2,"
                     "\"bg_tolerance\":30}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command reseparates with bg_tolerance");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after bg command");
    check(plate_count <= 2, "bg command stays within the colors cap");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo bg reseparation");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after bg undo");
    check(plate_count == count_before_bg,
          "bg undo restored the previous plate count");
    check_status(pp_project_separate(project, "{\"bg_tolerance\":500}",
                                     nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG, "bg_tolerance above 100 rejected");

    // Smart background knockout: direct separate + command carry + undo.
    check_status(pp_project_separate(project,
                                     "{\"colors\":2,\"smart_bg\":true}",
                                     nullptr, nullptr, &job),
                 PP_OK, "separate with smart_bg knockout");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after smart_bg separate");
    check(plate_count >= 1 && plate_count <= 2,
          "smart_bg separate stays within the colors cap");
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"set_color_count\",\"colors\":3,"
                     "\"smart_bg\":true}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command carries smart_bg");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after smart_bg command");
    check(plate_count <= 3, "smart_bg command stays within the colors cap");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo smart_bg reseparation");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after smart_bg undo");
    check(plate_count <= 2, "smart_bg undo restored the previous cap");
    check_status(pp_project_separate(project, "{\"bg_edge\":500}",
                                     nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG, "bg_edge above 60 rejected");
    check_status(pp_project_separate(project, "{\"smart_bg\":1}",
                                     nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG, "smart_bg non-boolean rejected");
    check_status(pp_project_separate(project,
                                     "{\"colors\":2,\"bg_tolerance\":30}",
                                     nullptr, nullptr, &job),
                 PP_OK, "baseline separation restored after smart_bg checks");

    // User selection: click on the white field keeps only white pixels,
    // which are substrate, so no plates remain; clearing restores them.
    check_status(pp_project_selection_click(project, 99.0f, 99.0f, 14.0f),
                 PP_ERR_INVALID_ARG, "selection click out of range rejected");
    check_status(pp_project_selection_click(project, 3.0f, 3.0f, 14.0f), PP_OK,
                 "selection click on the white field");
    check_status(pp_project_separate(project, "{\"colors\":2}",
                                     nullptr, nullptr, &job),
                 PP_OK, "separate with click selection");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after click selection");
    check(plate_count == 0,
          "click selection on substrate leaves no plates");
    check_status(pp_project_selection_rect(project, 0.0f, 0.0f, 1.0f, 1.0f),
                 PP_OK, "selection rect replaces the click region");
    check_status(pp_project_separate(project, "{\"colors\":2}",
                                     nullptr, nullptr, &job),
                 PP_OK, "separate with rect selection");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after rect selection");
    check(plate_count >= 1, "rect selection keeps the red pixel plate");
    check_status(pp_project_selection_clear(project), PP_OK,
                 "selection clear");
    check_status(pp_project_separate(project,
                                     "{\"colors\":2,\"bg_tolerance\":30}",
                                     nullptr, nullptr, &job),
                 PP_OK, "baseline separation restored after selection checks");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after selection clear");

    // Mask cleanup commands: despeckle + morph with snapshot undo.
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash before cleanup commands");
    const std::string cleanup_hash_before(hash_buf);
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"despeckle\",\"plate_id\":0,"
                     "\"min_area_px\":100000000}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command despeckle with a huge floor");
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash after despeckle");
    check(std::string(hash_buf) != cleanup_hash_before,
          "despeckle changed the mask");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo restores the pre-despeckle mask");
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash after despeckle undo");
    check(std::string(hash_buf) == cleanup_hash_before,
          "despeckle undo restored the exact mask");
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"morph\",\"plate_id\":0,\"op\":\"erode\","
                     "\"kernel_px\":3}",
                     result_buf, sizeof(result_buf)),
                 PP_OK, "execute_command morph erode");
    check(std::strstr(result_buf, "\"name\":\"morph\"") != nullptr,
          "morph result reports the command name");
    check_status(pp_project_command_undo(project, result_buf,
                                         sizeof(result_buf)),
                 PP_OK, "undo restores the pre-morph mask");
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash after morph undo");
    check(std::string(hash_buf) == cleanup_hash_before,
          "morph undo restored the exact mask");
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"morph\",\"plate_id\":0,\"op\":\"erode\","
                     "\"kernel_px\":4}",
                     result_buf, sizeof(result_buf)),
                 PP_ERR_INVALID_ARG, "morph rejects an even kernel");
    check_status(pp_project_execute_command(
                     project,
                     "{\"name\":\"despeckle\",\"plate_id\":0,"
                     "\"min_area_px\":0}",
                     result_buf, sizeof(result_buf)),
                 PP_ERR_INVALID_ARG, "despeckle rejects min_area_px=0");

    // Brush strokes: paint dot, history, undo/redo round-trip by hash.
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash before brush stroke");
    const std::string stroke_hash_before(hash_buf);
    const float stroke_points[2] = {2.0f, 2.0f};
    check_status(
        pp_plate_apply_stroke(project, 0, stroke_points, 1, 10.0f, 0), PP_OK,
        "pp_plate_apply_stroke paints a dot");
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash after stroke");
    check(std::string(hash_buf) != stroke_hash_before,
          "stroke changed the mask");
    uint32_t can_undo = 0;
    uint32_t can_redo = 0;
    uint32_t performed = 0;
    check_status(pp_project_plate_history(project, 0, &can_undo, &can_redo),
                 PP_OK, "plate history after stroke");
    check(can_undo == 1 && can_redo == 0, "history reports undo available");
    check_status(pp_project_plate_undo(project, 0, &performed), PP_OK,
                 "plate undo after stroke");
    check(performed == 1, "undo performed the stroke revert");
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash after stroke undo");
    check(std::string(hash_buf) == stroke_hash_before,
          "stroke undo restored the exact mask");
    check_status(pp_project_plate_redo(project, 0, &performed), PP_OK,
                 "plate redo after undo");
    check(performed == 1, "redo performed the stroke");
    check_status(pp_project_mask_hash(project, 0, hash_buf, sizeof(hash_buf)),
                 PP_OK, "mask hash after stroke redo");
    check(std::string(hash_buf) != stroke_hash_before,
          "redo changed the mask again");
    check_status(pp_project_plate_undo(project, 0, &performed), PP_OK,
                 "plate undo after redo");
    check_status(
        pp_plate_apply_stroke(project, plate_count, stroke_points, 1, 2.0f, 0),
        PP_ERR_INVALID_ARG, "apply_stroke rejects out-of-range plate");
    check_status(pp_plate_apply_stroke(project, 0, stroke_points, 1, 2.0f, 7),
                 PP_ERR_INVALID_ARG, "apply_stroke rejects unknown mode");

    PPPlateInfo plate{};
    plate.struct_size = sizeof(PPPlateInfo);
    plate.abi_version = PP_ABI_VERSION;
    check_status(pp_project_plate_info(project, 0, &plate), PP_OK,
                 "pp_project_plate_info returns the first plate");
    check(plate.plate_id == 0, "plate info reports plate_id 0");
    check(plate.ink_name[0] != '\0', "plate info has a non-empty ink name");
    check(plate.ink_kind == PP_PLATE_KIND_SPOT,
          "separated clusters are spot inks");
    check(plate.enabled == 1, "plates are enabled by default");
    check(plate.lpi == 0.0F, "lpi is unset by default");
    check(plate.angle_deg == 0.0F, "angle defaults to 0");
    check(plate.coverage_permille > 0 && plate.coverage_permille <= 1000,
          "coverage is within 0..1000 permille");

    PPPlateInfo stale{};
    stale.abi_version = PP_ABI_VERSION;
    check_status(pp_project_plate_info(project, 0, &stale),
                 PP_ERR_ABI_MISMATCH,
                 "pp_project_plate_info rejects a stale struct_size");
    check_status(pp_project_plate_info(project, plate_count, &plate),
                 PP_ERR_INVALID_ARG,
                 "pp_project_plate_info rejects an out-of-range plate_id");

    PPPlateOptions options{};
    options.struct_size = sizeof(PPPlateOptions);
    options.abi_version = PP_ABI_VERSION;
    options.enabled = 0;
    options.lpi = 175.0F;
    options.angle_deg = 45.0F;
    options.dot_shape = 1;
    check_status(pp_project_plate_set_options(project, 0, &options), PP_OK,
                 "pp_project_plate_set_options updates metadata");
    PPPlateInfo updated{};
    updated.struct_size = sizeof(PPPlateInfo);
    updated.abi_version = PP_ABI_VERSION;
    check_status(pp_project_plate_info(project, 0, &updated), PP_OK,
                 "plate info after the options update");
    check(updated.enabled == 0 && updated.lpi == 175.0F &&
              updated.angle_deg == 45.0F && updated.dot_shape == 1,
          "plate options round-trip");

    PPPlateOptions invalid = options;
    invalid.lpi = 5.0F;
    check_status(pp_project_plate_set_options(project, 0, &invalid),
                 PP_ERR_INVALID_ARG, "plate options reject lpi below 10");
    invalid = options;
    invalid.angle_deg = 360.0F;
    check_status(pp_project_plate_set_options(project, 0, &invalid),
                 PP_ERR_INVALID_ARG, "plate options reject angle 360");
    invalid = options;
    invalid.enabled = 2;
    check_status(pp_project_plate_set_options(project, 0, &invalid),
                 PP_ERR_INVALID_ARG, "plate options reject enabled=2");

    PPPixelBufferHandle plate_proxy = nullptr;
    check_status(pp_project_plate_proxy(project, 0, &plate_proxy), PP_OK,
                 "pp_project_plate_proxy returns a buffer");
    PPBufferView plate_view{};
    plate_view.struct_size = sizeof(PPBufferView);
    plate_view.abi_version = PP_ABI_VERSION;
    check_status(pp_buffer_get_view(plate_proxy, &plate_view), PP_OK,
                 "the plate proxy is readable");
    check(plate_view.width <= 1500 && plate_view.height <= 1500,
          "the plate proxy respects the 1500 px cap");
    check(plate_view.format == PP_PIXEL_FORMAT_RGBA8, "plate proxy is RGBA8");
    check(plate_view.data != nullptr &&
              plate_view.data_size ==
                  static_cast<uint64_t>(plate_view.width) *
                      plate_view.height * 4U,
          "plate proxy size matches its dimensions");
    pp_buffer_release(plate_proxy);

    // Film export: one 1-bit DeviceGray page per enabled plate (plate 0 is
    // disabled above). The PDF stays in the temp dir so a sample film can
    // be inspected after the run.
    const std::filesystem::path pdf_path = temp_dir / "vd_selftest_film.pdf";
    const std::string pdf_path_utf8 = pdf_path.string();
    // The options checks above disabled plate 0; the 4x4 fixture separates
    // into a single plate, so re-enable it before exporting.
    PPPlateOptions reenable{};
    reenable.struct_size = sizeof(PPPlateOptions);
    reenable.abi_version = PP_ABI_VERSION;
    reenable.enabled = 1;
    check_status(pp_project_plate_set_options(project, 0, &reenable), PP_OK,
                 "re-enable the only plate for export checks");
    uint32_t enabled_count = 0;
    for (uint32_t i = 0; i < plate_count; ++i) {
        PPPlateInfo export_info{};
        export_info.struct_size = sizeof(PPPlateInfo);
        export_info.abi_version = PP_ABI_VERSION;
        check_status(pp_project_plate_info(project, i, &export_info), PP_OK,
                     "plate info while counting enabled plates for export");
        if (export_info.enabled != 0) {
            ++enabled_count;
        }
    }
    ProgressState export_progress;
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(), "{}",
                                       on_progress, &export_progress, &job),
                 PP_OK, "pp_project_export_pdf writes the film PDF");
    check(job != nullptr, "pp_project_export_pdf returns a job handle");
    check(export_progress.calls >= 2 && export_progress.last_stage == 2,
          "export reports progress to the done stage");
    const std::string pdf_text = read_file_text(pdf_path);
    check(pdf_text.rfind("%PDF-", 0) == 0,
          "exported film starts with the PDF header");
    check(pdf_text.find("/DeviceGray") != std::string::npos,
          "exported film is DeviceGray");
    check(pdf_text.find("/Count " + std::to_string(enabled_count)) !=
              std::string::npos,
          "exported film has one page per enabled plate");
    check(pdf_text.find("/BlackIs1 false") != std::string::npos,
          "positive film keeps BlackIs1 false");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"polarity\":\"negative\"}", nullptr,
                                       nullptr, &job),
                 PP_OK, "pp_project_export_pdf accepts negative polarity");
    const std::string negative_text = read_file_text(pdf_path);
    check(negative_text.find("/BlackIs1 true") != std::string::npos,
          "negative film flips BlackIs1");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(), "{",
                                       nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_export_pdf rejects malformed spec_json");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"dpi\":0}", nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_export_pdf rejects dpi below the print range");
    check_status(pp_project_export_pdf(project, "", "{}", nullptr, nullptr,
                                       &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_export_pdf rejects an empty output path");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"placement\":\"actual_size\",\"source_dpi\":600}",
                                       nullptr, nullptr, &job),
                 PP_OK, "pp_project_export_pdf accepts actual-size placement");
    // Leave a default positive film behind as the inspection sample.
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(), "{}",
                                       nullptr, nullptr, &job),
                 PP_OK, "pp_project_export_pdf rewrites the default film");

    // C5 dimension contract: target ink width + re-measure tolerance.
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"target_width_mm\":40}", nullptr,
                                       nullptr, &job),
                 PP_OK, "pp_project_export_pdf accepts a target width");
    check(std::filesystem::exists(pdf_path),
          "target-width export wrote the film file");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"target_width_mm\":5000}", nullptr,
                                       nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "target width above the page limit is rejected");
    check_status(pp_project_export_pdf(
                     project, pdf_path_utf8.c_str(),
                     "{\"page_width_mm\":210,\"page_height_mm\":297,"
                     "\"target_width_mm\":250}",
                     nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "target width exceeding the printable area is rejected");
    // C5 dimension contract, height axis (DELEG-FEAT-001).
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"target_height_mm\":40}", nullptr,
                                       nullptr, &job),
                 PP_OK, "pp_project_export_pdf accepts a target height");
    check(std::filesystem::exists(pdf_path),
          "target-height export wrote the film file");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"target_height_mm\":0}", nullptr,
                                       nullptr, &job),
                 PP_ERR_INVALID_ARG, "target height of zero is rejected");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"target_height_mm\":5000}", nullptr,
                                       nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "target height above the page limit is rejected");
    check_status(pp_project_export_pdf(project, pdf_path_utf8.c_str(),
                                       "{\"target_height_mm\":\"40\"}",
                                       nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG, "target height as text is rejected");
    check_status(pp_project_export_pdf(
                     project, pdf_path_utf8.c_str(),
                     "{\"target_width_mm\":40,\"target_height_mm\":40}",
                     nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "target width and height together are rejected");
    check_status(pp_project_export_pdf(
                     project, pdf_path_utf8.c_str(),
                     "{\"page_width_mm\":210,\"page_height_mm\":297,"
                     "\"target_height_mm\":290}",
                     nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "target height exceeding the printable area is rejected");
    check_status(pp_project_plate_proxy(project, plate_count, &plate_proxy),
                 PP_ERR_INVALID_ARG,
                 "pp_project_plate_proxy rejects an out-of-range plate_id");

    // ---- Screen Optimizer (W9b S5) -------------------------------------

    // Re-enable plate 0: the options checks above disabled it and the
    // optimizer only considers enabled plates.
    options.enabled = 1;
    options.lpi = 0.0F;
    options.angle_deg = 0.0F;
    options.dot_shape = 0;
    check_status(pp_project_plate_set_options(project, 0, &options), PP_OK,
                 "re-enable plate 0 for optimizer checks");

    uint32_t suggestion_count = 999;
    check_status(pp_project_plate_suggestion_count(project, &suggestion_count),
                 PP_OK, "pp_project_plate_suggestion_count starts empty");
    check(suggestion_count == 0, "no suggestions exist before optimizing");

    uint32_t history_count = 999;
    check_status(
        pp_project_plate_merge_history_count(project, &history_count), PP_OK,
        "pp_project_plate_merge_history_count starts empty");
    check(history_count == 0, "no merge history exists before merging");

    PPPlateOptimizeOptions optimize{};
    optimize.struct_size = sizeof(PPPlateOptimizeOptions);
    optimize.abi_version = PP_ABI_VERSION;
    optimize.mode = PP_PLATE_OPTIMIZE_NEAREST;
    optimize.max_delta_e = 1000.0;

    PPPlateOptimizeOptions stale_optimize = optimize;
    stale_optimize.struct_size = 0;
    check_status(pp_project_plate_optimize(project, &stale_optimize, nullptr,
                                           nullptr, &job),
                 PP_ERR_ABI_MISMATCH,
                 "optimizer rejects a stale struct_size");

    PPPlateOptimizeOptions bad_mode = optimize;
    bad_mode.mode = 99;
    check_status(
        pp_project_plate_optimize(project, &bad_mode, nullptr, nullptr, &job),
        PP_ERR_INVALID_ARG, "optimizer rejects an unknown mode");

    ProgressState optimize_progress;
    check_status(pp_project_plate_optimize(project, &optimize, on_progress,
                                           &optimize_progress, &job),
                 PP_OK, "pp_project_plate_optimize runs on separated plates");
    check(job != nullptr, "the optimizer returns a job handle");
    check(optimize_progress.calls >= 2, "the optimizer reports progress");
    check(optimize_progress.last_progress >= 0.99F,
          "optimizer progress reaches 100%");

    check_status(pp_project_plate_suggestion_count(project, &suggestion_count),
                 PP_OK, "suggestion count after optimizing");
    const uint32_t expected_suggestions = plate_count >= 2 ? 1U : 0U;
    check(suggestion_count == expected_suggestions,
          "nearest produces at most one suggestion");

    PPPlateMergeSuggestion suggestion{};
    suggestion.struct_size = sizeof(PPPlateMergeSuggestion);
    suggestion.abi_version = PP_ABI_VERSION;
    if (suggestion_count == 1) {
        check_status(pp_project_plate_suggestion(project, 0, &suggestion),
                     PP_OK, "pp_project_plate_suggestion returns the plan");
        check(suggestion.keep_plate_id < plate_count &&
                  suggestion.merge_plate_id < plate_count,
              "suggestion ids are in range");
        check(suggestion.keep_plate_id != suggestion.merge_plate_id,
              "a suggestion never merges a plate with itself");
        check(std::isfinite(suggestion.delta_e) && suggestion.delta_e >= 0.0,
              "suggestion delta_e is finite and non-negative");
        check(suggestion.merged_coverage_permille <= 1000,
              "suggestion coverage is clamped to 1000");
    }
    check_status(pp_project_plate_suggestion(project, suggestion_count,
                                             &suggestion),
                 PP_ERR_INVALID_ARG,
                 "pp_project_plate_suggestion rejects an out-of-range index");
    check_status(pp_project_plate_suggestion_count(project, nullptr),
                 PP_ERR_INVALID_ARG,
                 "pp_project_plate_suggestion_count rejects a null out_count");

    auto read_plate = [&](uint32_t id, PPPlateInfo* out) {
        *out = PPPlateInfo{};
        out->struct_size = sizeof(PPPlateInfo);
        out->abi_version = PP_ABI_VERSION;
        return pp_project_plate_info(project, id, out);
    };

    if (suggestion_count == 1) {
        const uint32_t keep_before = suggestion.keep_plate_id;
        const uint32_t merge_before = suggestion.merge_plate_id;
        const uint32_t keep_current =
            keep_before - (merge_before < keep_before ? 1U : 0U);

        std::vector<PPPlateInfo> snapshot(plate_count);
        bool snapshot_ok = true;
        for (uint32_t i = 0; i < plate_count; ++i) {
            snapshot_ok =
                read_plate(i, &snapshot[i]) == PP_OK && snapshot_ok;
        }
        check(snapshot_ok, "snapshot the plate list before merging");
        const uint32_t keep_coverage = snapshot[keep_before].coverage_permille;
        const uint32_t merge_coverage =
            snapshot[merge_before].coverage_permille;

        check_status(pp_project_plate_merge(project, 0, 0),
                     PP_ERR_INVALID_ARG,
                     "pp_project_plate_merge rejects identical ids");
        check_status(pp_project_plate_merge(project, 0, plate_count),
                     PP_ERR_INVALID_ARG,
                     "pp_project_plate_merge rejects out-of-range ids");
        check_status(pp_project_plate_split(project, 0), PP_ERR_INVALID_ARG,
                     "pp_project_plate_split rejects an empty history");

        check_status(
            pp_project_plate_merge(project, keep_before, merge_before), PP_OK,
            "pp_project_plate_merge combines the suggested pair");

        uint32_t merged_count = 0;
        check_status(pp_project_plate_count(project, &merged_count), PP_OK,
                     "plate count after merging");
        check(merged_count == plate_count - 1U,
              "merging removes exactly one plate");
        check_status(
            pp_project_plate_merge_history_count(project, &history_count),
            PP_OK, "merge history after merging");
        check(history_count == 1, "the merge is recorded for splitting");
        check_status(
            pp_project_plate_suggestion_count(project, &suggestion_count),
            PP_OK, "merge invalidates optimizer suggestions");
        check(suggestion_count == 0, "the stale suggestion list is cleared");

        PPPlateInfo merged{};
        check_status(read_plate(keep_current, &merged), PP_OK,
                     "read the kept plate after merging");
        check(std::strncmp(merged.ink_name, snapshot[keep_before].ink_name,
                           sizeof(merged.ink_name)) == 0,
              "the kept plate keeps its ink name");
        check(merged.ink_rgb == snapshot[keep_before].ink_rgb,
              "the kept plate keeps its display colour");
        check(merged.coverage_permille >=
                  std::max(keep_coverage, merge_coverage),
              "merged coverage covers at least each source plate");
        check(merged.coverage_permille <= 1000,
              "merged coverage stays within 1000 permille");

        check_status(pp_project_plate_split(project, merged_count),
                     PP_ERR_INVALID_ARG,
                     "pp_project_plate_split rejects an out-of-range plate");
        check_status(pp_project_plate_split(project, keep_current), PP_OK,
                     "pp_project_plate_split restores the merge");

        uint32_t restored_count = 0;
        check_status(pp_project_plate_count(project, &restored_count), PP_OK,
                     "plate count after splitting");
        check(restored_count == plate_count,
              "splitting restores the original plate count");
        check_status(
            pp_project_plate_merge_history_count(project, &history_count),
            PP_OK, "merge history after splitting");
        check(history_count == 0, "splitting consumes the merge record");

        bool restored_ok = true;
        for (uint32_t i = 0; i < restored_count; ++i) {
            PPPlateInfo plate_now{};
            if (read_plate(i, &plate_now) != PP_OK) {
                restored_ok = false;
                break;
            }
            restored_ok =
                std::strncmp(plate_now.ink_name, snapshot[i].ink_name,
                             sizeof(plate_now.ink_name)) == 0 &&
                plate_now.ink_kind == snapshot[i].ink_kind &&
                plate_now.ink_rgb == snapshot[i].ink_rgb &&
                plate_now.enabled == snapshot[i].enabled &&
                plate_now.lpi == snapshot[i].lpi &&
                plate_now.angle_deg == snapshot[i].angle_deg &&
                plate_now.dot_shape == snapshot[i].dot_shape &&
                plate_now.coverage_permille ==
                    snapshot[i].coverage_permille &&
                restored_ok;
        }
        check(restored_ok, "splitting restores every plate exactly");

        check_status(pp_project_plate_split(project, keep_current),
                     PP_ERR_INVALID_ARG,
                     "pp_project_plate_split rejects a second split");
    }

    // Default options (NULL) exercise the close_pairs path.
    check_status(pp_project_plate_optimize(project, nullptr, nullptr, nullptr,
                                           &job),
                 PP_OK, "pp_project_plate_optimize accepts NULL options");
    check_status(pp_project_plate_suggestion_count(project, &suggestion_count),
                 PP_OK, "suggestion count after the default run");
    check(suggestion_count < plate_count,
          "the default plan cannot remove every plate");

    // A new import invalidates plates from the previous document.
    check_status(pp_project_import(project, png_path_utf8.c_str(), nullptr,
                                   nullptr, &job),
                 PP_OK, "pp_project_import accepts a new document");
    check_status(pp_project_plate_count(project, &plate_count), PP_OK,
                 "plate count after a re-import");
    check(plate_count == 0, "a re-import clears the previous plates");

    std::error_code remove_error;
    std::filesystem::remove(png_path, remove_error);
    std::filesystem::remove(bmp_path, remove_error);
    std::filesystem::remove(oversized_path, remove_error);
    std::filesystem::remove(oversized_jpeg_path, remove_error);
    std::filesystem::remove(oversized_tiff_path, remove_error);
    std::filesystem::remove(oversized_bmp_path, remove_error);

    const float points[2] = {0.0f, 0.0f};
    check_status(pp_plate_apply_stroke(project, 0, points, 1, 0.0f, 0),
                 PP_ERR_INVALID_ARG, "pp_plate_apply_stroke rejects radius == 0");
    check_status(pp_plate_apply_stroke(project, 0, points, 1, 4.0f, 0),
                 PP_ERR_INVALID_ARG,
                 "pp_plate_apply_stroke rejects a plate with no plates separated");
    check_status(pp_project_export_pdf(project, "x.pdf", "{}", nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG,
                 "pp_project_export_pdf rejects export with no plates");
    check_status(pp_job_cancel(nullptr), PP_ERR_INVALID_ARG,
                 "pp_job_cancel rejects null job");

    pp_project_destroy(project);
    pp_engine_destroy(engine);
    pp_buffer_release(nullptr);
    std::printf("[PASS] teardown completed\n");

    if (g_failures == 0) {
        std::printf("\nSELFTEST PASSED\n");
        return 0;
    }
    std::printf("\nSELFTEST FAILED: %d check(s)\n", g_failures);
    return 1;
}
