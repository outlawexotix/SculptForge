#include "app/AutosaveManager.hpp"
#include "io/SforgeProjectIO.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include <sstream>

namespace sculptforge {

AutosaveManager::AutosaveManager(Document& document, QObject* parent)
    : QObject(parent),
      m_document(document) {
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        if (m_document.isDirty() && m_document.sceneRevision() != m_lastSavedRevision) {
            writeRecoverySnapshotNow();
        }
    });
}

void AutosaveManager::start(int intervalMs) {
    m_timer.start(intervalMs);
}

void AutosaveManager::stop() {
    m_timer.stop();
}

QString AutosaveManager::recoveryFilePath() const {
    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return QDir(baseDir).filePath(QStringLiteral("recovery/autosave.sforge"));
}

bool AutosaveManager::hasRecoverySnapshot() const {
    return QFileInfo::exists(recoveryFilePath());
}

bool AutosaveManager::writeRecoverySnapshotNow() {
    const QString path = recoveryFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());

    std::ostringstream oss(std::ios::binary);
    const IoStatus status = writeSforgeStream(oss, m_document);
    if (!status.ok) {
        return false;
    }

    const std::string payload = oss.str();
    QSaveFile saveFile(path);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (saveFile.write(payload.data(), static_cast<qint64>(payload.size())) !=
            static_cast<qint64>(payload.size()) ||
        !saveFile.commit()) {
        return false;
    }

    m_lastSavedRevision = m_document.sceneRevision();
    return true;
}

void AutosaveManager::clearRecoverySnapshot() {
    const QString path = recoveryFilePath();
    if (QFileInfo::exists(path)) {
        QFile::remove(path);
    }
    m_lastSavedRevision = m_document.sceneRevision();
}

}  // namespace sculptforge
