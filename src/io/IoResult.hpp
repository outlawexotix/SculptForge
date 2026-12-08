#pragma once

#include <optional>
#include <string>
#include <utility>

namespace sculptforge {

struct IoStatus {
    bool ok = false;
    std::string error;

    static IoStatus success() { return IoStatus{true, {}}; }
    static IoStatus failure(std::string msg) { return IoStatus{false, std::move(msg)}; }
    explicit operator bool() const noexcept { return ok; }
};

template <typename T>
struct IoResult {
    std::optional<T> value;
    std::string error;

    static IoResult success(T v) { return IoResult{std::move(v), {}}; }
    static IoResult failure(std::string msg) { return IoResult{std::nullopt, std::move(msg)}; }

    [[nodiscard]] bool ok() const noexcept { return value.has_value(); }
    explicit operator bool() const noexcept { return ok(); }
};

}  // namespace sculptforge
