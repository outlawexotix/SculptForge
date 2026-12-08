#pragma once

#include "core/Brush.hpp"
#include "core/Document.hpp"

#include <QMainWindow>

class QAction;
class QButtonGroup;
class QCheckBox;
class QLabel;
class QSlider;
class QWidget;

namespace sculptforge {

class ViewportWindow;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

    [[nodiscard]] QWidget* viewportHost() const noexcept { return m_viewportHost; }

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUi();
    void setupMenusAndToolbar();
    void setupBrushDock();
    void applyBrushUiToViewport();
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
    void onExportObj();
    void onExportStl();
    bool confirmDiscardChanges();
    void onRendererInitFailed(const QString& errorMessage);

    Document m_document;
    QString m_currentFilePath;
    BrushSettings m_brushSettings;

    QWidget* m_viewportHost = nullptr;
    ViewportWindow* m_viewportWindow = nullptr;
    QWidget* m_viewportContainer = nullptr;

    QAction* m_undoAction = nullptr;
    QAction* m_redoAction = nullptr;
    QAction* m_frameAction = nullptr;

    QButtonGroup* m_brushGroup = nullptr;
    QSlider* m_radiusSlider = nullptr;
    QLabel* m_radiusValueLabel = nullptr;
    QSlider* m_strengthSlider = nullptr;
    QLabel* m_strengthValueLabel = nullptr;
    QCheckBox* m_mirrorXCheck = nullptr;
    QCheckBox* m_pressureCheck = nullptr;

    QLabel* m_navHintLabel = nullptr;
    QLabel* m_meshStatsLabel = nullptr;
};

}  // namespace sculptforge
