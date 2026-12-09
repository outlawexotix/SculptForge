#pragma once

#include "core/Alpha.hpp"
#include "core/Document.hpp"
#include "core/UndoHistory.hpp"
#include "core/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace sculptforge {

enum class BrushKind {
    Draw,
    ClayBuildup,
    Inflate,
    Smooth,
    Crease,
    Pinch,
    Flatten,
    Move,
    Morph,
    Mask,
    Paint,
};

enum class EraserMode {
    InvertBrush,
    Smooth,
};

struct BrushSettings {
    BrushKind kind = BrushKind::Draw;
    float radius = 0.25f;
    float strength = 0.35f;
    bool mirrorX = true;
    bool pressureSensitivity = true;
    bool pressureAffectsRadius = false;
    float pressureGamma = 1.0f;  // [0.4, 2.5]: < 1 soft, > 1 firm
    bool tiltRotatesAlpha = true;
    bool lazyMouse = false;
    float lazySmoothing = 0.65f;  // [0.0, 0.92]
    EraserMode eraserMode = EraserMode::InvertBrush;
    bool invertStroke = false;
    Vec3 paintColor{0.82f, 0.34f, 0.26f};
    AlphaMap alpha{};
};

struct StrokeSample {
    Vec3 position{};
    Vec3 normal{};
    float pressure = 1.0f;
    double timestampSeconds = 0.0;
    float tiltXDegrees = 0.0f;
    float tiltYDegrees = 0.0f;
    float rotationDegrees = 0.0f;
    bool isEraser = false;
};

class StrokeSession {
public:
    void begin(Document& document, const BrushSettings& settings);
    bool step(const StrokeSample& sample);
    std::vector<VertexDelta> end();
    std::optional<UndoAction> endAction();

    [[nodiscard]] bool active() const noexcept { return m_document != nullptr; }
    [[nodiscard]] const BrushSettings& recordedSettings() const noexcept { return m_settings; }
    [[nodiscard]] const std::vector<StrokeSample>& recordedSamples() const noexcept { return m_samples; }

private:
    struct MoveWeight {
        std::uint32_t index = 0;
        Vec3 initialPos{};
        float weightPrimary = 0.0f;
        float weightMirror = 0.0f;
    };

    Document* m_document = nullptr;
    std::uint64_t m_subToolId = 0;
    BrushSettings m_settings{};
    std::unordered_map<std::uint32_t, Vec3> m_originalPositions;
    std::unordered_map<std::uint32_t, float> m_originalMasks;
    std::unordered_map<std::uint32_t, Vec3> m_originalColors;

    bool m_moveInitialized = false;
    Vec3 m_moveAnchor{};
    std::vector<MoveWeight> m_moveWeights;
    std::vector<StrokeSample> m_samples;
};

}  // namespace sculptforge
