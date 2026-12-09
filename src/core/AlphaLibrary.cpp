#include "core/AlphaLibrary.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <utility>

namespace sculptforge {
namespace {

constexpr std::uint32_t kMaximumDimension = 4096;
constexpr std::uint64_t kMaximumPixels = 16ull * 1024ull * 1024ull;
constexpr char kSignature[] = "SCULPTFORGE_ALPHA 1\n";

bool fail(std::string* error, const char* message) {
    if (error) *error = message;
    return false;
}

bool writeU32(std::ostream& out, std::uint32_t value) {
    for (unsigned int shift = 0; shift < 32; shift += 8)
        out.put(static_cast<char>((value >> shift) & 0xffu));
    return static_cast<bool>(out);
}

bool readU32(std::istream& in, std::uint32_t& value) {
    value = 0;
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        const int byte = in.get();
        if (byte == std::char_traits<char>::eof()) return false;
        value |= static_cast<std::uint32_t>(static_cast<unsigned char>(byte)) << shift;
    }
    return true;
}

float sampleProfile(std::span<const float> profile, float radius) {
    if (profile.empty()) return 0.0f;
    if (profile.size() == 1) return std::clamp(profile.front(), 0.0f, 1.0f);
    const float position = radius * static_cast<float>(profile.size() - 1);
    const auto first = static_cast<std::size_t>(position);
    const auto second = std::min(profile.size() - 1, first + 1);
    const float t = position - static_cast<float>(first);
    const float a = std::clamp(profile[first], 0.0f, 1.0f);
    const float b = std::clamp(profile[second], 0.0f, 1.0f);
    return a + (b - a) * t;
}

}  // namespace

AlphaMap makeRadialProfileAlpha(std::span<const float> profile, std::uint32_t resolution) {
    AlphaMap alpha;
    if (profile.empty() || resolution < 2 || resolution > kMaximumDimension) return alpha;
    if (std::any_of(profile.begin(), profile.end(),
                    [](float value) { return !std::isfinite(value); })) return alpha;
    const std::uint64_t pixelCount = static_cast<std::uint64_t>(resolution) * resolution;
    if (pixelCount > kMaximumPixels) return alpha;
    alpha.kind = AlphaKind::CustomImage;
    alpha.width = resolution;
    alpha.height = resolution;
    alpha.pixels.resize(static_cast<std::size_t>(pixelCount));
    for (std::uint32_t y = 0; y < resolution; ++y) {
        const float v = 2.0f * static_cast<float>(y) / static_cast<float>(resolution - 1) - 1.0f;
        for (std::uint32_t x = 0; x < resolution; ++x) {
            const float u = 2.0f * static_cast<float>(x) / static_cast<float>(resolution - 1) - 1.0f;
            const float radius = std::sqrt(u * u + v * v);
            alpha.pixels[static_cast<std::size_t>(y) * resolution + x] =
                radius >= 1.0f ? 0.0f : sampleProfile(profile, radius);
        }
    }
    return alpha;
}

bool writeAlphaAsset(const std::filesystem::path& path, const AlphaAsset& asset,
                     std::string* error) {
    const auto& alpha = asset.alpha;
    const std::uint64_t pixelCount = static_cast<std::uint64_t>(alpha.width) * alpha.height;
    if (asset.name.empty() || asset.name.size() > 255 ||
        alpha.kind != AlphaKind::CustomImage ||
        alpha.width == 0 || alpha.height == 0 ||
        alpha.width > kMaximumDimension || alpha.height > kMaximumDimension ||
        pixelCount > kMaximumPixels || alpha.pixels.size() != pixelCount ||
        std::any_of(alpha.pixels.begin(), alpha.pixels.end(),
                    [](float value) { return !std::isfinite(value); })) {
        return fail(error, "The alpha asset has invalid dimensions, name, or pixel data.");
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return fail(error, "Could not create the alpha asset file.");
    out.write(kSignature, static_cast<std::streamsize>(sizeof(kSignature) - 1));
    out.put(static_cast<char>(asset.name.size()));
    out.write(asset.name.data(), static_cast<std::streamsize>(asset.name.size()));
    if (!writeU32(out, alpha.width) || !writeU32(out, alpha.height))
        return fail(error, "Could not write the alpha asset header.");
    for (const float value : alpha.pixels) {
        const auto byte = static_cast<unsigned char>(
            std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
        out.put(static_cast<char>(byte));
    }
    if (!out) return fail(error, "Could not finish writing the alpha asset.");
    return true;
}

bool readAlphaAsset(const std::filesystem::path& path, AlphaAsset& asset,
                    std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return fail(error, "Could not open the alpha asset file.");
    char signature[sizeof(kSignature) - 1]{};
    in.read(signature, static_cast<std::streamsize>(sizeof(signature)));
    if (!in || !std::equal(std::begin(signature), std::end(signature), std::begin(kSignature)))
        return fail(error, "The file is not a supported SculptForge alpha asset.");

    const int nameLength = in.get();
    if (nameLength <= 0 || nameLength > 255) return fail(error, "The alpha asset name is invalid.");
    AlphaAsset loaded;
    loaded.name.resize(static_cast<std::size_t>(nameLength));
    in.read(loaded.name.data(), nameLength);
    if (!in || !readU32(in, loaded.alpha.width) || !readU32(in, loaded.alpha.height))
        return fail(error, "The alpha asset header is incomplete.");
    const std::uint64_t pixelCount =
        static_cast<std::uint64_t>(loaded.alpha.width) * loaded.alpha.height;
    if (loaded.alpha.width == 0 || loaded.alpha.height == 0 ||
        loaded.alpha.width > kMaximumDimension || loaded.alpha.height > kMaximumDimension ||
        pixelCount > kMaximumPixels) {
        return fail(error, "The alpha asset dimensions exceed supported limits.");
    }

    loaded.alpha.kind = AlphaKind::CustomImage;
    loaded.alpha.pixels.resize(static_cast<std::size_t>(pixelCount));
    for (float& value : loaded.alpha.pixels) {
        const int byte = in.get();
        if (byte == std::char_traits<char>::eof())
            return fail(error, "The alpha asset pixel data is truncated.");
        value = static_cast<float>(static_cast<unsigned char>(byte)) / 255.0f;
    }
    if (in.peek() != std::char_traits<char>::eof())
        return fail(error, "The alpha asset contains unexpected trailing data.");
    asset = std::move(loaded);
    return true;
}

}  // namespace sculptforge
