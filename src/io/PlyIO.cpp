#include "io/PlyIO.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace sculptforge {

namespace {

constexpr std::size_t kMaxPlyVertices = 5000000;
constexpr std::size_t kMaxPlyFaces = 10000000;

enum class PlyScalarType {
    Int8,
    UInt8,
    Int16,
    UInt16,
    Int32,
    UInt32,
    Float32,
    Float64,
    Unknown,
};

PlyScalarType parseScalarType(const std::string& t) {
    if (t == "char" || t == "int8") return PlyScalarType::Int8;
    if (t == "uchar" || t == "uint8") return PlyScalarType::UInt8;
    if (t == "short" || t == "int16") return PlyScalarType::Int16;
    if (t == "ushort" || t == "uint16") return PlyScalarType::UInt16;
    if (t == "int" || t == "int32") return PlyScalarType::Int32;
    if (t == "uint" || t == "uint32") return PlyScalarType::UInt32;
    if (t == "float" || t == "float32") return PlyScalarType::Float32;
    if (t == "double" || t == "float64") return PlyScalarType::Float64;
    return PlyScalarType::Unknown;
}

bool readBinaryScalar(std::istream& in, PlyScalarType type, double& out) {
    switch (type) {
        case PlyScalarType::Int8: {
            std::int8_t v = 0;
            if (!in.read(reinterpret_cast<char*>(&v), 1)) return false;
            out = static_cast<double>(v);
            return true;
        }
        case PlyScalarType::UInt8: {
            std::uint8_t v = 0;
            if (!in.read(reinterpret_cast<char*>(&v), 1)) return false;
            out = static_cast<double>(v);
            return true;
        }
        case PlyScalarType::Int16: {
            std::int16_t v = 0;
            if (!in.read(reinterpret_cast<char*>(&v), 2)) return false;
            out = static_cast<double>(v);
            return true;
        }
        case PlyScalarType::UInt16: {
            std::uint16_t v = 0;
            if (!in.read(reinterpret_cast<char*>(&v), 2)) return false;
            out = static_cast<double>(v);
            return true;
        }
        case PlyScalarType::Int32: {
            std::int32_t v = 0;
            if (!in.read(reinterpret_cast<char*>(&v), 4)) return false;
            out = static_cast<double>(v);
            return true;
        }
        case PlyScalarType::UInt32: {
            std::uint32_t v = 0;
            if (!in.read(reinterpret_cast<char*>(&v), 4)) return false;
            out = static_cast<double>(v);
            return true;
        }
        case PlyScalarType::Float32: {
            float v = 0.0f;
            if (!in.read(reinterpret_cast<char*>(&v), 4)) return false;
            out = static_cast<double>(v);
            return true;
        }
        case PlyScalarType::Float64: {
            double v = 0.0;
            if (!in.read(reinterpret_cast<char*>(&v), 8)) return false;
            out = v;
            return true;
        }
        case PlyScalarType::Unknown:
            return false;
    }
    return false;
}

struct VertexProp {
    PlyScalarType type = PlyScalarType::Unknown;
    std::string name;
};

}  // namespace

IoResult<Mesh> readPly(std::istream& in) {
    std::string line;
    if (!std::getline(in, line)) {
        return IoResult<Mesh>::failure("PLY input is empty.");
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (line != "ply") {
        return IoResult<Mesh>::failure("Not a valid PLY file (missing 'ply' header).");
    }

    bool isBinary = false;
    bool sawFormat = false;
    bool sawEndHeader = false;
    std::size_t vertexCount = 0;
    std::size_t faceCount = 0;
    std::string currentElement;
    std::vector<VertexProp> vertexProps;
    PlyScalarType faceCountType = PlyScalarType::UInt8;
    PlyScalarType faceIndexType = PlyScalarType::Int32;

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::istringstream iss(line);
        std::string kw;
        if (!(iss >> kw)) {
            continue;
        }
        if (kw == "end_header") {
            sawEndHeader = true;
            break;
        }
        if (kw == "format") {
            std::string fmt;
            iss >> fmt;
            if (fmt == "ascii") {
                isBinary = false;
                sawFormat = true;
            } else if (fmt == "binary_little_endian") {
                isBinary = true;
                sawFormat = true;
            } else {
                return IoResult<Mesh>::failure("Unsupported PLY format '" + fmt + "'.");
            }
        } else if (kw == "element") {
            std::size_t count = 0;
            iss >> currentElement >> count;
            if (currentElement == "vertex") {
                if (count == 0 || count > kMaxPlyVertices) {
                    return IoResult<Mesh>::failure("Invalid PLY vertex count.");
                }
                vertexCount = count;
            } else if (currentElement == "face") {
                if (count > kMaxPlyFaces) {
                    return IoResult<Mesh>::failure("PLY face count exceeds safety limit.");
                }
                faceCount = count;
            }
        } else if (kw == "property") {
            if (currentElement == "vertex") {
                std::string typeStr;
                std::string name;
                iss >> typeStr >> name;
                const PlyScalarType st = parseScalarType(typeStr);
                if (st == PlyScalarType::Unknown) {
                    return IoResult<Mesh>::failure("Unsupported PLY vertex property type '" + typeStr + "'.");
                }
                vertexProps.push_back(VertexProp{st, name});
            } else if (currentElement == "face") {
                std::string listKw;
                std::string cntTypeStr;
                std::string idxTypeStr;
                iss >> listKw >> cntTypeStr >> idxTypeStr;
                if (listKw == "list") {
                    faceCountType = parseScalarType(cntTypeStr);
                    faceIndexType = parseScalarType(idxTypeStr);
                    if (faceCountType == PlyScalarType::Unknown || faceIndexType == PlyScalarType::Unknown) {
                        return IoResult<Mesh>::failure("Unsupported PLY face list types.");
                    }
                }
            }
        }
    }

    if (!sawFormat || !sawEndHeader || vertexCount == 0 || faceCount == 0) {
        return IoResult<Mesh>::failure("Incomplete or empty PLY header.");
    }

    int idxX = -1, idxY = -1, idxZ = -1;
    int idxR = -1, idxG = -1, idxB = -1;
    for (int i = 0; i < static_cast<int>(vertexProps.size()); ++i) {
        const std::string& n = vertexProps[i].name;
        if (n == "x") idxX = i;
        else if (n == "y") idxY = i;
        else if (n == "z") idxZ = i;
        else if (n == "red" || n == "r") idxR = i;
        else if (n == "green" || n == "g") idxG = i;
        else if (n == "blue" || n == "b") idxB = i;
    }
    if (idxX < 0 || idxY < 0 || idxZ < 0) {
        return IoResult<Mesh>::failure("PLY vertex element is missing x/y/z properties.");
    }
    const bool hasColor = (idxR >= 0 && idxG >= 0 && idxB >= 0);

    Mesh mesh;
    mesh.vertices.resize(vertexCount);
    mesh.colors.assign(vertexCount, Mesh::kDefaultClayColor);

    auto normalizeColor = [&](int propIdx, double val) -> float {
        const PlyScalarType t = vertexProps[propIdx].type;
        if (t == PlyScalarType::Float32 || t == PlyScalarType::Float64) {
            return std::clamp(static_cast<float>(val), 0.0f, 1.0f);
        }
        return std::clamp(static_cast<float>(val / 255.0), 0.0f, 1.0f);
    };

    if (isBinary) {
        std::vector<double> vals(vertexProps.size());
        for (std::size_t v = 0; v < vertexCount; ++v) {
            for (std::size_t p = 0; p < vertexProps.size(); ++p) {
                if (!readBinaryScalar(in, vertexProps[p].type, vals[p])) {
                    return IoResult<Mesh>::failure("Truncated binary PLY vertex data.");
                }
            }
            const Vec3 pos{
                static_cast<float>(vals[idxX]),
                static_cast<float>(vals[idxY]),
                static_cast<float>(vals[idxZ]),
            };
            if (!isFinite(pos)) {
                return IoResult<Mesh>::failure("Non-finite vertex coordinate in binary PLY.");
            }
            mesh.vertices[v] = pos;
            if (hasColor) {
                mesh.colors[v] = Vec3{
                    normalizeColor(idxR, vals[idxR]),
                    normalizeColor(idxG, vals[idxG]),
                    normalizeColor(idxB, vals[idxB]),
                };
            }
        }

        mesh.indices.reserve(faceCount * 3u);
        for (std::size_t f = 0; f < faceCount; ++f) {
            double countD = 0.0;
            if (!readBinaryScalar(in, faceCountType, countD)) {
                return IoResult<Mesh>::failure("Truncated binary PLY face data.");
            }
            const int n = static_cast<int>(countD);
            if (n < 3 || n > 64) {
                return IoResult<Mesh>::failure("Invalid face vertex count in binary PLY.");
            }
            std::vector<std::uint32_t> face(static_cast<std::size_t>(n));
            for (int k = 0; k < n; ++k) {
                double idxD = 0.0;
                if (!readBinaryScalar(in, faceIndexType, idxD) || idxD < 0.0 ||
                    static_cast<std::size_t>(idxD) >= vertexCount) {
                    return IoResult<Mesh>::failure("Invalid face vertex index in binary PLY.");
                }
                face[static_cast<std::size_t>(k)] = static_cast<std::uint32_t>(idxD);
            }
            for (int k = 1; k + 1 < n; ++k) {
                mesh.indices.push_back(face[0]);
                mesh.indices.push_back(face[static_cast<std::size_t>(k)]);
                mesh.indices.push_back(face[static_cast<std::size_t>(k + 1)]);
            }
        }
    } else {
        std::vector<double> vals(vertexProps.size());
        for (std::size_t v = 0; v < vertexCount; ++v) {
            if (!std::getline(in, line)) {
                return IoResult<Mesh>::failure("Truncated ASCII PLY vertex section.");
            }
            std::istringstream lss(line);
            for (std::size_t p = 0; p < vertexProps.size(); ++p) {
                if (!(lss >> vals[p])) {
                    return IoResult<Mesh>::failure("Malformed ASCII PLY vertex line.");
                }
            }
            const Vec3 pos{
                static_cast<float>(vals[idxX]),
                static_cast<float>(vals[idxY]),
                static_cast<float>(vals[idxZ]),
            };
            if (!isFinite(pos)) {
                return IoResult<Mesh>::failure("Non-finite vertex coordinate in ASCII PLY.");
            }
            mesh.vertices[v] = pos;
            if (hasColor) {
                mesh.colors[v] = Vec3{
                    normalizeColor(idxR, vals[idxR]),
                    normalizeColor(idxG, vals[idxG]),
                    normalizeColor(idxB, vals[idxB]),
                };
            }
        }

        mesh.indices.reserve(faceCount * 3u);
        for (std::size_t f = 0; f < faceCount; ++f) {
            if (!std::getline(in, line)) {
                return IoResult<Mesh>::failure("Truncated ASCII PLY face section.");
            }
            std::istringstream lss(line);
            int n = 0;
            if (!(lss >> n) || n < 3 || n > 64) {
                return IoResult<Mesh>::failure("Invalid ASCII PLY face vertex count.");
            }
            std::vector<std::uint32_t> face(static_cast<std::size_t>(n));
            for (int k = 0; k < n; ++k) {
                long long idx = -1;
                if (!(lss >> idx) || idx < 0 || static_cast<std::size_t>(idx) >= vertexCount) {
                    return IoResult<Mesh>::failure("Invalid ASCII PLY face vertex index.");
                }
                face[static_cast<std::size_t>(k)] = static_cast<std::uint32_t>(idx);
            }
            for (int k = 1; k + 1 < n; ++k) {
                mesh.indices.push_back(face[0]);
                mesh.indices.push_back(face[static_cast<std::size_t>(k)]);
                mesh.indices.push_back(face[static_cast<std::size_t>(k + 1)]);
            }
        }
    }

    if (mesh.empty()) {
        return IoResult<Mesh>::failure("PLY file contains no valid triangles.");
    }
    rebuildDerivedData(mesh);
    return IoResult<Mesh>::success(std::move(mesh));
}

IoStatus writeBinaryPly(std::ostream& out, const Mesh& mesh) {
    if (mesh.empty()) {
        return IoStatus::failure("Cannot export an empty mesh to PLY.");
    }
    const std::size_t vCount = mesh.vertices.size();
    const std::size_t triCount = mesh.triangleCount();

    out << "ply\n"
        << "format binary_little_endian 1.0\n"
        << "comment SculptForge PLY export\n"
        << "element vertex " << vCount << "\n"
        << "property float x\n"
        << "property float y\n"
        << "property float z\n"
        << "property uchar red\n"
        << "property uchar green\n"
        << "property uchar blue\n"
        << "element face " << triCount << "\n"
        << "property list uchar uint vertex_indices\n"
        << "end_header\n";

    for (std::size_t i = 0; i < vCount; ++i) {
        const Vec3& v = mesh.vertices[i];
        if (!isFinite(v)) {
            return IoStatus::failure("Mesh contains non-finite vertex coordinates.");
        }
        const float pos[3] = {v.x, v.y, v.z};
        out.write(reinterpret_cast<const char*>(pos), sizeof(pos));

        const Vec3 c = (i < mesh.colors.size()) ? mesh.colors[i] : Mesh::kDefaultClayColor;
        const std::uint8_t rgb[3] = {
            static_cast<std::uint8_t>(std::clamp(c.x, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<std::uint8_t>(std::clamp(c.y, 0.0f, 1.0f) * 255.0f + 0.5f),
            static_cast<std::uint8_t>(std::clamp(c.z, 0.0f, 1.0f) * 255.0f + 0.5f),
        };
        out.write(reinterpret_cast<const char*>(rgb), sizeof(rgb));
    }

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint8_t n = 3;
        const std::uint32_t tri[3] = {
            mesh.indices[t * 3 + 0],
            mesh.indices[t * 3 + 1],
            mesh.indices[t * 3 + 2],
        };
        out.write(reinterpret_cast<const char*>(&n), 1);
        out.write(reinterpret_cast<const char*>(tri), sizeof(tri));
    }

    if (!out.good()) {
        return IoStatus::failure("I/O error while writing binary PLY output.");
    }
    return IoStatus::success();
}

}  // namespace sculptforge
