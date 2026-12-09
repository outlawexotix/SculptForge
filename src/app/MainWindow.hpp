#pragma once

#include "app/AutosaveManager.hpp"
#include "app/UpdateManager.hpp"
#include "app/UserPreferences.hpp"
#include "core/Brush.hpp"
#include "core/Document.hpp"
#include "core/PoseRig.hpp"
#include "core/SceneSettings.hpp"

#include <QMainWindow>
#include <QByteArray>
#include <QTimer>
#include <vector>

class QAction;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSlider;
class QTabWidget;
class QToolButton;
class QVBoxLayout;
class QWidget;

namespace sculptforge {

class RadialBrushMenu;
class ViewportWindow;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

    [[nodiscard]] QWidget* viewportHost() const noexcept { return m_viewportHost; }

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void setupUi();
    void setupMenusAndToolbar();
    void setupBrushPage();
    void setupInspectorPages();
    void setupTimeline();
    void setupWorkspaceControls();
    void positionFloatingPanels();
    void openCommandConsole();
    void openCommandSearch();
    void openRadialBrushMenu(int holdKey = 0);
    void openCheckForUpdatesDialog();
    void checkUpdatesOnStartupIfEnabled();
    void performLiveUpdateInstall(const QString& installerPath, const QStringList& args);
    void loadUserPreferences();
    void saveUserPreferences() const;
    void applyBrushUiToViewport();
    void applySceneLookToViewport();
    void refreshInspectorUi();
    void applyTransformUiToActiveSubTool();
    void updateWindowTitleAndActions();
    void updateStatusMetrics();
    void performUndo();
    void performRedo();
    void adjustBrushRadius(float delta);
    void onNewDocument();
    void onOpenProject();
    bool onSaveProject();
    bool onSaveProjectAs();
    void onImportMesh();
    void onImportSubTool();
    void onExportObj();
    void onExportStl();
    void onExportPly();
    void onExportUsda();
    void onImportUsda();
    void onExportFbx();
    void onImportFbx();
    void onBakePolypaintTexture();
    void onRenderStillImage();
    void checkCrashRecoveryOnStartup();
    bool confirmDiscardChanges();
    void onRendererInitFailed(const QString& errorMessage);

    Document m_document;
    AutosaveManager m_autosave;
    UpdateManager m_updateManager;
    QString m_currentFilePath;
    UserPreferences m_preferences;
    BrushSettings m_brushSettings;
    MaterialSettings m_materialSettings;
    LightingSettings m_lightingSettings;
    std::vector<CameraBookmark> m_cameraBookmarks;
    Timeline m_timeline;
    QTimer m_timelineTimer;
    float m_timelineTime = 0.0f;
    bool m_timelinePlaying = false;
    bool m_recordingBrushStrokes = false;
    std::vector<QByteArray> m_brushReplayEvents;

    QWidget* m_viewportHost = nullptr;
    ViewportWindow* m_viewportWindow = nullptr;
    QWidget* m_viewportContainer = nullptr;
    RadialBrushMenu* m_radialBrushMenu = nullptr;
    QVBoxLayout* m_workspaceLayout = nullptr;
    QTabWidget* m_workspacePages = nullptr;
    QWidget* m_timelinePanel = nullptr;
    QWidget* m_controlsPanel = nullptr;
    QWidget* m_commandPanel = nullptr;
    QToolButton* m_activeBrushButton = nullptr;
    QSlider* m_quickRadius = nullptr;
    QSlider* m_quickStrength = nullptr;
    QLabel* m_quickRadiusValue = nullptr;
    QLabel* m_quickStrengthValue = nullptr;

    QAction* m_undoAction = nullptr;
    QAction* m_redoAction = nullptr;
    QAction* m_frameAction = nullptr;

    QButtonGroup* m_brushGroup = nullptr;
    QComboBox* m_alphaCombo = nullptr;
    QSlider* m_radiusSlider = nullptr;
    QLabel* m_radiusValueLabel = nullptr;
    QSlider* m_strengthSlider = nullptr;
    QLabel* m_strengthValueLabel = nullptr;
    QCheckBox* m_mirrorXCheck = nullptr;
    QCheckBox* m_pressureCheck = nullptr;
    QCheckBox* m_pressureRadiusCheck = nullptr;
    QSlider* m_pressureGammaSlider = nullptr;
    QLabel* m_pressureGammaLabel = nullptr;
    QCheckBox* m_tiltAlphaCheck = nullptr;
    QCheckBox* m_lazyMouseCheck = nullptr;
    QSlider* m_lazySmoothSlider = nullptr;
    QLabel* m_lazySmoothLabel = nullptr;
    QComboBox* m_eraserModeCombo = nullptr;
    QCheckBox* m_invertCheck = nullptr;
    QPushButton* m_paintColorBtn = nullptr;

    QListWidget* m_subToolList = nullptr;
    QComboBox* m_selectionSetCombo = nullptr;
    QDoubleSpinBox* m_posSpin[3] = {nullptr, nullptr, nullptr};
    QDoubleSpinBox* m_rotSpin[3] = {nullptr, nullptr, nullptr};
    QDoubleSpinBox* m_scaleSpin[3] = {nullptr, nullptr, nullptr};
    QLabel* m_subdivLabel = nullptr;
    QPushButton* m_lowerSubdivBtn = nullptr;
    QPushButton* m_higherSubdivBtn = nullptr;
    QListWidget* m_layerList = nullptr;
    QSlider* m_layerIntensitySlider = nullptr;
    QLabel* m_layerIntensityLabel = nullptr;
    QComboBox* m_materialPresetCombo = nullptr;
    QSlider* m_roughnessSlider = nullptr;
    QLabel* m_roughnessLabel = nullptr;
    QSlider* m_metallicSlider = nullptr;
    QLabel* m_metallicLabel = nullptr;
    QSlider* m_keyAzimuthSlider = nullptr;
    QSlider* m_keyElevationSlider = nullptr;
    QSlider* m_keyIntensitySlider = nullptr;
    QListWidget* m_cameraBookmarkList = nullptr;
    QSlider* m_timelineSlider = nullptr;
    QLabel* m_timelineTimeLabel = nullptr;
    QPushButton* m_timelinePlayBtn = nullptr;
    bool m_updatingInspectorUi = false;

    QLabel* m_navHintLabel = nullptr;
    QLabel* m_penTelemetryLabel = nullptr;
    QLabel* m_meshStatsLabel = nullptr;
};

}  // namespace sculptforge
