#pragma once

#include "prepress_c_api.h"

#include <cstdint>
#include <string>
#include <utility>

/**
 * Internal engine state. The C header only exposes an opaque pointer.
 * Keep this definition private to the native target.
 */
struct PPEngine_T {
    uint32_t max_threads = 1;
    uint64_t ram_budget_bytes = 0;
};

struct PPProject_T {
    PPEngine_T* engine = nullptr;
};

namespace pp {

/** Stores a thread-local error message. Never throws. */
void set_last_error(const char* message) noexcept;

/** Sets the error message and returns the status for concise call sites. */
PPStatus fail(PPStatus status, const char* message) noexcept;

/**
 * Runs a C ABI body and converts any escaped exception into a PPStatus.
 * The callable must return PPStatus.
 */
template <typename Fn>
PPStatus guard(Fn&& fn) noexcept {
    try {
        return std::forward<Fn>(fn)();
    } catch (const std::bad_alloc&) {
        set_last_error("out of memory");
        return PP_ERR_OUT_OF_MEMORY;
    } catch (...) {
        set_last_error("unhandled C++ exception crossed the C ABI boundary");
        return PP_ERR_INTERNAL;
    }
}

}  // namespace pp
