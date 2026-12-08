#include "app/MainWindow.hpp"
#include "core/MeshPicker.hpp"
#include "io/ObjIO.hpp"
#include "io/SforgeProjectIO.hpp"
#include "io/StlIO.hpp"
#include "viewport/D3D12Renderer.hpp"
#include "viewport/ViewportWindow.hpp"

#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QShortcut>
#include <QSlider>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <sstream>

namespace sculptforge {

namespace {

constexpr int kRadiusMinSlider = 5;    // 0.05
constexpr int kRadiusMaxSlider = 150;  // 1.50
constexpr int kStrengthMinSlider = 1;  // 0.01
constexpr int kStrengthMaxSlider = 100;

}  // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setupUi();
    setupMenusAndToolbar();
    setupBrushDock();
    applyBrushUiToViewport();
    updateWindowTitleAndActions();
    updateStatusMetrics();
}

void MainWindow::setupUi() {
    resize(1280, 800);
    setMinimumSize(800, 600);

    m_viewportHost = new QWidget(this);
    m_viewportHost->setObjectName(QStringLiteral("ViewportHost"));

    auto* layout = new QVBoxLayout(m_viewportHost);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_viewportWindow = new ViewportWindow(std::make_unique<D3D12Renderer>());
    connect(m_viewportWindow,
            &ViewportWindow::rendererInitFailed,
            this,
            &MainWindow::onRendererInitFailed);
    connect(m_viewportWindow, &ViewportWindow::documentModified, this, [this]() {
        updateWindowTitleAndActions();
        updateStatusMetrics();
    });

    m_viewportContainer = QWidget::createWindowContainer(m_viewportWindow, m_viewportHost);
    m_viewportContainer->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(m_viewportContainer);

    m_viewportWindow->setDocument(&m_document);
    setCentralWidget(m_viewportHost);

    m_navHintLabel = new QLabel(
        tr("LMB Sculpt  |  RMB / Alt+LMB Orbit  |  MMB Pan  |  Wheel Zoom  |  F Frame"), this);
    m_navHintLabel->setContentsMargins(8, 0, 8, 0);
    statusBar()->addWidget(m_navHintLabel, 1);

    m_meshStatsLabel = new QLabel(this);
    m_meshStatsLabel->setContentsMargins(8, 0, 8, 0);
    statusBar()->addPermanentWidget(m_meshStatsLabel);
}

void MainWindow::setupMenusAndToolbar() {
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));

    QAction* newAction = fileMenu->addAction(tr("&New Sphere"));
    newAction->setShortcut(QKeySequence::New);
    newAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(newAction, &QAction::triggered, this, &MainWindow::onNewDocument);

    QAction* openAction = fileMenu->addAction(tr("&Open Project..."));
    openAction->setShortcut(QKeySequence::Open);
    openAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(openAction, &QAction::triggered, this, &MainWindow::onOpenProject);

    QAction* saveAction = fileMenu->addAction(tr("&Save"));
    saveAction->setShortcut(QKeySequence::Save);
    saveAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(saveAction, &QAction::triggered, this, &MainWindow::onSaveProject);

    QAction* saveAsAction = fileMenu->addAction(tr("Save &As..."));
    saveAsAction->setShortcut(QKeySequence::SaveAs);
    saveAsAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(saveAsAction, &QAction::triggered, this, &MainWindow::onSaveProjectAs);

    fileMenu->addSeparator();

    QAction* importAction = fileMenu->addAction(tr("&Import OBJ / STL..."));
    connect(importAction, &QAction::triggered, this, &MainWindow::onImportMesh);

    QAction* exportObjAction = fileMenu->addAction(tr("Export &OBJ..."));
    connect(exportObjAction, &QAction::triggered, this, &MainWindow::onExportObj);

    QAction* exportStlAction = fileMenu->addAction(tr("Export &STL (Binary)..."));
    connect(exportStlAction, &QAction::triggered, this, &MainWindow::onExportStl);

    fileMenu->addSeparator();

    QAction* exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    QMenu* editMenu = menuBar()->addMenu(tr("&Edit"));
    m_undoAction = editMenu->addAction(tr("&Undo"));
    m_undoAction->setShortcut(QKeySequence::Undo);
    m_undoAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_undoAction, &QAction::triggered, this, &MainWindow::performUndo);

    m_redoAction = editMenu->addAction(tr("&Redo"));
    m_redoAction->setShortcuts({QKeySequence::Redo, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)});
    m_redoAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_redoAction, &QAction::triggered, this, &MainWindow::performRedo);

    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    m_frameAction = viewMenu->addAction(tr("&Frame Mesh"));
    m_frameAction->setShortcut(QKeySequence(Qt::Key_F));
    m_frameAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_frameAction, &QAction::triggered, this, [this]() {
        if (m_viewportWindow) {
            m_viewportWindow->frameMesh();
        }
    });

    auto* toolbar = addToolBar(tr("Workspace"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->addAction(m_undoAction);
    toolbar->addAction(m_redoAction);
    toolbar->addSeparator();
    toolbar->addAction(m_frameAction);

    // Quick radius shortcuts: [ and ]
    auto* decRadius = new QShortcut(QKeySequence(Qt::Key_BracketLeft), this);
    decRadius->setContext(Qt::ApplicationShortcut);
    connect(decRadius, &QShortcut::activated, this, [this]() { adjustBrushRadius(-0.04f); });

    auto* incRadius = new QShortcut(QKeySequence(Qt::Key_BracketRight), this);
    incRadius->setContext(Qt::ApplicationShortcut);
    connect(incRadius, &QShortcut::activated, this, [this]() { adjustBrushRadius(0.04f); });
}

void MainWindow::setupBrushDock() {
    auto* dock = new QDockWidget(tr("Brush"), this);
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    dock->setFeatures(QDockWidget::DockWidgetMovable);

    auto* panel = new QWidget(dock);
    panel->setObjectName(QStringLiteral("BrushPanel"));
    panel->setFixedWidth(228);

    auto* root = new QVBoxLayout(panel);
    root->setContentsMargins(16, 12, 16, 16);
    root->setSpacing(10);

    // Brush family selector (1 primary control group)
    auto* familyLabel = new QLabel(tr("Tool"), panel);
    familyLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(familyLabel);

    m_brushGroup = new QButtonGroup(panel);
    m_brushGroup->setExclusive(true);

    auto addBrushButton = [&](const QString& label, BrushKind kind, const QKeySequence& shortcut) {
        auto* btn = new QPushButton(label, panel);
        btn->setCheckable(true);
        btn->setShortcut(shortcut);
        m_brushGroup->addButton(btn, static_cast<int>(kind));
        root->addWidget(btn);
        return btn;
    };

    QPushButton* drawBtn = addBrushButton(tr("Draw"), BrushKind::Draw, QKeySequence(Qt::Key_1));
    addBrushButton(tr("Smooth"), BrushKind::Smooth, QKeySequence(Qt::Key_2));
    addBrushButton(tr("Inflate"), BrushKind::Inflate, QKeySequence(Qt::Key_3));
    drawBtn->setChecked(true);

    connect(m_brushGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_brushSettings.kind = static_cast<BrushKind>(id);
        applyBrushUiToViewport();
    });

    // Radius control
    auto* radiusHeader = new QHBoxLayout();
    auto* radiusLabel = new QLabel(tr("Radius"), panel);
    radiusLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_radiusValueLabel = new QLabel(panel);
    m_radiusValueLabel->setObjectName(QStringLiteral("ValueReadout"));
    radiusHeader->addWidget(radiusLabel);
    radiusHeader->addStretch(1);
    radiusHeader->addWidget(m_radiusValueLabel);
    root->addLayout(radiusHeader);

    m_radiusSlider = new QSlider(Qt::Horizontal, panel);
    m_radiusSlider->setRange(kRadiusMinSlider, kRadiusMaxSlider);
    m_radiusSlider->setValue(static_cast<int>(std::lround(m_brushSettings.radius * 100.0f)));
    connect(m_radiusSlider, &QSlider::valueChanged, this, [this](int value) {
        m_brushSettings.radius = static_cast<float>(value) / 100.0f;
        applyBrushUiToViewport();
    });
    root->addWidget(m_radiusSlider);

    // Strength control
    auto* strengthHeader = new QHBoxLayout();
    auto* strengthLabel = new QLabel(tr("Strength"), panel);
    strengthLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_strengthValueLabel = new QLabel(panel);
    m_strengthValueLabel->setObjectName(QStringLiteral("ValueReadout"));
    strengthHeader->addWidget(strengthLabel);
    strengthHeader->addStretch(1);
    strengthHeader->addWidget(m_strengthValueLabel);
    root->addLayout(strengthHeader);

    m_strengthSlider = new QSlider(Qt::Horizontal, panel);
    m_strengthSlider->setRange(kStrengthMinSlider, kStrengthMaxSlider);
    m_strengthSlider->setValue(static_cast<int>(std::lround(m_brushSettings.strength * 100.0f)));
    connect(m_strengthSlider, &QSlider::valueChanged, this, [this](int value) {
        m_brushSettings.strength = static_cast<float>(value) / 100.0f;
        applyBrushUiToViewport();
    });
    root->addWidget(m_strengthSlider);

    // Symmetry & input options
    auto* optionsLabel = new QLabel(tr("Symmetry & Input"), panel);
    optionsLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(optionsLabel);

    m_mirrorXCheck = new QCheckBox(tr("Mirror X (X)"), panel);
    m_mirrorXCheck->setChecked(m_brushSettings.mirrorX);
    connect(m_mirrorXCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_brushSettings.mirrorX = checked;
        applyBrushUiToViewport();
    });
    root->addWidget(m_mirrorXCheck);

    auto* mirrorShortcut = new QShortcut(QKeySequence(Qt::Key_X), this);
    mirrorShortcut->setContext(Qt::ApplicationShortcut);
    connect(mirrorShortcut, &QShortcut::activated, this, [this]() {
        if (m_mirrorXCheck) {
            m_mirrorXCheck->toggle();
        }
    });

    m_pressureCheck = new QCheckBox(tr("Tablet pressure"), panel);
    m_pressureCheck->setChecked(m_brushSettings.pressureSensitivity);
    connect(m_pressureCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_brushSettings.pressureSensitivity = checked;
        applyBrushUiToViewport();
    });
    root->addWidget(m_pressureCheck);

    root->addStretch(1);
    dock->setWidget(panel);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
}

void MainWindow::applyBrushUiToViewport() {
    if (m_radiusValueLabel) {
        m_radiusValueLabel->setText(QString::number(m_brushSettings.radius, 'f', 2));
    }
    if (m_strengthValueLabel) {
        m_strengthValueLabel->setText(QString::number(m_brushSettings.strength, 'f', 2));
    }
    if (m_viewportWindow) {
        m_viewportWindow->setBrushSettings(m_brushSettings);
    }
}

void MainWindow::adjustBrushRadius(float delta) {
    if (!m_radiusSlider) {
        return;
    }
    const int nextVal = std::clamp(
        m_radiusSlider->value() + static_cast<int>(std::lround(delta * 100.0f)),
        kRadiusMinSlider,
        kRadiusMaxSlider);
    m_radiusSlider->setValue(nextVal);
}

void MainWindow::performUndo() {
    if (m_document.history().undo(m_document)) {
        if (m_viewportWindow) {
            m_viewportWindow->syncDocument();
        }
        updateWindowTitleAndActions();
        updateStatusMetrics();
    }
}

void MainWindow::performRedo() {
    if (m_document.history().redo(m_document)) {
        if (m_viewportWindow) {
            m_viewportWindow->syncDocument();
        }
        updateWindowTitleAndActions();
        updateStatusMetrics();
    }
}

void MainWindow::updateWindowTitleAndActions() {
    const QString dirtyMark = m_document.isDirty() ? QStringLiteral("*") : QString();
    setWindowTitle(QStringLiteral("%1%2 — %3 %4")
                       .arg(QString::fromStdString(m_document.name()),
                            dirtyMark,
                            QCoreApplication::applicationName(),
                            QCoreApplication::applicationVersion()));
    if (m_undoAction) {
        m_undoAction->setEnabled(m_document.history().canUndo());
    }
    if (m_redoAction) {
        m_redoAction->setEnabled(m_document.history().canRedo());
    }
}

void MainWindow::updateStatusMetrics() {
    if (!m_meshStatsLabel) {
        return;
    }
    const Mesh& mesh = m_document.mesh();
    m_meshStatsLabel->setText(QStringLiteral("%1  |  %2 verts  %3 tris")
                                  .arg(QString::fromStdString(m_document.name()))
                                  .arg(mesh.vertexCount())
                                  .arg(mesh.triangleCount()));
}

bool MainWindow::confirmDiscardChanges() {
    if (!m_document.isDirty()) {
        return true;
    }
    const auto choice = QMessageBox::question(
        this,
        tr("Unsaved Changes"),
        tr("Save changes to \"%1\" before continuing?")
            .arg(QString::fromStdString(m_document.name())),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);
    if (choice == QMessageBox::Save) {
        return onSaveProject();
    }
    return choice == QMessageBox::Discard;
}

void MainWindow::onNewDocument() {
    if (!confirmDiscardChanges()) {
        return;
    }
    m_document.replaceMesh(makeSubdividedSphere(1.0f, 16), "Sphere");
    m_document.markSaved();
    m_currentFilePath.clear();
    if (m_viewportWindow) {
        m_viewportWindow->setDocument(&m_document);
    }
    updateWindowTitleAndActions();
    updateStatusMetrics();
}

void MainWindow::onOpenProject() {
    if (!confirmDiscardChanges()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open SculptForge Project"), QString(), tr("SculptForge Projects (*.sforge)"));
    if (path.isEmpty()) {
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(
            this, tr("Open Failed"), tr("Could not open file:\n%1").arg(file.errorString()));
        return;
    }

    const QByteArray bytes = file.readAll();
    std::istringstream iss(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())),
                           std::ios::binary);
    auto result = readSforgeStream(iss);
    if (!result.ok()) {
        QMessageBox::warning(
            this, tr("Open Failed"), QString::fromStdString(result.error));
        return;
    }

    m_document.replaceMesh(std::move(result.value->mesh()), result.value->name());
    m_document.markSaved();
    m_currentFilePath = path;
    if (m_viewportWindow) {
        m_viewportWindow->setDocument(&m_document);
    }
    updateWindowTitleAndActions();
    updateStatusMetrics();
}

bool MainWindow::onSaveProject() {
    if (m_currentFilePath.isEmpty()) {
        return onSaveProjectAs();
    }

    std::ostringstream oss(std::ios::binary);
    const IoStatus status = writeSforgeStream(oss, m_document);
    if (!status.ok) {
        QMessageBox::warning(this, tr("Save Failed"), QString::fromStdString(status.error));
        return false;
    }

    const std::string payload = oss.str();
    QSaveFile saveFile(m_currentFilePath);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(
            this, tr("Save Failed"), tr("Could not open target file:\n%1").arg(saveFile.errorString()));
        return false;
    }
    if (saveFile.write(payload.data(), static_cast<qint64>(payload.size())) !=
            static_cast<qint64>(payload.size()) ||
        !saveFile.commit()) {
        QMessageBox::warning(
            this, tr("Save Failed"), tr("Could not write project file:\n%1").arg(saveFile.errorString()));
        return false;
    }

    m_document.markSaved();
    updateWindowTitleAndActions();
    return true;
}

bool MainWindow::onSaveProjectAs() {
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save SculptForge Project"), m_currentFilePath, tr("SculptForge Projects (*.sforge)"));
    if (path.isEmpty()) {
        return false;
    }
    m_currentFilePath = path.endsWith(QStringLiteral(".sforge"), Qt::CaseInsensitive)
                            ? path
                            : path + QStringLiteral(".sforge");
    m_document.setName(QFileInfo(m_currentFilePath).completeBaseName().toStdString());
    return onSaveProject();
}

void MainWindow::onImportMesh() {
    if (!confirmDiscardChanges()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Import Mesh"), QString(), tr("Meshes (*.obj *.stl);;Wavefront OBJ (*.obj);;STL (*.stl)"));
    if (path.isEmpty()) {
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(
            this, tr("Import Failed"), tr("Could not open file:\n%1").arg(file.errorString()));
        return;
    }

    const QByteArray bytes = file.readAll();
    std::istringstream iss(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())),
                           std::ios::binary);

    const bool isStl = path.endsWith(QStringLiteral(".stl"), Qt::CaseInsensitive);
    auto result = isStl ? readStl(iss) : readObj(iss);
    if (!result.ok()) {
        QMessageBox::warning(this, tr("Import Failed"), QString::fromStdString(result.error));
        return;
    }

    if (result.value->triangleCount() > MeshPicker::kRecommendedMaxTriangles) {
        QMessageBox::information(
            this,
            tr("High-Density Mesh"),
            tr("This mesh has %1 triangles, which exceeds the Phase 1 interactive target (%2). "
               "Sculpting responsiveness may be reduced.")
                .arg(result.value->triangleCount())
                .arg(MeshPicker::kRecommendedMaxTriangles));
    }

    m_document.replaceMesh(std::move(*result.value),
                           QFileInfo(path).completeBaseName().toStdString());
    m_document.markSaved();
    m_currentFilePath.clear();
    if (m_viewportWindow) {
        m_viewportWindow->setDocument(&m_document);
    }
    updateWindowTitleAndActions();
    updateStatusMetrics();
}

void MainWindow::onExportObj() {
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Export OBJ"), QString(), tr("Wavefront OBJ (*.obj)"));
    if (path.isEmpty()) {
        return;
    }

    std::ostringstream oss;
    const IoStatus status = writeObj(oss, m_document.mesh());
    if (!status.ok) {
        QMessageBox::warning(this, tr("Export Failed"), QString::fromStdString(status.error));
        return;
    }

    const std::string payload = oss.str();
    QSaveFile saveFile(path);
    if (!saveFile.open(QIODevice::WriteOnly) ||
        saveFile.write(payload.data(), static_cast<qint64>(payload.size())) !=
            static_cast<qint64>(payload.size()) ||
        !saveFile.commit()) {
        QMessageBox::warning(
            this, tr("Export Failed"), tr("Could not write OBJ file:\n%1").arg(saveFile.errorString()));
    }
}

void MainWindow::onExportStl() {
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Export Binary STL"), QString(), tr("STL Mesh (*.stl)"));
    if (path.isEmpty()) {
        return;
    }

    std::ostringstream oss(std::ios::binary);
    const IoStatus status = writeBinaryStl(oss, m_document.mesh());
    if (!status.ok) {
        QMessageBox::warning(this, tr("Export Failed"), QString::fromStdString(status.error));
        return;
    }

    const std::string payload = oss.str();
    QSaveFile saveFile(path);
    if (!saveFile.open(QIODevice::WriteOnly) ||
        saveFile.write(payload.data(), static_cast<qint64>(payload.size())) !=
            static_cast<qint64>(payload.size()) ||
        !saveFile.commit()) {
        QMessageBox::warning(
            this, tr("Export Failed"), tr("Could not write STL file:\n%1").arg(saveFile.errorString()));
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!confirmDiscardChanges()) {
        event->ignore();
        return;
    }
    if (m_viewportWindow) {
        m_viewportWindow->shutdownRenderer();
        m_viewportWindow->close();
    }
    QMainWindow::closeEvent(event);
    if (event->isAccepted()) {
        QCoreApplication::quit();
    }
}

void MainWindow::onRendererInitFailed(const QString& errorMessage) {
    statusBar()->showMessage(tr("DirectX 12 initialization failed"));
    QMessageBox::critical(
        this,
        tr("DirectX 12 Viewport Error"),
        tr("SculptForge could not initialize the DirectX 12 viewport.\n\n"
           "Details: %1\n\n"
           "Ensure a DirectX 12 compatible graphics driver is installed and try restarting.")
            .arg(errorMessage));
}

}  // namespace sculptforge
