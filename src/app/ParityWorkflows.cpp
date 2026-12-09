#include "app/ParityWorkflows.hpp"

#include "core/Remesh.hpp"
#include "core/UVStudio.hpp"
#include "core/UvUnwrap.hpp"
#include "io/ReviewPackage.hpp"
#include "io/SforgeProjectIO.hpp"

#include <QComboBox>
#include <QCheckBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <utility>

namespace sculptforge {
namespace {

void styleFloatingDialog(QDialog& dialog) {
    dialog.setObjectName(QStringLiteral("ControlSurface"));
    dialog.setWindowFlag(Qt::Tool, true);
    dialog.setWindowFlag(Qt::WindowCloseButtonHint, true);
    dialog.setAttribute(Qt::WA_TranslucentBackground, true);
    dialog.setWindowOpacity(0.97);
}

void commitActiveMesh(Document& document, Mesh mesh) {
    const auto before = document.subTools();
    const std::size_t activeIndex = document.activeSubToolIndex();
    auto& active = document.activeSubTool();
    active.mesh = std::move(mesh);
    if (!active.subdivLevels.empty() && active.activeSubdivLevel < active.subdivLevels.size()) {
        active.subdivLevels[active.activeSubdivLevel].mesh = active.mesh;
    }
    ++active.geometryRevision;
    document.notifyGeometryChanged();
    document.history().pushAction(SubToolSnapshotAction{before, activeIndex, document.subTools(), activeIndex});
}

class UvCanvas final : public QWidget {
public:
    explicit UvCanvas(Mesh& mesh, QWidget* parent = nullptr) : QWidget(parent), m_mesh(mesh) {
        setMinimumSize(380, 380);
        setMouseTracking(true);
    }
    void setSelectedIsland(std::size_t selected) { m_selected = selected; update(); }
    void setUdim(std::uint32_t udim) { m_udim = udim; update(); }
    void setChanged(std::function<void()> changed) { m_changed = std::move(changed); }
    void refresh() { update(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillRect(rect(), QColor(5, 14, 24, 150));
        const QRectF tile = tileRect();
        painter.setPen(QPen(QColor(79, 177, 208, 150), 1.2));
        painter.setBrush(QColor(8, 27, 42, 165));
        painter.drawRect(tile);
        painter.setPen(QPen(QColor(89, 154, 177, 42), 1));
        for (int i = 1; i < 10; ++i) {
            const qreal t = static_cast<qreal>(i) / 10.0;
            painter.drawLine(QPointF(tile.left() + tile.width() * t, tile.top()),
                             QPointF(tile.left() + tile.width() * t, tile.bottom()));
            painter.drawLine(QPointF(tile.left(), tile.top() + tile.height() * t),
                             QPointF(tile.right(), tile.top() + tile.height() * t));
        }
        const auto islands = findUvIslands(m_mesh);
        for (std::size_t i = 0; i < islands.size(); ++i) {
            const QColor fill = i == m_selected ? QColor(255, 170, 78, 94) : QColor(81, 194, 223, 62);
            const QColor edge = i == m_selected ? QColor(255, 191, 112, 230) : QColor(106, 222, 237, 168);
            painter.setPen(QPen(edge, i == m_selected ? 1.5 : 0.8));
            painter.setBrush(fill);
            for (const auto triangle : islands[i].triangles) {
                const std::size_t p = static_cast<std::size_t>(triangle) * 3;
                if (p + 2 >= m_mesh.indices.size()) continue;
                QPolygonF poly;
                for (int c = 0; c < 3; ++c) {
                    const auto vi = m_mesh.indices[p + static_cast<std::size_t>(c)];
                    if (vi >= m_mesh.uvs.size()) continue;
                poly << toCanvas(m_mesh.uvs[vi]);
                }
                if (poly.size() == 3) painter.drawPolygon(poly);
            }
        }
        painter.setPen(QColor(185, 209, 222));
        painter.drawText(QRectF(tile.left(), tile.bottom() + 8, tile.width(), 20), Qt::AlignLeft,
                         QStringLiteral("0–1 UV tile  ·  drag an island to arrange"));
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton) return;
        const auto islands = findUvIslands(m_mesh);
        const QPointF p = event->position();
        m_dragStart = p;
        m_dragTile = tileRect();
        const float u = static_cast<float>((p.x() - m_dragTile.left()) / m_dragTile.width());
        const float v = static_cast<float>(1.0 - (p.y() - m_dragTile.top()) / m_dragTile.height());
        const float tileU = static_cast<float>((m_udim - 1001u) % 10u);
        const float tileV = static_cast<float>((m_udim - 1001u) / 10u);
        m_dragIsland = -1;
        for (std::size_t i = 0; i < islands.size(); ++i) {
            const auto& b = islands[i].bounds;
            if (u + tileU >= b.minU && u + tileU <= b.maxU &&
                v + tileV >= b.minV && v + tileV <= b.maxV) {
                m_dragIsland = static_cast<int>(i);
            }
        }
        if (m_dragIsland >= 0) {
            m_selected = static_cast<std::size_t>(m_dragIsland);
            update();
        }
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (m_dragIsland < 0 || !(event->buttons() & Qt::LeftButton)) return;
        const double pxPerUv = m_dragTile.width();
        const QPointF d = event->position() - m_dragStart;
        if (pxPerUv > 0.0) {
            translateUvIsland(m_mesh, static_cast<std::size_t>(m_dragIsland),
                              static_cast<float>(d.x() / pxPerUv),
                              static_cast<float>(-d.y() / pxPerUv));
            m_dragStart = event->position();
            if (m_changed) m_changed();
            update();
        }
    }
    void mouseReleaseEvent(QMouseEvent*) override { m_dragIsland = -1; }

private:
    QRectF tileRect() const {
        const qreal side = std::max<qreal>(80.0, std::min(width(), height()) - 64.0);
        return QRectF((width() - side) * 0.5, 12.0, side, side);
    }
    QPointF toCanvas(const Vec2& uv) const {
        const QRectF tile = tileRect();
        const float tileU = static_cast<float>((m_udim - 1001u) % 10u);
        const float tileV = static_cast<float>((m_udim - 1001u) / 10u);
        return {tile.left() + static_cast<qreal>(uv.u - tileU) * tile.width(),
                tile.bottom() - static_cast<qreal>(uv.v - tileV) * tile.height()};
    }
    Mesh& m_mesh;
    std::size_t m_selected = 0;
    std::uint32_t m_udim = 1001;
    int m_dragIsland = -1;
    QPointF m_dragStart{};
    QRectF m_dragTile{};
    std::function<void()> m_changed;
};

ReviewVariation makeVariation(const Document& document, const std::string& name) {
    ReviewVariation variation;
    variation.name = name;
    for (const auto& source : document.subTools()) {
        ReviewSubTool item;
        item.name = source.name;
        item.transform = source.transform;
        item.mesh = source.mesh;
        variation.subTools.push_back(std::move(item));
    }
    return variation;
}

std::uint64_t utcMillis() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
}

std::pair<std::size_t, std::size_t> geometryStats(const ReviewVariation& v) {
    std::size_t vertices = 0, triangles = 0;
    for (const auto& item : v.subTools) {
        vertices += item.mesh.vertexCount();
        triangles += item.mesh.triangleCount();
    }
    return {vertices, triangles};
}

bool parseGuideCurve(const QString& text, std::vector<Vec3>& points) {
    points.clear();
    if (text.trimmed().isEmpty()) return true;
    const auto entries = text.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const auto& entry : entries) {
        const auto coordinates = entry.split(QLatin1Char(','), Qt::SkipEmptyParts);
        if (coordinates.size() != 3) return false;
        bool valid[3]{};
        const float x = coordinates[0].trimmed().toFloat(&valid[0]);
        const float y = coordinates[1].trimmed().toFloat(&valid[1]);
        const float z = coordinates[2].trimmed().toFloat(&valid[2]);
        const Vec3 point{x, y, z};
        if (!valid[0] || !valid[1] || !valid[2] || !isFinite(point)) return false;
        points.push_back(point);
    }
    return points.empty() || points.size() >= 2;
}

}  // namespace

bool openUvStudio(QWidget* parent, Document& document) {
    if (document.mesh().empty()) return false;
    Mesh working = document.mesh();
    if (working.uvs.size() != working.vertices.size()) working = unwrapMeshBoxAtlas(working);

    QDialog dialog(parent);
    styleFloatingDialog(dialog);
    dialog.setWindowTitle(QObject::tr("UV Studio"));
    dialog.resize(760, 610);
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(18, 16, 18, 16);
    auto* title = new QLabel(QObject::tr("UV STUDIO  /  ISLAND LAYOUT"), &dialog);
    title->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(title);
    auto* description = new QLabel(QObject::tr("Cut charts at sharp edges, arrange them across UDIM tiles, and drag islands to refine the layout."), &dialog);
    description->setWordWrap(true);
    root->addWidget(description);

    auto* canvas = new UvCanvas(working, &dialog);
    root->addWidget(canvas, 1);
    auto* controls = new QHBoxLayout();
    auto* islands = new QComboBox(&dialog);
    auto* udim = new QComboBox(&dialog);
    for (std::uint32_t tile = 1001; tile <= 1010; ++tile)
        udim->addItem(QString::number(tile), tile);
    auto* seamAngle = new QSpinBox(&dialog);
    seamAngle->setRange(15, 150);
    seamAngle->setValue(60);
    seamAngle->setSuffix(QObject::tr("°"));
    auto* cutSeams = new QPushButton(QObject::tr("Cut Sharp Seams"), &dialog);
    auto* density = new QDoubleSpinBox(&dialog);
    density->setRange(1.0, 8192.0);
    density->setDecimals(0);
    density->setSuffix(QObject::tr(" px/unit"));
    density->setValue(std::max(1.0, measureTexelDensity(working, 2048)));
    auto* rotate = new QPushButton(QObject::tr("Rotate 90°"), &dialog);
    auto* islandScale = new QDoubleSpinBox(&dialog);
    islandScale->setRange(10.0, 400.0);
    islandScale->setDecimals(0);
    islandScale->setValue(100.0);
    islandScale->setSuffix(QObject::tr("%"));
    auto* scaleIsland = new QPushButton(QObject::tr("Scale"), &dialog);
    auto* pack = new QPushButton(QObject::tr("Pack Islands"), &dialog);
    auto* packByTile = new QCheckBox(QObject::tr("Keep UDIM tiles"), &dialog);
    packByTile->setChecked(true);
    auto* setDensity = new QPushButton(QObject::tr("Set Density"), &dialog);
    auto* unwrap = new QPushButton(QObject::tr("Re-unwrap"), &dialog);
    controls->addWidget(islands, 1);
    controls->addWidget(udim);
    controls->addWidget(seamAngle);
    controls->addWidget(cutSeams);
    controls->addWidget(density);
    controls->addWidget(setDensity);
    controls->addWidget(rotate);
    controls->addWidget(islandScale);
    controls->addWidget(scaleIsland);
    controls->addWidget(pack);
    controls->addWidget(packByTile);
    controls->addWidget(unwrap);
    root->addLayout(controls);
    auto refreshIslands = [&, canvas]() {
        const auto charts = findUvIslands(working);
        const QSignalBlocker blocker(islands);
        islands->clear();
        for (std::size_t i = 0; i < charts.size(); ++i) {
            islands->addItem(QObject::tr("Island %1  ·  %2 faces").arg(i + 1).arg(charts[i].triangles.size()));
        }
        canvas->refresh();
    };
    canvas->setChanged(refreshIslands);
    refreshIslands();
    QObject::connect(islands, QOverload<int>::of(&QComboBox::currentIndexChanged), canvas,
                     [canvas](int index) { if (index >= 0) canvas->setSelectedIsland(static_cast<std::size_t>(index)); });
    QObject::connect(udim, QOverload<int>::of(&QComboBox::currentIndexChanged), canvas,
                     [canvas, udim](int index) {
                         if (index >= 0) canvas->setUdim(udim->itemData(index).toUInt());
                     });
    QObject::connect(udim, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog,
                     [&, udim, islands](int index) {
                         if (index >= 0 && islands->currentIndex() >= 0)
                             moveUvIslandToUdim(working, static_cast<std::size_t>(islands->currentIndex()),
                                                udim->itemData(index).toUInt());
                         refreshIslands();
                     });
    QObject::connect(cutSeams, &QPushButton::clicked, &dialog, [&]() {
        const auto count = cutUvSeamsByAngle(working, static_cast<float>(seamAngle->value()));
        if (count == 0)
            QMessageBox::information(&dialog, QObject::tr("UV seams"), QObject::tr("No edges exceeded this angle threshold."));
        else {
            working = unwrapMeshBoxAtlas(working);
            refreshIslands();
        }
    });
    QObject::connect(rotate, &QPushButton::clicked, &dialog, [&]() {
        const int i = islands->currentIndex();
        if (i >= 0) { rotateUvIsland(working, static_cast<std::size_t>(i), 1.57079632679f); refreshIslands(); }
    });
    QObject::connect(scaleIsland, &QPushButton::clicked, &dialog, [&]() {
        const int i = islands->currentIndex();
        if (i >= 0) { scaleUvIsland(working, static_cast<std::size_t>(i), static_cast<float>(islandScale->value() / 100.0)); refreshIslands(); }
    });
    QObject::connect(pack, &QPushButton::clicked, &dialog, [&]() {
        const bool packed = packByTile->isChecked()
            ? packUvIslandsByUdim(working, UvPackOptions{2048, 12, true})
            : packUvIslands(working, UvPackOptions{2048, 12, true});
        if (!packed) QMessageBox::information(&dialog, QObject::tr("UV packing"),
            QObject::tr("The charts could not fit with the current padding in their selected tile."));
        refreshIslands();
    });
    QObject::connect(setDensity, &QPushButton::clicked, &dialog, [&]() {
        setTexelDensity(working, density->value(), 2048); refreshIslands();
    });
    QObject::connect(unwrap, &QPushButton::clicked, &dialog, [&]() {
        working = unwrapMeshBoxAtlas(working); refreshIslands();
    });
    auto* footer = new QHBoxLayout();
    auto* densityReadout = new QLabel(&dialog);
    densityReadout->setObjectName(QStringLiteral("ValueReadout"));
    auto updateDensity = [&, densityReadout]() {
        densityReadout->setText(QObject::tr("Density: %1 px/unit").arg(measureTexelDensity(working, 2048), 0, 'f', 1));
    };
    updateDensity();
    canvas->setChanged([&]() { refreshIslands(); updateDensity(); });
    auto* apply = new QPushButton(QObject::tr("Apply UVs"), &dialog);
    auto* cancel = new QPushButton(QObject::tr("Cancel"), &dialog);
    footer->addWidget(densityReadout);
    footer->addStretch(1);
    footer->addWidget(apply);
    footer->addWidget(cancel);
    root->addLayout(footer);
    bool committed = false;
    QObject::connect(apply, &QPushButton::clicked, &dialog, [&]() { committed = true; dialog.accept(); });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || !committed) return false;
    commitActiveMesh(document, std::move(working));
    return true;
}

bool openTopologyWorkbench(QWidget* parent, Document& document, const std::function<void()>& syncViewport) {
    if (document.mesh().empty()) return false;
    const auto beforeSubTools = document.subTools();
    const std::size_t activeIndex = document.activeSubToolIndex();
    SubTool evaluatedSource = document.activeSubTool();
    if (!evaluatedSource.layers.empty()) evaluatedSource.evaluateLayers();
    const Mesh sourceMesh = evaluatedSource.mesh;
    QDialog dialog(parent);
    styleFloatingDialog(dialog);
    dialog.setWindowTitle(QObject::tr("Topology Workbench"));
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(18, 16, 18, 16);
    auto* title = new QLabel(QObject::tr("TOPOLOGY WORKBENCH  /  PREVIEW → COMMIT"), &dialog);
    title->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(title);
    auto* note = new QLabel(QObject::tr("Preview either triangle reduction or a guided Surface Nets remesh. Guide points align the sampling grid with their dominant XZ direction. Paint and masks transfer through the result. The mesh stores paired triangles rather than native quad faces."), &dialog);
    note->setWordWrap(true);
    root->addWidget(note);
    auto* form = new QFormLayout();
    auto* resolution = new QSpinBox(&dialog);
    resolution->setRange(16, 96);
    resolution->setSingleStep(4);
    resolution->setValue(48);
    auto* target = new QSlider(Qt::Horizontal, &dialog);
    target->setRange(10, 100);
    target->setValue(65);
    auto* targetLabel = new QLabel(&dialog);
    targetLabel->setObjectName(QStringLiteral("ValueReadout"));
    targetLabel->setText(QObject::tr("%1% of remeshed faces").arg(target->value()));
    auto* mode = new QComboBox(&dialog);
    mode->addItem(QObject::tr("Triangle reduction"));
    mode->addItem(QObject::tr("Guided quad flow"));
    auto* guideAngle = new QSpinBox(&dialog);
    guideAngle->setRange(-90, 90);
    guideAngle->setSuffix(QObject::tr("° around Y"));
    guideAngle->setToolTip(QObject::tr("Rotate the sampling grid to align the quad flow with the form."));
    auto* guideCurve = new QLineEdit(&dialog);
    guideCurve->setPlaceholderText(QObject::tr("x,y,z; x,y,z; x,y,z"));
    guideCurve->setToolTip(QObject::tr("Optional guide points in active-subtool local coordinates. The dominant XZ direction aligns the remesh sampling grid."));
    form->addRow(QObject::tr("Retopology mode"), mode);
    form->addRow(QObject::tr("Surface resolution"), resolution);
    form->addRow(QObject::tr("Flow direction"), guideAngle);
    form->addRow(QObject::tr("Guide curve points"), guideCurve);
    form->addRow(QObject::tr("Triangle target"), target);
    form->addRow(QObject::tr("Reduction"), targetLabel);
    root->addLayout(form);
    const auto updateModeControls = [mode, guideAngle, guideCurve, target, targetLabel]() {
        const bool quadMode = mode->currentIndex() == 1;
        guideAngle->setEnabled(quadMode);
        guideCurve->setEnabled(quadMode);
        target->setEnabled(!quadMode);
        targetLabel->setEnabled(!quadMode);
    };
    QObject::connect(mode, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog,
                     [updateModeControls](int) { updateModeControls(); });
    updateModeControls();
    QObject::connect(target, &QSlider::valueChanged, targetLabel,
                     [targetLabel](int value) { targetLabel->setText(QObject::tr("%1% of remeshed faces").arg(value)); });
    auto* preview = new QPushButton(QObject::tr("Compute Preview"), &dialog);
    auto* summary = new QLabel(QObject::tr("Current: %1 vertices · %2 triangles")
        .arg(sourceMesh.vertexCount()).arg(sourceMesh.triangleCount()), &dialog);
    summary->setWordWrap(true);
    root->addWidget(preview);
    root->addWidget(summary);
    auto* footer = new QHBoxLayout();
    auto* apply = new QPushButton(QObject::tr("Commit Result"), &dialog);
    auto* cancel = new QPushButton(QObject::tr("Cancel"), &dialog);
    footer->addStretch(1); footer->addWidget(apply); footer->addWidget(cancel);
    root->addLayout(footer);
    Mesh previewMesh;
    bool havePreview = false;
    auto compute = [&]() {
        const bool quadMode = mode->currentIndex() == 1;
        summary->setText(quadMode ? QObject::tr("Computing guided quad-flow surface…")
                                  : QObject::tr("Computing voxel surface and target density…"));
        dialog.repaint();
        if (quadMode) {
            std::vector<Vec3> guidePoints;
            if (!parseGuideCurve(guideCurve->text(), guidePoints)) {
                summary->setText(QObject::tr("Guide points must use x,y,z; x,y,z format with at least two points."));
                havePreview = false;
                apply->setEnabled(false);
                return;
            }
            if (guidePoints.empty()) {
                previewMesh = guidedQuadRemesh(sourceMesh, static_cast<std::uint32_t>(resolution->value()),
                                               static_cast<float>(guideAngle->value()));
            } else {
                const std::array<std::vector<Vec3>, 1> curves{std::move(guidePoints)};
                previewMesh = guidedQuadRemesh(sourceMesh, static_cast<std::uint32_t>(resolution->value()),
                                               curves);
            }
        } else {
            Mesh remeshed = voxelRemesh(sourceMesh, static_cast<std::uint32_t>(resolution->value()));
            previewMesh = decimateMesh(remeshed, static_cast<float>(target->value()) / 100.0f);
        }
        havePreview = !previewMesh.empty();
        summary->setText(havePreview
            ? QObject::tr("%1 preview: %2 vertices · %3 triangles  |  before: %4 vertices · %5 triangles")
                  .arg(quadMode ? QObject::tr("Guided quad-flow") : QObject::tr("Triangle reduction"))
                  .arg(previewMesh.vertexCount()).arg(previewMesh.triangleCount())
                  .arg(sourceMesh.vertexCount()).arg(sourceMesh.triangleCount())
            : QObject::tr("Preview failed. Try a different resolution or target."));
        apply->setEnabled(havePreview);
        if (havePreview) {
            document.subTools() = beforeSubTools;
            document.activeSubTool().mesh = previewMesh;
            document.notifyGeometryChanged();
            if (syncViewport) syncViewport();
        } else {
            document.subTools() = beforeSubTools;
            document.notifyGeometryChanged();
            if (syncViewport) syncViewport();
        }
    };
    QObject::connect(preview, &QPushButton::clicked, &dialog, compute);
    QObject::connect(resolution, QOverload<int>::of(&QSpinBox::valueChanged), &dialog, [&]() { havePreview = false; apply->setEnabled(false); });
    QObject::connect(target, &QSlider::valueChanged, &dialog, [&]() { havePreview = false; apply->setEnabled(false); });
    QObject::connect(guideAngle, QOverload<int>::of(&QSpinBox::valueChanged), &dialog, [&]() {
        havePreview = false;
        apply->setEnabled(false);
    });
    QObject::connect(guideCurve, &QLineEdit::textChanged, &dialog, [&]() {
        havePreview = false;
        apply->setEnabled(false);
    });
    QObject::connect(apply, &QPushButton::clicked, &dialog, [&]() {
        if (!havePreview && !previewMesh.empty()) return;
        if (previewMesh.empty()) compute();
        if (havePreview) dialog.accept();
    });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    const bool accepted = dialog.exec() == QDialog::Accepted && havePreview;
    if (!accepted) {
        document.subTools() = beforeSubTools;
        document.notifyGeometryChanged();
        if (syncViewport) syncViewport();
        return false;
    }
    document.subTools() = beforeSubTools;
    auto& active = document.activeSubTool();
    if (!active.layers.empty()) {
        active.evaluateLayers();
        active.layers.clear(); active.layerBaseVertices.clear(); active.activeLayerIndex.reset();
    }
    active.mesh = std::move(previewMesh);
    active.subdivLevels.clear(); active.activeSubdivLevel = 0;
    ++active.topologyRevision; ++active.geometryRevision;
    document.notifyGeometryChanged();
    document.history().pushAction(SubToolSnapshotAction{beforeSubTools, activeIndex, document.subTools(), activeIndex});
    return true;
}

bool openBranchHistory(QWidget* parent, Document& document) {
    QDialog dialog(parent);
    styleFloatingDialog(dialog);
    dialog.setWindowTitle(QObject::tr("Sculpt History Branches"));
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(18, 16, 18, 16);
    auto* title = new QLabel(QObject::tr("SCULPT HISTORY  /  BRANCH FILES"), &dialog);
    title->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(title);
    auto* explanation = new QLabel(QObject::tr("Create named .sforge checkpoints before experimenting. Compare a checkpoint with the current scene or load it as the active branch."), &dialog);
    explanation->setWordWrap(true);
    root->addWidget(explanation);
    auto* path = new QLineEdit(&dialog);
    path->setPlaceholderText(QObject::tr("Choose a .sforge branch file"));
    auto* choose = new QPushButton(QObject::tr("Browse…"), &dialog);
    auto* row = new QHBoxLayout(); row->addWidget(path, 1); row->addWidget(choose); root->addLayout(row);
    auto* summary = new QLabel(&dialog); summary->setWordWrap(true); root->addWidget(summary);
    auto* actions = new QHBoxLayout();
    auto* save = new QPushButton(QObject::tr("Save Current Branch"), &dialog);
    auto* compare = new QPushButton(QObject::tr("Compare"), &dialog);
    auto* load = new QPushButton(QObject::tr("Load Branch"), &dialog);
    actions->addWidget(save); actions->addWidget(compare); actions->addWidget(load); root->addLayout(actions);
    auto* close = new QPushButton(QObject::tr("Close"), &dialog); root->addWidget(close, 0, Qt::AlignRight);
    QObject::connect(choose, &QPushButton::clicked, &dialog, [&]() {
        const QString selected = QFileDialog::getOpenFileName(&dialog, QObject::tr("Choose SculptForge branch"), {},
                                                               QObject::tr("SculptForge project (*.sforge)"));
        if (!selected.isEmpty()) path->setText(selected);
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [&]() {
        const QString selected = QFileDialog::getSaveFileName(&dialog, QObject::tr("Save named history branch"),
            QString::fromStdString(document.name() + "-branch.sforge"), QObject::tr("SculptForge project (*.sforge)"));
        if (selected.isEmpty()) return;
        const QString branchPath = selected.endsWith(QStringLiteral(".sforge"), Qt::CaseInsensitive)
            ? selected : selected + QStringLiteral(".sforge");
        std::ofstream out(std::filesystem::path(branchPath.toStdWString()), std::ios::binary);
        const auto status = out ? writeSforgeStream(out, document) : IoStatus::failure("Could not open branch file.");
        if (status.ok) { path->setText(branchPath); summary->setText(QObject::tr("Saved checkpoint: %1").arg(branchPath)); }
        else QMessageBox::warning(&dialog, QObject::tr("Branch save failed"), QString::fromStdString(status.error));
    });
    auto readBranch = [&]() -> IoResult<Document> {
        std::ifstream in(std::filesystem::path(path->text().toStdWString()), std::ios::binary);
        if (!in) return IoResult<Document>::failure("Could not open the selected branch file.");
        return readSforgeStream(in);
    };
    QObject::connect(compare, &QPushButton::clicked, &dialog, [&]() {
        if (path->text().isEmpty()) return;
        auto branch = readBranch();
        if (!branch) { QMessageBox::warning(&dialog, QObject::tr("Branch compare failed"), QString::fromStdString(branch.error)); return; }
        const auto& other = branch.value->activeSubTool().mesh;
        const auto& current = document.mesh();
        summary->setText(QObject::tr("Current: %1 verts / %2 faces    Branch: %3 verts / %4 faces\nΔ: %5 verts / %6 faces")
            .arg(current.vertexCount()).arg(current.triangleCount()).arg(other.vertexCount()).arg(other.triangleCount())
            .arg(static_cast<qlonglong>(other.vertexCount()) - static_cast<qlonglong>(current.vertexCount()))
            .arg(static_cast<qlonglong>(other.triangleCount()) - static_cast<qlonglong>(current.triangleCount())));
    });
    QObject::connect(load, &QPushButton::clicked, &dialog, [&]() {
        if (path->text().isEmpty()) return;
        if (document.isDirty() && QMessageBox::question(&dialog, QObject::tr("Load branch"),
            QObject::tr("The current document has unsaved changes. Load the branch and replace this scene?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        auto branch = readBranch();
        if (!branch) { QMessageBox::warning(&dialog, QObject::tr("Branch load failed"), QString::fromStdString(branch.error)); return; }
        document = std::move(*branch.value);
        dialog.accept();
    });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    return dialog.exec() == QDialog::Accepted;
}

bool openReviewManager(QWidget* parent, Document& document, const CameraBookmark& camera) {
    QDialog dialog(parent);
    styleFloatingDialog(dialog);
    dialog.setWindowTitle(QObject::tr("Offline Model Review"));
    dialog.resize(650, 520);
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(18, 16, 18, 16);
    auto* title = new QLabel(QObject::tr("OFFLINE REVIEW  /  VERSIONS & ANNOTATIONS"), &dialog);
    title->setObjectName(QStringLiteral("SectionLabel")); root->addWidget(title);
    auto* help = new QLabel(QObject::tr("Create a portable local review folder. It contains OBJ versions, camera-pinned notes, and an editable manifest; no cloud account or network is used."), &dialog);
    help->setWordWrap(true); root->addWidget(help);
    auto* path = new QLineEdit(&dialog); path->setPlaceholderText(QObject::tr("Choose an existing .sfreview folder or a new folder path"));
    auto* browse = new QPushButton(QObject::tr("Browse…"), &dialog);
    auto* pathRow = new QHBoxLayout(); pathRow->addWidget(path, 1); pathRow->addWidget(browse); root->addLayout(pathRow);
    auto* load = new QPushButton(QObject::tr("Load Bundle"), &dialog);
    auto bundle = std::make_unique<ReviewPackage>();
    auto* metadata = new QFormLayout();
    auto* name = new QLineEdit(QString::fromStdString(document.name()), &dialog);
    auto* author = new QLineEdit(QStringLiteral("Artist"), &dialog);
    auto* note = new QLineEdit(&dialog); note->setPlaceholderText(QObject::tr("Feedback note anchored at the active model center"));
    metadata->addRow(QObject::tr("Review title"), name);
    metadata->addRow(QObject::tr("Author"), author);
    metadata->addRow(QObject::tr("New note"), note);
    root->addWidget(load); root->addLayout(metadata);
    auto* list = new QListWidget(&dialog); root->addWidget(list, 1);
    auto* compareInfo = new QLabel(&dialog); compareInfo->setWordWrap(true); root->addWidget(compareInfo);
    auto* buttons = new QHBoxLayout();
    auto* addVersion = new QPushButton(QObject::tr("Add Current as Version"), &dialog);
    auto* addNote = new QPushButton(QObject::tr("Add Camera-Pinned Note"), &dialog);
    auto* compare = new QPushButton(QObject::tr("Compare Versions"), &dialog);
    auto* openVersion = new QPushButton(QObject::tr("Open Selected Version"), &dialog);
    auto* save = new QPushButton(QObject::tr("Save Review Folder"), &dialog);
    buttons->addWidget(addVersion); buttons->addWidget(addNote); buttons->addWidget(compare); buttons->addWidget(openVersion); buttons->addWidget(save);
    root->addLayout(buttons);
    auto refresh = [&]() {
        name->setText(QString::fromStdString(bundle->title.empty() ? document.name() : bundle->title));
        list->clear();
        for (const auto& v : bundle->variations) {
            const auto [vertices, triangles] = geometryStats(v);
            list->addItem(QObject::tr("%1  ·  %2 verts  ·  %3 faces").arg(QString::fromStdString(v.name)).arg(vertices).arg(triangles));
        }
        for (const auto& c : bundle->comments) {
            list->addItem(QObject::tr("Note · %1: %2").arg(QString::fromStdString(c.author), QString::fromStdString(c.text)));
        }
    };
    bool loadedVersion = false;
    QObject::connect(browse, &QPushButton::clicked, &dialog, [&]() {
        const QString selected = QFileDialog::getExistingDirectory(&dialog, QObject::tr("Choose review bundle folder"));
        if (!selected.isEmpty()) path->setText(selected);
    });
    QObject::connect(load, &QPushButton::clicked, &dialog, [&]() {
        auto read = readReviewPackage(std::filesystem::path(path->text().toStdWString()));
        if (!read) { QMessageBox::warning(&dialog, QObject::tr("Review load failed"), QString::fromStdString(read.error)); return; }
        *bundle = std::move(*read.value); refresh();
    });
    QObject::connect(addVersion, &QPushButton::clicked, &dialog, [&]() {
        bool ok = false;
        const QString version = QInputDialog::getText(&dialog, QObject::tr("Add review version"),
            QObject::tr("Version name:"), QLineEdit::Normal, QObject::tr("Version %1").arg(bundle->variations.size() + 1), &ok);
        if (!ok || version.trimmed().isEmpty()) return;
        bundle->title = name->text().toStdString();
        bundle->sourceDocument = document.name();
        if (bundle->createdUtcMillis == 0) bundle->createdUtcMillis = utcMillis();
        bundle->variations.push_back(makeVariation(document, version.trimmed().toStdString()));
        refresh();
    });
    QObject::connect(addNote, &QPushButton::clicked, &dialog, [&]() {
        if (note->text().trimmed().isEmpty()) { QMessageBox::information(&dialog, QObject::tr("Review note"), QObject::tr("Enter a note first.")); return; }
        ReviewComment comment;
        comment.id = utcMillis(); comment.createdUtcMillis = comment.id;
        comment.author = author->text().trimmed().toStdString(); comment.text = note->text().trimmed().toStdString();
        comment.anchorPosition = document.activeSubTool().worldBounds().center();
        comment.camera = camera;
        bundle->comments.push_back(std::move(comment));
        note->clear(); refresh();
    });
    QObject::connect(compare, &QPushButton::clicked, &dialog, [&]() {
        if (bundle->variations.size() < 2) { compareInfo->setText(QObject::tr("Add at least two versions to compare.")); return; }
        const int currentRow = list->currentRow();
        const std::size_t a = 0;
        const std::size_t b = currentRow > 0 ? std::min<std::size_t>(static_cast<std::size_t>(currentRow), bundle->variations.size() - 1) : 1;
        const auto [av, at] = geometryStats(bundle->variations[a]);
        const auto [bv, bt] = geometryStats(bundle->variations[b]);
        compareInfo->setText(QObject::tr("%1 vs %2  ·  vertices %3 → %4 (%5)  ·  faces %6 → %7 (%8)")
            .arg(QString::fromStdString(bundle->variations[a].name), QString::fromStdString(bundle->variations[b].name))
            .arg(av).arg(bv).arg(static_cast<qlonglong>(bv) - static_cast<qlonglong>(av))
            .arg(at).arg(bt).arg(static_cast<qlonglong>(bt) - static_cast<qlonglong>(at)));
    });
    QObject::connect(openVersion, &QPushButton::clicked, &dialog, [&]() {
        const int row = list->currentRow();
        if (row < 0 || static_cast<std::size_t>(row) >= bundle->variations.size()) {
            QMessageBox::information(&dialog, QObject::tr("Choose a version"), QObject::tr("Select a model version in the list first."));
            return;
        }
        if (document.isDirty() && QMessageBox::question(&dialog, QObject::tr("Open review version"),
            QObject::tr("The current document has unsaved changes. Replace it with this review version?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        const auto& version = bundle->variations[static_cast<std::size_t>(row)];
        std::vector<SubTool> subTools;
        subTools.reserve(version.subTools.size());
        std::uint64_t id = 1;
        for (const auto& source : version.subTools) {
            SubTool item;
            item.id = id++;
            item.name = source.name;
            item.transform = source.transform;
            item.mesh = source.mesh;
            subTools.push_back(std::move(item));
        }
        document.replaceSubTools(std::move(subTools), 0, version.name);
        document.markSaved();
        loadedVersion = true;
        dialog.accept();
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [&]() {
        if (path->text().isEmpty()) {
            const QString selected = QFileDialog::getSaveFileName(&dialog, QObject::tr("Save review bundle folder"),
                QStringLiteral("SculptForge-Review.sfreview"), QObject::tr("Review folder name (*.sfreview)"));
            if (selected.isEmpty()) return;
            path->setText(selected.endsWith(QStringLiteral(".sfreview"), Qt::CaseInsensitive)
                ? selected : selected + QStringLiteral(".sfreview"));
        }
        bundle->title = name->text().toStdString();
        bundle->sourceDocument = document.name();
        if (bundle->createdUtcMillis == 0) bundle->createdUtcMillis = utcMillis();
        const IoStatus status = writeReviewPackage(std::filesystem::path(path->text().toStdWString()), *bundle);
        if (!status.ok) { QMessageBox::warning(&dialog, QObject::tr("Review save failed"), QString::fromStdString(status.error)); return; }
        QMessageBox::information(&dialog, QObject::tr("Review saved"), QObject::tr("Offline review folder saved. Copy the complete folder to share it."));
    });
    auto* close = new QPushButton(QObject::tr("Close"), &dialog);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    root->addWidget(close, 0, Qt::AlignRight);
    return dialog.exec() == QDialog::Accepted && loadedVersion;
}

}  // namespace sculptforge
