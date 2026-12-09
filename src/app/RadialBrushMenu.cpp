#include "app/RadialBrushMenu.hpp"
#include "app/BrushIcons.hpp"

#include <QCheckBox>
#include <QFont>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QScreen>
#include <QSlider>
#include <QVBoxLayout>
#include <QVector3D>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace sculptforge {

namespace {

constexpr float kPi = 3.14159265359f;
constexpr float kTwoPi = 6.28318530718f;
constexpr int kRadiusMinSlider = 5;
constexpr int kRadiusMaxSlider = 150;
constexpr int kStrengthMinSlider = 1;
constexpr int kStrengthMaxSlider = 100;

// Sample the ring in 3D; keep labels and hit targets on the stable front plane.
QPainterPath projectedOrbit(const QPointF& center, float radius, float depth,
                            const QMatrix4x4& orientation) {
    constexpr int segments = 96;
    constexpr qreal cameraDistance = 610.0;
    QPainterPath path;
    for (int step = 0; step < segments; ++step) {
        const float angle = kTwoPi * static_cast<float>(step) / segments;
        const QVector3D point = orientation.map(
            QVector3D(radius * std::cos(angle), radius * std::sin(angle), depth));
        const qreal scale = cameraDistance / (cameraDistance - point.z());
        const QPointF screenPoint = center + QPointF(point.x() * scale, point.y() * scale);
        if (step == 0) {
            path.moveTo(screenPoint);
        } else {
            path.lineTo(screenPoint);
        }
    }
    path.closeSubpath();
    return path;
}

}  // namespace

RadialBrushMenu::RadialBrushMenu(QWidget* parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMouseTracking(true);
    setAccessibleName(tr("Radial Brush Menu"));
    setAccessibleDescription(tr("Choose a brush. Use arrow keys and Enter, or move and release Space or B."));

    rebuildLayout();

    // Bottom floating quick-controls card for Size, Strength, Mirror X, and Invert.
    m_controlsCard = new QWidget(this);
    m_controlsCard->setObjectName(QStringLiteral("RadialControlsCard"));
    m_controlsCard->setStyleSheet(QStringLiteral(R"(
        QWidget#RadialControlsCard {
            background-color: rgba(8, 25, 35, 221);
            border: 1px solid rgba(102, 220, 228, 145);
            border-radius: 10px;
        }
        QLabel#RadialLabel {
            color: #bad4df;
            font-weight: 600;
        }
        QLabel#RadialReadout {
            color: #e6fbff;
            font-family: "Cascadia Mono", "Consolas", monospace;
            font-weight: 600;
        }
        QCheckBox {
            color: #d0e9f0;
            spacing: 4px;
        }
    )"));

    m_controlsLayout = new QVBoxLayout(m_controlsCard);
    m_controlsLayout->setContentsMargins(14, 10, 14, 10);
    m_controlsLayout->setSpacing(6);

    // Size (Radius) row
    m_sizeRow = new QHBoxLayout();
    m_sizeRow->setSpacing(8);
    m_sizeLabel = new QLabel(tr("Size"), m_controlsCard);
    m_sizeLabel->setObjectName(QStringLiteral("RadialLabel"));
    m_sizeLabel->setFixedWidth(54);
    m_radiusSlider = new QSlider(Qt::Horizontal, m_controlsCard);
    m_radiusSlider->setRange(kRadiusMinSlider, kRadiusMaxSlider);
    m_radiusValueLabel = new QLabel(m_controlsCard);
    m_radiusValueLabel->setObjectName(QStringLiteral("RadialReadout"));
    m_radiusValueLabel->setFixedWidth(38);
    m_radiusValueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_sizeRow->addWidget(m_sizeLabel);
    m_sizeRow->addWidget(m_radiusSlider, 1);
    m_sizeRow->addWidget(m_radiusValueLabel);
    m_controlsLayout->addLayout(m_sizeRow);

    // Strength row
    m_strengthRow = new QHBoxLayout();
    m_strengthRow->setSpacing(8);
    m_strengthLabel = new QLabel(tr("Strength"), m_controlsCard);
    m_strengthLabel->setObjectName(QStringLiteral("RadialLabel"));
    m_strengthLabel->setFixedWidth(54);
    m_strengthSlider = new QSlider(Qt::Horizontal, m_controlsCard);
    m_strengthSlider->setRange(kStrengthMinSlider, kStrengthMaxSlider);
    m_strengthValueLabel = new QLabel(m_controlsCard);
    m_strengthValueLabel->setObjectName(QStringLiteral("RadialReadout"));
    m_strengthValueLabel->setFixedWidth(38);
    m_strengthValueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_strengthRow->addWidget(m_strengthLabel);
    m_strengthRow->addWidget(m_strengthSlider, 1);
    m_strengthRow->addWidget(m_strengthValueLabel);
    m_controlsLayout->addLayout(m_strengthRow);

    // Quick toggles + hint row
    m_toggleRow = new QHBoxLayout();
    m_toggleRow->setSpacing(12);
    m_mirrorCheck = new QCheckBox(tr("Mirror X"), m_controlsCard);
    m_invertCheck = new QCheckBox(tr("Invert"), m_controlsCard);
    m_hintLabel = new QLabel(tr("Wheel: Size · Arrows: Select · Esc: Close"), m_controlsCard);
    m_hintLabel->setStyleSheet(QStringLiteral("color: #9bbbc8;"));
    m_toggleRow->addWidget(m_mirrorCheck);
    m_toggleRow->addWidget(m_invertCheck);
    m_toggleRow->addStretch(1);
    m_toggleRow->addWidget(m_hintLabel);
    m_controlsLayout->addLayout(m_toggleRow);

    connect(m_radiusSlider, &QSlider::valueChanged, this, [this](int v) {
        if (m_syncing) {
            return;
        }
        m_settings.radius = static_cast<float>(v) / 100.0f;
        updateReadoutLabels();
        update();
        emit radiusChanged(m_settings.radius);
    });
    connect(m_strengthSlider, &QSlider::valueChanged, this, [this](int v) {
        if (m_syncing) {
            return;
        }
        m_settings.strength = static_cast<float>(v) / 100.0f;
        updateReadoutLabels();
        update();
        emit strengthChanged(m_settings.strength);
    });
    connect(m_mirrorCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_syncing) {
            return;
        }
        m_settings.mirrorX = checked;
        emit mirrorXChanged(checked);
    });
    connect(m_invertCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_syncing) {
            return;
        }
        m_settings.invertStroke = checked;
        emit invertChanged(checked);
    });

    applyUiScale(1.0f);
}

void RadialBrushMenu::rebuildLayout() {
    const auto brushes = allBrushVisualInfo();
    m_nodes.clear();
    m_nodes.reserve(brushes.size());
    if (brushes.empty()) {
        return;
    }
    const float step = kTwoPi / static_cast<float>(brushes.size());
    for (std::size_t i = 0; i < brushes.size(); ++i) {
        // Start at 12 o'clock (-pi/2) and proceed clockwise.
        const float angle = -kPi * 0.5f + static_cast<float>(i) * step;
        m_nodes.push_back(NodeLayout{
            brushes[i].kind,
            QPointF(m_ringCenter.x() + std::cos(angle) * m_nodeOrbitRadius,
                    m_ringCenter.y() + std::sin(angle) * m_nodeOrbitRadius),
            angle - step * 0.5f,
            step,
        });
    }
}

void RadialBrushMenu::syncSettings(const BrushSettings& settings) {
    m_syncing = true;
    m_settings = settings;
    m_radiusSlider->setValue(std::clamp(static_cast<int>(std::lround(settings.radius * 100.0f)),
                                        kRadiusMinSlider,
                                        kRadiusMaxSlider));
    m_strengthSlider->setValue(std::clamp(static_cast<int>(std::lround(settings.strength * 100.0f)),
                                          kStrengthMinSlider,
                                          kStrengthMaxSlider));
    m_mirrorCheck->setChecked(settings.mirrorX);
    m_invertCheck->setChecked(settings.invertStroke);
    updateReadoutLabels();
    m_syncing = false;
    update();
}

void RadialBrushMenu::openAt(const QPoint& globalPos,
                             const BrushSettings& currentSettings,
                             int holdKey) {
    syncSettings(currentSettings);
    m_hoveredIndex = -1;
    m_pointerTilt = {};
    unsetCursor();
    m_holdKey = holdKey;
    if (m_holdKey != 0) {
        m_holdTimer.start();
        m_hintLabel->setText(tr("Move to a brush · Release to select"));
    } else {
        m_holdTimer.invalidate();
        m_hintLabel->setText(tr("Arrows: Select · Wheel: Size · Esc: Close"));
    }

    const QScreen* screen = QGuiApplication::screenAt(globalPos);
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    QRect bounds = screen ? screen->availableGeometry().adjusted(8, 8, -8, -8) : QRect();
    if (bounds.width() < 1 || bounds.height() < 1) {
        bounds = screen ? screen->geometry() : QRect(globalPos.x() - 230, globalPos.y() - 260, 460, 520);
    }

    const float fitX = static_cast<float>(bounds.width()) / 460.0f;
    const float fitY = static_cast<float>(bounds.height()) / 520.0f;
    applyUiScale(std::clamp(std::min({1.0f, fitX, fitY}), 0.05f, 1.0f));

    // Center under the pointer, then clamp the complete popup frame to the
    // cursor's display. Using inclusive QRect::right/bottom needs the +1.
    QPoint topLeft(globalPos.x() - qRound(230.0f * m_uiScale),
                   globalPos.y() - qRound(204.0f * m_uiScale));
    const int maxX = bounds.right() - width() + 1;
    const int maxY = bounds.bottom() - height() + 1;
    if (maxX >= bounds.left()) {
        topLeft.setX(std::clamp(topLeft.x(), bounds.left(), maxX));
    } else {
        topLeft.setX(bounds.left());
    }
    if (maxY >= bounds.top()) {
        topLeft.setY(std::clamp(topLeft.y(), bounds.top(), maxY));
    } else {
        topLeft.setY(bounds.top());
    }

    move(topLeft);
    show();
    raise();
    activateWindow();
    setFocus(Qt::PopupFocusReason);

    // Recheck the actual native frame after show; platform window margins can
    // differ from the QWidget client size.
    const QRect frame = frameGeometry();
    const int frameMaxX = bounds.right() - frame.width() + 1;
    const int frameMaxY = bounds.bottom() - frame.height() + 1;
    const int frameX = frameMaxX >= bounds.left()
                           ? std::clamp(frame.left(), bounds.left(), frameMaxX)
                           : bounds.left();
    const int frameY = frameMaxY >= bounds.top()
                           ? std::clamp(frame.top(), bounds.top(), frameMaxY)
                           : bounds.top();
    if (frameX != frame.left() || frameY != frame.top()) {
        move(QPoint(frameX, frameY));
    }
    update();
}

void RadialBrushMenu::beginHoldSelection(int key) {
    if (!isVisible() || key == 0) {
        return;
    }
    if (m_holdKey == key && m_holdTimer.isValid()) {
        return;
    }
    m_holdKey = key;
    m_holdTimer.start();
    m_hintLabel->setText(tr("Move to a brush · Release to select"));
}

void RadialBrushMenu::applyUiScale(float scale) {
    m_uiScale = std::clamp(scale, 0.05f, 1.0f);
    const auto scaled = [this](int value) { return std::max(1, qRound(value * m_uiScale)); };
    setFixedSize(scaled(460), scaled(520));
    m_controlsCard->setGeometry(scaled(55), scaled(396), scaled(350), scaled(114));
    m_controlsLayout->setContentsMargins(scaled(14), scaled(10), scaled(14), scaled(10));
    m_controlsLayout->setSpacing(scaled(6));
    m_sizeRow->setSpacing(scaled(8));
    m_strengthRow->setSpacing(scaled(8));
    m_toggleRow->setSpacing(scaled(12));
    m_sizeLabel->setFixedWidth(scaled(54));
    m_strengthLabel->setFixedWidth(scaled(54));
    m_radiusValueLabel->setFixedWidth(scaled(38));
    m_strengthValueLabel->setFixedWidth(scaled(38));

    const auto setFontScale = [this](QWidget* widget, qreal basePoints) {
        QFont font = widget->font();
        font.setPointSizeF(std::max<qreal>(5.0, basePoints * m_uiScale));
        widget->setFont(font);
    };
    setFontScale(m_sizeLabel, 9.0);
    setFontScale(m_strengthLabel, 9.0);
    setFontScale(m_radiusValueLabel, 8.5);
    setFontScale(m_strengthValueLabel, 8.5);
    setFontScale(m_mirrorCheck, 9.0);
    setFontScale(m_invertCheck, 9.0);
    setFontScale(m_hintLabel, 7.5);
}

void RadialBrushMenu::updateReadoutLabels() {
    m_radiusValueLabel->setText(QString::number(m_settings.radius, 'f', 2));
    m_strengthValueLabel->setText(QString::number(m_settings.strength, 'f', 2));
}

int RadialBrushMenu::hitTestBrush(const QPointF& pos) const noexcept {
    const QPointF basePos = pos / static_cast<qreal>(m_uiScale);
    if (m_nodes.empty()) {
        return -1;
    }
    // 1. Direct node circle hit first (most precise).
    for (std::size_t i = 0; i < m_nodes.size(); ++i) {
        const QPointF delta = basePos - m_nodes[i].center;
        const double distSq = delta.x() * delta.x() + delta.y() * delta.y();
        const double hitR = static_cast<double>(m_nodeRadius + 4.0f);
        if (distSq <= hitR * hitR) {
            return static_cast<int>(i);
        }
    }

    // 2. Angular sector hit inside the radial ring band for fast flick selection.
    const double dx = basePos.x() - m_ringCenter.x();
    const double dy = basePos.y() - m_ringCenter.y();
    const double dist = std::hypot(dx, dy);
    if (dist >= static_cast<double>(m_hubRadius + 4.0f) &&
        dist <= static_cast<double>(m_outerRadius + 6.0f)) {
        double angle = std::atan2(dy, dx);  // [-pi, pi]
        // Shift so index 0 (12 o'clock, -pi/2) starts at 0.
        const double step = static_cast<double>(kTwoPi) / static_cast<double>(m_nodes.size());
        double rel = angle + static_cast<double>(kPi) * 0.5 + step * 0.5;
        while (rel < 0.0) {
            rel += static_cast<double>(kTwoPi);
        }
        while (rel >= static_cast<double>(kTwoPi)) {
            rel -= static_cast<double>(kTwoPi);
        }
        const int idx = static_cast<int>(rel / step) % static_cast<int>(m_nodes.size());
        return idx;
    }

    return -1;
}

bool RadialBrushMenu::hitTestCenterHub(const QPointF& pos) const noexcept {
    const QPointF basePos = pos / static_cast<qreal>(m_uiScale);
    const double dx = basePos.x() - m_ringCenter.x();
    const double dy = basePos.y() - m_ringCenter.y();
    return (dx * dx + dy * dy) <= static_cast<double>(m_hubRadius * m_hubRadius);
}

void RadialBrushMenu::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(m_uiScale, m_uiScale);

    QRadialGradient glass(m_ringCenter, m_outerRadius);
    glass.setColorAt(0.0, QColor(9, 24, 32, 198));
    glass.setColorAt(0.75, QColor(9, 28, 41, 184));
    glass.setColorAt(1.0, QColor(17, 59, 71, 171));
    p.setPen(QPen(QColor(119, 231, 233, 142), 1.0));
    p.setBrush(glass);
    p.drawEllipse(m_ringCenter, m_outerRadius, m_outerRadius);

    QMatrix4x4 orientation;
    orientation.rotate(-10.0f + 8.0f * static_cast<float>(m_pointerTilt.y()), 1.0f, 0.0f, 0.0f);
    orientation.rotate(10.0f * static_cast<float>(m_pointerTilt.x()), 0.0f, 1.0f, 0.0f);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(80, 193, 211, 90), 1.0, Qt::DashLine));
    p.drawPath(projectedOrbit(m_ringCenter, m_outerRadius - 10.0f, -24.0f, orientation));
    p.setPen(QPen(QColor(122, 237, 232, 145), 1.1));
    p.drawPath(projectedOrbit(m_ringCenter, m_outerRadius - 15.0f, 10.0f, orientation));
    p.setPen(QPen(QColor(104, 194, 205, 72), 1.0));
    p.drawEllipse(m_ringCenter, m_nodeOrbitRadius, m_nodeOrbitRadius);

    // Highlighted angular sector wedge for the hovered brush
    if (m_hoveredIndex >= 0 && m_hoveredIndex < static_cast<int>(m_nodes.size())) {
        const auto& node = m_nodes[static_cast<std::size_t>(m_hoveredIndex)];
        const auto& info = brushVisualInfo(node.kind);

        // Qt drawPie uses 1/16th degrees counter-clockwise from 3 o'clock.
        const double startDegQt = -(static_cast<double>(node.startAngleRad + node.spanAngleRad) * 180.0 / kPi);
        const double spanDegQt = static_cast<double>(node.spanAngleRad) * 180.0 / kPi;

        QPainterPath outerWedge;
        outerWedge.moveTo(m_ringCenter);
        outerWedge.arcTo(QRectF(m_ringCenter.x() - m_outerRadius + 2.0,
                                m_ringCenter.y() - m_outerRadius + 2.0,
                                (m_outerRadius - 2.0) * 2.0,
                                (m_outerRadius - 2.0) * 2.0),
                         startDegQt,
                         spanDegQt);
        outerWedge.closeSubpath();

        QPainterPath innerHole;
        innerHole.addEllipse(m_ringCenter, m_hubRadius + 2.0, m_hubRadius + 2.0);
        QPainterPath sector = outerWedge.subtracted(innerHole);

        QColor wedgeFill = info.accent;
        wedgeFill.setAlpha(42);
        p.setPen(Qt::NoPen);
        p.setBrush(wedgeFill);
        p.drawPath(sector);
    }

    // Draw the brush controls on the front plane.
    QFont badgeFont(QStringLiteral("Cascadia Mono"), 7);
    badgeFont.setBold(true);

    for (int i = 0; i < static_cast<int>(m_nodes.size()); ++i) {
        const auto& node = m_nodes[static_cast<std::size_t>(i)];
        const auto& info = brushVisualInfo(node.kind);
        const bool isActive = (node.kind == m_settings.kind);
        const bool isHovered = (i == m_hoveredIndex);

        const float r = isHovered ? (m_nodeRadius + 3.0f) : m_nodeRadius;

        QColor bg(8, 32, 45, 232);
        QColor border(65, 128, 150, 232);
        QColor glyphStroke(0xD8, 0xDC, 0xE4);

        if (isActive) {
            bg = QColor(18, 63, 76, 243);
            border = info.accent;
            glyphStroke = QColor(0xFF, 0xFF, 0xFF);
        }
        if (isHovered) {
            bg = QColor(24, 78, 92, 248);
            border = info.accent;
            glyphStroke = QColor(0xFF, 0xFF, 0xFF);
        }

        p.setPen(QPen(border, (isActive || isHovered) ? 1.8 : 1.0));
        p.setBrush(bg);
        p.drawEllipse(node.center, r, r);

        // Unique vector glyph
        const float iconSize = isHovered ? 27.0f : 24.0f;
        QRectF iconRect(node.center.x() - iconSize * 0.5f,
                        node.center.y() - iconSize * 0.5f - 2.0f,
                        iconSize,
                        iconSize);
        drawBrushGlyph(p, iconRect, node.kind, glyphStroke, info.accent);

        // Compact shortcut tag tucked at bottom of node
        p.setFont(badgeFont);
        p.setPen(isHovered || isActive ? info.accent : QColor(163, 194, 208));
        QRectF keyRect(node.center.x() - 16.0, node.center.y() + r - 13.0, 32.0, 11.0);
        p.drawText(keyRect, Qt::AlignCenter, QString::fromLatin1(info.shortcut));
    }

    // Center Hub showing hovered (or active) brush details
    const BrushKind displayKind =
        (m_hoveredIndex >= 0 && m_hoveredIndex < static_cast<int>(m_nodes.size()))
            ? m_nodes[static_cast<std::size_t>(m_hoveredIndex)].kind
            : m_settings.kind;
    const auto& centerInfo = brushVisualInfo(displayKind);

    p.setPen(QPen(centerInfo.accent, 1.5));
    p.setBrush(QColor(7, 25, 35, 230));
    p.drawEllipse(m_ringCenter, m_hubRadius, m_hubRadius);

    // Large center glyph
    QRectF hubIconRect(m_ringCenter.x() - 19.0, m_ringCenter.y() - 42.0, 38.0, 38.0);
    drawBrushGlyph(p, hubIconRect, displayKind, QColor(0xF5, 0xF7, 0xFA), centerInfo.accent);

    // Brush title
    QFont titleFont(QStringLiteral("Segoe UI"), 10);
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(0xF5, 0xF7, 0xFA));
    p.drawText(QRectF(m_ringCenter.x() - 56.0, m_ringCenter.y() + 2.0, 112.0, 20.0),
               Qt::AlignCenter,
               QString::fromLatin1(centerInfo.name));

    // Brush role subtitle
    QFont subFont(QStringLiteral("Segoe UI"), 7.5);
    p.setFont(subFont);
    p.setPen(QColor(0x94, 0x9B, 0xA8));
    p.drawText(QRectF(m_ringCenter.x() - 58.0, m_ringCenter.y() + 21.0, 116.0, 15.0),
               Qt::AlignCenter,
               QString::fromLatin1(centerInfo.subtitle));

    // Compact live Size / Strength telemetry
    QFont statFont(QStringLiteral("Cascadia Mono"), 7.5);
    p.setFont(statFont);
    p.setPen(centerInfo.accent);
    p.drawText(QRectF(m_ringCenter.x() - 58.0, m_ringCenter.y() + 36.0, 116.0, 14.0),
               Qt::AlignCenter,
               QStringLiteral("R %1 · S %2")
                   .arg(m_settings.radius, 0, 'f', 2)
                   .arg(m_settings.strength, 0, 'f', 2));
}

void RadialBrushMenu::mouseMoveEvent(QMouseEvent* event) {
    const QPointF delta = (event->position() / m_uiScale - m_ringCenter) / m_outerRadius;
    m_pointerTilt = {std::clamp(delta.x(), qreal(-1), qreal(1)),
                     std::clamp(delta.y(), qreal(-1), qreal(1))};
    const int hit = hitTestBrush(event->position());
    if (hit != m_hoveredIndex) {
        m_hoveredIndex = hit;
        setCursor(hit >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
    update();
    event->accept();
}

void RadialBrushMenu::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton) {
        hide();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        const int hit = hitTestBrush(event->position());
        if (hit >= 0 && hit < static_cast<int>(m_nodes.size())) {
            selectBrush(hit);
            event->accept();
            return;
        }
        if (hitTestCenterHub(event->position())) {
            hide();
            event->accept();
            return;
        }
        // Click outside the ring and outside the controls card dismisses the popup.
        if (!m_controlsCard->geometry().contains(event->position().toPoint())) {
            hide();
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

int RadialBrushMenu::activeBrushIndex() const noexcept {
    for (std::size_t i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i].kind == m_settings.kind) {
            return static_cast<int>(i);
        }
    }
    return m_nodes.empty() ? -1 : 0;
}

void RadialBrushMenu::selectBrush(int index) {
    if (index < 0 || index >= static_cast<int>(m_nodes.size())) {
        return;
    }
    m_settings.kind = m_nodes[static_cast<std::size_t>(index)].kind;
    emit brushSelected(m_settings.kind);
    m_holdKey = 0;
    m_holdTimer.invalidate();
    hide();
}

void RadialBrushMenu::wheelEvent(QWheelEvent* event) {
    const int deltaSteps = event->angleDelta().y() / 120;
    if (deltaSteps != 0) {
        const int nextVal = std::clamp(m_radiusSlider->value() + deltaSteps * 5,
                                       kRadiusMinSlider,
                                       kRadiusMaxSlider);
        m_radiusSlider->setValue(nextVal);
    }
    event->accept();
}

void RadialBrushMenu::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        m_holdKey = 0;
        m_holdTimer.invalidate();
        hide();
        event->accept();
        return;
    }
    if (m_holdKey != 0 && event->key() == m_holdKey) {
        event->accept();
        return;
    }
    if (!m_nodes.empty() && (event->key() == Qt::Key_Left || event->key() == Qt::Key_Up ||
                             event->key() == Qt::Key_Right || event->key() == Qt::Key_Down ||
                             event->key() == Qt::Key_Home || event->key() == Qt::Key_End)) {
        int index = m_hoveredIndex >= 0 ? m_hoveredIndex : activeBrushIndex();
        if (event->key() == Qt::Key_Left || event->key() == Qt::Key_Up) {
            index = (index + static_cast<int>(m_nodes.size()) - 1) % static_cast<int>(m_nodes.size());
        } else if (event->key() == Qt::Key_Right || event->key() == Qt::Key_Down) {
            index = (index + 1) % static_cast<int>(m_nodes.size());
        } else if (event->key() == Qt::Key_Home) {
            index = 0;
        } else {
            index = static_cast<int>(m_nodes.size()) - 1;
        }
        m_hoveredIndex = index;
        setCursor(Qt::PointingHandCursor);
        update();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        const int index = m_hoveredIndex >= 0 ? m_hoveredIndex : activeBrushIndex();
        selectBrush(index);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void RadialBrushMenu::keyReleaseEvent(QKeyEvent* event) {
    if (m_holdKey != 0 && event->key() == m_holdKey) {
        if (event->isAutoRepeat()) {
            event->accept();
            return;
        }
        const bool flicked = m_holdTimer.isValid() && m_holdTimer.elapsed() >= 120;
        m_holdKey = 0;
        m_holdTimer.invalidate();
        if (flicked && m_hoveredIndex >= 0) {
            selectBrush(m_hoveredIndex);
        } else if (isVisible()) {
            m_hintLabel->setText(tr("Arrows: Select · Click a brush · Esc: Close"));
        }
        event->accept();
        return;
    }
    QWidget::keyReleaseEvent(event);
}

}  // namespace sculptforge
