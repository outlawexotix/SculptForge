#include "io/FbxAsciiIO.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace sculptforge {

namespace {

constexpr std::size_t kMaxFbxVertices = 5000000;
constexpr std::size_t kMaxFbxIndices = 30000000;

bool extractArrayAfterColon(const std::string& block, const std::string& key, std::string& out) {
    const std::size_t kPos = block.find(key);
    if (kPos == std::string::npos) {
        return false;
    }
    const std::size_t aPos = block.find("a:", kPos);
    if (aPos == std::string::npos) {
        return false;
    }
    const std::size_t closeBrace = block.find('}', aPos);
    if (closeBrace == std::string::npos) {
        return false;
    }
    out = block.substr(aPos + 2, closeBrace - (aPos + 2));
    return true;
}

}  // namespace

IoStatus writeFbxAscii(std::ostream& out, const Document& document) {
    if (document.subTools().empty()) {
        return IoStatus::failure("Cannot export an empty document to FBX ASCII.");
    }

    out << "; FBX 7.4.0 project file\n"
        << "; Created by SculptForge\n"
        << "FBXHeaderExtension:  {\n"
        << "    FBXHeaderVersion: 1003\n"
        << "    FBXVersion: 7400\n"
        << "}\n\n"
        << "Objects:  {\n";

    out << std::fixed << std::setprecision(6);
    for (std::size_t sIdx = 0; sIdx < document.subTools().size(); ++sIdx) {
        const SubTool& st = document.subTools()[sIdx];
        const Mesh& mesh = st.mesh;
        if (mesh.empty()) {
            continue;
        }
        const std::uint64_t geomId = 100000 + sIdx;
        out << "    Geometry: " << geomId << ", \"Geometry::" << st.name << "\", \"Mesh\" {\n";

        out << "        Vertices: *" << (mesh.vertices.size() * 3u) << " {\n            a: ";
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            if (!isFinite(mesh.vertices[i])) {
                return IoStatus::failure("Non-finite vertex during FBX ASCII export.");
            }
            if (i > 0) out << ',';
            out << mesh.vertices[i].x << ',' << mesh.vertices[i].y << ',' << mesh.vertices[i].z;
        }
        out << "\n        }\n";

        const std::size_t triCount = mesh.triangleCount();
        out << "        PolygonVertexIndex: *" << mesh.indices.size() << " {\n            a: ";
        for (std::size_t t = 0; t < triCount; ++t) {
            if (t > 0) out << ',';
            const std::int64_t i0 = static_cast<std::int64_t>(mesh.indices[t * 3 + 0]);
            const std::int64_t i1 = static_cast<std::int64_t>(mesh.indices[t * 3 + 1]);
            // FBX marks the final vertex of each polygon by bitwise-inverting its index (-(idx+1)).
            const std::int64_t i2 = -static_cast<std::int64_t>(mesh.indices[t * 3 + 2]) - 1;
            out << i0 << ',' << i1 << ',' << i2;
        }
        out << "\n        }\n";

        if (mesh.uvs.size() == mesh.vertices.size()) {
            out << "        LayerElementUV: 0 {\n"
                << "            MappingInformationType: \"ByVertice\"\n"
                << "            ReferenceInformationType: \"Direct\"\n"
                << "            UV: *" << (mesh.uvs.size() * 2u) << " {\n                a: ";
            for (std::size_t i = 0; i < mesh.uvs.size(); ++i) {
                if (i > 0) out << ',';
                out << mesh.uvs[i].u << ',' << mesh.uvs[i].v;
            }
            out << "\n            }\n        }\n";
        }

        out << "    }\n";
    }

    out << "}\n";
    if (!out.good()) {
        return IoStatus::failure("I/O error while writing FBX ASCII file.");
    }
    return IoStatus::success();
}

IoResult<Document> readFbxAscii(std::istream& in) {
    std::ostringstream buf;
    buf << in.rdbuf();
    const std::string src = buf.str();
    if (src.find("FBX") == std::string::npos || src.find("Geometry:") == std::string::npos) {
        return IoResult<Document>::failure(
            "Not a valid FBX ASCII file (binary FBX requires external conversion to OBJ/PLY/USDA/FBX ASCII).");
    }

    std::vector<SubTool> subTools;
    std::size_t searchPos = 0;
    std::uint64_t nextId = 1;

    while (true) {
        const std::size_t gPos = src.find("Geometry:", searchPos);
        if (gPos == std::string::npos) {
            break;
        }
        const std::size_t braceOpen = src.find('{', gPos);
        if (braceOpen == std::string::npos) {
            return IoResult<Document>::failure("Malformed Geometry block in FBX ASCII.");
        }

        int depth = 0;
        std::size_t braceClose = std::string::npos;
        for (std::size_t i = braceOpen; i < src.size(); ++i) {
            if (src[i] == '{') ++depth;
            else if (src[i] == '}') {
                --depth;
                if (depth == 0) {
                    braceClose = i;
                    break;
                }
            }
        }
        if (braceClose == std::string::npos) {
            return IoResult<Document>::failure("Unterminated Geometry block in FBX ASCII.");
        }

        const std::string headerLine = src.substr(gPos, braceOpen - gPos);
        std::string name = "FBXMesh_" + std::to_string(nextId);
        if (const std::size_t tag = headerLine.find("Geometry::"); tag != std::string::npos) {
            const std::size_t endQ = headerLine.find('"', tag + 10);
            if (endQ != std::string::npos && endQ > tag + 10) {
                name = headerLine.substr(tag + 10, endQ - (tag + 10));
            }
        }

        const std::string block = src.substr(braceOpen + 1, braceClose - braceOpen - 1);
        searchPos = braceClose + 1;

        std::string vertsStr, polyStr;
        if (!extractArrayAfterColon(block, "Vertices:", vertsStr) ||
            !extractArrayAfterColon(block, "PolygonVertexIndex:", polyStr)) {
            return IoResult<Document>::failure("Missing Vertices or PolygonVertexIndex in FBX ASCII.");
        }

        SubTool st;
        st.id = nextId++;
        st.name = std::move(name);

        std::replace(vertsStr.begin(), vertsStr.end(), ',', ' ');
        std::istringstream vss(vertsStr);
        float x = 0.0f, y = 0.0f, z = 0.0f;
        while (vss >> x >> y >> z) {
            const Vec3 v{x, y, z};
            if (!isFinite(v) || st.mesh.vertices.size() >= kMaxFbxVertices) {
                return IoResult<Document>::failure("Invalid or excessive vertices in FBX ASCII.");
            }
            st.mesh.vertices.push_back(v);
        }
        if (st.mesh.vertices.empty()) {
            return IoResult<Document>::failure("FBX ASCII Geometry contains no vertices.");
        }

        std::replace(polyStr.begin(), polyStr.end(), ',', ' ');
        std::istringstream pss(polyStr);
        std::vector<std::uint32_t> poly;
        long long rawIdx = 0;
        while (pss >> rawIdx) {
            const bool isEnd = (rawIdx < 0);
            const long long decoded = isEnd ? (-rawIdx - 1) : rawIdx;
            if (decoded < 0 || static_cast<std::size_t>(decoded) >= st.mesh.vertices.size()) {
                return IoResult<Document>::failure("Out-of-range polygon vertex index in FBX ASCII.");
            }
            poly.push_back(static_cast<std::uint32_t>(decoded));
            if (isEnd) {
                if (poly.size() >= 3) {
                    for (std::size_t k = 1; k + 1 < poly.size(); ++k) {
                        if (st.mesh.indices.size() + 3 > kMaxFbxIndices) {
                            return IoResult<Document>::failure("FBX ASCII triangle count exceeds limit.");
                        }
                        st.mesh.indices.push_back(poly[0]);
                        st.mesh.indices.push_back(poly[k]);
                        st.mesh.indices.push_back(poly[k + 1]);
                    }
                }
                poly.clear();
            }
        }

        std::string uvStr;
        if (extractArrayAfterColon(block, "UV:", uvStr)) {
            std::replace(uvStr.begin(), uvStr.end(), ',', ' ');
            std::istringstream uss(uvStr);
            std::vector<Vec2> uvs;
            float u = 0.0f, v = 0.0f;
            while (uss >> u >> v) {
                if (std::isfinite(u) && std::isfinite(v)) {
                    uvs.push_back(Vec2{u, v});
                }
            }
            if (uvs.size() == st.mesh.vertices.size()) {
                st.mesh.uvs = std::move(uvs);
            }
        }

        if (!st.mesh.empty()) {
            subTools.push_back(std::move(st));
        }
    }

    if (subTools.empty()) {
        return IoResult<Document>::failure("FBX ASCII file contains no valid mesh geometry.");
    }

    Document doc;
    doc.replaceSubTools(std::move(subTools), 0, "FBX Scene");
    doc.markSaved();
    return IoResult<Document>::success(std::move(doc));
}

}  // namespace sculptforge
