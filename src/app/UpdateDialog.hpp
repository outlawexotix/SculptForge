#pragma once

#include "app/UpdateManager.hpp"

#include <QDialog>
#include <QString>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

namespace sculptforge {

class UpdateDialog final : public QDialog {
    Q_OBJECT

public:
    explicit UpdateDialog(UpdateManager* manager,
                          const QString& currentVersion,
                          const QString& initialFeedUrl,
                          bool autoCheckEnabled,
                          QWidget* parent = nullptr);
    ~UpdateDialog() override = default;

    [[nodiscard]] QString feedUrl() const;
    [[nodiscard]] bool autoCheckEnabled() const;

    void startCheckNow();

signals:
    void feedSettingsChanged(const QString& feedUrl, bool autoCheck);
    void readyToLaunchInstaller(const QString& installerPath, const QStringList& args);

private:
    void setBusyUi(bool busy);

    UpdateManager* m_manager = nullptr;
    QString m_currentVersion;
    UpdateInfo m_latestInfo;
    bool m_hasUpdate = false;

    QLineEdit* m_feedEdit = nullptr;
    QCheckBox* m_autoCheckBox = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPlainTextEdit* m_notesView = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QPushButton* m_checkBtn = nullptr;
    QPushButton* m_installBtn = nullptr;
    QPushButton* m_closeBtn = nullptr;
};

}  // namespace sculptforge
