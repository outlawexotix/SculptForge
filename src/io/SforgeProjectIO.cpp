#include "io/SforgeProjectIO.hpp"

#include <algorithm>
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

constexpr std::array<char, 4> kMagic{'S', 'F', 'G', 'E'};
constexpr std::uint32_t kSchemaVersionV1 = 1;
constexpr std::uint32_t kSchemaVersionV2 = 2;
constexpr std::uint32_t kMaxChunks = 512;
constexpr std::uint32_t kMaxSubTools = 256;
constexpr std::uint32_t kMaxLayersPerSubTool = 64;
constexpr std::uint32_t kMaxSelectionSetsPerSubTool = 128;
constexpr std::uint32_t kMaxNameLength = 4096;
constexpr std::uint32_t kMaxVertices = 5000000;
constexpr std::uint32_t kMaxIndices = 30000000;

std::uint32_t crc32(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const std::uint32_t mask = static_cast<std::uint32_t>(-static_cast<std::int32_t>(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

void appendLeU32(std::vector<std::uint8_t>& buf, std::uint32_t v) {
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFu));
    buf.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFu));
}

void appendLeU64(std::vector<std::uint8_t>& buf, std::uint64_t v) {
    appendLeU32(buf, static_cast<std::uint32_t>(v & 0xFFFFFFFFull));
    appendLeU32(buf, static_cast<std::uint32_t>((v >> 32u) & 0xFFFFFFFFull));
}

void appendLeF32(std::vector<std::uint8_t>& buf, float f) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(float));
    appendLeU32(buf, bits);
}

void appendVec3(std::vector<std::uint8_t>& buf, const Vec3& v) {
    appendLeF32(buf, v.x);
    appendLeF32(buf, v.y);
    appendLeF32(buf, v.z);
}

void appendVec2(std::vector<std::uint8_t>& buf, const Vec2& v) {
    appendLeF32(buf, v.u);
    appendLeF32(buf, v.v);
}

void appendChunk(std::vector<std::uint8_t>& body,
                 const char tag[4],
                 const std::vector<std::uint8_t>& payload) {
    body.insert(body.end(), tag, tag + 4);
    appendLeU32(body, static_cast<std::uint32_t>(payload.size()));
    body.insert(body.end(), payload.begin(), payload.end());
}

bool readU8(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint8_t& out) noexcept {
    if (offset + 1 > size) return false;
    out = data[offset++];
    return true;
}

bool readLeU32(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint32_t& out) noexcept {
    if (offset + 4 > size) return false;
    out = static_cast<std::uint32_t>(data[offset]) |
          (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
          (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
          (static_cast<std::uint32_t>(data[offset + 3]) << 24);
    offset += 4;
    return true;
}

bool readLeU64(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint64_t& out) noexcept {
    std::uint32_t lo = 0, hi = 0;
    if (!readLeU32(data, size, offset, lo) || !readLeU32(data, size, offset, hi)) return false;
    out = static_cast<std::uint64_t>(lo) | (static_cast<std::uint64_t>(hi) << 32u);
    return true;
}

bool readLeF32(const std::uint8_t* data, std::size_t size, std::size_t& offset, float& out) noexcept {
    std::uint32_t bits = 0;
    if (!readLeU32(data, size, offset, bits)) return false;
    std::memcpy(&out, &bits, sizeof(float));
    return true;
}

bool readVec3(const std::uint8_t* data, std::size_t size, std::size_t& offset, Vec3& out) noexcept {
    return readLeF32(data, size, offset, out.x) &&
           readLeF32(data, size, offset, out.y) &&
           readLeF32(data, size, offset, out.z) &&
           isFinite(out);
}

bool readVec2(const std::uint8_t* data, std::size_t size, std::size_t& offset, Vec2& out) noexcept {
    return readLeF32(data, size, offset, out.u) && std::isfinite(out.u) &&
           readLeF32(data, size, offset, out.v) && std::isfinite(out.v);
}

IoResult<Document> readV1Body(const std::uint8_t* data,
                              std::size_t totalSize,
                              std::size_t offset,
                              std::uint32_t chunkCount) {
    std::string docName = "Untitled";
    Mesh mesh;
    bool hasMesh = false;

    for (std::uint32_t c = 0; c < chunkCount; ++c) {
        if (offset + 8 > totalSize) {
            return IoResult<Document>::failure("Truncated v1 chunk header in .sforge file.");
        }
        char tag[4];
        std::memcpy(tag, data + offset, 4);
        offset += 4;

        std::uint32_t chunkLen = 0;
        if (!readLeU32(data, totalSize, offset, chunkLen) || offset + chunkLen > totalSize) {
            return IoResult<Document>::failure("Invalid or truncated v1 chunk payload.");
        }
        const std::size_t chunkStart = offset;
        const std::size_t chunkEnd = offset + chunkLen;

        if (std::memcmp(tag, "NAME", 4) == 0) {
            if (chunkLen > kMaxNameLength) {
                return IoResult<Document>::failure("Document name chunk exceeds safety limit.");
            }
            docName.assign(reinterpret_cast<const char*>(data + chunkStart), chunkLen);
        } else if (std::memcmp(tag, "MESH", 4) == 0) {
            std::size_t pOff = chunkStart;
            std::uint32_t vCount = 0, iCount = 0;
            if (!readLeU32(data, chunkEnd, pOff, vCount) || !readLeU32(data, chunkEnd, pOff, iCount)) {
                return IoResult<Document>::failure("Truncated v1 MESH chunk header.");
            }
            if (vCount == 0 || iCount < 3 || (iCount % 3) != 0 ||
                vCount > kMaxVertices || iCount > kMaxIndices) {
                return IoResult<Document>::failure("Invalid vertex or index count in v1 MESH chunk.");
            }
            const std::uint64_t expectedBytes =
                8ull + static_cast<std::uint64_t>(vCount) * 12ull + static_cast<std::uint64_t>(iCount) * 4ull;
            if (expectedBytes != chunkLen) {
                return IoResult<Document>::failure("v1 MESH chunk length mismatch.");
            }

            mesh.vertices.resize(vCount);
            for (std::uint32_t i = 0; i < vCount; ++i) {
                if (!readVec3(data, chunkEnd, pOff, mesh.vertices[i])) {
                    return IoResult<Document>::failure("Invalid vertex in v1 MESH chunk.");
                }
            }
            mesh.indices.resize(iCount);
            for (std::uint32_t i = 0; i < iCount; ++i) {
                std::uint32_t idx = 0;
                if (!readLeU32(data, chunkEnd, pOff, idx) || idx >= vCount) {
                    return IoResult<Document>::failure("Out-of-range index in v1 MESH chunk.");
                }
                mesh.indices[i] = idx;
            }
            hasMesh = true;
        }
        offset = chunkEnd;
    }

    if (offset != totalSize || !hasMesh || mesh.empty()) {
        return IoResult<Document>::failure("Invalid or incomplete v1 .sforge file.");
    }

    Document doc(std::move(mesh), std::move(docName));
    doc.markSaved();
    return IoResult<Document>::success(std::move(doc));
}

IoResult<Document> readV2Body(const std::uint8_t* data,
                              std::size_t totalSize,
                              std::size_t offset,
                              std::uint32_t chunkCount) {
    std::string docName = "Untitled";
    std::uint32_t activeSubToolIdx = 0;
    std::vector<SubTool> subTools;
    std::unordered_map<std::uint64_t, std::vector<SelectionSet>> selectionSets;

    for (std::uint32_t c = 0; c < chunkCount; ++c) {
        if (offset + 8 > totalSize) {
            return IoResult<Document>::failure("Truncated v2 chunk header in .sforge file.");
        }
        char tag[4];
        std::memcpy(tag, data + offset, 4);
        offset += 4;

        std::uint32_t chunkLen = 0;
        if (!readLeU32(data, totalSize, offset, chunkLen) || offset + chunkLen > totalSize) {
            return IoResult<Document>::failure("Invalid or truncated v2 chunk payload.");
        }
        const std::size_t chunkStart = offset;
        const std::size_t chunkEnd = offset + chunkLen;

        if (std::memcmp(tag, "NAME", 4) == 0) {
            if (chunkLen > kMaxNameLength) {
                return IoResult<Document>::failure("Document name chunk exceeds safety limit.");
            }
            docName.assign(reinterpret_cast<const char*>(data + chunkStart), chunkLen);
        } else if (std::memcmp(tag, "SCNE", 4) == 0) {
            std::size_t pOff = chunkStart;
            std::uint32_t stCount = 0;
            if (!readLeU32(data, chunkEnd, pOff, activeSubToolIdx) ||
                !readLeU32(data, chunkEnd, pOff, stCount) ||
                stCount == 0 || stCount > kMaxSubTools) {
                return IoResult<Document>::failure("Invalid SCNE chunk in .sforge v2 file.");
            }
        } else if (std::memcmp(tag, "SUBT", 4) == 0) {
            if (subTools.size() >= kMaxSubTools) {
                return IoResult<Document>::failure("Too many subtools in .sforge v2 file.");
            }
            std::size_t pOff = chunkStart;
            SubTool st;
            std::uint8_t vis = 1;
            std::uint32_t nameLen = 0;
            if (!readLeU64(data, chunkEnd, pOff, st.id) ||
                !readU8(data, chunkEnd, pOff, vis) ||
                !readLeU32(data, chunkEnd, pOff, nameLen) ||
                nameLen > kMaxNameLength ||
                pOff + nameLen > chunkEnd) {
                return IoResult<Document>::failure("Malformed SUBT header in .sforge v2 file.");
            }
            st.visible = (vis != 0);
            st.name.assign(reinterpret_cast<const char*>(data + pOff), nameLen);
            pOff += nameLen;

            if (!readVec3(data, chunkEnd, pOff, st.transform.position) ||
                !readVec3(data, chunkEnd, pOff, st.transform.rotationDegrees) ||
                !readVec3(data, chunkEnd, pOff, st.transform.scale)) {
                return IoResult<Document>::failure("Malformed Transform in SUBT chunk.");
            }

            std::uint32_t vCount = 0, iCount = 0;
            if (!readLeU32(data, chunkEnd, pOff, vCount) ||
                !readLeU32(data, chunkEnd, pOff, iCount) ||
                vCount == 0 || iCount < 3 || (iCount % 3) != 0 ||
                vCount > kMaxVertices || iCount > kMaxIndices) {
                return IoResult<Document>::failure("Invalid geometry counts in SUBT chunk.");
            }

            st.mesh.vertices.resize(vCount);
            for (std::uint32_t i = 0; i < vCount; ++i) {
                if (!readVec3(data, chunkEnd, pOff, st.mesh.vertices[i])) {
                    return IoResult<Document>::failure("Invalid vertex in SUBT chunk.");
                }
            }
            st.mesh.indices.resize(iCount);
            for (std::uint32_t i = 0; i < iCount; ++i) {
                std::uint32_t idx = 0;
                if (!readLeU32(data, chunkEnd, pOff, idx) || idx >= vCount) {
                    return IoResult<Document>::failure("Out-of-range index in SUBT chunk.");
                }
                st.mesh.indices[i] = idx;
            }
            st.mesh.colors.resize(vCount);
            for (std::uint32_t i = 0; i < vCount; ++i) {
                if (!readVec3(data, chunkEnd, pOff, st.mesh.colors[i])) {
                    return IoResult<Document>::failure("Invalid vertex color in SUBT chunk.");
                }
            }
            st.mesh.masks.resize(vCount);
            for (std::uint32_t i = 0; i < vCount; ++i) {
                float m = 0.0f;
                if (!readLeF32(data, chunkEnd, pOff, m) || !std::isfinite(m)) {
                    return IoResult<Document>::failure("Invalid vertex mask in SUBT chunk.");
                }
                st.mesh.masks[i] = std::clamp(m, 0.0f, 1.0f);
            }

            // Layers
            std::uint32_t layerCount = 0;
            std::uint32_t activeLayerRaw = 0xFFFFFFFFu;
            if (!readLeU32(data, chunkEnd, pOff, layerCount) ||
                !readLeU32(data, chunkEnd, pOff, activeLayerRaw) ||
                layerCount > kMaxLayersPerSubTool) {
                return IoResult<Document>::failure("Invalid layer header in SUBT chunk.");
            }
            if (layerCount > 0) {
                st.layerBaseVertices.resize(vCount);
                for (std::uint32_t i = 0; i < vCount; ++i) {
                    if (!readVec3(data, chunkEnd, pOff, st.layerBaseVertices[i])) {
                        return IoResult<Document>::failure("Invalid layer base vertex in SUBT chunk.");
                    }
                }
                std::uint64_t maxLayerId = 0;
                for (std::uint32_t l = 0; l < layerCount; ++l) {
                    SculptLayer layer;
                    std::uint8_t lVis = 1;
                    std::uint32_t lNameLen = 0;
                    std::uint32_t offCount = 0;
                    if (!readLeU64(data, chunkEnd, pOff, layer.id) ||
                        !readU8(data, chunkEnd, pOff, lVis) ||
                        !readLeF32(data, chunkEnd, pOff, layer.intensity) ||
                        !std::isfinite(layer.intensity) ||
                        !readLeU32(data, chunkEnd, pOff, lNameLen) ||
                        lNameLen > kMaxNameLength ||
                        pOff + lNameLen > chunkEnd) {
                        return IoResult<Document>::failure("Malformed sculpt layer in SUBT chunk.");
                    }
                    layer.visible = (lVis != 0);
                    layer.intensity = std::clamp(layer.intensity, -1.0f, 2.0f);
                    layer.name.assign(reinterpret_cast<const char*>(data + pOff), lNameLen);
                    pOff += lNameLen;

                    if (!readLeU32(data, chunkEnd, pOff, offCount) || offCount > vCount) {
                        return IoResult<Document>::failure("Invalid layer offset count in SUBT chunk.");
                    }
                    for (std::uint32_t k = 0; k < offCount; ++k) {
                        std::uint32_t vIdx = 0;
                        Vec3 delta{};
                        if (!readLeU32(data, chunkEnd, pOff, vIdx) || vIdx >= vCount ||
                            !readVec3(data, chunkEnd, pOff, delta)) {
                            return IoResult<Document>::failure("Invalid layer offset entry in SUBT chunk.");
                        }
                        layer.positionOffsets[vIdx] = delta;
                    }
                    maxLayerId = std::max(maxLayerId, layer.id);
                    st.layers.push_back(std::move(layer));
                }
                st.nextLayerId = maxLayerId + 1;
                if (activeLayerRaw < layerCount) {
                    st.activeLayerIndex = static_cast<std::size_t>(activeLayerRaw);
                }
            }

            if (pOff != chunkEnd) {
                return IoResult<Document>::failure("Trailing bytes inside SUBT chunk.");
            }
            subTools.push_back(std::move(st));
        } else if (std::memcmp(tag, "SELS", 4) == 0) {
            std::size_t pOff = chunkStart;
            std::uint64_t subToolId = 0;
            std::uint32_t nameLen = 0;
            SelectionSet set;
            std::uint32_t flags = 0;
            std::uint32_t maskCount = 0, colorCount = 0, uvCount = 0, groupCount = 0, morphCount = 0;
            if (!readLeU64(data, chunkEnd, pOff, subToolId) || subToolId == 0 ||
                !readLeU32(data, chunkEnd, pOff, nameLen) || nameLen > kMaxNameLength ||
                pOff + nameLen > chunkEnd) {
                return IoResult<Document>::failure("Malformed SELS header in .sforge v2 file.");
            }
            set.name.assign(reinterpret_cast<const char*>(data + pOff), nameLen);
            pOff += nameLen;
            if (!readLeU64(data, chunkEnd, pOff, set.topologySignature) ||
                !readLeU32(data, chunkEnd, pOff, set.vertexCount) ||
                !readLeU32(data, chunkEnd, pOff, set.indexCount) ||
                !readLeU32(data, chunkEnd, pOff, set.subdivisionLevel) ||
                !readLeU32(data, chunkEnd, pOff, flags) ||
                !readLeU32(data, chunkEnd, pOff, maskCount) ||
                !readLeU32(data, chunkEnd, pOff, colorCount) ||
                !readLeU32(data, chunkEnd, pOff, uvCount) ||
                !readLeU32(data, chunkEnd, pOff, groupCount) ||
                !readLeU32(data, chunkEnd, pOff, morphCount)) {
                return IoResult<Document>::failure("Truncated SELS metadata in .sforge v2 file.");
            }
            const std::uint32_t triCount = set.indexCount / 3u;
            if ((flags & ~1u) != 0 || set.vertexCount > kMaxVertices ||
                set.indexCount > kMaxIndices || (set.indexCount % 3u) != 0 ||
                (maskCount != 0 && maskCount != set.vertexCount) ||
                (colorCount != 0 && colorCount != set.vertexCount) ||
                (uvCount != 0 && uvCount != set.vertexCount) ||
                (groupCount != 0 && groupCount != triCount) ||
                (morphCount != 0 && morphCount != set.vertexCount)) {
                return IoResult<Document>::failure("Invalid SELS counts in .sforge v2 file.");
            }
            set.fullState = (flags & 1u) != 0;
            if (set.fullState && (set.topologySignature == 0 || maskCount != set.vertexCount ||
                                  colorCount != set.vertexCount || groupCount != triCount)) {
                return IoResult<Document>::failure("Incomplete full-state SELS data.");
            }
            set.masks.resize(maskCount);
            for (float& value : set.masks) {
                if (!readLeF32(data, chunkEnd, pOff, value) || !std::isfinite(value) ||
                    value < 0.0f || value > 1.0f) {
                    return IoResult<Document>::failure("Invalid SELS mask value.");
                }
            }
            set.colors.resize(colorCount);
            for (Vec3& value : set.colors) {
                if (!readVec3(data, chunkEnd, pOff, value))
                    return IoResult<Document>::failure("Invalid SELS color value.");
            }
            set.uvs.resize(uvCount);
            for (Vec2& value : set.uvs) {
                if (!readVec2(data, chunkEnd, pOff, value))
                    return IoResult<Document>::failure("Invalid SELS UV value.");
            }
            set.polygroups.resize(groupCount);
            for (std::uint16_t& value : set.polygroups) {
                std::uint32_t wide = 0;
                if (!readLeU32(data, chunkEnd, pOff, wide) || wide > 65535u)
                    return IoResult<Document>::failure("Invalid SELS polygroup value.");
                value = static_cast<std::uint16_t>(wide);
            }
            set.morphVertices.resize(morphCount);
            for (Vec3& value : set.morphVertices) {
                if (!readVec3(data, chunkEnd, pOff, value))
                    return IoResult<Document>::failure("Invalid SELS morph target value.");
            }
            if (pOff != chunkEnd) {
                return IoResult<Document>::failure("Trailing bytes inside SELS chunk.");
            }
            auto& sets = selectionSets[subToolId];
            if (sets.size() >= kMaxSelectionSetsPerSubTool) {
                return IoResult<Document>::failure("Too many selection sets for a subtool.");
            }
            sets.push_back(std::move(set));
        }
        offset = chunkEnd;
    }

    if (offset != totalSize || subTools.empty()) {
        return IoResult<Document>::failure("Incomplete or empty .sforge v2 file.");
    }

    for (SubTool& st : subTools) {
        const auto found = selectionSets.find(st.id);
        if (found != selectionSets.end()) {
            st.selectionSets = std::move(found->second);
        }
    }
    for (const auto& [subToolId, sets] : selectionSets) {
        const bool knownSubTool = std::any_of(subTools.begin(), subTools.end(),
            [subToolId](const SubTool& st) { return st.id == subToolId; });
        if (!knownSubTool || sets.size() > kMaxSelectionSetsPerSubTool) {
            return IoResult<Document>::failure("SELS chunk references a missing subtool.");
        }
    }

    Document doc;
    doc.replaceSubTools(std::move(subTools), activeSubToolIdx, std::move(docName));
    doc.markSaved();
    return IoResult<Document>::success(std::move(doc));
}

}  // namespace

IoStatus writeSforgeStream(std::ostream& out, const Document& document) {
    if (document.subTools().empty() || document.subTools().size() > kMaxSubTools) {
        return IoStatus::failure("Invalid subtool list for .sforge v2 save.");
    }

    std::vector<std::uint8_t> body;
    std::uint32_t chunkCount = 0;

    // NAME chunk
    const std::string& docName = document.name();
    if (docName.size() > kMaxNameLength) {
        return IoStatus::failure("Document name exceeds .sforge limit.");
    }
    std::vector<std::uint8_t> namePayload(docName.begin(), docName.end());
    appendChunk(body, "NAME", namePayload);
    ++chunkCount;

    // SCNE chunk
    std::vector<std::uint8_t> scenePayload;
    appendLeU32(scenePayload, static_cast<std::uint32_t>(document.activeSubToolIndex()));
    appendLeU32(scenePayload, static_cast<std::uint32_t>(document.subTools().size()));
    appendChunk(body, "SCNE", scenePayload);
    ++chunkCount;

    // SUBT chunks
    for (const SubTool& st : document.subTools()) {
        const Mesh& mesh = st.mesh;
        if (mesh.empty() || mesh.vertices.size() > kMaxVertices || mesh.indices.size() > kMaxIndices) {
            return IoStatus::failure("SubTool geometry exceeds .sforge v2 limits.");
        }
        if (st.name.size() > kMaxNameLength || !st.transform.isFinite()) {
            return IoStatus::failure("SubTool metadata/transform invalid for .sforge v2.");
        }

        std::vector<std::uint8_t> p;
        appendLeU64(p, st.id);
        p.push_back(st.visible ? 1u : 0u);
        appendLeU32(p, static_cast<std::uint32_t>(st.name.size()));
        p.insert(p.end(), st.name.begin(), st.name.end());

        appendVec3(p, st.transform.position);
        appendVec3(p, st.transform.rotationDegrees);
        appendVec3(p, st.transform.scale);

        const std::size_t vCount = mesh.vertices.size();
        appendLeU32(p, static_cast<std::uint32_t>(vCount));
        appendLeU32(p, static_cast<std::uint32_t>(mesh.indices.size()));

        for (const Vec3& v : mesh.vertices) {
            if (!isFinite(v)) {
                return IoStatus::failure("Cannot save non-finite vertex to .sforge.");
            }
            appendVec3(p, v);
        }
        for (const std::uint32_t idx : mesh.indices) {
            appendLeU32(p, idx);
        }
        for (std::size_t i = 0; i < vCount; ++i) {
            const Vec3 c = (i < mesh.colors.size()) ? mesh.colors[i] : Mesh::kDefaultClayColor;
            appendVec3(p, c);
        }
        for (std::size_t i = 0; i < vCount; ++i) {
            const float m = (i < mesh.masks.size()) ? mesh.masks[i] : 0.0f;
            appendLeF32(p, std::clamp(m, 0.0f, 1.0f));
        }

        const bool saveLayers = !st.layers.empty() && st.layerBaseVertices.size() == vCount;
        appendLeU32(p, saveLayers ? static_cast<std::uint32_t>(st.layers.size()) : 0u);
        appendLeU32(p, (saveLayers && st.activeLayerIndex.has_value())
                           ? static_cast<std::uint32_t>(*st.activeLayerIndex)
                           : 0xFFFFFFFFu);
        if (saveLayers) {
            for (const Vec3& bv : st.layerBaseVertices) {
                appendVec3(p, bv);
            }
            for (const SculptLayer& layer : st.layers) {
                appendLeU64(p, layer.id);
                p.push_back(layer.visible ? 1u : 0u);
                appendLeF32(p, layer.intensity);
                appendLeU32(p, static_cast<std::uint32_t>(layer.name.size()));
                p.insert(p.end(), layer.name.begin(), layer.name.end());
                appendLeU32(p, static_cast<std::uint32_t>(layer.positionOffsets.size()));
                for (const auto& [idx, delta] : layer.positionOffsets) {
                    appendLeU32(p, idx);
                    appendVec3(p, delta);
                }
            }
        }

        appendChunk(body, "SUBT", p);
        ++chunkCount;
    }

    // Selection Sets are separate optional chunks so older v2 readers can
    // safely skip them and existing v2 projects remain readable.
    for (const SubTool& st : document.subTools()) {
        if (st.selectionSets.size() > kMaxSelectionSetsPerSubTool) {
            return IoStatus::failure("Too many Selection Sets for a subtool.");
        }
        for (const SelectionSet& set : st.selectionSets) {
            if (chunkCount >= kMaxChunks || set.name.size() > kMaxNameLength ||
                set.vertexCount > kMaxVertices || set.indexCount > kMaxIndices ||
                (set.indexCount % 3u) != 0 ||
                (set.fullState && (set.topologySignature == 0 ||
                                   set.masks.size() != set.vertexCount ||
                                   set.colors.size() != set.vertexCount ||
                                   set.polygroups.size() != set.indexCount / 3u)) ||
                (!set.masks.empty() && set.masks.size() != set.vertexCount) ||
                (!set.colors.empty() && set.colors.size() != set.vertexCount) ||
                (!set.uvs.empty() && set.uvs.size() != set.vertexCount) ||
                (!set.polygroups.empty() && set.polygroups.size() != set.indexCount / 3u) ||
                (!set.morphVertices.empty() && set.morphVertices.size() != set.vertexCount)) {
                return IoStatus::failure("Invalid Selection Set state for .sforge v2 save.");
            }

            std::vector<std::uint8_t> p;
            appendLeU64(p, st.id);
            appendLeU32(p, static_cast<std::uint32_t>(set.name.size()));
            p.insert(p.end(), set.name.begin(), set.name.end());
            appendLeU64(p, set.topologySignature);
            appendLeU32(p, set.vertexCount);
            appendLeU32(p, set.indexCount);
            appendLeU32(p, set.subdivisionLevel);
            appendLeU32(p, set.fullState ? 1u : 0u);
            appendLeU32(p, static_cast<std::uint32_t>(set.masks.size()));
            appendLeU32(p, static_cast<std::uint32_t>(set.colors.size()));
            appendLeU32(p, static_cast<std::uint32_t>(set.uvs.size()));
            appendLeU32(p, static_cast<std::uint32_t>(set.polygroups.size()));
            appendLeU32(p, static_cast<std::uint32_t>(set.morphVertices.size()));
            for (const float value : set.masks) {
                if (!std::isfinite(value) || value < 0.0f || value > 1.0f)
                    return IoStatus::failure("Invalid Selection Set mask.");
                appendLeF32(p, value);
            }
            for (const Vec3& value : set.colors) {
                if (!isFinite(value)) return IoStatus::failure("Invalid Selection Set color.");
                appendVec3(p, value);
            }
            for (const Vec2& value : set.uvs) {
                if (!std::isfinite(value.u) || !std::isfinite(value.v))
                    return IoStatus::failure("Invalid Selection Set UV.");
                appendVec2(p, value);
            }
            for (const std::uint16_t value : set.polygroups) appendLeU32(p, value);
            for (const Vec3& value : set.morphVertices) {
                if (!isFinite(value)) return IoStatus::failure("Invalid Selection Set morph target.");
                appendVec3(p, value);
            }
            appendChunk(body, "SELS", p);
            ++chunkCount;
        }
    }

    const std::uint32_t checksum = crc32(body.data(), body.size());
    std::vector<std::uint8_t> header;
    header.reserve(16);
    header.insert(header.end(), kMagic.begin(), kMagic.end());
    appendLeU32(header, kSchemaVersionV2);
    appendLeU32(header, chunkCount);
    appendLeU32(header, checksum);

    out.write(reinterpret_cast<const char*>(header.data()), static_cast<std::streamsize>(header.size()));
    out.write(reinterpret_cast<const char*>(body.data()), static_cast<std::streamsize>(body.size()));
    if (!out.good()) {
        return IoStatus::failure("I/O error while writing .sforge project.");
    }
    return IoStatus::success();
}

IoResult<Document> readSforgeStream(std::istream& in) {
    std::ostringstream buffer;
    buffer << in.rdbuf();
    const std::string rawStr = buffer.str();
    const auto* data = reinterpret_cast<const std::uint8_t*>(rawStr.data());
    const std::size_t totalSize = rawStr.size();

    if (totalSize < 16) {
        return IoResult<Document>::failure("Invalid or truncated .sforge file (header too short).");
    }
    if (std::memcmp(data, kMagic.data(), 4) != 0) {
        return IoResult<Document>::failure("Not a valid SculptForge (.sforge) project file.");
    }

    std::size_t offset = 4;
    std::uint32_t version = 0, chunkCount = 0, expectedCrc = 0;
    if (!readLeU32(data, totalSize, offset, version) ||
        !readLeU32(data, totalSize, offset, chunkCount) ||
        !readLeU32(data, totalSize, offset, expectedCrc)) {
        return IoResult<Document>::failure("Truncated .sforge header.");
    }

    if (version != kSchemaVersionV1 && version != kSchemaVersionV2) {
        return IoResult<Document>::failure(
            "Unsupported .sforge schema version " + std::to_string(version) +
            " (this build supports versions 1 and 2).");
    }
    if (chunkCount == 0 || chunkCount > kMaxChunks) {
        return IoResult<Document>::failure("Invalid chunk count in .sforge file.");
    }

    const std::uint32_t actualCrc = crc32(data + offset, totalSize - offset);
    if (actualCrc != expectedCrc) {
        return IoResult<Document>::failure("Corrupted or truncated .sforge file (checksum mismatch).");
    }

    if (version == kSchemaVersionV1) {
        return readV1Body(data, totalSize, offset, chunkCount);
    }
    return readV2Body(data, totalSize, offset, chunkCount);
}

}  // namespace sculptforge
