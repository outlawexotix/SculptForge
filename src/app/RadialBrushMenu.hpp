#pragma once

#include "core/Brush.hpp"

#include <QPoint>
#include <QElapsedTimer>
#include <QWidget>

#include <vector>

class QCheckBox;
class QHBoxLayout;
class QKeyEvent;
class QLabel;
class QSlider;
class QVBoxLayout;

namespace sculptforge {

class RadialBrushMenu final : public QWidget {
    Q_OBJECT

public:
    explicit RadialBrushMenu(QWidget* parent = nullptr);
    ~RadialBrushMenu() override = default;

    void openAt(const QPoint& globalPos, const BrushSettings& currentSettings, int holdKey = 0);
    void beginHoldSelection(int key);
    void syncSettings(const BrushSettings& settings);

signals:
    void brushSelected(BrushKind kind);
    void radiusChanged(float radius);
    void strengthChanged(float strength);
    void mirrorXChanged(bool enabled);
    void invertChanged(bool enabled);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    struct NodeLayout {
        BrushKind kind;
        QPointF center;
        float startAngleRad = 0.0f;
        float spanAngleRad = 0.0f;
    };

    void rebuildLayout();
    [[nodiscard]] int hitTestBrush(const QPointF& pos) const noexcept;
    [[nodiscard]] bool hitTestCenterHub(const QPointF& pos) const noexcept;
    void selectBrush(int index);
    [[nodiscard]] int activeBrushIndex() const noexcept;
    void applyUiScale(float scale);
    void updateReadoutLabels();

    BrushSettings m_settings{};
    std::vector<NodeLayout> m_nodes;
    QPointF m_ringCenter{230.0, 204.0};
    float m_outerRadius = 178.0f;
    float m_nodeOrbitRadius = 136.0f;
    float m_nodeRadius = 27.0f;
    float m_hubRadius = 68.0f;
    int m_hoveredIndex = -1;
    QPointF m_pointerTilt;
    bool m_syncing = false;
    float m_uiScale = 1.0f;
    int m_holdKey = 0;
    QElapsedTimer m_holdTimer;

    QWidget* m_controlsCard = nullptr;
    QVBoxLayout* m_controlsLayout = nullptr;
    QHBoxLayout* m_sizeRow = nullptr;
    QHBoxLayout* m_strengthRow = nullptr;
    QHBoxLayout* m_toggleRow = nullptr;
    QLabel* m_sizeLabel = nullptr;
    QLabel* m_strengthLabel = nullptr;
    QLabel* m_hintLabel = nullptr;
    QSlider* m_radiusSlider = nullptr;
    QLabel* m_radiusValueLabel = nullptr;
    QSlider* m_strengthSlider = nullptr;
    QLabel* m_strengthValueLabel = nullptr;
    QCheckBox* m_mirrorCheck = nullptr;
    QCheckBox* m_invertCheck = nullptr;
};

}  // namespace sculptforge
