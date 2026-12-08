#include "io/StlIO.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace sculptforge {

namespace {

constexpr std::uint32_t kMaxStlTriangles = 10000000;
constexpr float kWeldTolerance = 1e-5f;

struct QuantizedKey {
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t z = 0;

    bool operator==(const QuantizedKey& rhs) const noexcept = default;
};

struct QuantizedKeyHash {
    std::size_t operator()(const QuantizedKey& k) const noexcept {
        std::size_t h = static_cast<std::size_t>(k.x) * 73856093u;
        h ^= static_cast<std::size_t>(k.y) * 19349663u;
        h ^= static_cast<std::size_t>(k.z) * 83492791u;
        return h;
    }
};

class VertexWelder {
public:
    explicit VertexWelder(Mesh& mesh) : m_mesh(mesh) {}

    std::uint32_t addVertex(const Vec3& v) {
        constexpr double kInvTol = 1.0 / static_cast<double>(kWeldTolerance);
        const QuantizedKey key{
            static_cast<std::int64_t>(std::llround(static_cast<double>(v.x) * kInvTol)),
            static_cast<std::int64_t>(std::llround(static_cast<double>(v.y) * kInvTol)),
            static_cast<std::int64_t>(std::llround(static_cast<double>(v.z) * kInvTol)),
        };
        if (const auto it = m_map.find(key); it != m_map.end()) {
            return it->second;
        }
        const auto idx = static_cast<std::uint32_t>(m_mesh.vertices.size());
        m_mesh.vertices.push_back(v);
        m_map.emplace(key, idx);
        return idx;
    }

private:
    Mesh& m_mesh;
    std::unordered_map<QuantizedKey, std::uint32_t, QuantizedKeyHash> m_map;
};

std::uint32_t readLeU32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

float readLeF32(const std::uint8_t* p) noexcept {
    const std::uint32_t bits = readLeU32(p);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(float));
    return value;
}

void writeLeU32(std::ostream& out, std::uint32_t v) {
    const char bytes[4] = {
        static_cast<char>(v & 0xFFu),
        static_cast<char>((v >> 8) & 0xFFu),
        static_cast<char>((v >> 16) & 0xFFu),
        static_cast<char>((v >> 24) & 0xFFu),
    };
    out.write(bytes, 4);
}

void writeLeF32(std::ostream& out, float f) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(float));
    writeLeU32(out, bits);
}

IoResult<Mesh> parseBinaryStl(const std::string& data) {
    if (data.size() < 84) {
        return IoResult<Mesh>::failure("Binary STL data is truncated.");
    }
    const auto* raw = reinterpret_cast<const std::uint8_t*>(data.data());
    const std::uint32_t triCount = readLeU32(raw + 80);
    if (triCount == 0) {
        return IoResult<Mesh>::failure("Binary STL contains zero triangles.");
    }
    if (triCount > kMaxStlTriangles) {
        return IoResult<Mesh>::failure("Binary STL triangle count exceeds Phase 1 safety limit.");
    }
    const std::uint64_t expectedSize = 84ull + static_cast<std::uint64_t>(triCount) * 50ull;
    if (data.size() != expectedSize) {
        return IoResult<Mesh>::failure("Binary STL size does not match declared triangle count.");
    }

    Mesh mesh;
    mesh.indices.reserve(static_cast<std::size_t>(triCount) * 3u);
    VertexWelder welder(mesh);

    for (std::uint32_t t = 0; t < triCount; ++t) {
        const std::uint8_t* facet = raw + 84 + static_cast<std::size_t>(t) * 50u;
        Vec3 v[3];
        for (int k = 0; k < 3; ++k) {
            const std::uint8_t* vp = facet + 12 + k * 12;
            v[k] = Vec3{readLeF32(vp), readLeF32(vp + 4), readLeF32(vp + 8)};
            if (!isFinite(v[k])) {
                return IoResult<Mesh>::failure("Binary STL contains non-finite vertex coordinates.");
            }
        }
        const std::uint32_t i0 = welder.addVertex(v[0]);
        const std::uint32_t i1 = welder.addVertex(v[1]);
        const std::uint32_t i2 = welder.addVertex(v[2]);
        if (i0 != i1 && i1 != i2 && i2 != i0) {
            mesh.indices.push_back(i0);
            mesh.indices.push_back(i1);
            mesh.indices.push_back(i2);
        }
    }

    if (mesh.empty()) {
        return IoResult<Mesh>::failure("Binary STL contains no valid non-degenerate triangles.");
    }
    rebuildDerivedData(mesh);
    return IoResult<Mesh>::success(std::move(mesh));
}

IoResult<Mesh> parseAsciiStl(const std::string& data) {
    std::istringstream iss(data);
    std::string line;
    Mesh mesh;
    VertexWelder welder(mesh);
    std::vector<Vec3> facetVerts;
    bool sawSolid = false;
    bool sawEndSolid = false;

    while (std::getline(iss, line)) {
        std::istringstream lss(line);
        std::string word;
        if (!(lss >> word)) {
            continue;
        }
        if (word == "solid") {
            sawSolid = true;
        } else if (word == "endsolid") {
            sawEndSolid = true;
        } else if (word == "vertex") {
            float x = 0.0f;
            float y = 0.0f;
            float z = 0.0f;
            if (!(lss >> x >> y >> z)) {
                return IoResult<Mesh>::failure("Malformed vertex line in ASCII STL.");
            }
            const Vec3 v{x, y, z};
            if (!isFinite(v)) {
                return IoResult<Mesh>::failure("Non-finite vertex coordinate in ASCII STL.");
            }
            facetVerts.push_back(v);
        } else if (word == "endfacet") {
            if (facetVerts.size() != 3) {
                return IoResult<Mesh>::failure("ASCII STL facet does not contain exactly 3 vertices.");
            }
            if (mesh.triangleCount() >= kMaxStlTriangles) {
                return IoResult<Mesh>::failure("ASCII STL triangle count exceeds Phase 1 safety limit.");
            }
            const std::uint32_t i0 = welder.addVertex(facetVerts[0]);
            const std::uint32_t i1 = welder.addVertex(facetVerts[1]);
            const std::uint32_t i2 = welder.addVertex(facetVerts[2]);
            if (i0 != i1 && i1 != i2 && i2 != i0) {
                mesh.indices.push_back(i0);
                mesh.indices.push_back(i1);
                mesh.indices.push_back(i2);
            }
            facetVerts.clear();
        }
    }

    if (!sawSolid || !sawEndSolid || !facetVerts.empty() || mesh.empty()) {
        return IoResult<Mesh>::failure("Malformed or empty ASCII STL file.");
    }

    rebuildDerivedData(mesh);
    return IoResult<Mesh>::success(std::move(mesh));
}

}  // namespace

IoResult<Mesh> readStl(std::istream& in) {
    std::ostringstream buffer;
    buffer << in.rdbuf();
    const std::string data = buffer.str();
    if (data.empty()) {
        return IoResult<Mesh>::failure("STL input is empty.");
    }

    // Check binary STL exact byte length first (some binary STLs start with "solid").
    if (data.size() >= 84) {
        const auto* raw = reinterpret_cast<const std::uint8_t*>(data.data());
        const std::uint32_t triCount = readLeU32(raw + 80);
        const std::uint64_t expectedBinarySize = 84ull + static_cast<std::uint64_t>(triCount) * 50ull;
        if (triCount > 0 && expectedBinarySize == data.size()) {
            return parseBinaryStl(data);
        }
    }

    if (data.rfind("solid", 0) == 0) {
        return parseAsciiStl(data);
    }

    return parseBinaryStl(data);
}

IoStatus writeBinaryStl(std::ostream& out, const Mesh& mesh) {
    if (mesh.empty()) {
        return IoStatus::failure("Cannot export an empty mesh to STL.");
    }
    const std::size_t triCount = mesh.triangleCount();
    if (triCount > kMaxStlTriangles) {
        return IoStatus::failure("Mesh triangle count exceeds STL export limit.");
    }

    std::array<char, 80> header{};
    constexpr const char kLabel[] = "SculptForge Binary STL";
    std::memcpy(header.data(), kLabel, sizeof(kLabel) - 1);
    out.write(header.data(), static_cast<std::streamsize>(header.size()));
    writeLeU32(out, static_cast<std::uint32_t>(triCount));

    for (std::size_t t = 0; t < triCount; ++t) {
        const Vec3& v0 = mesh.vertices[mesh.indices[t * 3 + 0]];
        const Vec3& v1 = mesh.vertices[mesh.indices[t * 3 + 1]];
        const Vec3& v2 = mesh.vertices[mesh.indices[t * 3 + 2]];
        if (!isFinite(v0) || !isFinite(v1) || !isFinite(v2)) {
            return IoStatus::failure("Mesh contains non-finite vertex coordinates.");
        }
        const Vec3 n = normalizedOrZero(cross(v1 - v0, v2 - v0));
        writeLeF32(out, n.x);
        writeLeF32(out, n.y);
        writeLeF32(out, n.z);

        writeLeF32(out, v0.x);
        writeLeF32(out, v0.y);
        writeLeF32(out, v0.z);

        writeLeF32(out, v1.x);
        writeLeF32(out, v1.y);
        writeLeF32(out, v1.z);

        writeLeF32(out, v2.x);
        writeLeF32(out, v2.y);
        writeLeF32(out, v2.z);

        const char attr[2] = {0, 0};
        out.write(attr, 2);
    }

    if (!out.good()) {
        return IoStatus::failure("I/O error while writing binary STL output.");
    }
    return IoStatus::success();
}

}  // namespace sculptforge
