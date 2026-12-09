#include "app/BrushIcons.hpp"

#include <QPainterPath>
#include <QPen>
#include <QPixmap>

#include <array>
#include <cmath>

namespace sculptforge {

namespace {

constexpr float kPi = 3.14159265359f;

const std::array<BrushVisualInfo, 11>& brushTable() {
    static const std::array<BrushVisualInfo, 11> kTable = {{
        {BrushKind::Draw,        "Draw",    "1", "Standard Lift",    QColor(0x3B, 0x82, 0xF6)},
        {BrushKind::ClayBuildup, "Clay",    "2", "Layered Buildup",  QColor(0xE0, 0x7A, 0x47)},
        {BrushKind::Inflate,     "Inflate", "3", "Radial Volume",    QColor(0x38, 0xBD, 0xF8)},
        {BrushKind::Smooth,      "Smooth",  "4", "Surface Relax",    QColor(0x34, 0xD3, 0x99)},
        {BrushKind::Crease,      "Crease",  "5", "Sharp Groove",     QColor(0xF5, 0x9E, 0x0B)},
        {BrushKind::Pinch,       "Pinch",   "6", "Edge Converge",    QColor(0xF4, 0x72, 0xB6)},
        {BrushKind::Flatten,     "Flatten", "7", "Planar Level",     QColor(0x94, 0xA3, 0xB8)},
        {BrushKind::Move,        "Move",    "8", "Elastic Grab",     QColor(0xA7, 0x8B, 0xFA)},
        {BrushKind::Morph,       "Morph",   "M", "Target Blend",     QColor(0x2D, 0xD4, 0xBF)},
        {BrushKind::Mask,        "Mask",    "9", "Protect Region",   QColor(0xFB, 0xBF, 0x24)},
        {BrushKind::Paint,       "Paint",   "0", "Polypaint RGB",    QColor(0xF8, 0x71, 0x71)},
    }};
    return kTable;
}

}  // namespace

const BrushVisualInfo& brushVisualInfo(BrushKind kind) noexcept {
    const auto& table = brushTable();
    for (const auto& info : table) {
        if (info.kind == kind) {
            return info;
        }
    }
    return table[0];
}

std::span<const BrushVisualInfo> allBrushVisualInfo() noexcept {
    return brushTable();
}

void drawBrushGlyph(QPainter& painter,
                    const QRectF& bounds,
                    BrushKind kind,
                    const QColor& strokeColor,
                    const QColor& accentColor) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal w = bounds.width();
    const qreal h = bounds.height();
    const qreal s = std::min(w, h);
    const qreal cx = bounds.center().x();
    const qreal cy = bounds.center().y();
    const qreal penW = std::max<qreal>(1.35, s * 0.085);

    auto pt = [&](qreal nx, qreal ny) {
        return QPointF(cx + nx * s * 0.44, cy + ny * s * 0.44);
    };

    QPen mainPen(strokeColor, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    QPen accentPen(accentColor, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    QPen subtlePen(strokeColor, std::max<qreal>(1.0, penW * 0.72), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setBrush(Qt::NoBrush);

    switch (kind) {
        case BrushKind::Draw: {
            // Sculpted bell dome + upward normal lift arrow.
            QPainterPath dome;
            dome.moveTo(pt(-0.95, 0.55));
            dome.cubicTo(pt(-0.45, 0.55), pt(-0.40, -0.30), pt(0.0, -0.30));
            dome.cubicTo(pt(0.40, -0.30), pt(0.45, 0.55), pt(0.95, 0.55));
            painter.setPen(mainPen);
            painter.drawPath(dome);

            painter.setPen(accentPen);
            painter.drawLine(pt(0.0, 0.35), pt(0.0, -0.82));
            painter.drawLine(pt(0.0, -0.82), pt(-0.26, -0.52));
            painter.drawLine(pt(0.0, -0.82), pt(0.26, -0.52));
            break;
        }
        case BrushKind::ClayBuildup: {
            // Three stacked terraced clay ribbons.
            painter.setPen(mainPen);
            const qreal hStrip = s * 0.16;
            painter.drawRoundedRect(QRectF(pt(-0.85, 0.30), QSizeF(s * 0.75, hStrip)), 2.0, 2.0);
            painter.drawRoundedRect(QRectF(pt(-0.68, -0.08), QSizeF(s * 0.60, hStrip)), 2.0, 2.0);
            painter.setPen(accentPen);
            painter.setBrush(QColor(accentColor.red(), accentColor.green(), accentColor.blue(), 48));
            painter.drawRoundedRect(QRectF(pt(-0.48, -0.46), QSizeF(s * 0.42, hStrip)), 2.0, 2.0);
            break;
        }
        case BrushKind::Inflate: {
            // Central sphere expanding outward in 4 diagonal directions.
            painter.setPen(mainPen);
            painter.setBrush(QColor(accentColor.red(), accentColor.green(), accentColor.blue(), 34));
            painter.drawEllipse(QPointF(cx, cy), s * 0.19, s * 0.19);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(accentPen);
            for (int i = 0; i < 4; ++i) {
                const float ang = (kPi * 0.25f) + static_cast<float>(i) * (kPi * 0.5f);
                const qreal dx = std::cos(ang);
                const qreal dy = std::sin(ang);
                const QPointF p0 = pt(dx * 0.52, dy * 0.52);
                const QPointF p1 = pt(dx * 0.92, dy * 0.92);
                painter.drawLine(p0, p1);
                const qreal tx = -dy;
                const qreal ty = dx;
                painter.drawLine(p1, pt(dx * 0.72 + tx * 0.20, dy * 0.72 + ty * 0.20));
                painter.drawLine(p1, pt(dx * 0.72 - tx * 0.20, dy * 0.72 - ty * 0.20));
            }
            break;
        }
        case BrushKind::Smooth: {
            // Flowing dual S-curves representing surface relaxation.
            QPainterPath topWave;
            topWave.moveTo(pt(-0.92, -0.22));
            topWave.cubicTo(pt(-0.35, -0.75), pt(0.35, 0.30), pt(0.92, -0.22));
            painter.setPen(accentPen);
            painter.drawPath(topWave);

            QPainterPath botWave;
            botWave.moveTo(pt(-0.92, 0.36));
            botWave.cubicTo(pt(-0.30, 0.05), pt(0.30, 0.65), pt(0.92, 0.36));
            painter.setPen(mainPen);
            painter.drawPath(botWave);
            break;
        }
        case BrushKind::Crease: {
            // Crisp V-groove valley with a downward chisel needle.
            QPainterPath groove;
            groove.moveTo(pt(-0.95, 0.10));
            groove.lineTo(pt(-0.32, 0.10));
            groove.lineTo(pt(0.0, 0.78));
            groove.lineTo(pt(0.32, 0.10));
            groove.lineTo(pt(0.95, 0.10));
            painter.setPen(mainPen);
            painter.drawPath(groove);

            painter.setPen(accentPen);
            painter.drawLine(pt(0.0, -0.86), pt(0.0, 0.36));
            painter.drawLine(pt(-0.22, 0.08), pt(0.0, 0.36));
            painter.drawLine(pt(0.22, 0.08), pt(0.0, 0.36));
            break;
        }
        case BrushKind::Pinch: {
            // Opposing inward arrows converging onto a crisp central ridge.
            painter.setPen(mainPen);
            painter.drawLine(pt(0.0, -0.75), pt(0.0, 0.75));
            painter.setPen(accentPen);
            // Left arrow -> center
            painter.drawLine(pt(-0.92, 0.0), pt(-0.22, 0.0));
            painter.drawLine(pt(-0.46, -0.26), pt(-0.22, 0.0));
            painter.drawLine(pt(-0.46, 0.26), pt(-0.22, 0.0));
            // Right arrow -> center
            painter.drawLine(pt(0.92, 0.0), pt(0.22, 0.0));
            painter.drawLine(pt(0.46, -0.26), pt(0.22, 0.0));
            painter.drawLine(pt(0.46, 0.26), pt(0.22, 0.0));
            break;
        }
        case BrushKind::Flatten: {
            // Horizontal planar bar pressing a dome flat.
            painter.setPen(accentPen);
            painter.drawLine(pt(-0.88, -0.15), pt(0.88, -0.15));
            painter.drawLine(pt(0.0, -0.82), pt(0.0, -0.24));
            painter.drawLine(pt(-0.22, -0.46), pt(0.0, -0.24));
            painter.drawLine(pt(0.22, -0.46), pt(0.0, -0.24));

            QPainterPath plateau;
            plateau.moveTo(pt(-0.92, 0.68));
            plateau.lineTo(pt(-0.48, 0.14));
            plateau.lineTo(pt(0.48, 0.14));
            plateau.lineTo(pt(0.92, 0.68));
            painter.setPen(mainPen);
            painter.drawPath(plateau);
            break;
        }
        case BrushKind::Move: {
            // 4-way precision move compass with center handle.
            painter.setPen(mainPen);
            painter.drawLine(pt(-0.84, 0.0), pt(0.84, 0.0));
            painter.drawLine(pt(0.0, -0.84), pt(0.0, 0.84));
            // Arrowheads
            painter.drawLine(pt(0.0, -0.84), pt(-0.20, -0.60));
            painter.drawLine(pt(0.0, -0.84), pt(0.20, -0.60));
            painter.drawLine(pt(0.0, 0.84), pt(-0.20, 0.60));
            painter.drawLine(pt(0.0, 0.84), pt(0.20, 0.60));
            painter.drawLine(pt(-0.84, 0.0), pt(-0.60, -0.20));
            painter.drawLine(pt(-0.84, 0.0), pt(-0.60, 0.20));
            painter.drawLine(pt(0.84, 0.0), pt(0.60, -0.20));
            painter.drawLine(pt(0.84, 0.0), pt(0.60, 0.20));

            painter.setPen(accentPen);
            painter.setBrush(accentColor);
            painter.drawEllipse(QPointF(cx, cy), s * 0.11, s * 0.11);
            break;
        }
        case BrushKind::Morph: {
            // Ghost dashed target circle blending into solid circle.
            QPen dashedPen(strokeColor, std::max<qreal>(1.1, penW * 0.8), Qt::DashLine, Qt::RoundCap);
            painter.setPen(dashedPen);
            painter.drawEllipse(pt(-0.28, -0.18), s * 0.22, s * 0.22);

            painter.setPen(accentPen);
            painter.setBrush(QColor(accentColor.red(), accentColor.green(), accentColor.blue(), 42));
            painter.drawEllipse(pt(0.26, 0.20), s * 0.24, s * 0.24);

            painter.setBrush(Qt::NoBrush);
            painter.setPen(mainPen);
            painter.drawLine(pt(-0.08, -0.02), pt(0.18, 0.14));
            break;
        }
        case BrushKind::Mask: {
            // Circle with diagonal protective mask hatch on one half.
            const qreal r = s * 0.36;
            painter.setPen(mainPen);
            painter.drawEllipse(QPointF(cx, cy), r, r);

            QPainterPath clipCircle;
            clipCircle.addEllipse(QPointF(cx, cy), r - penW * 0.4, r - penW * 0.4);
            painter.save();
            painter.setClipPath(clipCircle);
            painter.setPen(accentPen);
            for (int i = -3; i <= 3; ++i) {
                const qreal offset = static_cast<qreal>(i) * (r * 0.44);
                painter.drawLine(QPointF(cx, cy - r + offset), QPointF(cx + r, cy + offset));
            }
            painter.restore();
            painter.setPen(subtlePen);
            painter.drawLine(QPointF(cx, cy - r), QPointF(cx, cy + r));
            break;
        }
        case BrushKind::Paint: {
            // Angled artist brush nib + vibrant pigment droplet.
            QPainterPath handle;
            handle.moveTo(pt(0.78, -0.78));
            handle.lineTo(pt(0.08, -0.08));
            handle.lineTo(pt(-0.10, -0.26));
            handle.lineTo(pt(0.60, -0.96));
            handle.closeSubpath();
            painter.setPen(mainPen);
            painter.drawPath(handle);

            QPainterPath tip;
            tip.moveTo(pt(-0.08, -0.10));
            tip.cubicTo(pt(-0.46, 0.02), pt(-0.36, 0.56), pt(-0.78, 0.72));
            tip.cubicTo(pt(-0.28, 0.78), pt(0.14, 0.46), pt(0.06, -0.06));
            tip.closeSubpath();
            painter.setPen(accentPen);
            painter.setBrush(QColor(accentColor.red(), accentColor.green(), accentColor.blue(), 80));
            painter.drawPath(tip);
            break;
        }
    }

    painter.restore();
}

QIcon createBrushIcon(BrushKind kind, int logicalSize) {
    const auto& info = brushVisualInfo(kind);
    const int px = logicalSize * 2;  // 2x HiDPI crispness
    QPixmap pm(px, px);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    drawBrushGlyph(p, QRectF(1.0, 1.0, logicalSize - 2.0, logicalSize - 2.0),
                   kind, QColor(0xE4, 0xE6, 0xEB), info.accent);
    p.end();
    return QIcon(pm);
}

}  // namespace sculptforge
