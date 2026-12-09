#pragma once

#include "core/Mesh.hpp"
#include "core/SceneSettings.hpp"
#include "core/Transform.hpp"
#include "io/IoResult.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace sculptforge {

// Portable review bundle. A bundle is a directory containing manifest.sfreview
// and deterministic OBJ assets; it has no account, network, or application dependency.
struct ReviewSubTool {
    std::string name;
    Transform transform{};
    Mesh mesh;
};

struct ReviewVariation {
    std::string name;
    std::vector<ReviewSubTool> subTools;
};

struct ReviewStroke {
    // World-space points make annotation placement independent of viewport size.
    std::vector<Vec3> points;
};

struct ReviewComment {
    std::uint64_t id = 0;
    std::string author;
    std::string text;
    std::uint64_t createdUtcMillis = 0;
    Vec3 anchorPosition{};
    Vec3 anchorNormal{0.0f, 1.0f, 0.0f};
    CameraBookmark camera{};
    std::vector<ReviewStroke> drawings;
};

struct ReviewPackage {
    std::string title;
    std::string sourceDocument;
    std::uint64_t createdUtcMillis = 0;
    std::vector<ReviewVariation> variations;
    std::vector<ReviewComment> comments;
};

// Writes/reads a portable review directory. Geometry is stored in OBJ and the
// versioned manifest stores transforms, variations, saved cameras, and feedback.
IoStatus writeReviewPackage(const std::filesystem::path& directory, const ReviewPackage& package);
IoResult<ReviewPackage> readReviewPackage(const std::filesystem::path& directory);

}  // namespace sculptforge
