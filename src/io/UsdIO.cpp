#include "io/UsdIO.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace sculptforge {

namespace {

constexpr std::size_t kMaxUsdVertices = 5000000;
constexpr std::size_t kMaxUsdIndices = 30000000;

std::string sanitizeUsdIdent(const std::string& raw, std::size_t fallbackIdx) {
    std::string out;
    out.reserve(raw.size() + 8);
    for (char ch : raw) {
        if (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_') {
            out.push_back(ch);
        } else {
            out.push_back('_');
        }
    }
    if (out.empty() || std::isdigit(static_cast<unsigned char>(out[0]))) {
        out = "SubTool_" + std::to_string(fallbackIdx) + (out.empty() ? "" : "_" + out);
    }
    return out;
}

bool extractBracketContent(const std::string& src, std::size_t searchFrom, std::string& out, std::size_t& endPos) {
    const std::size_t open = src.find('[', searchFrom);
    if (open == std::string::npos) {
        return false;
    }
    const std::size_t close = src.find(']', open + 1);
    if (close == std::string::npos) {
        return false;
    }
    out = src.substr(open + 1, close - open - 1);
    endPos = close + 1;
    return true;
}

bool parseVec3List(const std::string& text, std::vector<Vec3>& out) {
    out.clear();
    std::size_t pos = 0;
    while (pos < text.size()) {
        const std::size_t lp = text.find('(', pos);
        if (lp == std::string::npos) {
            break;
        }
        const std::size_t rp = text.find(')', lp + 1);
        if (rp == std::string::npos) {
            return false;
        }
        std::string tuple = text.substr(lp + 1, rp - lp - 1);
        std::replace(tuple.begin(), tuple.end(), ',', ' ');
        std::istringstream iss(tuple);
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (!(iss >> x >> y >> z)) {
            return false;
        }
        const Vec3 v{x, y, z};
        if (!isFinite(v) || out.size() >= kMaxUsdVertices) {
            return false;
        }
        out.push_back(v);
        pos = rp + 1;
    }
    return true;
}

bool parseVec2List(const std::string& text, std::vector<Vec2>& out) {
    out.clear();
    std::size_t pos = 0;
    while (pos < text.size()) {
        const std::size_t lp = text.find('(', pos);
        if (lp == std::string::npos) {
            break;
        }
        const std::size_t rp = text.find(')', lp + 1);
        if (rp == std::string::npos) {
            return false;
        }
        std::string tuple = text.substr(lp + 1, rp - lp - 1);
        std::replace(tuple.begin(), tuple.end(), ',', ' ');
        std::istringstream iss(tuple);
        float u = 0.0f, v = 0.0f;
        if (!(iss >> u >> v) || !std::isfinite(u) || !std::isfinite(v)) {
            return false;
        }
        out.push_back(Vec2{u, v});
        pos = rp + 1;
    }
    return true;
}

bool parseIntList(const std::string& text, std::vector<std::uint32_t>& out) {
    out.clear();
    std::string cleaned = text;
    std::replace(cleaned.begin(), cleaned.end(), ',', ' ');
    std::istringstream iss(cleaned);
    long long val = 0;
    while (iss >> val) {
        if (val < 0 || out.size() >= kMaxUsdIndices) {
            return false;
        }
        out.push_back(static_cast<std::uint32_t>(val));
    }
    return true;
}

bool parseSingleVec3AfterEq(const std::string& block, const std::string& key, Vec3& out) {
    const std::size_t kPos = block.find(key);
    if (kPos == std::string::npos) {
        return false;
    }
    const std::size_t lp = block.find('(', kPos);
    const std::size_t rp = block.find(')', lp == std::string::npos ? kPos : lp + 1);
    if (lp == std::string::npos || rp == std::string::npos) {
        return false;
    }
    std::string tuple = block.substr(lp + 1, rp - lp - 1);
    std::replace(tuple.begin(), tuple.end(), ',', ' ');
    std::istringstream iss(tuple);
    Vec3 v{};
    if (!(iss >> v.x >> v.y >> v.z) || !isFinite(v)) {
        return false;
    }
    out = v;
    return true;
}

}  // namespace

IoStatus writeUsda(std::ostream& out, const Document& document) {
    if (document.subTools().empty()) {
        return IoStatus::failure("Cannot export an empty document to OpenUSD (.usda).");
    }

    out << "#usda 1.0\n"
        << "(\n"
        << "    defaultPrim = \"SculptForgeScene\"\n"
        << "    upAxis = \"Y\"\n"
        << ")\n\n"
        << "def Xform \"SculptForgeScene\"\n"
        << "{\n";

    out << std::fixed << std::setprecision(6);
    for (std::size_t sIdx = 0; sIdx < document.subTools().size(); ++sIdx) {
        const SubTool& st = document.subTools()[sIdx];
        const Mesh& mesh = st.mesh;
        if (mesh.empty()) {
            continue;
        }
        const std::string primName = sanitizeUsdIdent(st.name, sIdx);
        out << "    def Mesh \"" << primName << "\"\n"
            << "    {\n";

        out << "        double3 xformOp:translate = (" << st.transform.position.x << ", "
            << st.transform.position.y << ", " << st.transform.position.z << ")\n";
        out << "        float3 xformOp:rotateXYZ = (" << st.transform.rotationDegrees.x << ", "
            << st.transform.rotationDegrees.y << ", " << st.transform.rotationDegrees.z << ")\n";
        out << "        float3 xformOp:scale = (" << st.transform.scale.x << ", "
            << st.transform.scale.y << ", " << st.transform.scale.z << ")\n";
        out << "        uniform token[] xformOpOrder = [\"xformOp:translate\", \"xformOp:rotateXYZ\", \"xformOp:scale\"]\n";

        const std::size_t triCount = mesh.triangleCount();
        out << "        int[] faceVertexCounts = [";
        for (std::size_t t = 0; t < triCount; ++t) {
            if (t > 0) out << ", ";
            out << '3';
        }
        out << "]\n";

        out << "        int[] faceVertexIndices = [";
        for (std::size_t i = 0; i < mesh.indices.size(); ++i) {
            if (i > 0) out << ", ";
            out << mesh.indices[i];
        }
        out << "]\n";

        out << "        point3f[] points = [";
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            if (!isFinite(mesh.vertices[i])) {
                return IoStatus::failure("Non-finite vertex coordinate during .usda export.");
            }
            if (i > 0) out << ", ";
            out << '(' << mesh.vertices[i].x << ", " << mesh.vertices[i].y << ", " << mesh.vertices[i].z << ')';
        }
        out << "]\n";

        if (mesh.colors.size() == mesh.vertices.size()) {
            out << "        color3f[] primvars:displayColor = [";
            for (std::size_t i = 0; i < mesh.colors.size(); ++i) {
                if (i > 0) out << ", ";
                out << '(' << mesh.colors[i].x << ", " << mesh.colors[i].y << ", " << mesh.colors[i].z << ')';
            }
            out << "] (\n            interpolation = \"vertex\"\n        )\n";
        }

        if (mesh.uvs.size() == mesh.vertices.size()) {
            out << "        texCoord2f[] primvars:st = [";
            for (std::size_t i = 0; i < mesh.uvs.size(); ++i) {
                if (i > 0) out << ", ";
                out << '(' << mesh.uvs[i].u << ", " << mesh.uvs[i].v << ')';
            }
            out << "] (\n            interpolation = \"vertex\"\n        )\n";
        }

        out << "    }\n";
    }

    out << "}\n";
    if (!out.good()) {
        return IoStatus::failure("I/O error while writing .usda file.");
    }
    return IoStatus::success();
}

IoResult<Document> readUsda(std::istream& in) {
    std::ostringstream buf;
    buf << in.rdbuf();
    const std::string src = buf.str();
    if (src.find("#usda") == std::string::npos) {
        return IoResult<Document>::failure("Not a valid OpenUSD ASCII (.usda) file.");
    }

    std::vector<SubTool> subTools;
    std::size_t searchPos = 0;
    std::uint64_t nextId = 1;

    while (true) {
        const std::size_t defPos = src.find("def Mesh", searchPos);
        if (defPos == std::string::npos) {
            break;
        }
        const std::size_t q1 = src.find('"', defPos);
        const std::size_t q2 = (q1 == std::string::npos) ? std::string::npos : src.find('"', q1 + 1);
        const std::size_t braceOpen = src.find('{', q2 == std::string::npos ? defPos : q2);
        if (q1 == std::string::npos || q2 == std::string::npos || braceOpen == std::string::npos) {
            return IoResult<Document>::failure("Malformed 'def Mesh' prim in .usda file.");
        }

        // Match balanced braces for this Mesh prim.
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
            return IoResult<Document>::failure("Unterminated Mesh prim block in .usda file.");
        }

        const std::string primName = src.substr(q1 + 1, q2 - q1 - 1);
        const std::string block = src.substr(braceOpen + 1, braceClose - braceOpen - 1);
        searchPos = braceClose + 1;

        SubTool st;
        st.id = nextId++;
        st.name = primName.empty() ? ("Mesh_" + std::to_string(st.id)) : primName;

        parseSingleVec3AfterEq(block, "xformOp:translate", st.transform.position);
        parseSingleVec3AfterEq(block, "xformOp:rotateXYZ", st.transform.rotationDegrees);
        parseSingleVec3AfterEq(block, "xformOp:scale", st.transform.scale);

        std::string countsStr, indicesStr, pointsStr;
        std::size_t dummyEnd = 0;
        const std::size_t countsKey = block.find("faceVertexCounts");
        const std::size_t indicesKey = block.find("faceVertexIndices");
        const std::size_t pointsKey = block.find("points");
        if (countsKey == std::string::npos || indicesKey == std::string::npos || pointsKey == std::string::npos ||
            !extractBracketContent(block, countsKey, countsStr, dummyEnd) ||
            !extractBracketContent(block, indicesKey, indicesStr, dummyEnd) ||
            !extractBracketContent(block, pointsKey, pointsStr, dummyEnd)) {
            return IoResult<Document>::failure("Missing required mesh arrays in .usda Mesh prim.");
        }

        std::vector<std::uint32_t> faceCounts;
        std::vector<std::uint32_t> rawIndices;
        if (!parseIntList(countsStr, faceCounts) ||
            !parseIntList(indicesStr, rawIndices) ||
            !parseVec3List(pointsStr, st.mesh.vertices) ||
            st.mesh.vertices.empty()) {
            return IoResult<Document>::failure("Malformed geometry arrays in .usda Mesh prim.");
        }

        // Triangulate polygons using faceVertexCounts.
        std::size_t cursor = 0;
        for (const std::uint32_t fc : faceCounts) {
            if (fc < 3 || cursor + fc > rawIndices.size()) {
                return IoResult<Document>::failure("Invalid faceVertexCounts in .usda Mesh prim.");
            }
            for (std::uint32_t k = 1; k + 1 < fc; ++k) {
                const std::uint32_t i0 = rawIndices[cursor];
                const std::uint32_t i1 = rawIndices[cursor + k];
                const std::uint32_t i2 = rawIndices[cursor + k + 1];
                if (i0 >= st.mesh.vertices.size() || i1 >= st.mesh.vertices.size() || i2 >= st.mesh.vertices.size()) {
                    return IoResult<Document>::failure("Out-of-range vertex index in .usda Mesh prim.");
                }
                st.mesh.indices.push_back(i0);
                st.mesh.indices.push_back(i1);
                st.mesh.indices.push_back(i2);
            }
            cursor += fc;
        }

        if (const std::size_t colKey = block.find("primvars:displayColor"); colKey != std::string::npos) {
            std::string colStr;
            std::vector<Vec3> cols;
            if (extractBracketContent(block, colKey, colStr, dummyEnd) &&
                parseVec3List(colStr, cols) &&
                cols.size() == st.mesh.vertices.size()) {
                st.mesh.colors = std::move(cols);
            }
        }
        if (const std::size_t uvKey = block.find("primvars:st"); uvKey != std::string::npos) {
            std::string uvStr;
            std::vector<Vec2> uvs;
            if (extractBracketContent(block, uvKey, uvStr, dummyEnd) &&
                parseVec2List(uvStr, uvs) &&
                uvs.size() == st.mesh.vertices.size()) {
                st.mesh.uvs = std::move(uvs);
            }
        }

        if (!st.mesh.empty()) {
            subTools.push_back(std::move(st));
        }
    }

    if (subTools.empty()) {
        return IoResult<Document>::failure(".usda file contains no valid Mesh prims.");
    }

    Document doc;
    doc.replaceSubTools(std::move(subTools), 0, "USD Scene");
    doc.markSaved();
    return IoResult<Document>::success(std::move(doc));
}

}  // namespace sculptforge
