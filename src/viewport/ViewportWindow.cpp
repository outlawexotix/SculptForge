#include "viewport/ViewportWindow.hpp"

#include <QEvent>
#include <QExposeEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QTabletEvent>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <string>

namespace sculptforge {

ViewportWindow::ViewportWindow(std::unique_ptr<IRenderer> renderer, QWindow* parent)
    : QWindow(parent),
      m_renderer(std::move(renderer)) {
    setSurfaceType(QSurface::Direct3DSurface);
    m_clock.start();
}

ViewportWindow::~ViewportWindow() {
    shutdownRenderer();
}

void ViewportWindow::shutdownRenderer() {
    m_rendererReady = false;
    if (m_renderer) {
        m_renderer->shutdown();
    }
}

void ViewportWindow::setDocument(Document* document) {
    m_document = document;
    m_uploadedTopologyRevision = 0;
    m_uploadedGeometryRevision = 0;
    if (m_document && !m_document->mesh().empty()) {
        m_picker.build(m_document->mesh());
        m_camera.frameBounds(m_document->mesh().bounds);
    } else {
        m_picker.clear();
    }
    syncDocument();
}

void ViewportWindow::syncDocument() {
    if (!m_document) {
        requestUpdate();
        return;
    }

    const std::uint64_t topoRev = m_document->topologyRevision();
    const std::uint64_t geomRev = m_document->geometryRevision();

    if (topoRev != m_uploadedTopologyRevision) {
        m_picker.build(m_document->mesh());
    } else if (geomRev != m_uploadedGeometryRevision) {
        m_picker.refit(m_document->mesh());
    }

    if (!m_rendererReady || !m_renderer) {
        requestUpdate();
        return;
    }

    if (topoRev != m_uploadedTopologyRevision) {
        if (m_renderer->uploadMesh(m_document->mesh())) {
            m_uploadedTopologyRevision = topoRev;
            m_uploadedGeometryRevision = geomRev;
        }
    } else if (geomRev != m_uploadedGeometryRevision) {
        if (m_renderer->updateVertices(m_document->mesh())) {
            m_uploadedGeometryRevision = geomRev;
        }
    }

    requestUpdate();
}

void ViewportWindow::frameMesh() {
    if (m_document && !m_document->mesh().empty()) {
        m_camera.frameBounds(m_document->mesh().bounds);
        requestUpdate();
    }
}

void ViewportWindow::ensureInitialized() {
    if (m_rendererReady || m_initFailed || !m_renderer) {
        return;
    }
    if (width() <= 0 || height() <= 0) {
        return;
    }

    const qreal dpr = std::max<qreal>(1.0, devicePixelRatio());
    const auto physW = static_cast<std::uint32_t>(std::max(1L, std::lround(width() * dpr)));
    const auto physH = static_cast<std::uint32_t>(std::max(1L, std::lround(height() * dpr)));
    m_camera.setViewportSize(static_cast<std::uint32_t>(std::max(1, width())),
                             static_cast<std::uint32_t>(std::max(1, height())));

    std::string error;
    if (!m_renderer->initialize(reinterpret_cast<void*>(winId()), physW, physH, error)) {
        m_initFailed = true;
        emit rendererInitFailed(QString::fromStdString(error));
        return;
    }

    m_rendererReady = true;
    syncDocument();
}

void ViewportWindow::updatePhysicalSize() {
    const int logW = std::max(1, width());
    const int logH = std::max(1, height());
    m_camera.setViewportSize(static_cast<std::uint32_t>(logW), static_cast<std::uint32_t>(logH));

    if (m_rendererReady && m_renderer) {
        const qreal dpr = std::max<qreal>(1.0, devicePixelRatio());
        const auto physW = static_cast<std::uint32_t>(std::max(1L, std::lround(logW * dpr)));
        const auto physH = static_cast<std::uint32_t>(std::max(1L, std::lround(logH * dpr)));
        m_renderer->resize(physW, physH);
    }
}

void ViewportWindow::renderNow() {
    if (!isExposed()) {
        return;
    }
    ensureInitialized();
    if (!m_rendererReady || !m_renderer) {
        return;
    }

    if (m_document && (m_document->topologyRevision() != m_uploadedTopologyRevision ||
                       m_document->geometryRevision() != m_uploadedGeometryRevision)) {
        if (m_document->topologyRevision() != m_uploadedTopologyRevision) {
            if (m_renderer->uploadMesh(m_document->mesh())) {
                m_uploadedTopologyRevision = m_document->topologyRevision();
                m_uploadedGeometryRevision = m_document->geometryRevision();
            }
        } else if (m_renderer->updateVertices(m_document->mesh())) {
            m_uploadedGeometryRevision = m_document->geometryRevision();
        }
    }

    m_renderer->render(m_camera);
}

void ViewportWindow::exposeEvent(QExposeEvent* event) {
    QWindow::exposeEvent(event);
    if (isExposed()) {
        renderNow();
    }
}

void ViewportWindow::resizeEvent(QResizeEvent* event) {
    QWindow::resizeEvent(event);
    updatePhysicalSize();
    if (isExposed()) {
        renderNow();
    }
}

bool ViewportWindow::event(QEvent* event) {
    if (event->type() == QEvent::UpdateRequest) {
        renderNow();
        return true;
    }
    if (event->type() == QEvent::DevicePixelRatioChange) {
        updatePhysicalSize();
        requestUpdate();
    }
    return QWindow::event(event);
}

void ViewportWindow::beginPointer(const QPointF& pos,
                                  Qt::MouseButtons buttons,
                                  Qt::KeyboardModifiers mods,
                                  float pressure) {
    m_lastPointerPos = pos;
    const bool alt = mods.testFlag(Qt::AltModifier);
    const bool shift = mods.testFlag(Qt::ShiftModifier);

    if (buttons.testFlag(Qt::MiddleButton) || (buttons.testFlag(Qt::RightButton) && shift)) {
        m_mode = InteractionMode::Pan;
        return;
    }
    if (buttons.testFlag(Qt::RightButton) && alt) {
        m_mode = InteractionMode::Zoom;
        return;
    }
    if (buttons.testFlag(Qt::RightButton) || (buttons.testFlag(Qt::LeftButton) && alt)) {
        m_mode = InteractionMode::Orbit;
        return;
    }

    if (buttons.testFlag(Qt::LeftButton) && m_document && !m_document->mesh().empty()) {
        m_strokeInput.reset();
        const double nowSec = static_cast<double>(m_clock.elapsed()) * 0.001;
        const auto sample = m_strokeInput.sampleAt(m_camera,
                                                   m_document->mesh(),
                                                   m_picker,
                                                   static_cast<float>(pos.x()),
                                                   static_cast<float>(pos.y()),
                                                   pressure,
                                                   nowSec,
                                                   m_brushSettings.radius,
                                                   true);
        if (sample.has_value()) {
            m_mode = InteractionMode::Sculpt;
            m_strokeSession.begin(*m_document, m_brushSettings);
            if (m_strokeSession.step(*sample)) {
                syncDocument();
            }
            return;
        }
        // Left-drag on empty canvas orbits smoothly.
        m_mode = InteractionMode::Orbit;
        return;
    }

    m_mode = InteractionMode::None;
}

void ViewportWindow::movePointer(const QPointF& pos, float pressure) {
    const QPointF delta = pos - m_lastPointerPos;
    m_lastPointerPos = pos;

    switch (m_mode) {
        case InteractionMode::Orbit:
            m_camera.orbit(static_cast<float>(-delta.x()) * 0.0075f,
                           static_cast<float>(delta.y()) * 0.0075f);
            requestUpdate();
            break;
        case InteractionMode::Pan:
            m_camera.pan(static_cast<float>(delta.x()), static_cast<float>(delta.y()));
            requestUpdate();
            break;
        case InteractionMode::Zoom:
            m_camera.zoom(static_cast<float>(-delta.y()) * 0.025f);
            requestUpdate();
            break;
        case InteractionMode::Sculpt:
            if (m_document && m_strokeSession.active()) {
                const double nowSec = static_cast<double>(m_clock.elapsed()) * 0.001;
                const auto sample = m_strokeInput.sampleAt(m_camera,
                                                           m_document->mesh(),
                                                           m_picker,
                                                           static_cast<float>(pos.x()),
                                                           static_cast<float>(pos.y()),
                                                           pressure,
                                                           nowSec,
                                                           m_brushSettings.radius,
                                                           false);
                if (sample.has_value() && m_strokeSession.step(*sample)) {
                    syncDocument();
                }
            }
            break;
        case InteractionMode::None:
            break;
    }
}

void ViewportWindow::endPointer() {
    if (m_mode == InteractionMode::Sculpt && m_document && m_strokeSession.active()) {
        auto deltas = m_strokeSession.end();
        if (m_document->history().push(std::move(deltas))) {
            m_picker.refit(m_document->mesh());
            emit documentModified();
        }
    }
    m_strokeInput.reset();
    m_mode = InteractionMode::None;
}

void ViewportWindow::mousePressEvent(QMouseEvent* event) {
    if (m_tabletActive) {
        event->accept();
        return;
    }
    beginPointer(event->position(), event->buttons(), event->modifiers(), 1.0f);
    event->accept();
}

void ViewportWindow::mouseMoveEvent(QMouseEvent* event) {
    if (m_tabletActive) {
        event->accept();
        return;
    }
    if (m_mode != InteractionMode::None) {
        movePointer(event->position(), 1.0f);
    }
    event->accept();
}

void ViewportWindow::mouseReleaseEvent(QMouseEvent* event) {
    if (m_tabletActive) {
        event->accept();
        return;
    }
    endPointer();
    event->accept();
}

void ViewportWindow::wheelEvent(QWheelEvent* event) {
    const float steps = static_cast<float>(event->angleDelta().y()) / 120.0f;
    if (std::abs(steps) > 1e-4f) {
        m_camera.zoom(steps);
        requestUpdate();
    }
    event->accept();
}

void ViewportWindow::tabletEvent(QTabletEvent* event) {
    const float pressure = static_cast<float>(event->pressure());
    switch (event->type()) {
        case QEvent::TabletPress:
            m_tabletActive = true;
            beginPointer(event->position(), Qt::LeftButton, event->modifiers(), pressure);
            event->accept();
            break;
        case QEvent::TabletMove:
            if (m_tabletActive && m_mode != InteractionMode::None) {
                movePointer(event->position(), pressure);
            }
            event->accept();
            break;
        case QEvent::TabletRelease:
            endPointer();
            m_tabletActive = false;
            event->accept();
            break;
        default:
            QWindow::tabletEvent(event);
            break;
    }
}

}  // namespace sculptforge
