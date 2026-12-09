#include "core/Brush.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

namespace {

constexpr float kSeamEpsilon = 1e-5f;

void buildTangentFrame(const Vec3& normal, Vec3& outT, Vec3& outB) noexcept {
    const Vec3 up = (std::abs(normal.y) < 0.98f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    outT = normalizedOrZero(cross(up, normal));
    outB = normalizedOrZero(cross(normal, outT));
}

float evaluateBrushWeight(const Vec3& v,
                          const Vec3& center,
                          const Vec3& normal,
                          float radius,
                          const AlphaMap& alpha,
                          float angleRadians) noexcept {
    const Vec3 d = v - center;
    const float distSq = lengthSq(d);
    const float rSq = radius * radius;
    if (distSq >= rSq || rSq <= 0.0f) {
        return 0.0f;
    }
    if (alpha.kind == AlphaKind::SmoothRadial) {
        const float u = 1.0f - (distSq / rSq);
        return u * u;
    }
    Vec3 t{};
    Vec3 b{};
    buildTangentFrame(normal, t, b);
    const float invR = 1.0f / radius;
    float u = dot(d, t) * invR;
    float vv = dot(d, b) * invR;
    if (std::abs(angleRadians) > 1e-4f) {
        const float c = std::cos(angleRadians);
        const float s = std::sin(angleRadians);
        const float ru = u * c - vv * s;
        const float rv = u * s + vv * c;
        u = ru;
        vv = rv;
    }
    const float depthAtten = std::clamp(1.0f - std::abs(dot(d, normal)) * invR, 0.0f, 1.0f);
    return alpha.sample(u, vv) * depthAtten;
}

}  // namespace

void StrokeSession::begin(Document& document, const BrushSettings& settings) {
    m_document = &document;
    m_subToolId = document.activeSubTool().id;
    m_settings = settings;
    m_originalPositions.clear();
    m_originalMasks.clear();
    m_originalColors.clear();
    m_moveInitialized = false;
    m_moveAnchor = {};
    m_moveWeights.clear();
    m_samples.clear();
}

bool StrokeSession::step(const StrokeSample& sample) {
    if (!m_document) {
        return false;
    }
    if (!isFinite(sample.position) || !isFinite(sample.normal) || !std::isfinite(sample.pressure)) {
        return false;
    }
    m_samples.push_back(sample);

    const float baseRadius = std::clamp(m_settings.radius, 0.0f, 100.0f);
    const float strength = std::clamp(m_settings.strength, 0.0f, 1.0f);
    const float rawPressure = std::clamp(sample.pressure, 0.0f, 1.0f);
    const float gamma = std::clamp(m_settings.pressureGamma, 0.4f, 2.5f);
    const float curvedPressure = (rawPressure > 0.0f) ? std::pow(rawPressure, gamma) : 0.0f;
    const float pressure = m_settings.pressureSensitivity ? curvedPressure : 1.0f;
    const float radius = m_settings.pressureAffectsRadius
                             ? baseRadius * std::clamp(0.25f + 0.75f * curvedPressure, 0.1f, 1.0f)
                             : baseRadius;
    if (radius <= 1e-5f || strength <= 1e-5f || pressure <= 1e-4f) {
        return false;
    }

    float alphaAngleRad = 0.0f;
    if (m_settings.tiltRotatesAlpha) {
        if (std::isfinite(sample.rotationDegrees) && std::abs(sample.rotationDegrees) > 0.5f) {
            alphaAngleRad = sample.rotationDegrees * (3.14159265358979323846f / 180.0f);
        } else if (std::isfinite(sample.tiltXDegrees) && std::isfinite(sample.tiltYDegrees)) {
            const float tiltMagSq = sample.tiltXDegrees * sample.tiltXDegrees +
                                    sample.tiltYDegrees * sample.tiltYDegrees;
            if (tiltMagSq > 4.0f) {
                alphaAngleRad = std::atan2(sample.tiltYDegrees, sample.tiltXDegrees);
            }
        }
    }

    Mesh& mesh = m_document->mesh();
    const std::size_t vCount = mesh.vertices.size();
    if (vCount == 0) {
        return false;
    }
    ensureAttributes(mesh);

    const Vec3 c0 = sample.position;
    const Vec3 n0 = normalizedOrZero(sample.normal);
    const Vec3 c1{-c0.x, c0.y, c0.z};
    const Vec3 n1{-n0.x, n0.y, n0.z};
    const bool mirrorX = m_settings.mirrorX;
    const float sign = m_settings.invertStroke ? -1.0f : 1.0f;

    // Move brush: capture anchor + falloff weights on first sample, then drag smoothly.
    if (m_settings.kind == BrushKind::Move) {
        if (!m_moveInitialized) {
            m_moveInitialized = true;
            m_moveAnchor = c0;
            m_moveWeights.clear();
            for (std::size_t i = 0; i < vCount; ++i) {
                const float unmasked = 1.0f - std::clamp(mesh.masks[i], 0.0f, 1.0f);
                if (unmasked <= 1e-5f) {
                    continue;
                }
                const float w0 = evaluateBrushWeight(
                    mesh.vertices[i], c0, n0, radius, m_settings.alpha, alphaAngleRad) * unmasked;
                const float w1 = mirrorX
                                     ? evaluateBrushWeight(
                                           mesh.vertices[i], c1, n1, radius, m_settings.alpha, -alphaAngleRad) *
                                           unmasked
                                     : 0.0f;
                if (w0 > 0.0f || w1 > 0.0f) {
                    m_moveWeights.push_back(MoveWeight{
                        static_cast<std::uint32_t>(i), mesh.vertices[i], w0, w1});
                }
            }
            return false;
        }

        const Vec3 delta0 = (c0 - m_moveAnchor) * std::clamp(strength * pressure * 1.4f, 0.0f, 1.5f);
        const Vec3 delta1{-delta0.x, delta0.y, delta0.z};
        if (lengthSq(delta0) <= 1e-10f) {
            return false;
        }

        bool moved = false;
        for (const MoveWeight& mw : m_moveWeights) {
            if (mw.index >= vCount) {
                continue;
            }
            Vec3 offset{};
            if (mirrorX && mw.weightPrimary > 0.0f && mw.weightMirror > 0.0f) {
                const float w = std::max(mw.weightPrimary, mw.weightMirror);
                const float denom = mw.weightPrimary + mw.weightMirror;
                offset = ((delta0 * mw.weightPrimary + delta1 * mw.weightMirror) / denom) * w;
            } else if (mw.weightPrimary >= mw.weightMirror) {
                offset = delta0 * mw.weightPrimary;
            } else {
                offset = delta1 * mw.weightMirror;
            }
            Vec3 nextPos = mw.initialPos + offset;
            if (!isFinite(nextPos)) {
                continue;
            }
            if (mirrorX && std::abs(mw.initialPos.x) <= kSeamEpsilon) {
                nextPos.x = 0.0f;
            }
            if (nextPos != mesh.vertices[mw.index]) {
                const Vec3 prevPos = mesh.vertices[mw.index];
                m_originalPositions.try_emplace(mw.index, mw.initialPos);
                mesh.vertices[mw.index] = nextPos;
                SubTool& st = m_document->activeSubTool();
                if (st.activeLayerIndex.has_value() && *st.activeLayerIndex < st.layers.size() &&
                    st.layerBaseVertices.size() == vCount) {
                    SculptLayer& layer = st.layers[*st.activeLayerIndex];
                    if (layer.visible && std::abs(layer.intensity) > 1e-4f) {
                        layer.positionOffsets[mw.index] += (nextPos - prevPos) / layer.intensity;
                    }
                }
                moved = true;
            }
        }
        if (moved) {
            recomputeBounds(mesh);
            recomputeNormals(mesh);
            m_document->notifyGeometryChanged();
        }
        return moved;
    }

    std::vector<Vec3> smoothSnapshot;
    if (m_settings.kind == BrushKind::Smooth) {
        smoothSnapshot = mesh.vertices;
    }

    const float displacementScale = radius * strength * pressure * 0.12f * sign;
    const float smoothFactor = std::clamp(strength * pressure * 0.45f, 0.0f, 0.45f);
    const float maskPaintFactor = std::clamp(strength * pressure * 0.65f, 0.0f, 1.0f);
    const float colorPaintFactor = std::clamp(strength * pressure * 0.55f, 0.0f, 1.0f);
    bool geometryModified = false;
    bool attributeModified = false;

    for (std::size_t i = 0; i < vCount; ++i) {
        const Vec3 v = mesh.vertices[i];
        const float w0 = evaluateBrushWeight(v, c0, n0, radius, m_settings.alpha, alphaAngleRad);
        const float w1 = mirrorX
                             ? evaluateBrushWeight(v, c1, n1, radius, m_settings.alpha, -alphaAngleRad)
                             : 0.0f;
        const float w = std::max(w0, w1);
        if (w <= 0.0f) {
            continue;
        }

        const auto idx = static_cast<std::uint32_t>(i);
        const float currentMask = std::clamp(mesh.masks[i], 0.0f, 1.0f);

        if (m_settings.kind == BrushKind::Mask) {
            const float targetMask = m_settings.invertStroke ? 0.0f : 1.0f;
            const float nextMask = std::clamp(
                currentMask + (targetMask - currentMask) * (w * maskPaintFactor), 0.0f, 1.0f);
            if (std::abs(nextMask - currentMask) > 1e-6f) {
                m_originalMasks.try_emplace(idx, currentMask);
                mesh.masks[i] = nextMask;
                attributeModified = true;
            }
            continue;
        }

        const float unmasked = 1.0f - currentMask;
        if (unmasked <= 1e-5f) {
            continue;
        }
        const float effW = w * unmasked;

        if (m_settings.kind == BrushKind::Paint) {
            const Vec3 curColor = mesh.colors[i];
            const Vec3 targetColor{
                std::clamp(m_settings.paintColor.x, 0.0f, 1.0f),
                std::clamp(m_settings.paintColor.y, 0.0f, 1.0f),
                std::clamp(m_settings.paintColor.z, 0.0f, 1.0f),
            };
            const Vec3 nextColor = curColor + (targetColor - curColor) * (effW * colorPaintFactor);
            if (isFinite(nextColor) && lengthSq(nextColor - curColor) > 1e-10f) {
                m_originalColors.try_emplace(idx, curColor);
                mesh.colors[i] = nextColor;
                attributeModified = true;
            }
            continue;
        }

        const bool usePrimary = (w0 >= w1);
        const Vec3 activeCenter = usePrimary ? c0 : c1;
        Vec3 activeNormal{};
        if (mirrorX && w0 > 0.0f && w1 > 0.0f) {
            activeNormal = normalizedOrZero(n0 * w0 + n1 * w1);
        } else {
            activeNormal = usePrimary ? n0 : n1;
        }

        Vec3 nextPos = v;
        switch (m_settings.kind) {
            case BrushKind::Draw: {
                if (lengthSq(activeNormal) < 0.5f) {
                    continue;
                }
                nextPos = v + activeNormal * (effW * displacementScale);
                break;
            }
            case BrushKind::ClayBuildup: {
                if (lengthSq(activeNormal) < 0.5f) {
                    continue;
                }
                // Build clay toward an elevated plateau plane for crisp sculptural planes.
                const Vec3 planeOrigin = activeCenter + activeNormal * (radius * 0.14f * sign);
                const float planeDist = dot(planeOrigin - v, activeNormal);
                const float stepAmt = std::clamp(effW * strength * pressure * 0.55f, 0.0f, 0.65f);
                if (planeDist * sign > 0.0f) {
                    nextPos = v + activeNormal * (planeDist * stepAmt);
                }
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
                nextPos = v + vn * (effW * displacementScale);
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
                nextPos = v + (avg - v) * (effW * smoothFactor);
                break;
            }
            case BrushKind::Crease: {
                if (lengthSq(activeNormal) < 0.5f) {
                    continue;
                }
                // Carve inward while pinching toward the stroke center.
                const Vec3 toCenter = activeCenter - v;
                const Vec3 tangentPull = toCenter - activeNormal * dot(toCenter, activeNormal);
                const float pinchAmt = std::clamp(effW * strength * pressure * 0.25f, 0.0f, 0.35f);
                nextPos = v + tangentPull * pinchAmt - activeNormal * (effW * displacementScale * 1.15f);
                break;
            }
            case BrushKind::Pinch: {
                const Vec3 toCenter = activeCenter - v;
                const float pinchAmt = std::clamp(effW * strength * pressure * 0.32f * sign, -0.35f, 0.35f);
                nextPos = v + toCenter * pinchAmt;
                break;
            }
            case BrushKind::Flatten: {
                if (lengthSq(activeNormal) < 0.5f) {
                    continue;
                }
                const float signedDist = dot(v - activeCenter, activeNormal);
                const float flatAmt = std::clamp(effW * strength * pressure * 0.55f, 0.0f, 0.75f);
                nextPos = v - activeNormal * (signedDist * flatAmt);
                break;
            }
            case BrushKind::Morph: {
                const auto& morphVerts = m_document->activeSubTool().morphTargetVertices;
                if (i >= morphVerts.size()) {
                    continue;
                }
                const float morphAmt = std::clamp(effW * strength * pressure * 0.65f, 0.0f, 0.85f);
                nextPos = v + (morphVerts[i] - v) * morphAmt;
                break;
            }
            case BrushKind::Move:
            case BrushKind::Mask:
            case BrushKind::Paint:
                break;
        }

        if (!isFinite(nextPos)) {
            continue;
        }
        if (mirrorX && std::abs(v.x) <= kSeamEpsilon) {
            nextPos.x = 0.0f;
        }
        if (nextPos == v) {
            continue;
        }

        m_originalPositions.try_emplace(idx, v);
        mesh.vertices[i] = nextPos;
        SubTool& st = m_document->activeSubTool();
        if (st.activeLayerIndex.has_value() && *st.activeLayerIndex < st.layers.size() &&
            st.layerBaseVertices.size() == vCount) {
            SculptLayer& layer = st.layers[*st.activeLayerIndex];
            if (layer.visible && std::abs(layer.intensity) > 1e-4f) {
                layer.positionOffsets[idx] += (nextPos - v) / layer.intensity;
            }
        }
        geometryModified = true;
    }

    if (geometryModified) {
        recomputeBounds(mesh);
        recomputeNormals(mesh);
        m_document->notifyGeometryChanged();
    } else if (attributeModified) {
        m_document->notifyGeometryChanged();
    }
    return geometryModified || attributeModified;
}

std::vector<VertexDelta> StrokeSession::end() {
    std::vector<VertexDelta> deltas;
    if (!m_document) {
        m_originalPositions.clear();
        m_originalMasks.clear();
        m_originalColors.clear();
        m_moveWeights.clear();
        m_moveInitialized = false;
        m_samples.clear();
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
    m_originalMasks.clear();
    m_originalColors.clear();
    m_moveWeights.clear();
    m_moveInitialized = false;
    m_document = nullptr;
    m_samples.clear();
    return deltas;
}

std::optional<UndoAction> StrokeSession::endAction() {
    if (!m_document) {
        m_originalPositions.clear();
        m_originalMasks.clear();
        m_originalColors.clear();
        m_moveWeights.clear();
        m_moveInitialized = false;
        m_samples.clear();
        return std::nullopt;
    }

    const Mesh& mesh = m_document->mesh();
    const std::uint64_t subToolId = m_subToolId;

    if (!m_originalMasks.empty()) {
        std::vector<MaskDelta> deltas;
        deltas.reserve(m_originalMasks.size());
        for (const auto& [index, before] : m_originalMasks) {
            if (index < mesh.masks.size() && mesh.masks[index] != before) {
                deltas.push_back(MaskDelta{index, before, mesh.masks[index]});
            }
        }
        std::sort(deltas.begin(), deltas.end(), [](const MaskDelta& a, const MaskDelta& b) {
            return a.index < b.index;
        });
        m_originalPositions.clear();
        m_originalMasks.clear();
        m_originalColors.clear();
        m_moveWeights.clear();
        m_moveInitialized = false;
        m_document = nullptr;
        m_samples.clear();
        if (deltas.empty()) {
            return std::nullopt;
        }
        return UndoAction{MaskEditAction{subToolId, std::move(deltas)}};
    }

    if (!m_originalColors.empty()) {
        std::vector<ColorDelta> deltas;
        deltas.reserve(m_originalColors.size());
        for (const auto& [index, before] : m_originalColors) {
            if (index < mesh.colors.size() && mesh.colors[index] != before) {
                deltas.push_back(ColorDelta{index, before, mesh.colors[index]});
            }
        }
        std::sort(deltas.begin(), deltas.end(), [](const ColorDelta& a, const ColorDelta& b) {
            return a.index < b.index;
        });
        m_originalPositions.clear();
        m_originalMasks.clear();
        m_originalColors.clear();
        m_moveWeights.clear();
        m_moveInitialized = false;
        m_document = nullptr;
        m_samples.clear();
        if (deltas.empty()) {
            return std::nullopt;
        }
        return UndoAction{ColorEditAction{subToolId, std::move(deltas)}};
    }

    auto vDeltas = end();
    if (vDeltas.empty()) {
        return std::nullopt;
    }
    return UndoAction{VertexEditAction{subToolId, std::move(vDeltas)}};
}

}  // namespace sculptforge
