#pragma once

#include "prepress_c_api.h"

#include <exception>
#include <string>
#include <utility>

namespace pp {

/**
 * Internal exception carrying a PPStatus. It never crosses the C ABI: pp::guard
 * converts it into a status + thread-local message.
 */
class CoreError : public std::exception {
public:
    CoreError(PPStatus status, std::string message)
        : status_(status), message_(std::move(message)) {}

    [[nodiscard]] PPStatus status() const noexcept { return status_; }

    [[nodiscard]] const char* what() const noexcept override {
        return message_.c_str();
    }

private:
    PPStatus status_;
    std::string message_;
};

}  // namespace pp
