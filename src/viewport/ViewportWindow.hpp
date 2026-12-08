#pragma once

#include "core/Brush.hpp"
#include "core/Document.hpp"
#include "core/MeshPicker.hpp"
#include "viewport/Camera.hpp"
#include "viewport/IRenderer.hpp"
#include "viewport/StrokeInput.hpp"

#include <QElapsedTimer>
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
    void shutdownRenderer();

    void setBrushSettings(const BrushSettings& settings) noexcept { m_brushSettings = settings; }
    [[nodiscard]] const BrushSettings& brushSettings() const noexcept { return m_brushSettings; }

    [[nodiscard]] Camera& camera() noexcept { return m_camera; }
    [[nodiscard]] const Camera& camera() const noexcept { return m_camera; }

signals:
    void rendererInitFailed(const QString& errorMessage);
    void documentModified();

protected:
    void exposeEvent(QExposeEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void tabletEvent(QTabletEvent* event) override;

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
    void beginPointer(const QPointF& pos, Qt::MouseButtons buttons, Qt::KeyboardModifiers mods, float pressure);
    void movePointer(const QPointF& pos, float pressure);
    void endPointer();

    std::unique_ptr<IRenderer> m_renderer;
    Camera m_camera;
    Document* m_document = nullptr;
    MeshPicker m_picker;
    BrushSettings m_brushSettings;
    StrokeSession m_strokeSession;
    StrokeInput m_strokeInput;
    QElapsedTimer m_clock;

    InteractionMode m_mode = InteractionMode::None;
    QPointF m_lastPointerPos;
    bool m_tabletActive = false;

    bool m_rendererReady = false;
    bool m_initFailed = false;
    std::uint64_t m_uploadedTopologyRevision = 0;
    std::uint64_t m_uploadedGeometryRevision = 0;
};

}  // namespace sculptforge
