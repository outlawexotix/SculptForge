#pragma once

#include "core/Alpha.hpp"

#include <filesystem>
#include <span>
#include <string>

namespace sculptforge {

struct AlphaAsset {
    std::string name;
    AlphaMap alpha;
};

// Builds a square grayscale alpha from a radial profile sampled from center to edge.
AlphaMap makeRadialProfileAlpha(std::span<const float> profile,
                                std::uint32_t resolution = 256);

// Stores alpha assets as versioned, portable 8-bit grayscale .sfalpha files.
bool writeAlphaAsset(const std::filesystem::path& path, const AlphaAsset& asset,
                     std::string* error = nullptr);
bool readAlphaAsset(const std::filesystem::path& path, AlphaAsset& asset,
                    std::string* error = nullptr);

}  // namespace sculptforge
