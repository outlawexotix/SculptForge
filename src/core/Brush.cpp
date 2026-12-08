#include "core/Brush.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

namespace {

constexpr float kSeamEpsilon = 1e-5f;

float radialFalloff(float distSq, float radiusSq) noexcept {
    if (distSq >= radiusSq || radiusSq <= 0.0f) {
        return 0.0f;
    }
    const float u = 1.0f - (distSq / radiusSq);
    return u * u;
}

}  // namespace

void StrokeSession::begin(Document& document, const BrushSettings& settings) {
    m_document = &document;
    m_settings = settings;
    m_originalPositions.clear();
}

bool StrokeSession::step(const StrokeSample& sample) {
    if (!m_document) {
        return false;
    }
    if (!isFinite(sample.position) || !isFinite(sample.normal) || !std::isfinite(sample.pressure)) {
        return false;
    }

    const float radius = std::clamp(m_settings.radius, 0.0f, 100.0f);
    const float strength = std::clamp(m_settings.strength, 0.0f, 1.0f);
    const float pressure =
        m_settings.pressureSensitivity ? std::clamp(sample.pressure, 0.0f, 1.0f) : 1.0f;
    if (radius <= 1e-5f || strength <= 1e-5f || pressure <= 1e-4f) {
        return false;
    }

    Mesh& mesh = m_document->mesh();
    const std::size_t vCount = mesh.vertices.size();
    if (vCount == 0) {
        return false;
    }

    const float radiusSq = radius * radius;
    const Vec3 c0 = sample.position;
    const Vec3 n0 = normalizedOrZero(sample.normal);
    const Vec3 c1{-c0.x, c0.y, c0.z};
    const Vec3 n1{-n0.x, n0.y, n0.z};
    const bool mirrorX = m_settings.mirrorX;

    // For Smooth, read neighbor positions from a snapshot so vertex iteration order
    // never breaks mirror symmetry.
    std::vector<Vec3> smoothSnapshot;
    if (m_settings.kind == BrushKind::Smooth) {
        smoothSnapshot = mesh.vertices;
    }

    const float displacementScale = radius * strength * pressure * 0.12f;
    const float smoothFactor = std::clamp(strength * pressure * 0.45f, 0.0f, 0.45f);
    bool modified = false;

    for (std::size_t i = 0; i < vCount; ++i) {
        const Vec3 v = mesh.vertices[i];
        const float w0 = radialFalloff(lengthSq(v - c0), radiusSq);
        const float w1 = mirrorX ? radialFalloff(lengthSq(v - c1), radiusSq) : 0.0f;

        // Combine weights with max() instead of summing so overlapping strokes
        // near x = 0 never double-bulge along the mirror plane.
        const float w = std::max(w0, w1);
        if (w <= 0.0f) {
            continue;
        }

        Vec3 nextPos = v;
        switch (m_settings.kind) {
            case BrushKind::Draw: {
                Vec3 dir{};
                if (mirrorX && w0 > 0.0f && w1 > 0.0f) {
                    dir = normalizedOrZero(n0 * w0 + n1 * w1);
                } else {
                    dir = (w0 >= w1) ? n0 : n1;
                }
                if (lengthSq(dir) < 0.5f) {
                    continue;
                }
                nextPos = v + dir * (w * displacementScale);
                break;
            }
            case BrushKind::Inflate: {
                if (i >= mesh.normals.size()) {
                    continue;
                }
                const Vec3 vn = normalizedOrZero(mesh.normals[i]);
                if (lengthSq(vn) < 0.5f) {
                    continue;
                }
                nextPos = v + vn * (w * displacementScale);
                break;
            }
            case BrushKind::Smooth: {
                if (i >= mesh.adjacency.size() || mesh.adjacency[i].empty()) {
                    continue;
                }
                Vec3 avg{};
                const auto& neighbors = mesh.adjacency[i];
                for (const std::uint32_t nb : neighbors) {
                    if (nb < smoothSnapshot.size()) {
                        avg += smoothSnapshot[nb];
                    }
                }
                avg = avg / static_cast<float>(neighbors.size());
                nextPos = v + (avg - v) * (w * smoothFactor);
                break;
            }
        }

        if (!isFinite(nextPos)) {
            continue;
        }
        // Keep vertices that lie on the mirror plane constrained to x = 0 so the seam never tears.
        if (mirrorX && std::abs(v.x) <= kSeamEpsilon) {
            nextPos.x = 0.0f;
        }

        if (nextPos == v) {
            continue;
        }

        const auto idx = static_cast<std::uint32_t>(i);
        m_originalPositions.try_emplace(idx, v);
        mesh.vertices[i] = nextPos;
        modified = true;
    }

    if (modified) {
        recomputeBounds(mesh);
        recomputeNormals(mesh);
        m_document->notifyGeometryChanged();
    }
    return modified;
}

std::vector<VertexDelta> StrokeSession::end() {
    std::vector<VertexDelta> deltas;
    if (!m_document) {
        m_originalPositions.clear();
        return deltas;
    }

    const Mesh& mesh = m_document->mesh();
    deltas.reserve(m_originalPositions.size());
    for (const auto& [index, before] : m_originalPositions) {
        if (index < mesh.vertices.size()) {
            const Vec3 after = mesh.vertices[index];
            if (isFinite(before) && isFinite(after) && before != after) {
                deltas.push_back(VertexDelta{index, before, after});
            }
        }
    }

    std::sort(deltas.begin(), deltas.end(), [](const VertexDelta& a, const VertexDelta& b) {
        return a.index < b.index;
    });

    m_originalPositions.clear();
    m_document = nullptr;
    return deltas;
}

}  // namespace sculptforge
