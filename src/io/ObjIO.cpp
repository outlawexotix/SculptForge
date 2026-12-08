#include "io/ObjIO.hpp"

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace sculptforge {

namespace {

constexpr std::size_t kMaxObjVertices = 5000000;
constexpr std::size_t kMaxObjIndices = 30000000;

bool parseFaceVertexIndex(const std::string& token, std::size_t vertexCount, std::uint32_t& outIndex) {
    const std::size_t slashPos = token.find('/');
    const std::string indexStr = (slashPos == std::string::npos) ? token : token.substr(0, slashPos);
    if (indexStr.empty()) {
        return false;
    }

    long long raw = 0;
    try {
        std::size_t consumed = 0;
        raw = std::stoll(indexStr, &consumed, 10);
        if (consumed != indexStr.size()) {
            return false;
        }
    } catch (...) {
        return false;
    }

    if (raw == 0) {
        return false;
    }

    long long resolved = 0;
    if (raw > 0) {
        resolved = raw - 1;
    } else {
        resolved = static_cast<long long>(vertexCount) + raw;
    }

    if (resolved < 0 || static_cast<std::size_t>(resolved) >= vertexCount) {
        return false;
    }
    outIndex = static_cast<std::uint32_t>(resolved);
    return true;
}

}  // namespace

IoResult<Mesh> readObj(std::istream& in) {
    Mesh mesh;
    std::vector<Vec2> parsedUvs;
    bool hasUvs = false;
    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(in, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::size_t commentPos = line.find('#');
        if (commentPos != std::string::npos) {
            line.erase(commentPos);
        }

        std::istringstream iss(line);
        std::string keyword;
        if (!(iss >> keyword)) {
            continue;
        }

        if (keyword == "v") {
            if (mesh.vertices.size() >= kMaxObjVertices) {
                return IoResult<Mesh>::failure("OBJ vertex count exceeds Phase 1 safety limit.");
            }
            float x = 0.0f;
            float y = 0.0f;
            float z = 0.0f;
            if (!(iss >> x >> y >> z)) {
                return IoResult<Mesh>::failure(
                    "Malformed vertex definition at OBJ line " + std::to_string(lineNumber) + ".");
            }
            const Vec3 v{x, y, z};
            if (!isFinite(v)) {
                return IoResult<Mesh>::failure(
                    "Non-finite vertex coordinate at OBJ line " + std::to_string(lineNumber) + ".");
            }
            mesh.vertices.push_back(v);
            // Optional ZBrush/MeshLab per-vertex RGB colors: v x y z r g b
            float r = 0.0f, g = 0.0f, b = 0.0f;
            if (iss >> r >> g >> b) {
                const Vec3 c{r, g, b};
                if (isFinite(c)) {
                    mesh.colors.push_back(Vec3{
                        std::clamp(c.x, 0.0f, 1.0f),
                        std::clamp(c.y, 0.0f, 1.0f),
                        std::clamp(c.z, 0.0f, 1.0f),
                    });
                } else {
                    mesh.colors.push_back(Mesh::kDefaultClayColor);
                }
            } else {
                mesh.colors.push_back(Mesh::kDefaultClayColor);
            }
        } else if (keyword == "vt") {
            float u = 0.0f, v = 0.0f;
            if ((iss >> u >> v) && std::isfinite(u) && std::isfinite(v)) {
                parsedUvs.push_back(Vec2{u, v});
            }
        } else if (keyword == "f") {
            std::vector<std::uint32_t> faceIndices;
            std::string token;
            while (iss >> token) {
                std::uint32_t idx = 0;
                if (!parseFaceVertexIndex(token, mesh.vertices.size(), idx)) {
                    return IoResult<Mesh>::failure(
                        "Invalid face index '" + token + "' at OBJ line " + std::to_string(lineNumber) + ".");
                }
                // Bind optional vt index (v/vt or v/vt/vn) onto vertex idx
                const std::size_t slash1 = token.find('/');
                if (slash1 != std::string::npos && !parsedUvs.empty()) {
                    const std::size_t slash2 = token.find('/', slash1 + 1);
                    const std::string vtStr = (slash2 == std::string::npos)
                                                  ? token.substr(slash1 + 1)
                                                  : token.substr(slash1 + 1, slash2 - slash1 - 1);
                    std::uint32_t vtIdx = 0;
                    if (!vtStr.empty() && parseFaceVertexIndex(vtStr, parsedUvs.size(), vtIdx)) {
                        if (mesh.uvs.size() < mesh.vertices.size()) {
                            mesh.uvs.resize(mesh.vertices.size());
                        }
                        mesh.uvs[idx] = parsedUvs[vtIdx];
                        hasUvs = true;
                    }
                }
                faceIndices.push_back(idx);
            }
            if (faceIndices.size() < 3) {
                return IoResult<Mesh>::failure(
                    "Face with fewer than 3 vertices at OBJ line " + std::to_string(lineNumber) + ".");
            }

            // Fan-triangulate polygon faces.
            for (std::size_t i = 1; i + 1 < faceIndices.size(); ++i) {
                const std::uint32_t i0 = faceIndices[0];
                const std::uint32_t i1 = faceIndices[i];
                const std::uint32_t i2 = faceIndices[i + 1];
                if (i0 == i1 || i1 == i2 || i2 == i0) {
                    continue;
                }
                if (mesh.indices.size() + 3 > kMaxObjIndices) {
                    return IoResult<Mesh>::failure("OBJ triangle count exceeds Phase 1 safety limit.");
                }
                mesh.indices.push_back(i0);
                mesh.indices.push_back(i1);
                mesh.indices.push_back(i2);
            }
        }
    }

    if (mesh.empty()) {
        return IoResult<Mesh>::failure("OBJ file contains no valid triangle geometry.");
    }

    if (hasUvs && mesh.uvs.size() < mesh.vertices.size()) {
        mesh.uvs.resize(mesh.vertices.size());
    }
    rebuildDerivedData(mesh);
    return IoResult<Mesh>::success(std::move(mesh));
}

IoStatus writeObj(std::ostream& out, const Mesh& mesh) {
    if (mesh.empty()) {
        return IoStatus::failure("Cannot export an empty mesh to OBJ.");
    }

    bool hasCustomColors = false;
    if (mesh.colors.size() == mesh.vertices.size()) {
        for (const Vec3& c : mesh.colors) {
            if (lengthSq(c - Mesh::kDefaultClayColor) > 1e-5f) {
                hasCustomColors = true;
                break;
            }
        }
    }

    out << "# SculptForge OBJ export\n";
    out << std::fixed << std::setprecision(6);
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const Vec3& v = mesh.vertices[i];
        if (!isFinite(v)) {
            return IoStatus::failure("Mesh contains non-finite vertex coordinates.");
        }
        out << "v " << v.x << ' ' << v.y << ' ' << v.z;
        if (hasCustomColors) {
            const Vec3& c = mesh.colors[i];
            out << ' ' << std::clamp(c.x, 0.0f, 1.0f)
                << ' ' << std::clamp(c.y, 0.0f, 1.0f)
                << ' ' << std::clamp(c.z, 0.0f, 1.0f);
        }
        out << '\n';
    }

    const bool writeUvs = (mesh.uvs.size() == mesh.vertices.size());
    if (writeUvs) {
        for (const Vec2& uv : mesh.uvs) {
            out << "vt " << uv.u << ' ' << uv.v << '\n';
        }
    }

    const std::size_t triCount = mesh.triangleCount();
    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = mesh.indices[t * 3 + 0] + 1;
        const std::uint32_t i1 = mesh.indices[t * 3 + 1] + 1;
        const std::uint32_t i2 = mesh.indices[t * 3 + 2] + 1;
        if (writeUvs) {
            out << "f " << i0 << '/' << i0 << ' ' << i1 << '/' << i1 << ' ' << i2 << '/' << i2 << '\n';
        } else {
            out << "f " << i0 << ' ' << i1 << ' ' << i2 << '\n';
        }
    }

    if (!out.good()) {
        return IoStatus::failure("I/O error while writing OBJ output.");
    }
    return IoStatus::success();
}

}  // namespace sculptforge
