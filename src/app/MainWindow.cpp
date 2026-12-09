#include "app/MainWindow.hpp"
#include "app/BrushIcons.hpp"
#include "app/ParityWorkflows.hpp"
#include "app/PoseRigWorkflow.hpp"
#include "app/RadialBrushMenu.hpp"
#include "app/UpdateDialog.hpp"
#include "core/CommandRegistry.hpp"
#include "core/AlphaLibrary.hpp"
#include "core/FiberGen.hpp"
#include "core/MeshPicker.hpp"
#include "core/Primitives.hpp"
#include "core/UvUnwrap.hpp"
#include "io/FbxAsciiIO.hpp"
#include "io/ObjIO.hpp"
#include "io/PlyIO.hpp"
#include "io/SforgeProjectIO.hpp"
#include "io/StlIO.hpp"
#include "io/UsdIO.hpp"
#include "viewport/D3D12Renderer.hpp"
#include "viewport/ViewportWindow.hpp"

#include <QAction>
#include <QActionGroup>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QScrollArea>
#include <QResizeEvent>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>

#include <array>
#include <set>
#include <utility>
#include <QToolButton>
#include <QInputDialog>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <filesystem>
#include <sstream>

namespace sculptforge {

namespace {

constexpr int kRadiusMinSlider = 5;    // 0.05
constexpr int kRadiusMaxSlider = 150;  // 1.50
constexpr int kStrengthMinSlider = 1;  // 0.01
constexpr int kStrengthMaxSlider = 100;

void styleHologramMenu(QMenu* menu) {
    menu->setWindowFlags(menu->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    menu->setAttribute(Qt::WA_TranslucentBackground);
}

}  // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      m_autosave(m_document, this),
      m_updateManager(this) {
    loadUserPreferences();
    setupUi();
    setupMenusAndToolbar();
    setupBrushPage();
    setupInspectorPages();
    setupTimeline();
    setupWorkspaceControls();
    applyBrushUiToViewport();
    applySceneLookToViewport();
    refreshInspectorUi();
    updateWindowTitleAndActions();
    updateStatusMetrics();
    m_autosave.start(30000);
    QTimer::singleShot(0, this, [this]() {
        positionFloatingPanels();
        m_commandPanel->show();
        m_workspacePages->show();
        m_controlsPanel->show();
        m_commandPanel->raise();
        m_workspacePages->raise();
        m_controlsPanel->raise();
    });
    QTimer::singleShot(0, this, &MainWindow::checkCrashRecoveryOnStartup);
    QTimer::singleShot(2000, this, &MainWindow::checkUpdatesOnStartupIfEnabled);
}

void MainWindow::loadUserPreferences() {
    m_preferences = UserPreferences::load();
    m_brushSettings.pressureSensitivity = m_preferences.pressureStrength;
    m_brushSettings.pressureAffectsRadius = m_preferences.pressureRadius;
    m_brushSettings.pressureGamma = m_preferences.pressureGamma;
    m_brushSettings.tiltRotatesAlpha = m_preferences.tiltAlpha;
    m_brushSettings.lazyMouse = m_preferences.lazyMouse;
    m_brushSettings.lazySmoothing = m_preferences.lazySmoothing;
    m_brushSettings.eraserMode = m_preferences.eraserMode;
    m_brushSettings.mirrorX = m_preferences.mirrorX;
}

void MainWindow::saveUserPreferences() const {
    UserPreferences p = m_preferences;
    p.pressureStrength = m_brushSettings.pressureSensitivity;
    p.pressureRadius = m_brushSettings.pressureAffectsRadius;
    p.pressureGamma = m_brushSettings.pressureGamma;
    p.tiltAlpha = m_brushSettings.tiltRotatesAlpha;
    p.lazyMouse = m_brushSettings.lazyMouse;
    p.lazySmoothing = m_brushSettings.lazySmoothing;
    p.eraserMode = m_brushSettings.eraserMode;
    p.mirrorX = m_brushSettings.mirrorX;
    p.save();
}

void MainWindow::setupUi() {
    resize(1280, 800);
    setMinimumSize(760, 520);

    auto* workspace = new QWidget(this);
    workspace->setObjectName(QStringLiteral("HologramWorkspace"));
    m_workspaceLayout = new QVBoxLayout(workspace);
    m_workspaceLayout->setContentsMargins(0, 0, 0, 0);
    m_workspaceLayout->setSpacing(0);

    m_viewportHost = new QWidget(workspace);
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
    connect(m_viewportWindow, &ViewportWindow::strokeRecorded, this, [this](const QByteArray& event) {
        if (m_recordingBrushStrokes) m_brushReplayEvents.push_back(event);
    });
    connect(m_viewportWindow, &ViewportWindow::radialMenuRequested, this,
            [this](int key) { openRadialBrushMenu(key); });
    connect(m_viewportWindow,
            &ViewportWindow::penTelemetryChanged,
            this,
            [this](float pressure, float tiltX, float tiltY, bool isEraser, bool active) {
                if (!m_penTelemetryLabel) {
                    return;
                }
                if (active) {
                    const QString tip = isEraser ? QStringLiteral("Eraser") : QStringLiteral("Pen");
                    m_penTelemetryLabel->setText(
                        QStringLiteral("%1  P %2  Tilt %3, %4")
                            .arg(tip)
                            .arg(pressure, 0, 'f', 2)
                            .arg(static_cast<int>(std::lround(tiltX)))
                            .arg(static_cast<int>(std::lround(tiltY))));
                } else {
                    m_penTelemetryLabel->setText(QStringLiteral("Pen ready"));
                }
            });

    m_viewportContainer = QWidget::createWindowContainer(m_viewportWindow, m_viewportHost);
    m_viewportContainer->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(m_viewportContainer);

    m_viewportWindow->setDocument(&m_document);
    m_workspacePages = new QTabWidget(this);
    m_workspacePages->setObjectName(QStringLiteral("WorkspacePages"));
    m_workspacePages->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    m_workspacePages->setAttribute(Qt::WA_TranslucentBackground);
    m_workspacePages->setWindowOpacity(0.96);
    m_workspacePages->resize(332, 620);
    m_workspacePages->setUsesScrollButtons(true);
    m_viewportHost->setMinimumSize(1, 1);
    m_workspaceLayout->addWidget(m_viewportHost, 1);
    setCentralWidget(workspace);

    m_navHintLabel = new QLabel(tr("B / Space  Brush wheel"), this);
    m_navHintLabel->setToolTip(tr("Left drag sculpts · Ctrl masks · Shift smooths · Right drag orbits · Middle drag pans · Wheel zooms (SculptForge navigation)"));
    m_navHintLabel->setContentsMargins(8, 0, 8, 0);
    statusBar()->addWidget(m_navHintLabel, 1);

    m_penTelemetryLabel = new QLabel(tr("Pen ready"), this);
    m_penTelemetryLabel->setContentsMargins(8, 0, 8, 0);
    statusBar()->addPermanentWidget(m_penTelemetryLabel);

    m_meshStatsLabel = new QLabel(this);
    m_meshStatsLabel->setContentsMargins(8, 0, 8, 0);
    statusBar()->addPermanentWidget(m_meshStatsLabel);
}

void MainWindow::setupMenusAndToolbar() {
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    styleHologramMenu(fileMenu);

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
    auto* importMenu = fileMenu->addMenu(tr("&Import"));
    auto* exportMenu = fileMenu->addMenu(tr("&Export"));
    styleHologramMenu(importMenu);
    styleHologramMenu(exportMenu);

    QAction* importAction = importMenu->addAction(tr("OBJ / STL / PLY..."));
    connect(importAction, &QAction::triggered, this, &MainWindow::onImportMesh);

    QAction* importSubToolAction = importMenu->addAction(tr("Mesh as Su&bTool..."));
    connect(importSubToolAction, &QAction::triggered, this, &MainWindow::onImportSubTool);

    QAction* exportObjAction = exportMenu->addAction(tr("&OBJ..."));
    connect(exportObjAction, &QAction::triggered, this, &MainWindow::onExportObj);

    QAction* exportStlAction = exportMenu->addAction(tr("&STL (Binary)..."));
    connect(exportStlAction, &QAction::triggered, this, &MainWindow::onExportStl);

    QAction* exportPlyAction = exportMenu->addAction(tr("&PLY (Binary)..."));
    connect(exportPlyAction, &QAction::triggered, this, &MainWindow::onExportPly);

    QAction* importUsdaAction = importMenu->addAction(tr("OpenUSD (.usda)..."));
    connect(importUsdaAction, &QAction::triggered, this, &MainWindow::onImportUsda);

    QAction* exportUsdaAction = exportMenu->addAction(tr("OpenUSD (.usda)..."));
    connect(exportUsdaAction, &QAction::triggered, this, &MainWindow::onExportUsda);

    QAction* importFbxAction = importMenu->addAction(tr("FBX ASCII (.fbx)..."));
    connect(importFbxAction, &QAction::triggered, this, &MainWindow::onImportFbx);

    QAction* exportFbxAction = exportMenu->addAction(tr("FBX ASCII (.fbx)..."));
    connect(exportFbxAction, &QAction::triggered, this, &MainWindow::onExportFbx);

    fileMenu->addSeparator();

    QAction* bakeTexAction = fileMenu->addAction(tr("Bake Polypaint to PNG..."));
    connect(bakeTexAction, &QAction::triggered, this, &MainWindow::onBakePolypaintTexture);

    QAction* renderStillAction = fileMenu->addAction(tr("Render Still Image..."));
    renderStillAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    renderStillAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(renderStillAction, &QAction::triggered, this, &MainWindow::onRenderStillImage);

    fileMenu->addSeparator();

    QAction* exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    QMenu* editMenu = menuBar()->addMenu(tr("&Edit"));
    styleHologramMenu(editMenu);
    m_undoAction = editMenu->addAction(tr("&Undo"));
    m_undoAction->setShortcut(QKeySequence::Undo);
    m_undoAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_undoAction, &QAction::triggered, this, &MainWindow::performUndo);

    m_redoAction = editMenu->addAction(tr("&Redo"));
    m_redoAction->setShortcuts({QKeySequence::Redo, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)});
    m_redoAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_redoAction, &QAction::triggered, this, &MainWindow::performRedo);

    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    styleHologramMenu(viewMenu);
    QAction* frameAction = viewMenu->addAction(tr("&Frame Mesh"));
    m_frameAction = frameAction;
    m_frameAction->setShortcut(QKeySequence(Qt::Key_F));
    m_frameAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(m_frameAction, &QAction::triggered, this, [this]() {
        if (m_viewportWindow) {
            m_viewportWindow->frameMesh();
        }
    });

    QAction* polyFrameAction = viewMenu->addAction(tr("&PolyFrame (Wireframe)"));
    polyFrameAction->setIconText(tr("Wireframe"));
    polyFrameAction->setCheckable(true);
    polyFrameAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F));
    polyFrameAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(polyFrameAction, &QAction::toggled, this, [this](bool checked) {
        if (m_viewportWindow) {
            m_viewportWindow->setWireframeOverlay(checked);
        }
    });

    QMenu* toolsMenu = menuBar()->addMenu(tr("&Tools"));
    styleHologramMenu(toolsMenu);
    QAction* searchAction = toolsMenu->addAction(tr("Command &Search..."));
    searchAction->setIconText(tr("Find a tool"));
    searchAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_P));
    searchAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(searchAction, &QAction::triggered, this, &MainWindow::openCommandSearch);

    QAction* consoleAction = toolsMenu->addAction(tr("&Command Console..."));
    consoleAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    consoleAction->setShortcutContext(Qt::ApplicationShortcut);
    connect(consoleAction, &QAction::triggered, this, &MainWindow::openCommandConsole);

    toolsMenu->addSeparator();
    QAction* uvStudioAction = toolsMenu->addAction(tr("UV &Studio..."));
    connect(uvStudioAction, &QAction::triggered, this, [this]() {
        if (openUvStudio(this, m_document)) {
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            refreshInspectorUi(); updateWindowTitleAndActions(); updateStatusMetrics();
        }
    });
    QAction* topologyAction = toolsMenu->addAction(tr("Topology &Workbench..."));
    connect(topologyAction, &QAction::triggered, this, [this]() {
        m_autosave.stop();
        const bool changed = openTopologyWorkbench(this, m_document, [this]() {
                if (m_viewportWindow) m_viewportWindow->syncDocument();
            });
        m_autosave.start();
        if (changed) {
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            refreshInspectorUi(); updateWindowTitleAndActions(); updateStatusMetrics();
        }
    });
    QAction* branchesAction = toolsMenu->addAction(tr("Sculpt History &Branches..."));
    connect(branchesAction, &QAction::triggered, this, [this]() {
        if (openBranchHistory(this, m_document)) {
            m_currentFilePath.clear();
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            refreshInspectorUi(); updateWindowTitleAndActions(); updateStatusMetrics();
        }
    });
    QAction* reviewAction = toolsMenu->addAction(tr("Offline Model &Review..."));
    connect(reviewAction, &QAction::triggered, this, [this]() {
        const CameraBookmark camera = m_viewportWindow
            ? m_viewportWindow->camera().toBookmark("Review View") : CameraBookmark{};
        if (openReviewManager(this, m_document, camera)) {
            m_currentFilePath.clear();
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            refreshInspectorUi(); updateWindowTitleAndActions(); updateStatusMetrics();
        }
    });

    toolsMenu->addSeparator();
    QMenu* navMenu = toolsMenu->addMenu(tr("Navigation Preset"));
    styleHologramMenu(navMenu);
    auto* navPresets = new QActionGroup(navMenu);
    navPresets->setExclusive(true);
    auto addNavPreset = [&](const QString& label, NavigationPreset preset) {
        QAction* act = navMenu->addAction(label);
        act->setCheckable(true);
        navPresets->addAction(act);
        act->setChecked(m_preferences.navPreset == preset);
        connect(act, &QAction::triggered, this, [this, preset, label]() {
            m_preferences.navPreset = preset;
            if (m_viewportWindow) m_viewportWindow->setNavigationPreset(preset);
            saveUserPreferences();
            statusBar()->showMessage(tr("Navigation preset: %1").arg(label), 3000);
        });
    };
    addNavPreset(tr("SculptForge (Default)"), NavigationPreset::SculptForge);
    addNavPreset(tr("ZBrush Style"), NavigationPreset::ZBrush);
    addNavPreset(tr("Blender Style"), NavigationPreset::Blender);

    QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
    styleHologramMenu(helpMenu);
    QAction* checkUpdatesAction = helpMenu->addAction(tr("Check for &Updates..."));
    connect(checkUpdatesAction, &QAction::triggered, this, &MainWindow::openCheckForUpdatesDialog);
    helpMenu->addSeparator();
    QAction* aboutAction = helpMenu->addAction(tr("&About SculptForge"));
    connect(aboutAction, &QAction::triggered, this, [this]() {
        QMessageBox::about(
            this,
            tr("About SculptForge"),
            tr("<b>SculptForge %1</b><br>"
               "Standalone Windows 3D Sculpting &amp; Digital Modeling Studio<br>"
               "C++20 · Qt 6 · DirectX 12")
                .arg(QCoreApplication::applicationVersion()));
    });

    m_commandPanel = new QWidget(this);
    m_commandPanel->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    m_commandPanel->setAttribute(Qt::WA_TranslucentBackground);
    m_commandPanel->setWindowOpacity(0.96);
    auto* commandLayout = new QHBoxLayout(m_commandPanel);
    commandLayout->setContentsMargins(0, 0, 0, 0);
    auto* toolbar = new QToolBar(tr("Canvas commands"), m_commandPanel);
    toolbar->setObjectName(QStringLiteral("CanvasCommands"));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    commandLayout->addWidget(toolbar);
    auto* brand = new QLabel(tr("SculptForge"), toolbar);
    brand->setObjectName(QStringLiteral("WorkspaceBrand"));
    toolbar->addWidget(brand);
    toolbar->addSeparator();
    toolbar->addAction(m_undoAction);
    toolbar->addAction(m_redoAction);
    toolbar->addAction(m_frameAction);
    toolbar->addAction(polyFrameAction);
    auto* spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);
    toolbar->addAction(searchAction);
    viewMenu->addSeparator();
    auto* panelAction = viewMenu->addAction(tr("Tool Panel"));
    panelAction->setCheckable(true);
    panelAction->setChecked(true);
    panelAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Backslash));
    connect(panelAction, &QAction::toggled, m_workspacePages, &QWidget::setVisible);
    toolbar->addAction(panelAction);
    auto* timelineAction = viewMenu->addAction(tr("Timeline"));
    timelineAction->setCheckable(true);
    connect(timelineAction, &QAction::toggled, this, [this](bool visible) {
        m_timelinePanel->setVisible(visible);
        if (!visible && m_timelinePlaying) m_timelinePlayBtn->click();
    });
    toolbar->addAction(timelineAction);

    auto* radialMenuAction = viewMenu->addAction(tr("Radial Brush Menu"));
    radialMenuAction->setToolTip(tr("Open dynamic radial brush menu at cursor (Space or B)"));
    connect(radialMenuAction, &QAction::triggered, this,
            [this] { openRadialBrushMenu(); });

    auto* spaceRadialShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    spaceRadialShortcut->setContext(Qt::WindowShortcut);
    connect(spaceRadialShortcut, &QShortcut::activated, this,
            [this] { openRadialBrushMenu(Qt::Key_Space); });
    auto* brushRadialShortcut = new QShortcut(QKeySequence(Qt::Key_B), this);
    brushRadialShortcut->setContext(Qt::WindowShortcut);
    connect(brushRadialShortcut, &QShortcut::activated, this,
            [this] { openRadialBrushMenu(Qt::Key_B); });

    // Quick radius shortcuts: [ and ]
    auto* decRadius = new QShortcut(QKeySequence(Qt::Key_BracketLeft), this);
    decRadius->setContext(Qt::ApplicationShortcut);
    connect(decRadius, &QShortcut::activated, this, [this]() { adjustBrushRadius(-0.04f); });

    auto* incRadius = new QShortcut(QKeySequence(Qt::Key_BracketRight), this);
    incRadius->setContext(Qt::ApplicationShortcut);
    connect(incRadius, &QShortcut::activated, this, [this]() { adjustBrushRadius(0.04f); });
}

void MainWindow::setupBrushPage() {
    auto* scrollArea = new QScrollArea(m_workspacePages);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);

    auto* panel = new QWidget(scrollArea);
    panel->setObjectName(QStringLiteral("BrushPanel"));

    auto* root = new QVBoxLayout(panel);
    root->setContentsMargins(16, 12, 16, 16);
    root->setSpacing(10);

    // Brush family selector (1 primary control group)
    auto* familyLabel = new QLabel(tr("Tool"), panel);
    familyLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(familyLabel);

    m_brushGroup = new QButtonGroup(panel);
    m_brushGroup->setExclusive(true);

    auto* brushGrid = new QGridLayout();
    brushGrid->setHorizontalSpacing(6);
    brushGrid->setVerticalSpacing(6);

    int brushCell = 0;
    auto addBrushButton = [&](const QString& label, BrushKind kind, const QKeySequence& shortcut) {
        auto* btn = new QPushButton(label, panel);
        btn->setCheckable(true);
        btn->setIcon(createBrushIcon(kind, 18));
        btn->setIconSize(QSize(18, 18));
        btn->setToolTip(tr("%1 (%2)").arg(label, shortcut.toString(QKeySequence::NativeText)));
        auto* selectAction = new QAction(label, this);
        selectAction->setShortcut(shortcut);
        addAction(selectAction);
        connect(selectAction, &QAction::triggered, btn, &QPushButton::click);
        m_brushGroup->addButton(btn, static_cast<int>(kind));
        brushGrid->addWidget(btn, brushCell / 2, brushCell % 2);
        ++brushCell;
        return btn;
    };

    QPushButton* drawBtn = addBrushButton(tr("Draw"), BrushKind::Draw, QKeySequence(Qt::Key_1));
    addBrushButton(tr("Clay"), BrushKind::ClayBuildup, QKeySequence(Qt::Key_2));
    addBrushButton(tr("Inflate"), BrushKind::Inflate, QKeySequence(Qt::Key_3));
    addBrushButton(tr("Smooth"), BrushKind::Smooth, QKeySequence(Qt::Key_4));
    addBrushButton(tr("Crease"), BrushKind::Crease, QKeySequence(Qt::Key_5));
    addBrushButton(tr("Pinch"), BrushKind::Pinch, QKeySequence(Qt::Key_6));
    addBrushButton(tr("Flatten"), BrushKind::Flatten, QKeySequence(Qt::Key_7));
    addBrushButton(tr("Move"), BrushKind::Move, QKeySequence(Qt::Key_8));
    addBrushButton(tr("Morph"), BrushKind::Morph, QKeySequence(Qt::Key_M));
    addBrushButton(tr("Mask"), BrushKind::Mask, QKeySequence(Qt::Key_9));
    addBrushButton(tr("Paint"), BrushKind::Paint, QKeySequence(Qt::Key_0));
    drawBtn->setChecked(true);
    root->addLayout(brushGrid);

    connect(m_brushGroup, &QButtonGroup::idClicked, this, [this](int id) {
        m_brushSettings.kind = static_cast<BrushKind>(id);
        applyBrushUiToViewport();
    });

    // Alpha selector
    auto* alphaLabel = new QLabel(tr("Alpha"), panel);
    alphaLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(alphaLabel);

    m_alphaCombo = new QComboBox(panel);
    m_alphaCombo->addItem(tr("Smooth Radial"), static_cast<int>(AlphaKind::SmoothRadial));
    m_alphaCombo->addItem(tr("Sharp Radial"), static_cast<int>(AlphaKind::SharpRadial));
    m_alphaCombo->addItem(tr("Square Clay"), static_cast<int>(AlphaKind::Square));
    m_alphaCombo->addItem(tr("Organic Noise"), static_cast<int>(AlphaKind::Noise));
    m_alphaCombo->addItem(tr("Load Image..."), static_cast<int>(AlphaKind::CustomImage));
    connect(m_alphaCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int idx) {
        const auto kind = static_cast<AlphaKind>(m_alphaCombo->itemData(idx).toInt());
        if (kind == AlphaKind::CustomImage) {
            const QString path = QFileDialog::getOpenFileName(
                this, tr("Load Brush Alpha"), QString(), tr("Images (*.png *.jpg *.jpeg *.bmp)"));
            if (path.isEmpty()) {
                m_alphaCombo->setCurrentIndex(0);
                m_brushSettings.alpha = AlphaMap{};
            } else {
                QImage img(path);
                if (img.isNull()) {
                    QMessageBox::warning(this, tr("Alpha Load Failed"), tr("Could not read image file."));
                    m_alphaCombo->setCurrentIndex(0);
                    m_brushSettings.alpha = AlphaMap{};
                } else {
                    QImage gray = img.convertToFormat(QImage::Format_Grayscale8);
                    AlphaMap custom;
                    custom.kind = AlphaKind::CustomImage;
                    custom.width = static_cast<std::uint32_t>(gray.width());
                    custom.height = static_cast<std::uint32_t>(gray.height());
                    custom.pixels.resize(static_cast<std::size_t>(custom.width) * custom.height);
                    for (int y = 0; y < gray.height(); ++y) {
                        const uchar* row = gray.constScanLine(y);
                        for (int x = 0; x < gray.width(); ++x) {
                            custom.pixels[static_cast<std::size_t>(y) * custom.width + x] =
                                static_cast<float>(row[x]) / 255.0f;
                        }
                    }
                    m_brushSettings.alpha = std::move(custom);
                }
            }
        } else {
            m_brushSettings.alpha = AlphaMap{};
            m_brushSettings.alpha.kind = kind;
        }
        applyBrushUiToViewport();
    });
    root->addWidget(m_alphaCombo);
    auto* alphaWorkshop = new QPushButton(tr("Alpha Workshop…"), panel);
    alphaWorkshop->setToolTip(tr("Shape a radial brush profile and save or load a portable .sfalpha asset."));
    connect(alphaWorkshop, &QPushButton::clicked, this, [this, panel]() {
        QDialog dialog(panel);
        dialog.setWindowTitle(tr("Brush Alpha Workshop"));
        auto* layout = new QVBoxLayout(&dialog);
        auto* note = new QLabel(tr("Edit five radial falloff points from the brush center to its edge."), &dialog);
        note->setWordWrap(true);
        layout->addWidget(note);
        auto* form = new QFormLayout();
        std::array<QDoubleSpinBox*, 5> points{};
        const std::array<double, 5> defaults{1.0, 0.95, 0.72, 0.36, 0.0};
        for (int i = 0; i < 5; ++i) {
            points[static_cast<std::size_t>(i)] = new QDoubleSpinBox(&dialog);
            auto* control = points[static_cast<std::size_t>(i)];
            control->setRange(0.0, 1.0); control->setSingleStep(0.05); control->setDecimals(2);
            control->setValue(defaults[static_cast<std::size_t>(i)]);
            form->addRow(tr("Profile %1").arg(i + 1), control);
        }
        layout->addLayout(form);
        AlphaAsset loadedAsset;
        AlphaMap preview;
        auto makePreview = [&]() {
            std::array<float, 5> profile{};
            for (std::size_t i = 0; i < profile.size(); ++i) profile[i] = static_cast<float>(points[i]->value());
            preview = makeRadialProfileAlpha(profile);
        };
        auto* assetName = new QLineEdit(tr("SculptForge Radial Alpha"), &dialog);
        auto* buttons = new QHBoxLayout();
        auto* save = new QPushButton(tr("Save .sfalpha"), &dialog);
        auto* load = new QPushButton(tr("Load .sfalpha"), &dialog);
        auto* apply = new QPushButton(tr("Apply Alpha"), &dialog);
        buttons->addWidget(save); buttons->addWidget(load); buttons->addStretch(1); buttons->addWidget(apply);
        layout->addWidget(assetName); layout->addLayout(buttons);
        connect(save, &QPushButton::clicked, &dialog, [&]() {
            makePreview();
            const QString path = QFileDialog::getSaveFileName(&dialog, tr("Save Brush Alpha"), {}, tr("SculptForge Alpha (*.sfalpha)"));
            if (path.isEmpty()) return;
            AlphaAsset asset{assetName->text().trimmed().toStdString(), preview};
            std::string error;
            if (!writeAlphaAsset(std::filesystem::path(path.toStdWString()), asset, &error))
                QMessageBox::warning(&dialog, tr("Alpha Save Failed"), QString::fromStdString(error));
        });
        connect(load, &QPushButton::clicked, &dialog, [&]() {
            const QString path = QFileDialog::getOpenFileName(&dialog, tr("Load Brush Alpha"), {}, tr("SculptForge Alpha (*.sfalpha)"));
            if (path.isEmpty()) return;
            std::string error;
            if (!readAlphaAsset(std::filesystem::path(path.toStdWString()), loadedAsset, &error)) {
                QMessageBox::warning(&dialog, tr("Alpha Load Failed"), QString::fromStdString(error)); return;
            }
            preview = loadedAsset.alpha; assetName->setText(QString::fromStdString(loadedAsset.name));
        });
        connect(apply, &QPushButton::clicked, &dialog, &QDialog::accept);
        if (dialog.exec() != QDialog::Accepted) return;
        makePreview();
        m_brushSettings.alpha = loadedAsset.alpha.pixels.empty() ? std::move(preview) : std::move(loadedAsset.alpha);
        m_brushSettings.alpha.kind = AlphaKind::CustomImage;
        m_alphaCombo->setCurrentIndex(m_alphaCombo->findData(static_cast<int>(AlphaKind::CustomImage)));
        applyBrushUiToViewport();
        statusBar()->showMessage(tr("Applied brush alpha: %1").arg(assetName->text()), 3000);
    });
    root->addWidget(alphaWorkshop);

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

    // Stylus & Pen section
    auto* stylusLabel = new QLabel(tr("Stylus & Pen"), panel);
    stylusLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(stylusLabel);

    m_pressureCheck = new QCheckBox(tr("Pressure -> Strength"), panel);
    m_pressureCheck->setChecked(m_brushSettings.pressureSensitivity);
    connect(m_pressureCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_brushSettings.pressureSensitivity = checked;
        applyBrushUiToViewport();
    });
    root->addWidget(m_pressureCheck);

    m_pressureRadiusCheck = new QCheckBox(tr("Pressure -> Radius"), panel);
    m_pressureRadiusCheck->setChecked(m_brushSettings.pressureAffectsRadius);
    connect(m_pressureRadiusCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_brushSettings.pressureAffectsRadius = checked;
        applyBrushUiToViewport();
    });
    root->addWidget(m_pressureRadiusCheck);

    auto* gammaHeader = new QHBoxLayout();
    auto* gammaLabel = new QLabel(tr("Pen Curve"), panel);
    gammaLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_pressureGammaLabel = new QLabel(panel);
    m_pressureGammaLabel->setObjectName(QStringLiteral("ValueReadout"));
    gammaHeader->addWidget(gammaLabel);
    gammaHeader->addStretch(1);
    gammaHeader->addWidget(m_pressureGammaLabel);
    root->addLayout(gammaHeader);

    m_pressureGammaSlider = new QSlider(Qt::Horizontal, panel);
    m_pressureGammaSlider->setRange(40, 250);
    m_pressureGammaSlider->setValue(static_cast<int>(std::lround(m_brushSettings.pressureGamma * 100.0f)));
    connect(m_pressureGammaSlider, &QSlider::valueChanged, this, [this](int val) {
        m_brushSettings.pressureGamma = static_cast<float>(val) / 100.0f;
        applyBrushUiToViewport();
    });
    root->addWidget(m_pressureGammaSlider);

    m_tiltAlphaCheck = new QCheckBox(tr("Tilt -> Alpha angle"), panel);
    m_tiltAlphaCheck->setChecked(m_brushSettings.tiltRotatesAlpha);
    connect(m_tiltAlphaCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_brushSettings.tiltRotatesAlpha = checked;
        applyBrushUiToViewport();
    });
    root->addWidget(m_tiltAlphaCheck);

    m_lazyMouseCheck = new QCheckBox(tr("LazyMouse stabilizer (L)"), panel);
    m_lazyMouseCheck->setChecked(m_brushSettings.lazyMouse);
    connect(m_lazyMouseCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_brushSettings.lazyMouse = checked;
        applyBrushUiToViewport();
    });
    root->addWidget(m_lazyMouseCheck);

    auto* lazyShortcut = new QShortcut(QKeySequence(Qt::Key_L), this);
    lazyShortcut->setContext(Qt::ApplicationShortcut);
    connect(lazyShortcut, &QShortcut::activated, this, [this]() {
        if (m_lazyMouseCheck) {
            m_lazyMouseCheck->toggle();
        }
    });

    auto* lazyHeader = new QHBoxLayout();
    auto* lazyLabel = new QLabel(tr("Stabilize"), panel);
    lazyLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_lazySmoothLabel = new QLabel(panel);
    m_lazySmoothLabel->setObjectName(QStringLiteral("ValueReadout"));
    lazyHeader->addWidget(lazyLabel);
    lazyHeader->addStretch(1);
    lazyHeader->addWidget(m_lazySmoothLabel);
    root->addLayout(lazyHeader);

    m_lazySmoothSlider = new QSlider(Qt::Horizontal, panel);
    m_lazySmoothSlider->setRange(10, 90);
    m_lazySmoothSlider->setValue(static_cast<int>(std::lround(m_brushSettings.lazySmoothing * 100.0f)));
    connect(m_lazySmoothSlider, &QSlider::valueChanged, this, [this](int val) {
        m_brushSettings.lazySmoothing = static_cast<float>(val) / 100.0f;
        applyBrushUiToViewport();
    });
    root->addWidget(m_lazySmoothSlider);

    auto* eraserRow = new QHBoxLayout();
    auto* eraserLabel = new QLabel(tr("Eraser end"), panel);
    eraserLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_eraserModeCombo = new QComboBox(panel);
    m_eraserModeCombo->addItem(tr("Invert Brush"), static_cast<int>(EraserMode::InvertBrush));
    m_eraserModeCombo->addItem(tr("Smooth"), static_cast<int>(EraserMode::Smooth));
    connect(m_eraserModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        m_brushSettings.eraserMode = static_cast<EraserMode>(m_eraserModeCombo->itemData(idx).toInt());
        applyBrushUiToViewport();
    });
    eraserRow->addWidget(eraserLabel);
    eraserRow->addWidget(m_eraserModeCombo, 1);
    root->addLayout(eraserRow);

    m_invertCheck = new QCheckBox(tr("Invert stroke"), panel);
    m_invertCheck->setChecked(m_brushSettings.invertStroke);
    connect(m_invertCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_brushSettings.invertStroke = checked;
        applyBrushUiToViewport();
    });
    root->addWidget(m_invertCheck);

    // Paint color swatch
    auto* paintRow = new QHBoxLayout();
    auto* paintLabel = new QLabel(tr("Paint color"), panel);
    paintLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_paintColorBtn = new QPushButton(tr("Pick"), panel);
    m_paintColorBtn->setFixedHeight(26);
    auto updateSwatch = [this]() {
        if (!m_paintColorBtn) {
            return;
        }
        const QColor c = QColor::fromRgbF(
            m_brushSettings.paintColor.x, m_brushSettings.paintColor.y, m_brushSettings.paintColor.z);
        m_paintColorBtn->setStyleSheet(
            QStringLiteral("background-color: %1; color: %2; border: 1px solid #3b4150; border-radius: 4px;")
                .arg(c.name(), c.lightness() > 130 ? QStringLiteral("#111317") : QStringLiteral("#f4f5f7")));
    };
    updateSwatch();
    connect(m_paintColorBtn, &QPushButton::clicked, this, [this, updateSwatch]() {
        const QColor initial = QColor::fromRgbF(
            m_brushSettings.paintColor.x, m_brushSettings.paintColor.y, m_brushSettings.paintColor.z);
        const QColor chosen = QColorDialog::getColor(initial, this, tr("Select Polypaint Color"));
        if (chosen.isValid()) {
            m_brushSettings.paintColor = {
                static_cast<float>(chosen.redF()),
                static_cast<float>(chosen.greenF()),
                static_cast<float>(chosen.blueF()),
            };
            updateSwatch();
            applyBrushUiToViewport();
        }
    });
    paintRow->addWidget(paintLabel);
    paintRow->addStretch(1);
    paintRow->addWidget(m_paintColorBtn);
    root->addLayout(paintRow);

    // Mask actions
    auto* maskLabel = new QLabel(tr("Mask"), panel);
    maskLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(maskLabel);

    auto* maskRow = new QHBoxLayout();
    maskRow->setSpacing(6);
    auto* clearMaskBtn = new QPushButton(tr("Clear"), panel);
    auto* invertMaskBtn = new QPushButton(tr("Invert"), panel);
    auto* blurMaskBtn = new QPushButton(tr("Blur"), panel);
    maskRow->addWidget(clearMaskBtn);
    maskRow->addWidget(invertMaskBtn);
    maskRow->addWidget(blurMaskBtn);
    root->addLayout(maskRow);

    connect(clearMaskBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.clearActiveMask(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            updateWindowTitleAndActions();
        }
    });
    connect(invertMaskBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.invertActiveMask(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            updateWindowTitleAndActions();
        }
    });
    connect(blurMaskBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.blurActiveMask(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            updateWindowTitleAndActions();
        }
    });

    root->addStretch(1);
    scrollArea->setWidget(panel);
    m_workspacePages->addTab(scrollArea, tr("Sculpt"));
}

void MainWindow::setupInspectorPages() {
    auto* tabs = m_workspacePages;

    // Tab 1: Scene (SubTools, Transform, Geometry, Layers)
    auto* sceneScroll = new QScrollArea(tabs);
    sceneScroll->setWidgetResizable(true);
    sceneScroll->setFrameShape(QFrame::NoFrame);

    auto* panel = new QWidget(sceneScroll);
    panel->setObjectName(QStringLiteral("InspectorPanel"));

    auto* root = new QVBoxLayout(panel);
    root->setContentsMargins(14, 12, 14, 14);
    root->setSpacing(10);

    // SubTools section
    auto* stLabel = new QLabel(tr("SubTools"), panel);
    stLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(stLabel);

    m_subToolList = new QListWidget(panel);
    m_subToolList->setMinimumHeight(140);
    m_subToolList->setMaximumHeight(220);
    connect(m_subToolList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updatingInspectorUi || row < 0) {
            return;
        }
        if (m_document.setActiveSubTool(static_cast<std::size_t>(row))) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateStatusMetrics();
        }
    });
    connect(m_subToolList, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        if (m_updatingInspectorUi || !item) {
            return;
        }
        const int row = m_subToolList->row(item);
        if (row >= 0) {
            const bool vis = (item->checkState() == Qt::Checked);
            if (m_document.setSubToolVisible(static_cast<std::size_t>(row), vis)) {
                if (m_viewportWindow) {
                    m_viewportWindow->syncDocument();
                }
            }
        }
    });
    root->addWidget(m_subToolList);

    auto* stBtnRow = new QHBoxLayout();
    stBtnRow->setSpacing(6);
    auto* addSphereBtn = new QPushButton(tr("+ Sphere"), panel);
    auto* dupBtn = new QPushButton(tr("Duplicate"), panel);
    auto* delBtn = new QPushButton(tr("Delete"), panel);
    stBtnRow->addWidget(addSphereBtn);
    stBtnRow->addWidget(dupBtn);
    stBtnRow->addWidget(delBtn);
    root->addLayout(stBtnRow);

    connect(addSphereBtn, &QPushButton::clicked, this, [this]() {
        const std::size_t num = m_document.subTools().size() + 1;
        m_document.addSubTool(makeSubdividedSphere(0.75f, 14),
                              "Sphere " + std::to_string(num),
                              true);
        if (m_viewportWindow) {
            m_viewportWindow->syncDocument();
        }
        refreshInspectorUi();
        updateWindowTitleAndActions();
        updateStatusMetrics();
    });
    connect(dupBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.duplicateActiveSubTool(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        }
    });
    connect(delBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.removeActiveSubTool(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        }
    });

    // Transform section
    auto* xformHeader = new QHBoxLayout();
    auto* xformLabel = new QLabel(tr("Transform"), panel);
    xformLabel->setObjectName(QStringLiteral("SectionLabel"));
    auto* resetXformBtn = new QPushButton(tr("Reset"), panel);
    resetXformBtn->setFixedHeight(22);
    connect(resetXformBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.setActiveSubToolTransform(Transform{}, true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
        }
    });
    xformHeader->addWidget(xformLabel);
    xformHeader->addStretch(1);
    xformHeader->addWidget(resetXformBtn);
    root->addLayout(xformHeader);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(6);

    auto makeSpin = [&](double minV, double maxV, double step, int decimals) {
        auto* spin = new QDoubleSpinBox(panel);
        spin->setRange(minV, maxV);
        spin->setSingleStep(step);
        spin->setDecimals(decimals);
        spin->setKeyboardTracking(false);
        connect(spin,
                QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                this,
                [this](double) { applyTransformUiToActiveSubTool(); });
        return spin;
    };

    const char* rowLabels[3] = {"Pos", "Rot", "Scale"};
    for (int r = 0; r < 3; ++r) {
        auto* lbl = new QLabel(tr(rowLabels[r]), panel);
        lbl->setObjectName(QStringLiteral("SectionLabel"));
        grid->addWidget(lbl, r, 0);
        for (int c = 0; c < 3; ++c) {
            QDoubleSpinBox* spin = nullptr;
            if (r == 0) {
                spin = makeSpin(-50.0, 50.0, 0.1, 2);
                m_posSpin[c] = spin;
            } else if (r == 1) {
                spin = makeSpin(-360.0, 360.0, 5.0, 1);
                m_rotSpin[c] = spin;
            } else {
                spin = makeSpin(0.05, 20.0, 0.1, 2);
                m_scaleSpin[c] = spin;
            }
            grid->addWidget(spin, r, c + 1);
        }
    }
    root->addLayout(grid);

    // Geometry / Subdivision section
    auto* geomHeader = new QHBoxLayout();
    auto* geomLabel = new QLabel(tr("Geometry"), panel);
    geomLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_subdivLabel = new QLabel(tr("Lv 1 / 1"), panel);
    m_subdivLabel->setObjectName(QStringLiteral("ValueReadout"));
    geomHeader->addWidget(geomLabel);
    geomHeader->addStretch(1);
    geomHeader->addWidget(m_subdivLabel);
    root->addLayout(geomHeader);

    auto* subdivRow = new QHBoxLayout();
    subdivRow->setSpacing(6);
    m_lowerSubdivBtn = new QPushButton(tr("Lower"), panel);
    m_higherSubdivBtn = new QPushButton(tr("Higher"), panel);
    auto* subdivideBtn = new QPushButton(tr("Subdivide"), panel);
    subdivRow->addWidget(m_lowerSubdivBtn);
    subdivRow->addWidget(m_higherSubdivBtn);
    subdivRow->addWidget(subdivideBtn);
    root->addLayout(subdivRow);

    connect(subdivideBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.subdivideActiveSubTool(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        }
    });
    connect(m_lowerSubdivBtn, &QPushButton::clicked, this, [this]() {
        const std::size_t cur = m_document.activeSubTool().activeSubdivLevel;
        if (cur > 0 && m_document.setActiveSubdivisionLevel(cur - 1)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateStatusMetrics();
        }
    });
    connect(m_higherSubdivBtn, &QPushButton::clicked, this, [this]() {
        const auto& st = m_document.activeSubTool();
        if (st.activeSubdivLevel + 1 < st.subdivisionCount() &&
            m_document.setActiveSubdivisionLevel(st.activeSubdivLevel + 1)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateStatusMetrics();
        }
    });

    // Topology / Remesh / Decimate / UV row
    auto* topoRow = new QHBoxLayout();
    topoRow->setSpacing(6);
    auto* remeshBtn = new QPushButton(tr("Remesh"), panel);
    auto* decimateBtn = new QPushButton(tr("Decimate"), panel);
    auto* unwrapBtn = new QPushButton(tr("UVs"), panel);
    topoRow->addWidget(remeshBtn);
    topoRow->addWidget(decimateBtn);
    topoRow->addWidget(unwrapBtn);
    root->addLayout(topoRow);

    connect(remeshBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const int res = QInputDialog::getInt(
            this, tr("Voxel Remesh"), tr("Voxel grid resolution (16-96):"), 40, 16, 96, 4, &ok);
        if (ok && m_document.remeshActiveSubTool(static_cast<std::uint32_t>(res), true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        }
    });
    connect(decimateBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const int pct = QInputDialog::getInt(
            this, tr("Decimate Mesh"), tr("Target polygon percentage (10-90%):"), 50, 10, 90, 5, &ok);
        if (ok && m_document.decimateActiveSubTool(static_cast<float>(pct) / 100.0f, true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        }
    });
    connect(unwrapBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.unwrapActiveSubToolUvs(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
            statusBar()->showMessage(tr("Generated box-atlas UVs"), 3000);
        }
    });

    // Sculpt Layers section
    auto* layersHeader = new QHBoxLayout();
    auto* layersLabel = new QLabel(tr("Layers"), panel);
    layersLabel->setObjectName(QStringLiteral("SectionLabel"));
    m_layerIntensityLabel = new QLabel(tr("1.00"), panel);
    m_layerIntensityLabel->setObjectName(QStringLiteral("ValueReadout"));
    layersHeader->addWidget(layersLabel);
    layersHeader->addStretch(1);
    layersHeader->addWidget(m_layerIntensityLabel);
    root->addLayout(layersHeader);

    m_layerList = new QListWidget(panel);
    m_layerList->setMinimumHeight(90);
    m_layerList->setMaximumHeight(150);
    connect(m_layerList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updatingInspectorUi) {
            return;
        }
        if (row >= 0) {
            m_document.setActiveLayer(static_cast<std::size_t>(row));
        } else {
            m_document.setActiveLayer(std::nullopt);
        }
        refreshInspectorUi();
    });
    connect(m_layerList, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        if (m_updatingInspectorUi || !item) {
            return;
        }
        const int row = m_layerList->row(item);
        if (row >= 0) {
            const bool vis = (item->checkState() == Qt::Checked);
            if (m_document.setLayerVisible(static_cast<std::size_t>(row), vis)) {
                if (m_viewportWindow) {
                    m_viewportWindow->syncDocument();
                }
            }
        }
    });
    root->addWidget(m_layerList);

    m_layerIntensitySlider = new QSlider(Qt::Horizontal, panel);
    m_layerIntensitySlider->setRange(-100, 200);
    m_layerIntensitySlider->setValue(100);
    connect(m_layerIntensitySlider, &QSlider::valueChanged, this, [this](int val) {
        if (m_updatingInspectorUi) {
            return;
        }
        const auto& st = m_document.activeSubTool();
        if (st.activeLayerIndex.has_value()) {
            const float intensity = static_cast<float>(val) / 100.0f;
            if (m_layerIntensityLabel) {
                m_layerIntensityLabel->setText(QString::number(intensity, 'f', 2));
            }
            if (m_document.setLayerIntensity(*st.activeLayerIndex, intensity)) {
                if (m_viewportWindow) {
                    m_viewportWindow->syncDocument();
                }
            }
        }
    });
    root->addWidget(m_layerIntensitySlider);

    auto* layerBtnRow = new QHBoxLayout();
    layerBtnRow->setSpacing(6);
    auto* addLayerBtn = new QPushButton(tr("+ Layer"), panel);
    auto* delLayerBtn = new QPushButton(tr("Delete"), panel);
    auto* bakeLayerBtn = new QPushButton(tr("Bake"), panel);
    layerBtnRow->addWidget(addLayerBtn);
    layerBtnRow->addWidget(delLayerBtn);
    layerBtnRow->addWidget(bakeLayerBtn);
    root->addLayout(layerBtnRow);

    connect(addLayerBtn, &QPushButton::clicked, this, [this]() {
        m_document.addLayer("", true);
        refreshInspectorUi();
        updateWindowTitleAndActions();
    });
    connect(delLayerBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.deleteActiveLayer(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
        }
    });
    connect(bakeLayerBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.bakeAllLayers(true)) {
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
        }
    });

    root->addStretch(1);
    sceneScroll->setWidget(panel);
    tabs->addTab(sceneScroll, tr("Scene"));

    // Tab 2: Look (Material, Lighting, Camera Presets & Bookmarks, Still Render)
    auto* lookScroll = new QScrollArea(tabs);
    lookScroll->setWidgetResizable(true);
    lookScroll->setFrameShape(QFrame::NoFrame);

    auto* lookPanel = new QWidget(lookScroll);
    lookPanel->setObjectName(QStringLiteral("InspectorPanel"));
    auto* lookRoot = new QVBoxLayout(lookPanel);
    lookRoot->setContentsMargins(14, 12, 14, 14);
    lookRoot->setSpacing(10);

    auto* matLabel = new QLabel(tr("Material"), lookPanel);
    matLabel->setObjectName(QStringLiteral("SectionLabel"));
    lookRoot->addWidget(matLabel);

    m_materialPresetCombo = new QComboBox(lookPanel);
    m_materialPresetCombo->addItem(tr("Sculptor Clay"), static_cast<int>(MaterialPreset::SculptorClay));
    m_materialPresetCombo->addItem(tr("Matte Wax"), static_cast<int>(MaterialPreset::MatteWax));
    m_materialPresetCombo->addItem(tr("Brushed Metal"), static_cast<int>(MaterialPreset::BrushedMetal));
    m_materialPresetCombo->addItem(tr("Ceramic Gloss"), static_cast<int>(MaterialPreset::CeramicGloss));
    m_materialPresetCombo->addItem(tr("Chalk"), static_cast<int>(MaterialPreset::Chalk));
    connect(m_materialPresetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        const auto preset = static_cast<MaterialPreset>(m_materialPresetCombo->itemData(idx).toInt());
        m_materialSettings = MaterialSettings::fromPreset(preset);
        m_updatingInspectorUi = true;
        if (m_roughnessSlider) {
            m_roughnessSlider->setValue(static_cast<int>(std::lround(m_materialSettings.roughness * 100.0f)));
        }
        if (m_metallicSlider) {
            m_metallicSlider->setValue(static_cast<int>(std::lround(m_materialSettings.metallic * 100.0f)));
        }
        m_updatingInspectorUi = false;
        applySceneLookToViewport();
    });
    lookRoot->addWidget(m_materialPresetCombo);

    auto* roughHeader = new QHBoxLayout();
    auto* roughLbl = new QLabel(tr("Roughness"), lookPanel);
    roughLbl->setObjectName(QStringLiteral("SectionLabel"));
    m_roughnessLabel = new QLabel(lookPanel);
    m_roughnessLabel->setObjectName(QStringLiteral("ValueReadout"));
    roughHeader->addWidget(roughLbl);
    roughHeader->addStretch(1);
    roughHeader->addWidget(m_roughnessLabel);
    lookRoot->addLayout(roughHeader);

    m_roughnessSlider = new QSlider(Qt::Horizontal, lookPanel);
    m_roughnessSlider->setRange(5, 100);
    m_roughnessSlider->setValue(static_cast<int>(std::lround(m_materialSettings.roughness * 100.0f)));
    connect(m_roughnessSlider, &QSlider::valueChanged, this, [this](int val) {
        if (m_updatingInspectorUi) return;
        m_materialSettings.roughness = static_cast<float>(val) / 100.0f;
        applySceneLookToViewport();
    });
    lookRoot->addWidget(m_roughnessSlider);

    auto* metalHeader = new QHBoxLayout();
    auto* metalLbl = new QLabel(tr("Metallic"), lookPanel);
    metalLbl->setObjectName(QStringLiteral("SectionLabel"));
    m_metallicLabel = new QLabel(lookPanel);
    m_metallicLabel->setObjectName(QStringLiteral("ValueReadout"));
    metalHeader->addWidget(metalLbl);
    metalHeader->addStretch(1);
    metalHeader->addWidget(m_metallicLabel);
    lookRoot->addLayout(metalHeader);

    m_metallicSlider = new QSlider(Qt::Horizontal, lookPanel);
    m_metallicSlider->setRange(0, 100);
    m_metallicSlider->setValue(static_cast<int>(std::lround(m_materialSettings.metallic * 100.0f)));
    connect(m_metallicSlider, &QSlider::valueChanged, this, [this](int val) {
        if (m_updatingInspectorUi) return;
        m_materialSettings.metallic = static_cast<float>(val) / 100.0f;
        applySceneLookToViewport();
    });
    lookRoot->addWidget(m_metallicSlider);

    auto* lightLabel = new QLabel(tr("Key Light"), lookPanel);
    lightLabel->setObjectName(QStringLiteral("SectionLabel"));
    lookRoot->addWidget(lightLabel);

    m_keyAzimuthSlider = new QSlider(Qt::Horizontal, lookPanel);
    m_keyAzimuthSlider->setRange(-180, 180);
    m_keyAzimuthSlider->setValue(static_cast<int>(std::lround(m_lightingSettings.keyAzimuthDeg)));
    m_keyAzimuthSlider->setToolTip(tr("Key light azimuth"));
    connect(m_keyAzimuthSlider, &QSlider::valueChanged, this, [this](int val) {
        m_lightingSettings.keyAzimuthDeg = static_cast<float>(val);
        applySceneLookToViewport();
    });
    lookRoot->addWidget(m_keyAzimuthSlider);

    m_keyElevationSlider = new QSlider(Qt::Horizontal, lookPanel);
    m_keyElevationSlider->setRange(-60, 85);
    m_keyElevationSlider->setValue(static_cast<int>(std::lround(m_lightingSettings.keyElevationDeg)));
    m_keyElevationSlider->setToolTip(tr("Key light elevation"));
    connect(m_keyElevationSlider, &QSlider::valueChanged, this, [this](int val) {
        m_lightingSettings.keyElevationDeg = static_cast<float>(val);
        applySceneLookToViewport();
    });
    lookRoot->addWidget(m_keyElevationSlider);

    m_keyIntensitySlider = new QSlider(Qt::Horizontal, lookPanel);
    m_keyIntensitySlider->setRange(10, 160);
    m_keyIntensitySlider->setValue(static_cast<int>(std::lround(m_lightingSettings.keyIntensity * 100.0f)));
    m_keyIntensitySlider->setToolTip(tr("Key light intensity"));
    connect(m_keyIntensitySlider, &QSlider::valueChanged, this, [this](int val) {
        m_lightingSettings.keyIntensity = static_cast<float>(val) / 100.0f;
        applySceneLookToViewport();
    });
    lookRoot->addWidget(m_keyIntensitySlider);

    // Camera snap views + Bookmarks
    auto* camLabel = new QLabel(tr("Camera Views"), lookPanel);
    camLabel->setObjectName(QStringLiteral("SectionLabel"));
    lookRoot->addWidget(camLabel);

    auto* snapGrid = new QGridLayout();
    snapGrid->setSpacing(6);
    constexpr float kHalfPi = 1.57079632679f;
    struct ViewSnap { const char* name; float yaw; float pitch; };
    const ViewSnap snaps[6] = {
        {"Front", 0.0f, 0.0f},
        {"Back", 3.14159265f, 0.0f},
        {"Left", -kHalfPi, 0.0f},
        {"Right", kHalfPi, 0.0f},
        {"Top", 0.0f, 1.50f},
        {"3/4", 0.55f, 0.35f},
    };
    for (int i = 0; i < 6; ++i) {
        auto* btn = new QPushButton(tr(snaps[i].name), lookPanel);
        const float y = snaps[i].yaw;
        const float p = snaps[i].pitch;
        connect(btn, &QPushButton::clicked, this, [this, y, p]() {
            if (m_viewportWindow) {
                m_viewportWindow->camera().setOrientation(y, p);
                m_viewportWindow->requestUpdate();
            }
        });
        snapGrid->addWidget(btn, i / 3, i % 3);
    }
    lookRoot->addLayout(snapGrid);

    m_cameraBookmarkList = new QListWidget(lookPanel);
    m_cameraBookmarkList->setMaximumHeight(96);
    connect(m_cameraBookmarkList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        const int row = m_cameraBookmarkList->row(item);
        if (row >= 0 && static_cast<std::size_t>(row) < m_cameraBookmarks.size() && m_viewportWindow) {
            m_viewportWindow->camera().applyBookmark(m_cameraBookmarks[static_cast<std::size_t>(row)]);
            m_viewportWindow->requestUpdate();
        }
    });
    lookRoot->addWidget(m_cameraBookmarkList);

    auto* bmRow = new QHBoxLayout();
    auto* addBmBtn = new QPushButton(tr("Save View"), lookPanel);
    auto* renderBtn = new QPushButton(tr("Render PNG"), lookPanel);
    connect(addBmBtn, &QPushButton::clicked, this, [this]() {
        if (!m_viewportWindow) return;
        const std::string name = "View " + std::to_string(m_cameraBookmarks.size() + 1);
        m_cameraBookmarks.push_back(m_viewportWindow->camera().toBookmark(name));
        if (m_cameraBookmarkList) {
            m_cameraBookmarkList->addItem(QString::fromStdString(name));
        }
    });
    connect(renderBtn, &QPushButton::clicked, this, &MainWindow::onRenderStillImage);
    bmRow->addWidget(addBmBtn);
    bmRow->addWidget(renderBtn);
    lookRoot->addLayout(bmRow);

    lookRoot->addStretch(1);
    lookScroll->setWidget(lookPanel);
    tabs->addTab(lookScroll, tr("Look"));

    // Tab 3: Create (Primitives, Curve Tube, Fibers, Pose, Render Presets)
    auto* createScroll = new QScrollArea(tabs);
    createScroll->setWidgetResizable(true);
    createScroll->setFrameShape(QFrame::NoFrame);

    auto* createPanel = new QWidget(createScroll);
    createPanel->setObjectName(QStringLiteral("InspectorPanel"));
    auto* createRoot = new QVBoxLayout(createPanel);
    createRoot->setContentsMargins(14, 12, 14, 14);
    createRoot->setSpacing(10);

    auto* primLabel = new QLabel(tr("Primitives & Curves"), createPanel);
    primLabel->setObjectName(QStringLiteral("SectionLabel"));
    createRoot->addWidget(primLabel);

    auto* primGrid = new QGridLayout();
    primGrid->setSpacing(6);
    auto addPrimBtn = [&](const QString& label, int row, int col, auto maker) {
        auto* btn = new QPushButton(label, createPanel);
        connect(btn, &QPushButton::clicked, this, [this, label, maker]() {
            m_document.addSubTool(maker(), label.toStdString(), true);
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        });
        primGrid->addWidget(btn, row, col);
    };
    addPrimBtn(tr("Box"), 0, 0, []() { return makeBox(); });
    addPrimBtn(tr("Cylinder"), 0, 1, []() { return makeCylinder(); });
    addPrimBtn(tr("Torus"), 1, 0, []() { return makeTorus(); });
    addPrimBtn(tr("Cone"), 1, 1, []() { return makeCone(); });
    addPrimBtn(tr("Capsule"), 2, 0, []() { return makeCapsule(); });
    addPrimBtn(tr("Curve Tube"), 2, 1, []() {
        const std::vector<Vec3> pts{
            {-1.1f, -0.3f, 0.0f}, {-0.4f, 0.6f, 0.25f}, {0.4f, 0.7f, -0.25f}, {1.1f, 0.0f, 0.0f}};
        return makeCurveTube(pts, 0.22f, 0.07f, 16, 8);
    });
    createRoot->addLayout(primGrid);
    auto* stampPatternButton = new QPushButton(tr("Repeat Stamp Along Curve…"), createPanel);
    stampPatternButton->setToolTip(tr("Create a row of insert-mesh stamps along a curve on the active subtool."));
    connect(stampPatternButton, &QPushButton::clicked, this, [this]() {
        if (m_document.mesh().empty()) return;
        bool accepted = false;
        const int count = QInputDialog::getInt(this, tr("Curve Stamp Pattern"),
            tr("Number of stamps:"), 12, 1, 256, 1, &accepted);
        if (!accepted) return;
        const auto& bounds = m_document.mesh().bounds;
        const float span = std::max(0.25f, bounds.max.x - bounds.min.x);
        const float centerY = (bounds.min.y + bounds.max.y) * 0.5f;
        const float centerZ = (bounds.min.z + bounds.max.z) * 0.5f;
        const std::array path{
            Vec3{bounds.min.x + span * 0.12f, centerY, centerZ},
            Vec3{bounds.min.x + span * 0.36f, centerY + span * 0.16f, centerZ},
            Vec3{bounds.min.x + span * 0.64f, centerY - span * 0.16f, centerZ},
            Vec3{bounds.min.x + span * 0.88f, centerY, centerZ},
        };
        auto pattern = makeStampPattern(path, makeBox(0.22f, 0.16f, 0.08f, 1),
            static_cast<std::uint32_t>(count),
            std::clamp(span / static_cast<float>(count) * 0.34f, 0.025f, 0.16f));
        if (pattern.empty()) {
            QMessageBox::warning(this, tr("Curve Stamp Pattern"), tr("Could not generate the pattern."));
            return;
        }
        m_document.addSubTool(std::move(pattern), "Curve Stamp Pattern", true);
        if (m_viewportWindow) m_viewportWindow->syncDocument();
        refreshInspectorUi();
        updateWindowTitleAndActions();
        updateStatusMetrics();
    });
    createRoot->addWidget(stampPatternButton);

    auto* mannequinLabel = new QLabel(tr("Anatomy Mannequins"), createPanel);
    mannequinLabel->setObjectName(QStringLiteral("SectionLabel"));
    createRoot->addWidget(mannequinLabel);
    auto* mannequinRow = new QVBoxLayout();
    const auto addMannequinButton = [&](const QString& label, const QString& resource) {
        auto* button = new QPushButton(label, createPanel);
        connect(button, &QPushButton::clicked, this, [this, label, resource]() {
            QFile asset(resource);
            if (!asset.open(QIODevice::ReadOnly)) {
                QMessageBox::warning(this, tr("Could not add %1").arg(label), asset.errorString());
                return;
            }
            const QByteArray data = asset.readAll();
            std::istringstream input(std::string(data.constData(), static_cast<std::size_t>(data.size())));
            auto result = readObj(input);
            if (!result) {
                QMessageBox::warning(this, tr("Could not add %1").arg(label), QString::fromStdString(result.error));
                return;
            }
            Mesh& mesh = *result.value;
            const Aabb scene = m_document.sceneBounds();
            Transform placement;
            if (scene.valid) {
                placement.position.x = scene.max.x - mesh.bounds.min.x + 0.35f;
                placement.position.y = scene.min.y - mesh.bounds.min.y;
            }
            m_document.addSubTool(std::move(mesh), label.toStdString(), true, placement);
            if (m_viewportWindow) {
                m_viewportWindow->syncDocument();
                m_viewportWindow->frameMesh();
            }
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
            statusBar()->showMessage(tr("Added %1").arg(label), 3000);
        });
        mannequinRow->addWidget(button);
    };
    addMannequinButton(tr("Male Mannequin"), QStringLiteral(":/mannequins/male.obj"));
    addMannequinButton(tr("Female Mannequin"), QStringLiteral(":/mannequins/female.obj"));
    createRoot->addLayout(mannequinRow);

    auto* variantButton = new QPushButton(tr("Create Proportion Variant"), createPanel);
    variantButton->setToolTip(tr("Create a sculptable body shape from the active anatomy mannequin."));
    connect(variantButton, &QPushButton::clicked, this, [this]() {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Mannequin Proportions"));
        auto* form = new QFormLayout(&dialog);
        auto* height = new QDoubleSpinBox(&dialog);
        height->setRange(70.0, 140.0);
        height->setValue(100.0);
        height->setSuffix(tr("%"));
        auto* width = new QDoubleSpinBox(&dialog);
        width->setRange(65.0, 150.0);
        width->setValue(100.0);
        width->setSuffix(tr("%"));
        form->addRow(tr("Height"), height);
        form->addRow(tr("Build"), width);
        auto* buttons = new QHBoxLayout();
        auto* create = new QPushButton(tr("Create"), &dialog);
        auto* cancel = new QPushButton(tr("Cancel"), &dialog);
        buttons->addWidget(create);
        buttons->addWidget(cancel);
        form->addRow(buttons);
        connect(create, &QPushButton::clicked, &dialog, &QDialog::accept);
        connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return;
        Mesh variant = m_document.mesh();
        if (variant.empty()) return;
        const float heightScale = static_cast<float>(height->value() / 100.0);
        const float buildScale = static_cast<float>(width->value() / 100.0);
        for (auto& vertex : variant.vertices) {
            vertex.y *= heightScale;
            vertex.x *= buildScale;
            vertex.z *= buildScale;
        }
        rebuildDerivedData(variant);
        const std::string name = m_document.activeSubTool().name + " Variant";
        m_document.addSubTool(std::move(variant), name, true);
        if (m_viewportWindow) {
            m_viewportWindow->syncDocument();
            m_viewportWindow->frameMesh();
        }
        refreshInspectorUi();
        updateWindowTitleAndActions();
        updateStatusMetrics();
        statusBar()->showMessage(tr("Created %1").arg(QString::fromStdString(name)), 3000);
    });
    createRoot->addWidget(variantButton);

    auto* fiberLabel = new QLabel(tr("Fibers & Pose"), createPanel);
    fiberLabel->setObjectName(QStringLiteral("SectionLabel"));
    createRoot->addWidget(fiberLabel);

    auto* fiberBtn = new QPushButton(tr("Generate Fibers SubTool"), createPanel);
    connect(fiberBtn, &QPushButton::clicked, this, [this]() {
        FiberSettings fs;
        Mesh fibers = generateFibers(m_document.mesh(), fs);
        if (fibers.empty()) {
            QMessageBox::information(this, tr("Fibers"), tr("No unmasked surface available for fibers."));
            return;
        }
        m_document.addSubTool(std::move(fibers), "Fibers", true);
        if (m_viewportWindow) m_viewportWindow->syncDocument();
        refreshInspectorUi();
        updateWindowTitleAndActions();
        updateStatusMetrics();
    });
    createRoot->addWidget(fiberBtn);

    auto* poseBtn = new QPushButton(tr("Pose Rotate Unmasked..."), createPanel);
    connect(poseBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const double deg = QInputDialog::getDouble(
            this, tr("Transpose Pose Rotate (Y)"), tr("Angle (degrees):"), 20.0, -180.0, 180.0, 1, &ok);
        if (ok && poseRotateUnmasked(m_document, m_document.mesh().bounds.center(), Vec3{0.0f, 1.0f, 0.0f}, static_cast<float>(deg), true)) {
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            updateWindowTitleAndActions();
        }
    });
    createRoot->addWidget(poseBtn);

    auto* articulatedPose = new QPushButton(tr("Articulated Pose Rig…"), createPanel);
    articulatedPose->setToolTip(tr("Rotate shoulders, elbows, wrists, hips, and knees with smooth masked falloff."));
    connect(articulatedPose, &QPushButton::clicked, this, [this]() {
        if (openPoseRigWorkflow(this, m_document, [this]() {
                if (m_viewportWindow) m_viewportWindow->syncDocument();
            })) {
            refreshInspectorUi(); updateWindowTitleAndActions(); updateStatusMetrics();
        }
    });
    createRoot->addWidget(articulatedPose);

    auto* poseLibraryBtn = new QPushButton(tr("Save / Apply Named Pose..."), createPanel);
    connect(poseLibraryBtn, &QPushButton::clicked, this, [this]() {
        QSettings settings;
        const QString key = QStringLiteral("poseLibrary");
        QJsonObject library = QJsonDocument::fromJson(settings.value(key).toByteArray()).object();
        QStringList names;
        for (auto it = library.begin(); it != library.end(); ++it) names.push_back(it.key());
        bool accepted = false;
        const QString selected = QInputDialog::getItem(
            this, tr("Pose Library"), tr("Apply a saved subtool pose, or enter a new name to save the current transform:"),
            names, -1, true, &accepted);
        if (!accepted || selected.trimmed().isEmpty()) return;
        const QString name = selected.trimmed();
        if (library.contains(name)) {
            const QJsonObject pose = library.value(name).toObject();
            Transform target;
            const auto readVector = [&](const QString& field, Vec3& value) {
                const QJsonArray values = pose.value(field).toArray();
                if (values.size() != 3) return false;
                value = {static_cast<float>(values[0].toDouble()), static_cast<float>(values[1].toDouble()),
                         static_cast<float>(values[2].toDouble())};
                return isFinite(value);
            };
            if (!readVector(QStringLiteral("position"), target.position) ||
                !readVector(QStringLiteral("rotation"), target.rotationDegrees) ||
                !readVector(QStringLiteral("scale"), target.scale) ||
                !m_document.setActiveSubToolTransform(target, true)) {
                QMessageBox::warning(this, tr("Pose Library"), tr("The saved pose is invalid or made no change."));
                return;
            }
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            refreshInspectorUi();
            updateWindowTitleAndActions();
            statusBar()->showMessage(tr("Applied pose “%1”").arg(name), 3000);
            return;
        }
        const Transform& t = m_document.activeSubTool().transform;
        const auto vector = [](const Vec3& v) { return QJsonArray{v.x, v.y, v.z}; };
        library.insert(name, QJsonObject{{QStringLiteral("position"), vector(t.position)},
                                         {QStringLiteral("rotation"), vector(t.rotationDegrees)},
                                         {QStringLiteral("scale"), vector(t.scale)}});
        settings.setValue(key, QJsonDocument(library).toJson(QJsonDocument::Compact));
        statusBar()->showMessage(tr("Saved pose “%1”").arg(name), 3000);
    });
    createRoot->addWidget(poseLibraryBtn);

    auto* presetLabel = new QLabel(tr("Render Presets"), createPanel);
    presetLabel->setObjectName(QStringLiteral("SectionLabel"));
    createRoot->addWidget(presetLabel);

    auto* presetCombo = new QComboBox(createPanel);
    const auto presets = builtInRenderPresets();
    for (const auto& rp : presets) {
        presetCombo->addItem(QString::fromStdString(rp.name));
    }
    connect(presetCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int idx) {
        const auto all = builtInRenderPresets();
        if (idx >= 0 && static_cast<std::size_t>(idx) < all.size()) {
            m_materialSettings = all[static_cast<std::size_t>(idx)].material;
            m_lightingSettings = all[static_cast<std::size_t>(idx)].lighting;
            applySceneLookToViewport();
        }
    });
    createRoot->addWidget(presetCombo);

    auto* cmdBtn = new QPushButton(tr("Command Console (Ctrl+K)"), createPanel);
    connect(cmdBtn, &QPushButton::clicked, this, &MainWindow::openCommandConsole);
    createRoot->addWidget(cmdBtn);

    // Morph Target & Selection Sets parity controls
    auto* morphLabel = new QLabel(tr("Morph & Selection Sets"), createPanel);
    morphLabel->setObjectName(QStringLiteral("SectionLabel"));
    createRoot->addWidget(morphLabel);

    auto* morphRow = new QHBoxLayout();
    auto* storeMorphBtn = new QPushButton(tr("Store MT"), createPanel);
    auto* switchMorphBtn = new QPushButton(tr("Switch MT"), createPanel);
    connect(storeMorphBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.storeMorphTarget()) {
            statusBar()->showMessage(tr("Stored Morph Target"), 2500);
        }
    });
    connect(switchMorphBtn, &QPushButton::clicked, this, [this]() {
        if (m_document.switchMorphTarget(true)) {
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            updateWindowTitleAndActions();
        }
    });
    morphRow->addWidget(storeMorphBtn);
    morphRow->addWidget(switchMorphBtn);
    createRoot->addLayout(morphRow);

    auto* setRow = new QHBoxLayout();
    m_selectionSetCombo = new QComboBox(createPanel);
    m_selectionSetCombo->setMinimumContentsLength(18);
    m_selectionSetCombo->setPlaceholderText(tr("Saved states"));
    auto* saveSetBtn = new QPushButton(tr("Save State"), createPanel);
    auto* applySetBtn = new QPushButton(tr("Apply"), createPanel);
    auto* compareSetBtn = new QPushButton(tr("Compare"), createPanel);
    setRow->addWidget(m_selectionSetCombo, 1);
    setRow->addWidget(saveSetBtn);
    setRow->addWidget(applySetBtn);
    setRow->addWidget(compareSetBtn);
    createRoot->addLayout(setRow);
    auto* polyGroupBtn = new QPushButton(tr("Auto Groups"), createPanel);
    connect(saveSetBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Save Selection State"), tr("State name:"),
            QLineEdit::Normal, tr("State %1").arg(m_document.activeSubTool().selectionSets.size() + 1), &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        if (m_document.saveSelectionSet(name.trimmed().toStdString())) {
            refreshInspectorUi();
            updateWindowTitleAndActions();
            statusBar()->showMessage(tr("Saved full mesh state: masks, color, UVs, groups, morph and subdivision"), 3500);
        }
    });
    connect(applySetBtn, &QPushButton::clicked, this, [this]() {
        const int index = m_selectionSetCombo ? m_selectionSetCombo->currentIndex() : -1;
        if (index < 0) return;
        if (!m_document.applySelectionSet(static_cast<std::size_t>(index), true)) {
            QMessageBox::warning(this, tr("State not applied"),
                tr("This saved state does not match the current mesh topology or subdivision structure."));
            return;
        }
        if (m_viewportWindow) m_viewportWindow->syncDocument();
        refreshInspectorUi(); updateWindowTitleAndActions(); updateStatusMetrics();
    });
    connect(compareSetBtn, &QPushButton::clicked, this, [this]() {
        const int index = m_selectionSetCombo ? m_selectionSetCombo->currentIndex() : -1;
        if (index < 0) return;
        const auto& st = m_document.activeSubTool();
        const auto& set = st.selectionSets[static_cast<std::size_t>(index)];
        const Mesh& mesh = st.mesh;
        std::size_t maskDiff = 0, colorDiff = 0, uvDiff = 0, groupDiff = 0, morphDiff = 0;
        for (std::size_t i = 0; i < std::min(mesh.masks.size(), set.masks.size()); ++i) if (mesh.masks[i] != set.masks[i]) ++maskDiff;
        for (std::size_t i = 0; i < std::min(mesh.colors.size(), set.colors.size()); ++i) if (mesh.colors[i] != set.colors[i]) ++colorDiff;
        for (std::size_t i = 0; i < std::min(mesh.uvs.size(), set.uvs.size()); ++i) if (mesh.uvs[i] != set.uvs[i]) ++uvDiff;
        for (std::size_t i = 0; i < std::min(mesh.polygroups.size(), set.polygroups.size()); ++i) if (mesh.polygroups[i] != set.polygroups[i]) ++groupDiff;
        for (std::size_t i = 0; i < std::min(st.morphTargetVertices.size(), set.morphVertices.size()); ++i)
            if (st.morphTargetVertices[i] != set.morphVertices[i]) ++morphDiff;
        const bool compatible = set.topologySignature == meshTopologySignature(mesh) &&
                                set.subdivisionLevel == st.activeSubdivLevel;
        QMessageBox::information(this, tr("Saved State Comparison"),
            tr("%1\nTopology / subdivision: %2\nMask values changed: %3\nVertex colors changed: %4\nUVs changed: %5\nPolygroup IDs changed: %6\nMorph target values changed: %7\nSaved subdivision level: %8")
                .arg(QString::fromStdString(set.name), compatible ? tr("compatible") : tr("different"))
                .arg(maskDiff).arg(colorDiff).arg(uvDiff).arg(groupDiff).arg(morphDiff).arg(set.subdivisionLevel + 1));
    });
    connect(polyGroupBtn, &QPushButton::clicked, this, [this]() {
        const std::uint16_t count = autoPolygroupsByNormalAngle(m_document.mesh(), 40.0f);
        statusBar()->showMessage(tr("Generated %1 polygroups by normal angle").arg(count), 3000);
    });
    createRoot->addWidget(polyGroupBtn);

    createRoot->addStretch(1);
    createScroll->setWidget(createPanel);
    tabs->addTab(createScroll, tr("Create"));

}

void MainWindow::setupTimeline() {
    auto* bar = new QWidget(this);
    bar->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    bar->setAttribute(Qt::WA_TranslucentBackground);
    bar->setWindowOpacity(0.96);
    m_timelinePanel = bar;
    bar->setObjectName(QStringLiteral("ControlSurface"));
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(12, 6, 12, 6);
    row->setSpacing(8);

    m_timelinePlayBtn = new QPushButton(tr("Play"), bar);
    m_timelinePlayBtn->setFixedWidth(64);
    auto* keyBtn = new QPushButton(tr("Set Key"), bar);
    auto* clearBtn = new QPushButton(tr("Clear"), bar);
    auto* saveReplayBtn = new QPushButton(tr("Save Replay"), bar);
    auto* loadReplayBtn = new QPushButton(tr("Load Replay"), bar);
    auto* recordStrokesBtn = new QPushButton(tr("Record Strokes"), bar);
    recordStrokesBtn->setCheckable(true);
    auto* playStrokesBtn = new QPushButton(tr("Play Strokes"), bar);

    m_timelineSlider = new QSlider(Qt::Horizontal, bar);
    m_timelineSlider->setRange(0, static_cast<int>(m_timeline.duration() * 100.0f));
    m_timelineTimeLabel = new QLabel(QStringLiteral("0.00s"), bar);
    m_timelineTimeLabel->setObjectName(QStringLiteral("ValueReadout"));
    m_timelineTimeLabel->setFixedWidth(48);

    row->addWidget(m_timelinePlayBtn);
    row->addWidget(keyBtn);
    row->addWidget(clearBtn);
    row->addWidget(saveReplayBtn);
    row->addWidget(loadReplayBtn);
    row->addWidget(recordStrokesBtn);
    row->addWidget(playStrokesBtn);
    row->addWidget(m_timelineSlider, 1);
    row->addWidget(m_timelineTimeLabel);

    connect(m_timelineSlider, &QSlider::valueChanged, this, [this](int val) {
        m_timelineTime = static_cast<float>(val) / 100.0f;
        if (m_timelineTimeLabel) {
            m_timelineTimeLabel->setText(QStringLiteral("%1s").arg(m_timelineTime, 0, 'f', 2));
        }
        if (m_timeline.applyAtTime(m_document, m_timelineTime)) {
            if (m_viewportWindow) m_viewportWindow->syncDocument();
            refreshInspectorUi();
        }
    });

    connect(keyBtn, &QPushButton::clicked, this, [this]() {
        const auto& st = m_document.activeSubTool();
        m_timeline.setKeyframe(m_timelineTime, st.id, st.transform);
        statusBar()->showMessage(
            tr("Keyframed %1 at %2s").arg(QString::fromStdString(st.name)).arg(m_timelineTime, 0, 'f', 2), 2500);
    });

    connect(clearBtn, &QPushButton::clicked, this, [this]() {
        m_timeline.clear();
        m_brushReplayEvents.clear();
        statusBar()->showMessage(tr("Cleared timeline keyframes"), 2500);
    });

    connect(recordStrokesBtn, &QPushButton::toggled, this, [this, recordStrokesBtn](bool enabled) {
        m_recordingBrushStrokes = enabled;
        if (m_viewportWindow) m_viewportWindow->setStrokeRecording(enabled);
        recordStrokesBtn->setText(enabled ? tr("Recording…") : tr("Record Strokes"));
        if (enabled) m_brushReplayEvents.clear();
    });

    connect(playStrokesBtn, &QPushButton::clicked, this, [this]() {
        if (!m_viewportWindow || m_brushReplayEvents.empty()) {
            statusBar()->showMessage(tr("Load or record a stroke replay first"), 2500);
            return;
        }
        int applied = 0;
        for (const QByteArray& event : m_brushReplayEvents)
            if (m_viewportWindow->replayRecordedStroke(event)) ++applied;
        refreshInspectorUi(); updateWindowTitleAndActions(); updateStatusMetrics();
        statusBar()->showMessage(tr("Replayed %1 sculpt strokes").arg(applied), 3500);
    });

    connect(saveReplayBtn, &QPushButton::clicked, this, [this]() {
        if (m_timeline.keyframes().empty() && m_brushReplayEvents.empty()) {
            QMessageBox::information(this, tr("Session Replay"), tr("Add timeline keys or record brush strokes before saving a replay."));
            return;
        }
        const QString path = QFileDialog::getSaveFileName(this, tr("Save Session Replay"), {},
                                                           tr("SculptForge Replay (*.sfreplay)"));
        if (path.isEmpty()) return;
        QJsonArray keys;
        for (const Keyframe& key : m_timeline.keyframes()) {
            const auto vector = [](const Vec3& v) { return QJsonArray{v.x, v.y, v.z}; };
            keys.append(QJsonObject{{QStringLiteral("time"), key.timeSeconds},
                                    {QStringLiteral("subtool"), static_cast<qint64>(key.subToolId)},
                                    {QStringLiteral("position"), vector(key.transform.position)},
                                    {QStringLiteral("rotation"), vector(key.transform.rotationDegrees)},
                                    {QStringLiteral("scale"), vector(key.transform.scale)}});
        }
        const QJsonObject replay{{QStringLiteral("format"), QStringLiteral("SculptForgeReplay")},
                                 {QStringLiteral("version"), 2},
                                 {QStringLiteral("duration"), m_timeline.duration()},
                                 {QStringLiteral("document"), QString::fromStdString(m_document.name())},
                                 {QStringLiteral("keyframes"), keys},
                                 {QStringLiteral("strokes"), [&]() { QJsonArray events; for (const auto& event : m_brushReplayEvents) events.append(QJsonDocument::fromJson(event).object()); return events; }()}};
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) ||
            file.write(QJsonDocument(replay).toJson(QJsonDocument::Indented)) < 0 || !file.commit()) {
            QMessageBox::warning(this, tr("Session Replay"), tr("Could not save the replay file."));
            return;
        }
        statusBar()->showMessage(tr("Saved session replay"), 3000);
    });

    connect(loadReplayBtn, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(this, tr("Load Session Replay"), {},
                                                           tr("SculptForge Replay (*.sfreplay)"));
        if (path.isEmpty()) return;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this, tr("Session Replay"), tr("Could not read the replay file."));
            return;
        }
        QJsonParseError parseError;
        const QJsonDocument json = QJsonDocument::fromJson(file.readAll(), &parseError);
        const QJsonObject replay = json.object();
        const QJsonArray keys = replay.value(QStringLiteral("keyframes")).toArray();
        const QJsonArray strokes = replay.value(QStringLiteral("strokes")).toArray();
        const int version = replay.value(QStringLiteral("version")).toInt();
        if (parseError.error != QJsonParseError::NoError ||
            replay.value(QStringLiteral("format")).toString() != QStringLiteral("SculptForgeReplay") ||
            (version != 1 && version != 2) || (keys.isEmpty() && strokes.isEmpty())) {
            QMessageBox::warning(this, tr("Session Replay"), tr("This replay file is invalid or unsupported."));
            return;
        }
        Timeline loaded;
        loaded.setDuration(static_cast<float>(replay.value(QStringLiteral("duration")).toDouble(5.0)));
        const auto readVector = [](const QJsonValue& value, Vec3& result) {
            const QJsonArray values = value.toArray();
            if (values.size() != 3) return false;
            result = {static_cast<float>(values[0].toDouble()),
                      static_cast<float>(values[1].toDouble()),
                      static_cast<float>(values[2].toDouble())};
            return isFinite(result);
        };
        for (const QJsonValue& entry : keys) {
            const QJsonObject item = entry.toObject();
            Transform transform;
            if (!item.value(QStringLiteral("time")).isDouble() ||
                !readVector(item.value(QStringLiteral("position")), transform.position) ||
                !readVector(item.value(QStringLiteral("rotation")), transform.rotationDegrees) ||
                !readVector(item.value(QStringLiteral("scale")), transform.scale) ||
                !transform.isFinite()) {
                QMessageBox::warning(this, tr("Session Replay"), tr("The replay contains an invalid keyframe."));
                return;
            }
            const auto id = static_cast<std::uint64_t>(item.value(QStringLiteral("subtool")).toDouble());
            if (!m_document.findSubToolById(id)) continue;
            loaded.setKeyframe(static_cast<float>(item.value(QStringLiteral("time")).toDouble()), id, transform);
        }
        if (loaded.keyframes().empty() && strokes.isEmpty()) {
            QMessageBox::warning(this, tr("Session Replay"), tr("This replay has no tracks for the current document."));
            return;
        }
        m_timeline = std::move(loaded);
        m_brushReplayEvents.clear();
        for (const QJsonValue& stroke : strokes) {
            const QJsonObject item = stroke.toObject();
            if (!item.value(QStringLiteral("brush")).isObject() || !item.value(QStringLiteral("samples")).isArray()) continue;
            m_brushReplayEvents.push_back(QJsonDocument(item).toJson(QJsonDocument::Compact));
        }
        m_timelineSlider->setMaximum(static_cast<int>(m_timeline.duration() * 100.0f));
        m_timelineSlider->setValue(0);
        statusBar()->showMessage(tr("Loaded replay for %1").arg(QString::fromStdString(m_document.name())), 3000);
    });

    m_timelineTimer.setInterval(33);
    connect(&m_timelineTimer, &QTimer::timeout, this, [this]() {
        if (!m_timelinePlaying || !m_timelineSlider) return;
        int next = m_timelineSlider->value() + 3;
        if (next > m_timelineSlider->maximum()) next = 0;
        m_timelineSlider->setValue(next);
    });

    connect(m_timelinePlayBtn, &QPushButton::clicked, this, [this]() {
        m_timelinePlaying = !m_timelinePlaying;
        m_timelinePlayBtn->setText(m_timelinePlaying ? tr("Pause") : tr("Play"));
        if (m_timelinePlaying) m_timelineTimer.start();
        else m_timelineTimer.stop();
    });

    bar->adjustSize();
    bar->hide();
}

void MainWindow::setupWorkspaceControls() {
    auto* controls = new QWidget(centralWidget());
    controls->setObjectName(QStringLiteral("ControlSurface"));
    auto* row = new QHBoxLayout(controls);
    row->setContentsMargins(10, 6, 10, 6);
    row->setSpacing(10);

    m_activeBrushButton = new QToolButton(controls);
    m_activeBrushButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_activeBrushButton->setMinimumWidth(105);
    m_activeBrushButton->setToolTip(tr("Choose a brush (B or Space)"));
    connect(m_activeBrushButton, &QToolButton::clicked, this, [this] { openRadialBrushMenu(); });
    row->addWidget(m_activeBrushButton);

    auto addQuickSlider = [&](const QString& name, QSlider* source, QSlider*& slider, QLabel*& value) {
        slider = new QSlider(Qt::Horizontal, controls);
        slider->setRange(source->minimum(), source->maximum());
        slider->setAccessibleName(name);
        auto* label = new QLabel(name, controls);
        label->setBuddy(slider);
        value = new QLabel(controls);
        value->setObjectName(QStringLiteral("ValueReadout"));
        value->setMinimumWidth(34);
        row->addWidget(label);
        row->addWidget(slider, 1);
        row->addWidget(value);
        connect(slider, &QSlider::valueChanged, source, &QSlider::setValue);
    };
    addQuickSlider(tr("Size"), m_radiusSlider, m_quickRadius, m_quickRadiusValue);
    addQuickSlider(tr("Strength"), m_strengthSlider, m_quickStrength, m_quickStrengthValue);

    auto* mirror = new QToolButton(controls);
    mirror->setText(tr("Mirror X"));
    mirror->setCheckable(true);
    mirror->setChecked(m_mirrorXCheck->isChecked());
    connect(mirror, &QToolButton::toggled, m_mirrorXCheck, &QCheckBox::setChecked);
    connect(m_mirrorXCheck, &QCheckBox::toggled, mirror, &QToolButton::setChecked);
    row->addWidget(mirror);
    m_controlsPanel = controls;
    controls->setParent(this, Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    controls->setAttribute(Qt::WA_TranslucentBackground);
    controls->setWindowOpacity(0.96);
    controls->resize(760, 64);
    positionFloatingPanels();
}

void MainWindow::positionFloatingPanels() {
    const QRect area = centralWidget()->geometry();
    const QPoint origin = centralWidget()->mapToGlobal(QPoint(0, 0));
    m_commandPanel->adjustSize();
    m_commandPanel->move(origin + QPoint(18, 14));
    m_controlsPanel->move(origin + QPoint((area.width() - m_controlsPanel->width()) / 2,
                                          area.height() - m_controlsPanel->height() - 18));
    m_workspacePages->move(origin + QPoint(area.width() - m_workspacePages->width() - 18, 88));
    m_workspacePages->resize(332, std::max(280, area.height() - 180));
    if (m_timelinePanel) {
        m_timelinePanel->adjustSize();
        m_timelinePanel->move(origin + QPoint(180, area.height() - m_timelinePanel->height() - 24));
    }
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (m_commandPanel && m_controlsPanel && m_workspacePages) {
        positionFloatingPanels();
    }
}

void MainWindow::openCommandConsole() {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("SculptForge Command Console"));
    dlg.resize(560, 380);

    auto* layout = new QVBoxLayout(&dlg);
    auto* input = new QPlainTextEdit(&dlg);
    input->setPlaceholderText(tr("Enter commands (one per line), e.g.:\nadd_primitive torus\nset_preset metal\nhelp"));
    auto* output = new QPlainTextEdit(&dlg);
    output->setReadOnly(true);

    auto* btnRow = new QHBoxLayout();
    auto* helpBtn = new QPushButton(tr("Help"), &dlg);
    auto* runBtn = new QPushButton(tr("Run Script"), &dlg);
    auto* closeBtn = new QPushButton(tr("Close"), &dlg);
    btnRow->addWidget(helpBtn);
    btnRow->addStretch(1);
    btnRow->addWidget(runBtn);
    btnRow->addWidget(closeBtn);

    layout->addWidget(input, 2);
    layout->addWidget(output, 2);
    layout->addLayout(btnRow);

    connect(helpBtn, &QPushButton::clicked, &dlg, [this, output]() {
        CommandEngine engine(m_document, m_materialSettings, m_lightingSettings);
        output->setPlainText(QString::fromStdString(engine.helpText()));
    });
    connect(runBtn, &QPushButton::clicked, &dlg, [this, input, output]() {
        CommandEngine engine(m_document, m_materialSettings, m_lightingSettings);
        const CommandResult res = engine.executeScript(input->toPlainText().toStdString());
        output->setPlainText(QString::fromStdString(res.message.empty() ? (res.ok ? "OK" : "Error") : res.message));
        if (res.sceneChanged && m_viewportWindow) {
            m_viewportWindow->syncDocument();
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        }
        if (res.lookChanged) {
            applySceneLookToViewport();
        }
    });
    connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);

    dlg.exec();
}

void MainWindow::openCommandSearch() {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Command Search"));
    dlg.resize(420, 320);

    auto* layout = new QVBoxLayout(&dlg);
    auto* filterEdit = new QLineEdit(&dlg);
    filterEdit->setPlaceholderText(tr("Type a command (e.g. remesh, subdivide, unwrap_uvs, set_preset metal)..."));
    auto* list = new QListWidget(&dlg);

    const QStringList commands{
        QStringLiteral("subdivide"),
        QStringLiteral("remesh 40"),
        QStringLiteral("decimate 0.5"),
        QStringLiteral("unwrap_uvs"),
        QStringLiteral("clear_mask"),
        QStringLiteral("invert_mask"),
        QStringLiteral("blur_mask"),
        QStringLiteral("add_primitive box"),
        QStringLiteral("add_primitive cylinder"),
        QStringLiteral("add_primitive torus"),
        QStringLiteral("add_primitive cone"),
        QStringLiteral("add_primitive capsule"),
        QStringLiteral("generate_fibers 300 0.4"),
        QStringLiteral("set_preset clay"),
        QStringLiteral("set_preset wax"),
        QStringLiteral("set_preset metal"),
        QStringLiteral("set_preset ceramic"),
        QStringLiteral("set_preset silhouette"),
        QStringLiteral("add_layer Detail"),
        QStringLiteral("bake_layers"),
        QStringLiteral("undo"),
        QStringLiteral("redo"),
    };
    list->addItems(commands);
    if (list->count() > 0) list->setCurrentRow(0);

    connect(filterEdit, &QLineEdit::textChanged, &dlg, [list, commands](const QString& q) {
        list->clear();
        for (const QString& cmd : commands) {
            if (cmd.contains(q, Qt::CaseInsensitive)) {
                list->addItem(cmd);
            }
        }
        if (list->count() > 0) list->setCurrentRow(0);
    });

    auto runSelected = [this, &dlg, list, filterEdit]() {
        const QString cmdText = list->currentItem() ? list->currentItem()->text() : filterEdit->text().trimmed();
        if (cmdText.isEmpty()) return;
        CommandEngine engine(m_document, m_materialSettings, m_lightingSettings);
        const CommandResult res = engine.executeLine(cmdText.toStdString());
        if (res.sceneChanged && m_viewportWindow) {
            m_viewportWindow->syncDocument();
            refreshInspectorUi();
            updateWindowTitleAndActions();
            updateStatusMetrics();
        }
        if (res.lookChanged) {
            applySceneLookToViewport();
        }
        statusBar()->showMessage(QString::fromStdString(res.message), 3000);
        dlg.accept();
    };

    connect(filterEdit, &QLineEdit::returnPressed, &dlg, runSelected);
    connect(list, &QListWidget::itemDoubleClicked, &dlg, [runSelected](QListWidgetItem*) { runSelected(); });

    layout->addWidget(filterEdit);
    layout->addWidget(list, 1);
    filterEdit->setFocus();
    dlg.exec();
}

void MainWindow::applySceneLookToViewport() {
    if (m_roughnessLabel) {
        m_roughnessLabel->setText(QString::number(m_materialSettings.roughness, 'f', 2));
    }
    if (m_metallicLabel) {
        m_metallicLabel->setText(QString::number(m_materialSettings.metallic, 'f', 2));
    }
    if (m_viewportWindow) {
        m_viewportWindow->setSceneLook(m_materialSettings, m_lightingSettings);
    }
}

void MainWindow::refreshInspectorUi() {
    m_updatingInspectorUi = true;
    if (m_subToolList) {
        m_subToolList->clear();
        const auto& list = m_document.subTools();
        for (std::size_t i = 0; i < list.size(); ++i) {
            const SubTool& st = list[i];
            auto* item = new QListWidgetItem(QString::fromStdString(st.name), m_subToolList);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            item->setCheckState(st.visible ? Qt::Checked : Qt::Unchecked);
        }
        m_subToolList->setCurrentRow(static_cast<int>(m_document.activeSubToolIndex()));
    }

    if (!m_document.subTools().empty()) {
        const Transform& t = m_document.activeSubTool().transform;
        if (m_posSpin[0]) {
            m_posSpin[0]->setValue(t.position.x);
            m_posSpin[1]->setValue(t.position.y);
            m_posSpin[2]->setValue(t.position.z);
            m_rotSpin[0]->setValue(t.rotationDegrees.x);
            m_rotSpin[1]->setValue(t.rotationDegrees.y);
            m_rotSpin[2]->setValue(t.rotationDegrees.z);
            m_scaleSpin[0]->setValue(t.scale.x);
            m_scaleSpin[1]->setValue(t.scale.y);
            m_scaleSpin[2]->setValue(t.scale.z);
        }
        const SubTool& st = m_document.activeSubTool();
        if (m_subdivLabel) {
            m_subdivLabel->setText(
                QStringLiteral("Lv %1 / %2").arg(st.activeSubdivLevel + 1).arg(st.subdivisionCount()));
        }
        if (m_lowerSubdivBtn) {
            m_lowerSubdivBtn->setEnabled(st.activeSubdivLevel > 0);
        }
        if (m_higherSubdivBtn) {
            m_higherSubdivBtn->setEnabled(st.activeSubdivLevel + 1 < st.subdivisionCount());
        }
        if (m_layerList) {
            m_layerList->clear();
            for (const SculptLayer& layer : st.layers) {
                auto* item = new QListWidgetItem(QString::fromStdString(layer.name), m_layerList);
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable | Qt::ItemIsEnabled);
                item->setCheckState(layer.visible ? Qt::Checked : Qt::Unchecked);
            }
            if (st.activeLayerIndex.has_value() && *st.activeLayerIndex < st.layers.size()) {
                m_layerList->setCurrentRow(static_cast<int>(*st.activeLayerIndex));
                const float intensity = st.layers[*st.activeLayerIndex].intensity;
                if (m_layerIntensitySlider) {
                    m_layerIntensitySlider->setEnabled(true);
                    m_layerIntensitySlider->setValue(static_cast<int>(std::lround(intensity * 100.0f)));
                }
                if (m_layerIntensityLabel) {
                    m_layerIntensityLabel->setText(QString::number(intensity, 'f', 2));
                }
            } else {
                if (m_layerIntensitySlider) {
                    m_layerIntensitySlider->setEnabled(false);
                    m_layerIntensitySlider->setValue(100);
                }
                if (m_layerIntensityLabel) {
                    m_layerIntensityLabel->setText(QStringLiteral("--"));
                }
            }
        }
        if (m_selectionSetCombo) {
            const QSignalBlocker blocker(m_selectionSetCombo);
            m_selectionSetCombo->clear();
            for (const auto& state : st.selectionSets) {
                m_selectionSetCombo->addItem(QString::fromStdString(state.name));
            }
            if (!st.selectionSets.empty()) m_selectionSetCombo->setCurrentIndex(0);
        }
    }
    m_updatingInspectorUi = false;
}

void MainWindow::applyTransformUiToActiveSubTool() {
    if (m_updatingInspectorUi || !m_posSpin[0]) {
        return;
    }
    Transform t;
    t.position = {static_cast<float>(m_posSpin[0]->value()),
                  static_cast<float>(m_posSpin[1]->value()),
                  static_cast<float>(m_posSpin[2]->value())};
    t.rotationDegrees = {static_cast<float>(m_rotSpin[0]->value()),
                         static_cast<float>(m_rotSpin[1]->value()),
                         static_cast<float>(m_rotSpin[2]->value())};
    t.scale = {static_cast<float>(m_scaleSpin[0]->value()),
               static_cast<float>(m_scaleSpin[1]->value()),
               static_cast<float>(m_scaleSpin[2]->value())};

    if (m_document.setActiveSubToolTransform(t, true)) {
        if (m_viewportWindow) {
            m_viewportWindow->syncDocument();
        }
        updateWindowTitleAndActions();
    }
}

void MainWindow::applyBrushUiToViewport() {
    if (m_activeBrushButton) {
        const auto& brush = brushVisualInfo(m_brushSettings.kind);
        const QString name = QString::fromLatin1(brush.name);
        if (m_activeBrushButton->text() != name) {
            m_activeBrushButton->setText(name);
            m_activeBrushButton->setAccessibleName(tr("Choose brush. Current brush: %1").arg(name));
            m_activeBrushButton->setIcon(createBrushIcon(brush.kind));
        }
        const QSignalBlocker radiusBlocker(m_quickRadius);
        const QSignalBlocker strengthBlocker(m_quickStrength);
        m_quickRadius->setValue(m_radiusSlider->value());
        m_quickStrength->setValue(m_strengthSlider->value());
        m_quickRadiusValue->setText(QString::number(m_brushSettings.radius, 'f', 2));
        m_quickStrengthValue->setText(QString::number(m_brushSettings.strength, 'f', 2));
    }
    if (m_radiusValueLabel) {
        m_radiusValueLabel->setText(QString::number(m_brushSettings.radius, 'f', 2));
    }
    if (m_strengthValueLabel) {
        m_strengthValueLabel->setText(QString::number(m_brushSettings.strength, 'f', 2));
    }
    if (m_pressureGammaLabel) {
        m_pressureGammaLabel->setText(QString::number(m_brushSettings.pressureGamma, 'f', 2));
    }
    if (m_lazySmoothLabel) {
        m_lazySmoothLabel->setText(QString::number(m_brushSettings.lazySmoothing, 'f', 2));
    }
    if (m_viewportWindow) {
        m_viewportWindow->setBrushSettings(m_brushSettings);
        m_viewportWindow->setNavigationPreset(m_preferences.navPreset);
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

void MainWindow::openRadialBrushMenu(int holdKey) {
    if (!m_radialBrushMenu) {
        m_radialBrushMenu = new RadialBrushMenu(this);
        connect(m_radialBrushMenu, &RadialBrushMenu::brushSelected, this, [this](BrushKind kind) {
            m_brushSettings.kind = kind;
            if (m_brushGroup) {
                if (auto* btn = m_brushGroup->button(static_cast<int>(kind))) {
                    btn->setChecked(true);
                }
            }
            applyBrushUiToViewport();
        });
        connect(m_radialBrushMenu, &RadialBrushMenu::radiusChanged, this, [this](float radius) {
            if (m_radiusSlider) {
                const int sliderVal = std::clamp(static_cast<int>(std::lround(radius * 100.0f)),
                                                 kRadiusMinSlider,
                                                 kRadiusMaxSlider);
                m_radiusSlider->setValue(sliderVal);
            } else {
                m_brushSettings.radius = radius;
                applyBrushUiToViewport();
            }
        });
        connect(m_radialBrushMenu, &RadialBrushMenu::strengthChanged, this, [this](float strength) {
            if (m_strengthSlider) {
                const int sliderVal = std::clamp(static_cast<int>(std::lround(strength * 100.0f)),
                                                 kStrengthMinSlider,
                                                 kStrengthMaxSlider);
                m_strengthSlider->setValue(sliderVal);
            } else {
                m_brushSettings.strength = strength;
                applyBrushUiToViewport();
            }
        });
        connect(m_radialBrushMenu, &RadialBrushMenu::mirrorXChanged, this, [this](bool enabled) {
            if (m_mirrorXCheck) {
                m_mirrorXCheck->setChecked(enabled);
            } else {
                m_brushSettings.mirrorX = enabled;
                applyBrushUiToViewport();
            }
        });
        connect(m_radialBrushMenu, &RadialBrushMenu::invertChanged, this, [this](bool enabled) {
            if (m_invertCheck) {
                m_invertCheck->setChecked(enabled);
            } else {
                m_brushSettings.invertStroke = enabled;
                applyBrushUiToViewport();
            }
        });
    }

    if (m_radialBrushMenu->isVisible()) {
        if (holdKey != 0) {
            m_radialBrushMenu->beginHoldSelection(holdKey);
        }
        return;
    }
    m_radialBrushMenu->openAt(QCursor::pos(), m_brushSettings, holdKey);
}

void MainWindow::performUndo() {
    if (m_document.history().undo(m_document)) {
        if (m_viewportWindow) {
            m_viewportWindow->syncDocument();
        }
        refreshInspectorUi();
        updateWindowTitleAndActions();
        updateStatusMetrics();
    }
}

void MainWindow::performRedo() {
    if (m_document.history().redo(m_document)) {
        if (m_viewportWindow) {
            m_viewportWindow->syncDocument();
        }
        refreshInspectorUi();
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
    refreshInspectorUi();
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

    m_document.replaceSubTools(std::move(result.value->subTools()),
                               result.value->activeSubToolIndex(),
                               result.value->name());
    m_document.markSaved();
    m_autosave.clearRecoverySnapshot();
    m_currentFilePath = path;
    if (m_viewportWindow) {
        m_viewportWindow->setDocument(&m_document);
    }
    refreshInspectorUi();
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
    m_autosave.clearRecoverySnapshot();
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
        this,
        tr("Import Mesh"),
        QString(),
        tr("Meshes (*.obj *.stl *.ply);;Wavefront OBJ (*.obj);;STL (*.stl);;PLY (*.ply)"));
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

    IoResult<Mesh> result;
    if (path.endsWith(QStringLiteral(".stl"), Qt::CaseInsensitive)) {
        result = readStl(iss);
    } else if (path.endsWith(QStringLiteral(".ply"), Qt::CaseInsensitive)) {
        result = readPly(iss);
    } else {
        result = readObj(iss);
    }
    if (!result.ok()) {
        QMessageBox::warning(this, tr("Import Failed"), QString::fromStdString(result.error));
        return;
    }

    if (result.value->triangleCount() > MeshPicker::kRecommendedMaxTriangles) {
        QMessageBox::information(
            this,
            tr("High-Density Mesh"),
            tr("This mesh has %1 triangles, which exceeds the Phase 1/2 interactive target (%2). "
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
    refreshInspectorUi();
    updateWindowTitleAndActions();
    updateStatusMetrics();
}

void MainWindow::onImportSubTool() {
    const QString path = QFileDialog::getOpenFileName(
        this,
        tr("Import Mesh as SubTool"),
        QString(),
        tr("Meshes (*.obj *.stl *.ply);;Wavefront OBJ (*.obj);;STL (*.stl);;PLY (*.ply)"));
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

    IoResult<Mesh> result;
    if (path.endsWith(QStringLiteral(".stl"), Qt::CaseInsensitive)) {
        result = readStl(iss);
    } else if (path.endsWith(QStringLiteral(".ply"), Qt::CaseInsensitive)) {
        result = readPly(iss);
    } else {
        result = readObj(iss);
    }
    if (!result.ok()) {
        QMessageBox::warning(this, tr("Import Failed"), QString::fromStdString(result.error));
        return;
    }

    m_document.addSubTool(std::move(*result.value),
                          QFileInfo(path).completeBaseName().toStdString(),
                          true);
    if (m_viewportWindow) {
        m_viewportWindow->syncDocument();
    }
    refreshInspectorUi();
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

void MainWindow::onExportPly() {
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Export Binary PLY"), QString(), tr("PLY Mesh (*.ply)"));
    if (path.isEmpty()) {
        return;
    }

    std::ostringstream oss(std::ios::binary);
    const IoStatus status = writeBinaryPly(oss, m_document.mesh());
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
            this, tr("Export Failed"), tr("Could not write PLY file:\n%1").arg(saveFile.errorString()));
    }
}

void MainWindow::onImportUsda() {
    if (!confirmDiscardChanges()) return;
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Import OpenUSD ASCII"), QString(), tr("OpenUSD ASCII (*.usda)"));
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Import Failed"), file.errorString());
        return;
    }
    const QByteArray bytes = file.readAll();
    std::istringstream iss(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())));
    auto result = readUsda(iss);
    if (!result.ok()) {
        QMessageBox::warning(this, tr("Import Failed"), QString::fromStdString(result.error));
        return;
    }
    m_document.replaceSubTools(std::move(result.value->subTools()),
                               0,
                               QFileInfo(path).completeBaseName().toStdString());
    m_document.markSaved();
    m_currentFilePath.clear();
    if (m_viewportWindow) m_viewportWindow->setDocument(&m_document);
    refreshInspectorUi();
    updateWindowTitleAndActions();
    updateStatusMetrics();
}

void MainWindow::onExportUsda() {
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Export OpenUSD ASCII"), QString(), tr("OpenUSD ASCII (*.usda)"));
    if (path.isEmpty()) return;

    std::ostringstream oss;
    const IoStatus status = writeUsda(oss, m_document);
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
        QMessageBox::warning(this, tr("Export Failed"), saveFile.errorString());
    }
}

void MainWindow::onImportFbx() {
    if (!confirmDiscardChanges()) return;
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Import FBX ASCII"), QString(), tr("FBX ASCII (*.fbx)"));
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Import Failed"), file.errorString());
        return;
    }
    const QByteArray bytes = file.readAll();
    std::istringstream iss(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())));
    auto result = readFbxAscii(iss);
    if (!result.ok()) {
        QMessageBox::warning(this, tr("Import Failed"), QString::fromStdString(result.error));
        return;
    }
    m_document.replaceSubTools(std::move(result.value->subTools()),
                               0,
                               QFileInfo(path).completeBaseName().toStdString());
    m_document.markSaved();
    m_currentFilePath.clear();
    if (m_viewportWindow) m_viewportWindow->setDocument(&m_document);
    refreshInspectorUi();
    updateWindowTitleAndActions();
    updateStatusMetrics();
}

void MainWindow::onExportFbx() {
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Export FBX ASCII"), QString(), tr("FBX ASCII (*.fbx)"));
    if (path.isEmpty()) return;

    std::ostringstream oss;
    const IoStatus status = writeFbxAscii(oss, m_document);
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
        QMessageBox::warning(this, tr("Export Failed"), saveFile.errorString());
    }
}

void MainWindow::onBakePolypaintTexture() {
    if (m_document.mesh().uvs.size() != m_document.mesh().vertexCount()) {
        m_document.unwrapActiveSubToolUvs(true);
        if (m_viewportWindow) m_viewportWindow->syncDocument();
        refreshInspectorUi();
        updateWindowTitleAndActions();
    }
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Bake UDIM Polypaint Textures"), QStringLiteral("SculptForge_Color.png"),
        tr("PNG Image (*.png)"));
    if (path.isEmpty()) return;

    const Mesh& mesh = m_document.mesh();
    if (mesh.uvs.size() != mesh.vertexCount()) {
        QMessageBox::warning(this, tr("Bake Failed"), tr("The active mesh does not have valid UVs."));
        return;
    }

    std::set<std::pair<std::int32_t, std::int32_t>> tiles;
    for (std::size_t triangle = 0; triangle < mesh.triangleCount(); ++triangle) {
        const std::size_t offset = triangle * 3u;
        const auto i0 = mesh.indices[offset];
        const auto i1 = mesh.indices[offset + 1u];
        const auto i2 = mesh.indices[offset + 2u];
        if (i0 >= mesh.uvs.size() || i1 >= mesh.uvs.size() || i2 >= mesh.uvs.size()) continue;
        const float u = (mesh.uvs[i0].u + mesh.uvs[i1].u + mesh.uvs[i2].u) / 3.0f;
        const float v = (mesh.uvs[i0].v + mesh.uvs[i1].v + mesh.uvs[i2].v) / 3.0f;
        const auto tileU = static_cast<std::int32_t>(std::floor(u));
        const auto tileV = static_cast<std::int32_t>(std::floor(v));
        if (tileU >= 0 && tileU < 10 && tileV >= 0) tiles.emplace(tileU, tileV);
    }
    if (tiles.empty()) {
        QMessageBox::warning(this, tr("Bake Failed"), tr("No UDIM tiles contain mesh faces."));
        return;
    }

    const QFileInfo outputInfo(path);
    const QString baseName = outputInfo.completeBaseName();
    const QString extension = outputInfo.suffix().isEmpty() ? QStringLiteral("png") : outputInfo.suffix();
    for (const auto& [tileU, tileV] : tiles) {
        const auto tileNumber = 1001 + tileU + tileV * 10;
        const TextureImage texture = bakeVertexColorToTexture(mesh, 1024, 1024, tileU, tileV);
        if (texture.empty()) continue;
        QImage image(texture.rgba.data(), static_cast<int>(texture.width),
                     static_cast<int>(texture.height), static_cast<int>(texture.width * 4u),
                     QImage::Format_RGBA8888);
        const QString tilePath = outputInfo.path() + QLatin1Char('/') + baseName +
            QStringLiteral("_%1.%2").arg(tileNumber).arg(extension);
        if (!image.save(tilePath)) {
            QMessageBox::warning(this, tr("Bake Failed"),
                tr("Could not save UDIM tile %1 to %2.").arg(tileNumber).arg(tilePath));
            return;
        }
    }
    statusBar()->showMessage(tr("Baked %1 UDIM polypaint texture tile(s)").arg(tiles.size()), 3000);
}

void MainWindow::onRenderStillImage() {
    if (!m_viewportWindow) return;

    const QStringList resolutions{
        QStringLiteral("1280x720 (HD)"),
        QStringLiteral("1920x1080 (Full HD)"),
        QStringLiteral("2560x1440 (QHD)"),
        QStringLiteral("3840x2160 (4K UHD)"),
    };
    bool ok = false;
    const QString chosen = QInputDialog::getItem(
        this, tr("Render Still Image"), tr("Output resolution:"), resolutions, 1, false, &ok);
    if (!ok) return;

    std::uint32_t w = 1920, h = 1080;
    if (chosen.startsWith(QStringLiteral("1280"))) { w = 1280; h = 720; }
    else if (chosen.startsWith(QStringLiteral("2560"))) { w = 2560; h = 1440; }
    else if (chosen.startsWith(QStringLiteral("3840"))) { w = 3840; h = 2160; }

    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save Still Render"), QString(), tr("PNG Image (*.png);;JPEG Image (*.jpg)"));
    if (path.isEmpty()) return;

    std::vector<std::uint8_t> rgba;
    std::string error;
    if (!m_viewportWindow->renderStillImage(w, h, rgba, error)) {
        QMessageBox::warning(this, tr("Render Failed"), QString::fromStdString(error));
        return;
    }

    QImage img(rgba.data(),
               static_cast<int>(w),
               static_cast<int>(h),
               static_cast<int>(w * 4u),
               QImage::Format_RGBA8888);
    if (!img.save(path)) {
        QMessageBox::warning(this, tr("Render Failed"), tr("Could not save rendered image."));
    } else {
        statusBar()->showMessage(tr("Rendered %1x%2 still image").arg(w).arg(h), 3000);
    }
}

void MainWindow::checkCrashRecoveryOnStartup() {
    if (!m_autosave.hasRecoverySnapshot()) {
        return;
    }
    const auto choice = QMessageBox::question(
        this,
        tr("Recover Unsaved Work"),
        tr("SculptForge found an autosaved recovery snapshot from a previous session.\n\n"
           "Would you like to restore it?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);
    if (choice != QMessageBox::Yes) {
        m_autosave.clearRecoverySnapshot();
        return;
    }

    QFile file(m_autosave.recoveryFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        m_autosave.clearRecoverySnapshot();
        return;
    }
    const QByteArray bytes = file.readAll();
    std::istringstream iss(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())),
                           std::ios::binary);
    auto result = readSforgeStream(iss);
    if (result.ok()) {
        m_document.replaceSubTools(std::move(result.value->subTools()),
                                   result.value->activeSubToolIndex(),
                                   result.value->name());
        m_currentFilePath.clear();
        if (m_viewportWindow) {
            m_viewportWindow->setDocument(&m_document);
        }
        refreshInspectorUi();
        updateWindowTitleAndActions();
        updateStatusMetrics();
    }
    m_autosave.clearRecoverySnapshot();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!confirmDiscardChanges()) {
        event->ignore();
        return;
    }
    saveUserPreferences();
    m_autosave.stop();
    m_autosave.clearRecoverySnapshot();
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

void MainWindow::openCheckForUpdatesDialog() {
    UpdateDialog dlg(&m_updateManager,
                     QCoreApplication::applicationVersion(),
                     m_preferences.updateFeedUrl,
                     m_preferences.autoCheckUpdates,
                     this);

    connect(&dlg, &UpdateDialog::feedSettingsChanged, this, [this](const QString& url, bool autoCheck) {
        m_preferences.updateFeedUrl = url;
        m_preferences.autoCheckUpdates = autoCheck;
        saveUserPreferences();
    });

    connect(&dlg,
            &UpdateDialog::readyToLaunchInstaller,
            this,
            [this, &dlg](const QString& installerPath, const QStringList& args) {
                dlg.accept();
                performLiveUpdateInstall(installerPath, args);
            });

    dlg.startCheckNow();
    dlg.exec();
}

void MainWindow::checkUpdatesOnStartupIfEnabled() {
    if (!m_preferences.autoCheckUpdates) {
        return;
    }
    const QString feed = m_preferences.updateFeedUrl.isEmpty()
                             ? UpdateManager::defaultManifestUrl()
                             : m_preferences.updateFeedUrl;

    auto* startupChecker = new UpdateManager(this);
    connect(startupChecker, &UpdateManager::checkCompleted, this, [this, startupChecker](const UpdateInfo& info) {
        startupChecker->deleteLater();
        if (info.updateAvailable) {
            statusBar()->showMessage(
                tr("SculptForge %1 is available (Help → Check for Updates...)").arg(info.version), 12000);
        }
    });
    connect(startupChecker, &UpdateManager::checkFailed, this, [startupChecker](const QString&) {
        startupChecker->deleteLater();
    });
    startupChecker->checkForUpdates(feed, QCoreApplication::applicationVersion());
}

void MainWindow::performLiveUpdateInstall(const QString& installerPath, const QStringList& args) {
    if (!confirmDiscardChanges()) {
        return;
    }

    saveUserPreferences();
    m_autosave.stop();
    m_autosave.clearRecoverySnapshot();

    QString err;
    if (!UpdateManager::launchInstallerAndPrepareExit(installerPath, args, err)) {
        QMessageBox::critical(this, tr("Live Update Failed"), err);
        return;
    }

    if (m_viewportWindow) {
        m_viewportWindow->shutdownRenderer();
        m_viewportWindow->close();
    }
    QCoreApplication::quit();
}

}  // namespace sculptforge
