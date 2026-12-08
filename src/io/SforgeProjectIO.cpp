#include "io/SforgeProjectIO.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace sculptforge {

namespace {

constexpr std::array<char, 4> kMagic{'S', 'F', 'G', 'E'};
constexpr std::uint32_t kSchemaVersion = 1;
constexpr std::uint32_t kMaxChunks = 64;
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

void appendLeF32(std::vector<std::uint8_t>& buf, float f) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(float));
    appendLeU32(buf, bits);
}

void appendChunk(std::vector<std::uint8_t>& body,
                 const char tag[4],
                 const std::vector<std::uint8_t>& payload) {
    body.insert(body.end(), tag, tag + 4);
    appendLeU32(body, static_cast<std::uint32_t>(payload.size()));
    body.insert(body.end(), payload.begin(), payload.end());
}

bool readLeU32(const std::uint8_t* data, std::size_t size, std::size_t& offset, std::uint32_t& out) noexcept {
    if (offset + 4 > size) {
        return false;
    }
    out = static_cast<std::uint32_t>(data[offset]) |
          (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
          (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
          (static_cast<std::uint32_t>(data[offset + 3]) << 24);
    offset += 4;
    return true;
}

bool readLeF32(const std::uint8_t* data, std::size_t size, std::size_t& offset, float& out) noexcept {
    std::uint32_t bits = 0;
    if (!readLeU32(data, size, offset, bits)) {
        return false;
    }
    std::memcpy(&out, &bits, sizeof(float));
    return true;
}

}  // namespace

IoStatus writeSforgeStream(std::ostream& out, const Document& document) {
    const Mesh& mesh = document.mesh();
    if (mesh.empty()) {
        return IoStatus::failure("Cannot save an empty mesh to .sforge.");
    }
    if (mesh.vertices.size() > kMaxVertices || mesh.indices.size() > kMaxIndices) {
        return IoStatus::failure("Mesh size exceeds .sforge v1 limits.");
    }

    std::vector<std::uint8_t> body;

    // NAME chunk
    std::vector<std::uint8_t> namePayload;
    const std::string& docName = document.name();
    if (docName.size() > kMaxNameLength) {
        return IoStatus::failure("Document name exceeds .sforge limit.");
    }
    namePayload.assign(docName.begin(), docName.end());
    appendChunk(body, "NAME", namePayload);

    // MESH chunk
    std::vector<std::uint8_t> meshPayload;
    meshPayload.reserve(8 + mesh.vertices.size() * 12 + mesh.indices.size() * 4);
    appendLeU32(meshPayload, static_cast<std::uint32_t>(mesh.vertices.size()));
    appendLeU32(meshPayload, static_cast<std::uint32_t>(mesh.indices.size()));
    for (const Vec3& v : mesh.vertices) {
        if (!isFinite(v)) {
            return IoStatus::failure("Cannot save non-finite vertex coordinates to .sforge.");
        }
        appendLeF32(meshPayload, v.x);
        appendLeF32(meshPayload, v.y);
        appendLeF32(meshPayload, v.z);
    }
    for (const std::uint32_t idx : mesh.indices) {
        appendLeU32(meshPayload, idx);
    }
    appendChunk(body, "MESH", meshPayload);

    const std::uint32_t checksum = crc32(body.data(), body.size());
    std::vector<std::uint8_t> header;
    header.reserve(16);
    header.insert(header.end(), kMagic.begin(), kMagic.end());
    appendLeU32(header, kSchemaVersion);
    appendLeU32(header, 2u);  // chunkCount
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
    std::uint32_t version = 0;
    std::uint32_t chunkCount = 0;
    std::uint32_t expectedCrc = 0;
    if (!readLeU32(data, totalSize, offset, version) ||
        !readLeU32(data, totalSize, offset, chunkCount) ||
        !readLeU32(data, totalSize, offset, expectedCrc)) {
        return IoResult<Document>::failure("Truncated .sforge header.");
    }

    if (version != kSchemaVersion) {
        return IoResult<Document>::failure(
            "Unsupported .sforge schema version " + std::to_string(version) +
            " (this build supports version " + std::to_string(kSchemaVersion) + ").");
    }

    if (chunkCount == 0 || chunkCount > kMaxChunks) {
        return IoResult<Document>::failure("Invalid chunk count in .sforge file.");
    }

    const std::uint32_t actualCrc = crc32(data + offset, totalSize - offset);
    if (actualCrc != expectedCrc) {
        return IoResult<Document>::failure("Corrupted or truncated .sforge file (checksum mismatch).");
    }

    std::string docName = "Untitled";
    Mesh mesh;
    bool hasMesh = false;

    for (std::uint32_t c = 0; c < chunkCount; ++c) {
        if (offset + 8 > totalSize) {
            return IoResult<Document>::failure("Truncated chunk header in .sforge file.");
        }
        char tag[4];
        std::memcpy(tag, data + offset, 4);
        offset += 4;

        std::uint32_t chunkLen = 0;
        if (!readLeU32(data, totalSize, offset, chunkLen) || offset + chunkLen > totalSize) {
            return IoResult<Document>::failure("Invalid or truncated chunk payload in .sforge file.");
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
            std::uint32_t vCount = 0;
            std::uint32_t iCount = 0;
            if (!readLeU32(data, chunkEnd, pOff, vCount) || !readLeU32(data, chunkEnd, pOff, iCount)) {
                return IoResult<Document>::failure("Truncated MESH chunk header.");
            }
            if (vCount == 0 || iCount < 3 || (iCount % 3) != 0 ||
                vCount > kMaxVertices || iCount > kMaxIndices) {
                return IoResult<Document>::failure("Invalid vertex or index count in MESH chunk.");
            }
            const std::uint64_t expectedBytes =
                8ull + static_cast<std::uint64_t>(vCount) * 12ull + static_cast<std::uint64_t>(iCount) * 4ull;
            if (expectedBytes != chunkLen) {
                return IoResult<Document>::failure("MESH chunk length does not match declared counts.");
            }

            mesh.vertices.resize(vCount);
            for (std::uint32_t i = 0; i < vCount; ++i) {
                float x = 0.0f;
                float y = 0.0f;
                float z = 0.0f;
                if (!readLeF32(data, chunkEnd, pOff, x) ||
                    !readLeF32(data, chunkEnd, pOff, y) ||
                    !readLeF32(data, chunkEnd, pOff, z)) {
                    return IoResult<Document>::failure("Truncated vertex data in MESH chunk.");
                }
                const Vec3 v{x, y, z};
                if (!isFinite(v)) {
                    return IoResult<Document>::failure("Non-finite vertex coordinate in .sforge MESH chunk.");
                }
                mesh.vertices[i] = v;
            }

            mesh.indices.resize(iCount);
            for (std::uint32_t i = 0; i < iCount; ++i) {
                std::uint32_t idx = 0;
                if (!readLeU32(data, chunkEnd, pOff, idx) || idx >= vCount) {
                    return IoResult<Document>::failure("Out-of-range triangle index in .sforge MESH chunk.");
                }
                mesh.indices[i] = idx;
            }
            hasMesh = true;
        }

        offset = chunkEnd;
    }

    if (offset != totalSize) {
        return IoResult<Document>::failure("Unexpected trailing bytes in .sforge file.");
    }
    if (!hasMesh || mesh.empty()) {
        return IoResult<Document>::failure(".sforge file does not contain a valid MESH chunk.");
    }

    Document doc(std::move(mesh), std::move(docName));
    doc.markSaved();
    return IoResult<Document>::success(std::move(doc));
}

}  // namespace sculptforge
