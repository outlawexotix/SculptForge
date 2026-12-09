#include "app/UpdateManager.hpp"
#include "core/Version.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>

namespace sculptforge {

UpdateManager::UpdateManager(QObject* parent) : QObject(parent) {}

UpdateManager::~UpdateManager() {
    cancelActiveOperation();
}

QString UpdateManager::defaultManifestUrl() {
    return QStringLiteral(
        "https://github.com/sculptforge/sculptforge/releases/latest/download/update-manifest.json");
}

QUrl UpdateManager::normalizeUrlOrPath(const QString& input) {
    const QString trimmed = input.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (trimmed.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
        trimmed.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive) ||
        trimmed.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        return QUrl(trimmed);
    }
    return QUrl::fromLocalFile(QFileInfo(trimmed).absoluteFilePath());
}

void UpdateManager::cancelActiveOperation() {
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
    if (m_downloadFile) {
        m_downloadFile->close();
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
}

bool UpdateManager::parseManifestBytes(const QByteArray& bytes,
                                       const QString& currentVersion,
                                       const QUrl& baseUrl,
                                       UpdateInfo& outInfo,
                                       QString& errorOut) const {
    QJsonParseError parseErr{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        errorOut = tr("Invalid update manifest JSON: %1").arg(parseErr.errorString());
        return false;
    }

    const QJsonObject obj = doc.object();
    const QString version = obj.value(QStringLiteral("version")).toString().trimmed();
    QString installerUrl = obj.value(QStringLiteral("installerUrl")).toString().trimmed();
    if (version.isEmpty() || installerUrl.isEmpty()) {
        errorOut = tr("Update manifest is missing required 'version' or 'installerUrl' fields.");
        return false;
    }

    // Resolve relative installer URLs against the manifest URL/folder.
    const QUrl rawUrl = normalizeUrlOrPath(installerUrl);
    if (rawUrl.isRelative() && baseUrl.isValid()) {
        installerUrl = baseUrl.resolved(QUrl(installerUrl)).toString();
    } else if (!installerUrl.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) &&
               !installerUrl.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive) &&
               !installerUrl.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive) &&
               baseUrl.isLocalFile()) {
        const QFileInfo baseFi(baseUrl.toLocalFile());
        const QFileInfo resolvedFi(baseFi.dir(), installerUrl);
        installerUrl = QUrl::fromLocalFile(resolvedFi.absoluteFilePath()).toString();
    }

    outInfo = UpdateInfo{};
    outInfo.version = version;
    outInfo.installerUrl = installerUrl;
    outInfo.sha256 = obj.value(QStringLiteral("sha256")).toString().trimmed().toLower();
    outInfo.releaseNotes = obj.value(QStringLiteral("releaseNotes")).toString();
    outInfo.publishedAt = obj.value(QStringLiteral("publishedAt")).toString();

    const QJsonArray argsArr = obj.value(QStringLiteral("installerArgs")).toArray();
    for (const QJsonValue& v : argsArr) {
        if (v.isString()) {
            outInfo.installerArgs.push_back(v.toString());
        }
    }
    if (outInfo.installerArgs.isEmpty()) {
        outInfo.installerArgs = {
            QStringLiteral("/SP-"),
            QStringLiteral("/SILENT"),
            QStringLiteral("/CLOSEAPPLICATIONS"),
            QStringLiteral("/RESTARTAPPLICATIONS"),
        };
    }

    outInfo.updateAvailable =
        isNewerVersion(currentVersion.toStdString(), outInfo.version.toStdString());
    return true;
}

void UpdateManager::checkForUpdates(const QString& manifestUrlOrPath,
                                    const QString& currentVersion) {
    cancelActiveOperation();

    const QUrl url = normalizeUrlOrPath(manifestUrlOrPath);
    if (!url.isValid()) {
        emit checkFailed(tr("Invalid update feed URL or path."));
        return;
    }

    // Support direct local file:// manifests for offline/LAN testing and air-gapped studios.
    if (url.isLocalFile()) {
        QFile f(url.toLocalFile());
        if (!f.open(QIODevice::ReadOnly)) {
            emit checkFailed(tr("Could not open local update manifest:\n%1").arg(f.errorString()));
            return;
        }
        const QByteArray data = f.readAll();
        f.close();

        UpdateInfo info;
        QString err;
        if (!parseManifestBytes(data, currentVersion, url, info, err)) {
            emit checkFailed(err);
            return;
        }
        emit checkCompleted(info);
        return;
    }

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    req.setRawHeader("User-Agent", "SculptForge-Updater/1.0");

    QNetworkReply* reply = m_nam.get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, currentVersion, url]() {
        m_activeReply = nullptr;
        const auto netErr = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (netErr == QNetworkReply::OperationCanceledError) {
            emit checkFailed(tr("Update check canceled."));
            return;
        }
        if (netErr != QNetworkReply::NoError) {
            emit checkFailed(tr("Could not reach update server:\n%1").arg(errStr));
            return;
        }

        UpdateInfo info;
        QString parseErr;
        if (!parseManifestBytes(payload, currentVersion, url, info, parseErr)) {
            emit checkFailed(parseErr);
            return;
        }
        emit checkCompleted(info);
    });
}

QString UpdateManager::computeFileSha256(const QString& filePath, QString& errorOut) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        errorOut = tr("Could not open downloaded installer for verification: %1").arg(file.errorString());
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file)) {
        errorOut = tr("Failed to read downloaded installer while computing SHA-256.");
        return {};
    }
    return QString::fromLatin1(hash.result().toHex()).toLower();
}

void UpdateManager::downloadUpdate(const UpdateInfo& info) {
    cancelActiveOperation();
    m_pendingInfo = info;

    const QUrl url = normalizeUrlOrPath(info.installerUrl);
    if (!url.isValid()) {
        emit downloadFailed(tr("Invalid installer download URL."));
        return;
    }

    const QString tempRoot =
        QStandardPaths::writableLocation(QStandardPaths::TempLocation) +
        QStringLiteral("/SculptForgeUpdate");
    QDir().mkpath(tempRoot);

    QString fileName = QFileInfo(url.path()).fileName();
    if (fileName.isEmpty() || !fileName.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)) {
        fileName = QStringLiteral("SculptForge-Setup-%1-x64.exe").arg(info.version);
    }
    m_downloadPath = tempRoot + QStringLiteral("/") + fileName;

    // Local file:// installer copy path
    if (url.isLocalFile()) {
        const QString srcPath = url.toLocalFile();
        if (!QFileInfo::exists(srcPath)) {
            emit downloadFailed(tr("Local installer file not found:\n%1").arg(srcPath));
            return;
        }
        QFile::remove(m_downloadPath);
        if (!QFile::copy(srcPath, m_downloadPath)) {
            emit downloadFailed(tr("Failed to stage local installer into temp folder."));
            return;
        }
        const qint64 sz = QFileInfo(m_downloadPath).size();
        emit downloadProgress(sz, sz);

        if (!info.sha256.isEmpty()) {
            QString hashErr;
            const QString actual = computeFileSha256(m_downloadPath, hashErr);
            if (actual.isEmpty()) {
                QFile::remove(m_downloadPath);
                emit downloadFailed(hashErr);
                return;
            }
            if (actual != info.sha256) {
                QFile::remove(m_downloadPath);
                emit downloadFailed(
                    tr("Installer SHA-256 checksum mismatch.\nExpected: %1\nActual:   %2")
                        .arg(info.sha256, actual));
                return;
            }
        }
        emit downloadCompleted(m_downloadPath, m_pendingInfo);
        return;
    }

    QFile::remove(m_downloadPath);
    m_downloadFile = new QFile(m_downloadPath, this);
    if (!m_downloadFile->open(QIODevice::WriteOnly)) {
        const QString err = m_downloadFile->errorString();
        delete m_downloadFile;
        m_downloadFile = nullptr;
        emit downloadFailed(tr("Could not create temporary installer file: %1").arg(err));
        return;
    }

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(60000);
    req.setRawHeader("User-Agent", "SculptForge-Updater/1.0");

    QNetworkReply* reply = m_nam.get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        if (m_downloadFile) {
            m_downloadFile->write(reply->readAll());
        }
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 rec, qint64 tot) {
        emit downloadProgress(rec, tot);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_activeReply = nullptr;
        const auto netErr = reply->error();
        const QString errStr = reply->errorString();
        if (m_downloadFile) {
            m_downloadFile->write(reply->readAll());
            m_downloadFile->flush();
            m_downloadFile->close();
            delete m_downloadFile;
            m_downloadFile = nullptr;
        }
        reply->deleteLater();

        if (netErr == QNetworkReply::OperationCanceledError) {
            QFile::remove(m_downloadPath);
            emit downloadFailed(tr("Update download canceled."));
            return;
        }
        if (netErr != QNetworkReply::NoError) {
            QFile::remove(m_downloadPath);
            emit downloadFailed(tr("Installer download failed:\n%1").arg(errStr));
            return;
        }

        if (!m_pendingInfo.sha256.isEmpty()) {
            QString hashErr;
            const QString actual = computeFileSha256(m_downloadPath, hashErr);
            if (actual.isEmpty()) {
                QFile::remove(m_downloadPath);
                emit downloadFailed(hashErr);
                return;
            }
            if (actual != m_pendingInfo.sha256) {
                QFile::remove(m_downloadPath);
                emit downloadFailed(
                    tr("Installer SHA-256 checksum mismatch.\nExpected: %1\nActual:   %2")
                        .arg(m_pendingInfo.sha256, actual));
                return;
            }
        }

        emit downloadCompleted(m_downloadPath, m_pendingInfo);
    });
}

bool UpdateManager::launchInstallerAndPrepareExit(const QString& installerPath,
                                                  const QStringList& args,
                                                  QString& errorOut) {
    if (!QFileInfo::exists(installerPath)) {
        errorOut = tr("Downloaded installer no longer exists at: %1").arg(installerPath);
        return false;
    }

    qint64 pid = 0;
    const bool started = QProcess::startDetached(installerPath, args, QFileInfo(installerPath).absolutePath(), &pid);
    if (!started) {
        errorOut = tr("Failed to launch installer process: %1").arg(installerPath);
        return false;
    }
    return true;
}

}  // namespace sculptforge
