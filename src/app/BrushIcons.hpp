#pragma once

#include "core/Brush.hpp"

#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QRectF>
#include <QString>

#include <span>

namespace sculptforge {

struct BrushVisualInfo {
    BrushKind kind;
    const char* name;
    const char* shortcut;
    const char* subtitle;
    QColor accent;
};

[[nodiscard]] const BrushVisualInfo& brushVisualInfo(BrushKind kind) noexcept;
[[nodiscard]] std::span<const BrushVisualInfo> allBrushVisualInfo() noexcept;

void drawBrushGlyph(QPainter& painter,
                    const QRectF& bounds,
                    BrushKind kind,
                    const QColor& strokeColor,
                    const QColor& accentColor);

[[nodiscard]] QIcon createBrushIcon(BrushKind kind, int logicalSize = 20);

}  // namespace sculptforge
