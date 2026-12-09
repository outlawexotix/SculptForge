#include "app/UpdateDialog.hpp"

#include <QCheckBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace sculptforge {

UpdateDialog::UpdateDialog(UpdateManager* manager,
                           const QString& currentVersion,
                           const QString& initialFeedUrl,
                           bool autoCheckEnabled,
                           QWidget* parent)
    : QDialog(parent),
      m_manager(manager),
      m_currentVersion(currentVersion) {
    setWindowTitle(tr("SculptForge Updates"));
    resize(540, 390);
    setModal(true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(10);

    auto* headerLbl = new QLabel(
        tr("Installed version: <b>SculptForge %1</b>").arg(m_currentVersion), this);
    root->addWidget(headerLbl);

    auto* feedLabel = new QLabel(tr("Update Feed URL or Local Manifest (.json)"), this);
    feedLabel->setObjectName(QStringLiteral("SectionLabel"));
    root->addWidget(feedLabel);

    auto* feedRow = new QHBoxLayout();
    feedRow->setSpacing(6);
    m_feedEdit = new QLineEdit(
        initialFeedUrl.isEmpty() ? UpdateManager::defaultManifestUrl() : initialFeedUrl, this);
    m_feedEdit->setPlaceholderText(UpdateManager::defaultManifestUrl());
    auto* browseBtn = new QPushButton(tr("Browse..."), this);
    browseBtn->setFixedWidth(84);
    feedRow->addWidget(m_feedEdit, 1);
    feedRow->addWidget(browseBtn);
    root->addLayout(feedRow);

    m_autoCheckBox = new QCheckBox(tr("Check for updates automatically on startup"), this);
    m_autoCheckBox->setChecked(autoCheckEnabled);
    root->addWidget(m_autoCheckBox);

    m_statusLabel = new QLabel(tr("Ready to check for updates."), this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setStyleSheet(QStringLiteral("color: #d4d7de; font-weight: 500;"));
    root->addWidget(m_statusLabel);

    m_notesView = new QPlainTextEdit(this);
    m_notesView->setReadOnly(true);
    m_notesView->setPlaceholderText(tr("Release notes will appear here when an update is found."));
    root->addWidget(m_notesView, 1);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setVisible(false);
    root->addWidget(m_progressBar);

    auto* btnRow = new QHBoxLayout();
    m_checkBtn = new QPushButton(tr("Check for Updates"), this);
    m_installBtn = new QPushButton(tr("Download && Live Install"), this);
    m_installBtn->setEnabled(false);
    m_closeBtn = new QPushButton(tr("Close"), this);
    btnRow->addWidget(m_checkBtn);
    btnRow->addWidget(m_installBtn);
    btnRow->addStretch(1);
    btnRow->addWidget(m_closeBtn);
    root->addLayout(btnRow);

    connect(browseBtn, &QPushButton::clicked, this, [this]() {
        const QString file = QFileDialog::getOpenFileName(
            this, tr("Select Update Manifest"), QString(), tr("Update Manifest (*.json);;All Files (*.*)"));
        if (!file.isEmpty()) {
            m_feedEdit->setText(file);
            emit feedSettingsChanged(feedUrl(), this->autoCheckEnabled());
        }
    });

    connect(m_feedEdit, &QLineEdit::editingFinished, this, [this]() {
        emit feedSettingsChanged(feedUrl(), this->autoCheckEnabled());
    });
    connect(m_autoCheckBox, &QCheckBox::toggled, this, [this]() {
        emit feedSettingsChanged(feedUrl(), this->autoCheckEnabled());
    });

    connect(m_checkBtn, &QPushButton::clicked, this, &UpdateDialog::startCheckNow);
    connect(m_installBtn, &QPushButton::clicked, this, [this]() {
        if (!m_manager || !m_hasUpdate) {
            return;
        }
        setBusyUi(true);
        m_progressBar->setVisible(true);
        m_progressBar->setRange(0, 100);
        m_progressBar->setValue(0);
        m_statusLabel->setText(tr("Downloading SculptForge %1 installer...").arg(m_latestInfo.version));
        m_manager->downloadUpdate(m_latestInfo);
    });
    connect(m_closeBtn, &QPushButton::clicked, this, [this]() {
        if (m_manager && m_manager->isBusy()) {
            m_manager->cancelActiveOperation();
        }
        reject();
    });

    if (m_manager) {
        connect(m_manager, &UpdateManager::checkCompleted, this, [this](const UpdateInfo& info) {
            setBusyUi(false);
            m_latestInfo = info;
            m_hasUpdate = info.updateAvailable;
            m_installBtn->setEnabled(m_hasUpdate);

            if (info.updateAvailable) {
                m_statusLabel->setText(
                    tr("Update available: SculptForge %1 (published %2). Click 'Download & Live Install' to upgrade.")
                        .arg(info.version, info.publishedAt.isEmpty() ? tr("recently") : info.publishedAt));
                m_notesView->setPlainText(
                    info.releaseNotes.isEmpty() ? tr("No release notes provided.") : info.releaseNotes);
            } else {
                m_statusLabel->setText(
                    tr("You are up to date (installed %1, latest %2).")
                        .arg(m_currentVersion, info.version));
                m_notesView->setPlainText(info.releaseNotes);
            }
        });
        connect(m_manager, &UpdateManager::checkFailed, this, [this](const QString& err) {
            setBusyUi(false);
            m_hasUpdate = false;
            m_installBtn->setEnabled(false);
            m_statusLabel->setText(err);
        });
        connect(m_manager, &UpdateManager::downloadProgress, this, [this](qint64 rec, qint64 tot) {
            m_progressBar->setVisible(true);
            if (tot > 0) {
                m_progressBar->setRange(0, 100);
                m_progressBar->setValue(static_cast<int>((rec * 100) / tot));
                const double recMb = static_cast<double>(rec) / (1024.0 * 1024.0);
                const double totMb = static_cast<double>(tot) / (1024.0 * 1024.0);
                m_statusLabel->setText(
                    tr("Downloading SculptForge %1... %2 / %3 MB")
                        .arg(m_latestInfo.version)
                        .arg(recMb, 0, 'f', 1)
                        .arg(totMb, 0, 'f', 1));
            } else {
                m_progressBar->setRange(0, 0);
            }
        });
        connect(m_manager,
                &UpdateManager::downloadCompleted,
                this,
                [this](const QString& path, const UpdateInfo& info) {
                    setBusyUi(false);
                    m_progressBar->setRange(0, 100);
                    m_progressBar->setValue(100);
                    m_statusLabel->setText(
                        tr("Installer verified. Launching live upgrade to SculptForge %1...")
                            .arg(info.version));
                    emit readyToLaunchInstaller(path, info.installerArgs);
                });
        connect(m_manager, &UpdateManager::downloadFailed, this, [this](const QString& err) {
            setBusyUi(false);
            m_progressBar->setVisible(false);
            m_statusLabel->setText(err);
        });
    }
}

QString UpdateDialog::feedUrl() const {
    return m_feedEdit ? m_feedEdit->text().trimmed() : QString();
}

bool UpdateDialog::autoCheckEnabled() const {
    return m_autoCheckBox && m_autoCheckBox->isChecked();
}

void UpdateDialog::setBusyUi(bool busy) {
    m_checkBtn->setEnabled(!busy);
    m_feedEdit->setEnabled(!busy);
    if (busy) {
        m_installBtn->setEnabled(false);
        m_closeBtn->setText(tr("Cancel"));
    } else {
        m_installBtn->setEnabled(m_hasUpdate);
        m_closeBtn->setText(tr("Close"));
    }
}

void UpdateDialog::startCheckNow() {
    if (!m_manager) {
        return;
    }
    emit feedSettingsChanged(feedUrl(), autoCheckEnabled());
    setBusyUi(true);
    m_progressBar->setVisible(false);
    m_statusLabel->setText(tr("Checking for updates..."));
    m_manager->checkForUpdates(feedUrl(), m_currentVersion);
}

}  // namespace sculptforge
