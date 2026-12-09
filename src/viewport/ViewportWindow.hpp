#pragma once

#include "app/UserPreferences.hpp"
#include "core/Brush.hpp"
#include "core/Document.hpp"
#include "core/MeshPicker.hpp"
#include "viewport/Camera.hpp"
#include "viewport/IRenderer.hpp"
#include "viewport/StrokeInput.hpp"

#include <QElapsedTimer>
#include <QByteArray>
#include <QPointF>
#include <QWindow>

#include <cstdint>
#include <memory>

namespace sculptforge {

class ViewportWindow final : public QWindow {
    Q_OBJECT

public:
    explicit ViewportWindow(std::unique_ptr<IRenderer> renderer, QWindow* parent = nullptr);
    ~ViewportWindow() override;

    void setDocument(Document* document);
    void syncDocument();
    void frameMesh();
    void setSceneLook(const MaterialSettings& material, const LightingSettings& lighting);
    void setWireframeOverlay(bool enabled);
    bool renderStillImage(std::uint32_t width,
                          std::uint32_t height,
                          std::vector<std::uint8_t>& outRgba,
                          std::string& errorOut);
    void shutdownRenderer();

    void setBrushSettings(const BrushSettings& settings) noexcept { m_brushSettings = settings; }
    [[nodiscard]] const BrushSettings& brushSettings() const noexcept { return m_brushSettings; }
    void setNavigationPreset(NavigationPreset preset) noexcept { m_navPreset = preset; }
    void setStrokeRecording(bool enabled) noexcept { m_recordStrokeEvents = enabled; }
    bool replayRecordedStroke(const QByteArray& json);

    [[nodiscard]] Camera& camera() noexcept { return m_camera; }
    [[nodiscard]] const Camera& camera() const noexcept { return m_camera; }

signals:
    void rendererInitFailed(const QString& errorMessage);
    void documentModified();
    void penTelemetryChanged(float pressure, float tiltX, float tiltY, bool isEraser, bool active);
    void radialMenuRequested(int holdKey);
    void strokeRecorded(const QByteArray& json);

protected:
    void exposeEvent(QExposeEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void tabletEvent(QTabletEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    enum class InteractionMode {
        None,
        Orbit,
        Pan,
        Zoom,
        Sculpt,
    };

    void ensureInitialized();
    void updatePhysicalSize();
    void renderNow();
    void beginPointer(const QPointF& pos,
                      Qt::MouseButtons buttons,
                      Qt::KeyboardModifiers mods,
                      const PointerKinematics& kinematics);
    void movePointer(const QPointF& pos, const PointerKinematics& kinematics);
    void updateHoverCursor(const QPointF& pos);
    void endPointer();

    std::unique_ptr<IRenderer> m_renderer;
    Camera m_camera;
    Document* m_document = nullptr;
    MeshPicker m_picker;
    BrushSettings m_brushSettings;
    NavigationPreset m_navPreset = NavigationPreset::SculptForge;
    StrokeSession m_strokeSession;
    StrokeInput m_strokeInput;
    QElapsedTimer m_clock;

    InteractionMode m_mode = InteractionMode::None;
    QPointF m_lastPointerPos;
    bool m_tabletActive = false;
    bool m_recordStrokeEvents = false;

    bool m_rendererReady = false;
    bool m_initFailed = false;
    std::uint64_t m_syncedSceneRevision = 0;
    std::uint64_t m_pickerSubToolId = 0;
    std::uint64_t m_pickerTopologyRevision = 0;
    std::uint64_t m_pickerGeometryRevision = 0;
};

}  // namespace sculptforge
