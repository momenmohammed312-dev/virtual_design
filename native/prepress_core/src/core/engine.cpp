#include "core/engine_internal.h"

#include <algorithm>
#include <new>
#include <string>

#ifndef PP_VERSION_STRING
#define PP_VERSION_STRING "0.1.0-dev.0"
#endif

namespace {

thread_local std::string g_last_error;

constexpr uint64_t kMinRamBudgetBytes = 256ull * 1024ull * 1024ull;
constexpr uint32_t kMaxThreads = 64u;

}  // namespace

namespace pp {

void set_last_error(const char* message) noexcept {
    try {
        g_last_error.assign(message != nullptr ? message : "");
    } catch (...) {
        // A failed allocation while recording an error must not throw.
        g_last_error.clear();
    }
}

PPStatus fail(PPStatus status, const char* message) noexcept {
    set_last_error(message);
    return status;
}

}  // namespace pp

extern "C" {

uint32_t PP_CALL pp_abi_version(void) {
    return PP_ABI_VERSION;
}

const char* PP_CALL pp_version_string(void) {
    return PP_VERSION_STRING;
}

const char* PP_CALL pp_last_error(void) {
    try {
        return g_last_error.c_str();
    } catch (...) {
        return "internal error";
    }
}

PPStatus PP_CALL pp_engine_create(uint32_t max_threads,
                                  uint64_t ram_budget_bytes,
                                  PPEngineHandle* out_engine) {
    return pp::guard([&]() -> PPStatus {
        if (out_engine == nullptr) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_engine_create: out_engine is null");
        }
        *out_engine = nullptr;

        if (max_threads == 0u) {
            return pp::fail(PP_ERR_INVALID_ARG, "pp_engine_create: max_threads must be >= 1");
        }
        if (ram_budget_bytes < kMinRamBudgetBytes) {
            return pp::fail(PP_ERR_INVALID_ARG,
                            "pp_engine_create: ram_budget_bytes must be >= 256 MiB");
        }

        auto* engine = new (std::nothrow) PPEngine_T();
        if (engine == nullptr) {
            return pp::fail(PP_ERR_OUT_OF_MEMORY, "pp_engine_create: allocation failed");
        }

        engine->max_threads = std::min(max_threads, kMaxThreads);
        engine->ram_budget_bytes = ram_budget_bytes;
        *out_engine = engine;
        pp::set_last_error("");
        return PP_OK;
    });
}

void PP_CALL pp_engine_destroy(PPEngineHandle engine) {
    delete engine;
}

}  // extern "C"
