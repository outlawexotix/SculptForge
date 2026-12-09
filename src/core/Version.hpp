#pragma once

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace sculptforge {

struct SemanticVersion {
    std::uint32_t major = 0;
    std::uint32_t minor = 0;
    std::uint32_t patch = 0;

    auto operator<=>(const SemanticVersion&) const = default;

    [[nodiscard]] std::string toString() const {
        return std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
    }
};

[[nodiscard]] inline std::optional<SemanticVersion> parseSemanticVersion(std::string_view raw) noexcept {
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) {
        raw.remove_prefix(1);
    }
    if (!raw.empty() && (raw.front() == 'v' || raw.front() == 'V')) {
        raw.remove_prefix(1);
    }
    if (raw.empty()) {
        return std::nullopt;
    }

    // Strip optional -prerelease or +build metadata for core numeric comparison.
    const std::size_t metaPos = raw.find_first_of("-+ \t\r\n");
    if (metaPos != std::string_view::npos) {
        raw = raw.substr(0, metaPos);
    }
    if (raw.empty()) {
        return std::nullopt;
    }

    auto parsePart = [](std::string_view part) -> std::optional<std::uint32_t> {
        if (part.empty()) {
            return std::nullopt;
        }
        std::uint64_t val = 0;
        for (char c : part) {
            if (c < '0' || c > '9') {
                return std::nullopt;
            }
            val = val * 10u + static_cast<std::uint64_t>(c - '0');
            if (val > 0xFFFFFFFFu) {
                return std::nullopt;
            }
        }
        return static_cast<std::uint32_t>(val);
    };

    const std::size_t dot1 = raw.find('.');
    if (dot1 == std::string_view::npos) {
        auto maj = parsePart(raw);
        if (!maj) {
            return std::nullopt;
        }
        return SemanticVersion{*maj, 0, 0};
    }

    const std::size_t dot2 = raw.find('.', dot1 + 1);
    auto maj = parsePart(raw.substr(0, dot1));
    if (!maj) {
        return std::nullopt;
    }

    if (dot2 == std::string_view::npos) {
        auto min = parsePart(raw.substr(dot1 + 1));
        if (!min) {
            return std::nullopt;
        }
        return SemanticVersion{*maj, *min, 0};
    }

    auto min = parsePart(raw.substr(dot1 + 1, dot2 - dot1 - 1));
    auto pat = parsePart(raw.substr(dot2 + 1));
    if (!min || !pat) {
        return std::nullopt;
    }
    return SemanticVersion{*maj, *min, *pat};
}

[[nodiscard]] inline bool isNewerVersion(std::string_view current, std::string_view candidate) noexcept {
    const auto cur = parseSemanticVersion(current);
    const auto cand = parseSemanticVersion(candidate);
    if (!cur || !cand) {
        return false;
    }
    return *cand > *cur;
}

}  // namespace sculptforge
