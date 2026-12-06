/*
 * prepress_cli — ABI selftest harness for PrepressCore.
 *
 * This executable is intentionally dependency-free (no OpenCV, no lcms2,
 * no libharu) so that W1 can be built and verified on any machine with a
 * C++20 compiler. It exercises the C ABI contract and the lifecycle.
 *
 * Usage:
 *   prepress_cli --selftest
 */

#include "prepress_c_api.h"

#include <cstdio>
#include <cstring>

namespace {

int g_failures = 0;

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

    PPJobHandle job = nullptr;
    check_status(pp_project_import(nullptr, "x.png", nullptr, nullptr, &job),
                 PP_ERR_INVALID_ARG, "pp_project_import rejects null project");
    check_status(pp_project_import(project, "x.png", nullptr, nullptr, &job),
                 PP_ERR_NOT_IMPLEMENTED, "pp_project_import is a scaffold stub");
    check_status(pp_project_separate(project, "{}", nullptr, nullptr, &job),
                 PP_ERR_NOT_IMPLEMENTED, "pp_project_separate is a scaffold stub");

    const float points[2] = {0.0f, 0.0f};
    check_status(pp_plate_apply_stroke(project, 0, points, 1, 0.0f, 0),
                 PP_ERR_INVALID_ARG, "pp_plate_apply_stroke rejects radius == 0");
    check_status(pp_plate_apply_stroke(project, 0, points, 1, 4.0f, 0),
                 PP_ERR_NOT_IMPLEMENTED, "pp_plate_apply_stroke is a scaffold stub");
    check_status(pp_project_export_pdf(project, "x.pdf", "{}", nullptr, nullptr, &job),
                 PP_ERR_NOT_IMPLEMENTED, "pp_project_export_pdf is a scaffold stub");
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
