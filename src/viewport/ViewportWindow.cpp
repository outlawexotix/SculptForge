#include "viewport/ViewportWindow.hpp"

#include <QEvent>
#include <QExposeEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QResizeEvent>
#include <QTabletEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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
    m_syncedSceneRevision = 0;
    m_pickerSubToolId = 0;
    m_pickerTopologyRevision = 0;
    m_pickerGeometryRevision = 0;
    if (m_document && !m_document->subTools().empty()) {
        m_camera.frameBounds(m_document->sceneBounds());
    } else {
        m_picker.clear();
    }
    syncDocument();
}

void ViewportWindow::syncDocument() {
    if (!m_document || m_document->subTools().empty()) {
        requestUpdate();
        return;
    }

    const SubTool& active = m_document->activeSubTool();
    if (active.id != m_pickerSubToolId || active.topologyRevision != m_pickerTopologyRevision) {
        m_picker.build(active.mesh);
        m_pickerSubToolId = active.id;
        m_pickerTopologyRevision = active.topologyRevision;
        m_pickerGeometryRevision = active.geometryRevision;
    } else if (active.geometryRevision != m_pickerGeometryRevision) {
        m_picker.refit(active.mesh);
        m_pickerGeometryRevision = active.geometryRevision;
    }

    if (!m_rendererReady || !m_renderer) {
        requestUpdate();
        return;
    }

    std::vector<RenderSubTool> renderList;
    renderList.reserve(m_document->subTools().size());
    const std::size_t activeIdx = m_document->activeSubToolIndex();
    for (std::size_t i = 0; i < m_document->subTools().size(); ++i) {
        const SubTool& st = m_document->subTools()[i];
        if (!st.visible || st.mesh.empty()) {
            continue;
        }
        renderList.push_back(RenderSubTool{
            st.id,
            &st.mesh,
            st.transform.toMatrix(),
            st.topologyRevision,
            st.geometryRevision,
            i == activeIdx,
        });
    }

    if (m_renderer->syncScene(renderList)) {
        m_syncedSceneRevision = m_document->sceneRevision();
    }

    requestUpdate();
}

void ViewportWindow::frameMesh() {
    if (m_document && !m_document->subTools().empty()) {
        m_camera.frameBounds(m_document->sceneBounds());
        requestUpdate();
    }
}

void ViewportWindow::setSceneLook(const MaterialSettings& material, const LightingSettings& lighting) {
    if (m_renderer) {
        m_renderer->setSceneLook(material, lighting);
    }
    requestUpdate();
}

void ViewportWindow::setWireframeOverlay(bool enabled) {
    if (m_renderer) {
        m_renderer->setWireframeOverlay(enabled);
    }
    requestUpdate();
}

bool ViewportWindow::renderStillImage(std::uint32_t width,
                                      std::uint32_t height,
                                      std::vector<std::uint8_t>& outRgba,
                                      std::string& errorOut) {
    ensureInitialized();
    if (!m_rendererReady || !m_renderer) {
        errorOut = "Viewport renderer is not ready.";
        return false;
    }
    syncDocument();
    return m_renderer->renderToRgba8(m_camera, width, height, outRgba, errorOut);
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

    if (m_document && m_document->sceneRevision() != m_syncedSceneRevision) {
        syncDocument();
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
                                  const PointerKinematics& kinematics) {
    m_lastPointerPos = pos;
    const bool alt = mods.testFlag(Qt::AltModifier);
    const bool shift = mods.testFlag(Qt::ShiftModifier);
    const bool ctrl = mods.testFlag(Qt::ControlModifier);

    if (m_navPreset == NavigationPreset::Blender) {
        if (buttons.testFlag(Qt::MiddleButton) && shift) {
            m_mode = InteractionMode::Pan;
            return;
        }
        if (buttons.testFlag(Qt::MiddleButton) && ctrl) {
            m_mode = InteractionMode::Zoom;
            return;
        }
        if (buttons.testFlag(Qt::MiddleButton)) {
            m_mode = InteractionMode::Orbit;
            return;
        }
    } else if (m_navPreset == NavigationPreset::ZBrush) {
        if (buttons.testFlag(Qt::RightButton) && alt) {
            m_mode = InteractionMode::Pan;
            return;
        }
        if (buttons.testFlag(Qt::RightButton) && ctrl) {
            m_mode = InteractionMode::Zoom;
            return;
        }
        if (buttons.testFlag(Qt::RightButton)) {
            m_mode = InteractionMode::Orbit;
            return;
        }
    }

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
        const SubTool& active = m_document->activeSubTool();
        const auto sample = m_strokeInput.sampleAt(m_camera,
                                                   active.mesh,
                                                   active.transform,
                                                   m_picker,
                                                   static_cast<float>(pos.x()),
                                                   static_cast<float>(pos.y()),
                                                   kinematics,
                                                   nowSec,
                                                   m_brushSettings,
                                                   true);
        if (sample.has_value()) {
            m_mode = InteractionMode::Sculpt;
            BrushSettings effectiveSettings = m_brushSettings;
            if (mods.testFlag(Qt::ControlModifier)) {
                effectiveSettings.kind = BrushKind::Mask;
                effectiveSettings.invertStroke = mods.testFlag(Qt::ShiftModifier);
            } else if (mods.testFlag(Qt::ShiftModifier)) {
                effectiveSettings.kind = BrushKind::Smooth;
            } else if (kinematics.isEraser) {
                if (effectiveSettings.eraserMode == EraserMode::Smooth) {
                    effectiveSettings.kind = BrushKind::Smooth;
                } else {
                    effectiveSettings.invertStroke = !effectiveSettings.invertStroke;
                }
            }
            m_strokeSession.begin(*m_document, effectiveSettings);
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

void ViewportWindow::movePointer(const QPointF& pos, const PointerKinematics& kinematics) {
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
                const SubTool& active = m_document->activeSubTool();
                const auto sample = m_strokeInput.sampleAt(m_camera,
                                                           active.mesh,
                                                           active.transform,
                                                           m_picker,
                                                           static_cast<float>(pos.x()),
                                                           static_cast<float>(pos.y()),
                                                           kinematics,
                                                           nowSec,
                                                           m_brushSettings,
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
        if (m_recordStrokeEvents && m_strokeSession.recordedSamples().size() > 0) {
            const BrushSettings& settings = m_strokeSession.recordedSettings();
            QJsonArray samples;
            for (const StrokeSample& sample : m_strokeSession.recordedSamples()) {
                samples.append(QJsonObject{{QStringLiteral("p"), QJsonArray{sample.position.x, sample.position.y, sample.position.z}},
                    {QStringLiteral("n"), QJsonArray{sample.normal.x, sample.normal.y, sample.normal.z}},
                    {QStringLiteral("pressure"), sample.pressure}, {QStringLiteral("time"), sample.timestampSeconds},
                    {QStringLiteral("tiltX"), sample.tiltXDegrees}, {QStringLiteral("tiltY"), sample.tiltYDegrees},
                    {QStringLiteral("rotation"), sample.rotationDegrees}, {QStringLiteral("eraser"), sample.isEraser}});
            }
            QByteArray alphaBytes;
            alphaBytes.reserve(static_cast<qsizetype>(settings.alpha.pixels.size()));
            for (float value : settings.alpha.pixels) alphaBytes.append(static_cast<char>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f)));
            const QJsonObject brush{{QStringLiteral("kind"), static_cast<int>(settings.kind)},
                {QStringLiteral("radius"), settings.radius}, {QStringLiteral("strength"), settings.strength},
                {QStringLiteral("mirror"), settings.mirrorX}, {QStringLiteral("pressure"), settings.pressureSensitivity},
                {QStringLiteral("pressureRadius"), settings.pressureAffectsRadius}, {QStringLiteral("gamma"), settings.pressureGamma},
                {QStringLiteral("tiltAlpha"), settings.tiltRotatesAlpha}, {QStringLiteral("invert"), settings.invertStroke},
                {QStringLiteral("eraserMode"), static_cast<int>(settings.eraserMode)},
                {QStringLiteral("paint"), QJsonArray{settings.paintColor.x, settings.paintColor.y, settings.paintColor.z}},
                {QStringLiteral("alphaKind"), static_cast<int>(settings.alpha.kind)},
                {QStringLiteral("alphaWidth"), static_cast<int>(settings.alpha.width)},
                {QStringLiteral("alphaHeight"), static_cast<int>(settings.alpha.height)},
                {QStringLiteral("alphaPixels"), QString::fromLatin1(alphaBytes.toBase64())}};
            emit strokeRecorded(QJsonDocument(QJsonObject{{QStringLiteral("subtool"), static_cast<qint64>(m_document->activeSubTool().id)},
                {QStringLiteral("vertices"), static_cast<qint64>(m_document->mesh().vertexCount())},
                {QStringLiteral("triangles"), static_cast<qint64>(m_document->mesh().triangleCount())},
                {QStringLiteral("brush"), brush}, {QStringLiteral("samples"), samples}}).toJson(QJsonDocument::Compact));
        }
        if (auto action = m_strokeSession.endAction(); action.has_value()) {
            if (m_document->history().pushAction(std::move(*action))) {
                m_picker.refit(m_document->activeSubTool().mesh);
                emit documentModified();
            }
        }
    }
    m_strokeInput.reset();
    m_mode = InteractionMode::None;
}

bool ViewportWindow::replayRecordedStroke(const QByteArray& json) {
    if (!m_document || m_document->mesh().empty()) return false;
    QJsonParseError parseError;
    const QJsonDocument parsed = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !parsed.isObject()) return false;
    const QJsonObject event = parsed.object();
    const auto subToolId = static_cast<std::uint64_t>(event.value(QStringLiteral("subtool")).toDouble());
    std::size_t subToolIndex = m_document->subTools().size();
    for (std::size_t i = 0; i < m_document->subTools().size(); ++i) {
        if (m_document->subTools()[i].id == subToolId) { subToolIndex = i; break; }
    }
    if (subToolIndex >= m_document->subTools().size() ||
        event.value(QStringLiteral("vertices")).toDouble() != static_cast<double>(m_document->subTools()[subToolIndex].mesh.vertexCount()) ||
        event.value(QStringLiteral("triangles")).toDouble() != static_cast<double>(m_document->subTools()[subToolIndex].mesh.triangleCount())) return false;
    m_document->setActiveSubTool(subToolIndex);
    const QJsonObject brush = event.value(QStringLiteral("brush")).toObject();
    const QJsonArray samples = event.value(QStringLiteral("samples")).toArray();
    if (samples.isEmpty()) return false;
    for (const QJsonValue& value : samples) {
        const QJsonObject item = value.toObject();
        if (item.value(QStringLiteral("p")).toArray().size() != 3 ||
            item.value(QStringLiteral("n")).toArray().size() != 3) return false;
    }
    BrushSettings settings;
    settings.kind = static_cast<BrushKind>(brush.value(QStringLiteral("kind")).toInt());
    settings.radius = static_cast<float>(brush.value(QStringLiteral("radius")).toDouble());
    settings.strength = static_cast<float>(brush.value(QStringLiteral("strength")).toDouble());
    settings.mirrorX = brush.value(QStringLiteral("mirror")).toBool();
    settings.pressureSensitivity = brush.value(QStringLiteral("pressure")).toBool();
    settings.pressureAffectsRadius = brush.value(QStringLiteral("pressureRadius")).toBool();
    settings.pressureGamma = static_cast<float>(brush.value(QStringLiteral("gamma")).toDouble(1.0));
    settings.tiltRotatesAlpha = brush.value(QStringLiteral("tiltAlpha")).toBool();
    settings.invertStroke = brush.value(QStringLiteral("invert")).toBool();
    settings.eraserMode = static_cast<EraserMode>(brush.value(QStringLiteral("eraserMode")).toInt());
    const QJsonArray paint = brush.value(QStringLiteral("paint")).toArray();
    if (paint.size() == 3) settings.paintColor = {static_cast<float>(paint[0].toDouble()), static_cast<float>(paint[1].toDouble()), static_cast<float>(paint[2].toDouble())};
    settings.alpha.kind = static_cast<AlphaKind>(brush.value(QStringLiteral("alphaKind")).toInt());
    settings.alpha.width = static_cast<std::uint32_t>(brush.value(QStringLiteral("alphaWidth")).toInt());
    settings.alpha.height = static_cast<std::uint32_t>(brush.value(QStringLiteral("alphaHeight")).toInt());
    const QByteArray alphaBytes = QByteArray::fromBase64(brush.value(QStringLiteral("alphaPixels")).toString().toLatin1());
    settings.alpha.pixels.reserve(static_cast<std::size_t>(alphaBytes.size()));
    for (unsigned char byte : alphaBytes) settings.alpha.pixels.push_back(static_cast<float>(byte) / 255.0f);
    if (static_cast<int>(settings.kind) > static_cast<int>(BrushKind::Paint)) return false;
    m_strokeSession.begin(*m_document, settings);
    for (const QJsonValue& value : samples) {
        const QJsonObject item = value.toObject();
        const QJsonArray p = item.value(QStringLiteral("p")).toArray();
        const QJsonArray n = item.value(QStringLiteral("n")).toArray();
        const StrokeSample sample{{static_cast<float>(p[0].toDouble()), static_cast<float>(p[1].toDouble()), static_cast<float>(p[2].toDouble())},
            {static_cast<float>(n[0].toDouble()), static_cast<float>(n[1].toDouble()), static_cast<float>(n[2].toDouble())},
            static_cast<float>(item.value(QStringLiteral("pressure")).toDouble(1.0)), item.value(QStringLiteral("time")).toDouble(),
            static_cast<float>(item.value(QStringLiteral("tiltX")).toDouble()), static_cast<float>(item.value(QStringLiteral("tiltY")).toDouble()),
            static_cast<float>(item.value(QStringLiteral("rotation")).toDouble()), item.value(QStringLiteral("eraser")).toBool()};
        m_strokeSession.step(sample);
    }
    const auto action = m_strokeSession.endAction();
    if (!action || !m_document->history().pushAction(std::move(*action))) return false;
    syncDocument();
    emit documentModified();
    return true;
}

void ViewportWindow::mousePressEvent(QMouseEvent* event) {
    if (m_tabletActive) {
        event->accept();
        return;
    }
    beginPointer(event->position(), event->buttons(), event->modifiers(), PointerKinematics{});
    event->accept();
}

void ViewportWindow::updateHoverCursor(const QPointF& pos) {
    if (!m_renderer || !m_document || m_document->subTools().empty()) {
        return;
    }
    const SubTool& active = m_document->activeSubTool();
    if (!active.visible || active.mesh.empty()) {
        m_renderer->setBrushCursor(BrushCursorOverlay{});
        return;
    }

    const Ray worldRay = m_camera.screenRay(static_cast<float>(pos.x()), static_cast<float>(pos.y()));
    const Mat4 invModel = active.transform.toInverseMatrix();
    const Vec3 localOrigin = transformPoint(invModel, worldRay.origin);
    const Vec3 localDir = normalizedOrZero(transformVector(invModel, worldRay.direction));
    const auto hit = m_picker.pick(active.mesh, localOrigin, localDir);

    BrushCursorOverlay overlay;
    if (hit.has_value()) {
        const Mat4 model = active.transform.toMatrix();
        const float avgScale = (std::abs(active.transform.scale.x) +
                                std::abs(active.transform.scale.y) +
                                std::abs(active.transform.scale.z)) /
                               3.0f;
        overlay.visible = true;
        overlay.position = transformPoint(model, hit->position);
        overlay.normal = normalizedOrZero(transformVector(model, hit->normal));
        overlay.radius = m_brushSettings.radius * std::max(0.05f, avgScale);
        if (m_brushSettings.mirrorX && std::abs(hit->position.x) > 1e-4f) {
            overlay.mirrorVisible = true;
            overlay.mirrorPosition =
                transformPoint(model, Vec3{-hit->position.x, hit->position.y, hit->position.z});
            overlay.mirrorNormal = normalizedOrZero(
                transformVector(model, Vec3{-hit->normal.x, hit->normal.y, hit->normal.z}));
        }
    }
    m_renderer->setBrushCursor(overlay);
    requestUpdate();
}

void ViewportWindow::mouseMoveEvent(QMouseEvent* event) {
    if (m_tabletActive) {
        event->accept();
        return;
    }
    if (m_mode != InteractionMode::None) {
        movePointer(event->position(), PointerKinematics{});
    }
    if (m_mode == InteractionMode::None || m_mode == InteractionMode::Sculpt) {
        updateHoverCursor(event->position());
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
    PointerKinematics kin;
    kin.pressure = static_cast<float>(event->pressure());
    kin.tiltXDegrees = static_cast<float>(event->xTilt());
    kin.tiltYDegrees = static_cast<float>(event->yTilt());
    kin.rotationDegrees = static_cast<float>(event->rotation());
    kin.isEraser = (event->pointerType() == QPointingDevice::PointerType::Eraser);

    switch (event->type()) {
        case QEvent::TabletPress: {
            m_tabletActive = true;
            // Respect stylus barrel buttons (Right/Middle) for Orbit/Pan/Zoom; default to Left.
            Qt::MouseButtons btns = event->buttons();
            if (btns == Qt::NoButton) {
                btns = Qt::LeftButton;
            }
            emit penTelemetryChanged(kin.pressure, kin.tiltXDegrees, kin.tiltYDegrees, kin.isEraser, true);
            beginPointer(event->position(), btns, event->modifiers(), kin);
            updateHoverCursor(event->position());
            event->accept();
            break;
        }
        case QEvent::TabletMove:
            emit penTelemetryChanged(
                kin.pressure, kin.tiltXDegrees, kin.tiltYDegrees, kin.isEraser, m_tabletActive);
            if (m_tabletActive && m_mode != InteractionMode::None) {
                movePointer(event->position(), kin);
            }
            if (m_mode == InteractionMode::None || m_mode == InteractionMode::Sculpt) {
                updateHoverCursor(event->position());
            }
            event->accept();
            break;
        case QEvent::TabletRelease:
            endPointer();
            m_tabletActive = false;
            emit penTelemetryChanged(0.0f, kin.tiltXDegrees, kin.tiltYDegrees, kin.isEraser, false);
            event->accept();
            break;
        default:
            QWindow::tabletEvent(event);
            break;
    }
}

void ViewportWindow::keyPressEvent(QKeyEvent* event) {
    if (!event->isAutoRepeat() &&
        event->modifiers() == Qt::NoModifier &&
        (event->key() == Qt::Key_Space || event->key() == Qt::Key_B)) {
        emit radialMenuRequested(event->key());
        event->accept();
        return;
    }
    QWindow::keyPressEvent(event);
}

}  // namespace sculptforge
