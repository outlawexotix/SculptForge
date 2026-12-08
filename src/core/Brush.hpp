#pragma once

#include "core/Document.hpp"
#include "core/UndoHistory.hpp"
#include "core/Vec3.hpp"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace sculptforge {

enum class BrushKind {
    Draw,
    Smooth,
    Inflate,
};

struct BrushSettings {
    BrushKind kind = BrushKind::Draw;
    float radius = 0.25f;
    float strength = 0.35f;
    bool mirrorX = true;
    bool pressureSensitivity = true;
};

struct StrokeSample {
    Vec3 position{};
    Vec3 normal{};
    float pressure = 1.0f;
    double timestampSeconds = 0.0;
};

class StrokeSession {
public:
    void begin(Document& document, const BrushSettings& settings);
    bool step(const StrokeSample& sample);
    std::vector<VertexDelta> end();

    [[nodiscard]] bool active() const noexcept { return m_document != nullptr; }

private:
    Document* m_document = nullptr;
    BrushSettings m_settings{};
    std::unordered_map<std::uint32_t, Vec3> m_originalPositions;
};

}  // namespace sculptforge
