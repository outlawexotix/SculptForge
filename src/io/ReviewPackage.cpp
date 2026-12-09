#include "io/ReviewPackage.hpp"

#include "io/ObjIO.hpp"

#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <system_error>
#include <cmath>

namespace sculptforge {
namespace {

constexpr std::size_t kMaxVariations = 128;
constexpr std::size_t kMaxSubTools = 4096;
constexpr std::size_t kMaxComments = 100000;
constexpr std::size_t kMaxDrawingsPerComment = 4096;
constexpr std::size_t kMaxPointsPerStroke = 100000;

bool readVec3(std::istream& in, Vec3& v) {
    return static_cast<bool>(in >> v.x >> v.y >> v.z) && isFinite(v);
}

bool readFloat(std::istream& in, float& value) {
    return static_cast<bool>(in >> value) && std::isfinite(value);
}

std::string assetName(std::size_t variation, std::size_t subTool) {
    return "v" + std::to_string(variation) + "_s" + std::to_string(subTool) + ".obj";
}

}  // namespace

IoStatus writeReviewPackage(const std::filesystem::path& directory, const ReviewPackage& package) {
    if (directory.empty() || package.title.empty() || package.variations.empty() ||
        package.variations.size() > kMaxVariations || package.comments.size() > kMaxComments) {
        return IoStatus::failure("Review package needs a title and 1-128 variations, with supported comment counts.");
    }

    std::error_code ec;
    std::filesystem::create_directories(directory, ec);
    if (ec) return IoStatus::failure("Could not create review package directory: " + ec.message());
    const auto assets = directory / "assets";
    std::filesystem::create_directories(assets, ec);
    if (ec) return IoStatus::failure("Could not create review assets directory: " + ec.message());

    // Write meshes first. The manifest is written last, so its presence means the
    // bundle has at least reached a consistent, importable state.
    for (std::size_t vi = 0; vi < package.variations.size(); ++vi) {
        const auto& variation = package.variations[vi];
        if (variation.subTools.empty() || variation.subTools.size() > kMaxSubTools) {
            return IoStatus::failure("Each review variation must contain 1-4096 subtools.");
        }
        for (std::size_t si = 0; si < variation.subTools.size(); ++si) {
            const auto& subTool = variation.subTools[si];
            if (subTool.mesh.empty() || !subTool.transform.isFinite()) {
                return IoStatus::failure("Review subtools must have valid geometry and transforms.");
            }
            std::ofstream meshOut(assets / assetName(vi, si), std::ios::binary | std::ios::trunc);
            if (!meshOut) return IoStatus::failure("Could not write review mesh asset.");
            const IoStatus written = writeObj(meshOut, subTool.mesh);
            meshOut.close();
            if (!written || !meshOut) return IoStatus::failure(written ? "Failed closing review mesh asset." : written.error);
        }
    }

    const auto manifestPath = directory / "manifest.sfreview";
    const auto temporaryPath = directory / "manifest.sfreview.tmp";
    std::ofstream out(temporaryPath, std::ios::binary | std::ios::trunc);
    if (!out) return IoStatus::failure("Could not write review manifest.");
    out << "SCULPTFORGE_REVIEW 1\n" << std::setprecision(std::numeric_limits<float>::max_digits10);
    out << "TITLE " << std::quoted(package.title) << '\n';
    out << "SOURCE " << std::quoted(package.sourceDocument) << '\n';
    out << "CREATED " << package.createdUtcMillis << '\n';
    out << "VARIATIONS " << package.variations.size() << '\n';
    for (std::size_t vi = 0; vi < package.variations.size(); ++vi) {
        const auto& variation = package.variations[vi];
        out << "VARIATION " << std::quoted(variation.name) << ' ' << variation.subTools.size() << '\n';
        for (std::size_t si = 0; si < variation.subTools.size(); ++si) {
            const auto& subTool = variation.subTools[si];
            const auto& t = subTool.transform;
            out << "SUBTOOL " << std::quoted(subTool.name)
                << ' ' << t.position.x << ' ' << t.position.y << ' ' << t.position.z
                << ' ' << t.rotationDegrees.x << ' ' << t.rotationDegrees.y << ' ' << t.rotationDegrees.z
                << ' ' << t.scale.x << ' ' << t.scale.y << ' ' << t.scale.z
                << ' ' << std::quoted(std::string("assets/") + assetName(vi, si)) << '\n';
        }
    }
    out << "COMMENTS " << package.comments.size() << '\n';
    for (const auto& comment : package.comments) {
        if (!isFinite(comment.anchorPosition) || !isFinite(comment.anchorNormal) ||
            !isFinite(comment.camera.target) || !std::isfinite(comment.camera.yaw) ||
            !std::isfinite(comment.camera.pitch) || !std::isfinite(comment.camera.distance) ||
            comment.drawings.size() > kMaxDrawingsPerComment) {
            return IoStatus::failure("Review comments contain unsupported annotation data.");
        }
        out << "COMMENT " << comment.id << ' ' << comment.createdUtcMillis
            << ' ' << std::quoted(comment.author) << ' ' << std::quoted(comment.text)
            << ' ' << comment.anchorPosition.x << ' ' << comment.anchorPosition.y << ' ' << comment.anchorPosition.z
            << ' ' << comment.anchorNormal.x << ' ' << comment.anchorNormal.y << ' ' << comment.anchorNormal.z
            << ' ' << std::quoted(comment.camera.name)
            << ' ' << comment.camera.target.x << ' ' << comment.camera.target.y << ' ' << comment.camera.target.z
            << ' ' << comment.camera.yaw << ' ' << comment.camera.pitch << ' ' << comment.camera.distance
            << ' ' << comment.drawings.size() << '\n';
        for (const auto& drawing : comment.drawings) {
            if (drawing.points.size() > kMaxPointsPerStroke) return IoStatus::failure("Review drawing is too large.");
            out << "DRAWING " << drawing.points.size();
            for (const auto& point : drawing.points) {
                if (!isFinite(point)) return IoStatus::failure("Review drawing contains a non-finite point.");
                out << ' ' << point.x << ' ' << point.y << ' ' << point.z;
            }
            out << '\n';
        }
    }
    out << "END_REVIEW\n";
    out.close();
    if (!out) return IoStatus::failure("Failed writing review manifest.");
    std::filesystem::rename(temporaryPath, manifestPath, ec);
    if (ec) {
        // Windows rename does not replace an existing file.
        std::error_code removeError;
        std::filesystem::remove(manifestPath, removeError);
        ec.clear();
        std::filesystem::rename(temporaryPath, manifestPath, ec);
    }
    if (ec) return IoStatus::failure("Could not finalize review manifest: " + ec.message());
    return IoStatus::success();
}

IoResult<ReviewPackage> readReviewPackage(const std::filesystem::path& directory) {
    std::ifstream in(directory / "manifest.sfreview", std::ios::binary);
    if (!in) return IoResult<ReviewPackage>::failure("Could not open review manifest.");
    std::string magic;
    unsigned version = 0;
    if (!(in >> magic >> version) || magic != "SCULPTFORGE_REVIEW" || version != 1) {
        return IoResult<ReviewPackage>::failure("Unsupported or malformed review package version.");
    }
    ReviewPackage package;
    std::string key;
    if (!(in >> key >> std::quoted(package.title)) || key != "TITLE" || package.title.empty() ||
        !(in >> key >> std::quoted(package.sourceDocument)) || key != "SOURCE" ||
        !(in >> key >> package.createdUtcMillis) || key != "CREATED") {
        return IoResult<ReviewPackage>::failure("Malformed review package header.");
    }
    std::size_t variationCount = 0;
    if (!(in >> key >> variationCount) || key != "VARIATIONS" || variationCount == 0 || variationCount > kMaxVariations) {
        return IoResult<ReviewPackage>::failure("Review package has an invalid variation count.");
    }
    for (std::size_t vi = 0; vi < variationCount; ++vi) {
        ReviewVariation variation;
        std::size_t subToolCount = 0;
        if (!(in >> key >> std::quoted(variation.name) >> subToolCount) || key != "VARIATION" ||
            subToolCount == 0 || subToolCount > kMaxSubTools) {
            return IoResult<ReviewPackage>::failure("Malformed review variation.");
        }
        for (std::size_t si = 0; si < subToolCount; ++si) {
            ReviewSubTool subTool;
            std::string asset;
            auto& t = subTool.transform;
            if (!(in >> key >> std::quoted(subTool.name)
                  >> t.position.x >> t.position.y >> t.position.z
                  >> t.rotationDegrees.x >> t.rotationDegrees.y >> t.rotationDegrees.z
                  >> t.scale.x >> t.scale.y >> t.scale.z >> std::quoted(asset)) || key != "SUBTOOL" ||
                !t.isFinite() || asset != std::string("assets/") + assetName(vi, si)) {
                return IoResult<ReviewPackage>::failure("Malformed or unsafe review subtool asset reference.");
            }
            std::ifstream meshIn(directory / "assets" / assetName(vi, si), std::ios::binary);
            if (!meshIn) return IoResult<ReviewPackage>::failure("A review mesh asset is missing.");
            auto mesh = readObj(meshIn);
            if (!mesh) return IoResult<ReviewPackage>::failure("Could not load review mesh: " + mesh.error);
            subTool.mesh = std::move(*mesh.value);
            variation.subTools.push_back(std::move(subTool));
        }
        package.variations.push_back(std::move(variation));
    }
    std::size_t commentCount = 0;
    if (!(in >> key >> commentCount) || key != "COMMENTS" || commentCount > kMaxComments) {
        return IoResult<ReviewPackage>::failure("Review package has an invalid comment count.");
    }
    for (std::size_t ci = 0; ci < commentCount; ++ci) {
        ReviewComment comment;
        std::size_t drawingCount = 0;
        if (!(in >> key >> comment.id >> comment.createdUtcMillis
              >> std::quoted(comment.author) >> std::quoted(comment.text)
              >> comment.anchorPosition.x >> comment.anchorPosition.y >> comment.anchorPosition.z
              >> comment.anchorNormal.x >> comment.anchorNormal.y >> comment.anchorNormal.z
              >> std::quoted(comment.camera.name)
              >> comment.camera.target.x >> comment.camera.target.y >> comment.camera.target.z
              >> comment.camera.yaw >> comment.camera.pitch >> comment.camera.distance >> drawingCount) || key != "COMMENT" ||
            !isFinite(comment.anchorPosition) || !isFinite(comment.anchorNormal) || !isFinite(comment.camera.target) ||
            !std::isfinite(comment.camera.yaw) || !std::isfinite(comment.camera.pitch) ||
            !std::isfinite(comment.camera.distance) || drawingCount > kMaxDrawingsPerComment) {
            return IoResult<ReviewPackage>::failure("Malformed review comment or camera snapshot.");
        }
        for (std::size_t di = 0; di < drawingCount; ++di) {
            ReviewStroke stroke;
            std::size_t pointCount = 0;
            if (!(in >> key >> pointCount) || key != "DRAWING" || pointCount > kMaxPointsPerStroke) {
                return IoResult<ReviewPackage>::failure("Malformed review drawing annotation.");
            }
            stroke.points.resize(pointCount);
            for (auto& point : stroke.points) {
                if (!readVec3(in, point)) return IoResult<ReviewPackage>::failure("Invalid point in review drawing.");
            }
            comment.drawings.push_back(std::move(stroke));
        }
        package.comments.push_back(std::move(comment));
    }
    if (!(in >> key) || key != "END_REVIEW") return IoResult<ReviewPackage>::failure("Review manifest is truncated.");
    return IoResult<ReviewPackage>::success(std::move(package));
}

}  // namespace sculptforge
