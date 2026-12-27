#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <cstdint>

class QFile;
class QNetworkReply;

namespace sculptforge {

struct UpdateInfo {
    QString version;
    QString installerUrl;
    QString sha256;
    QString releaseNotes;
    QString publishedAt;
    QStringList installerArgs;
    bool updateAvailable = false;
};

class UpdateManager final : public QObject {
    Q_OBJECT

public:
    explicit UpdateManager(QObject* parent = nullptr);
    ~UpdateManager() override;

    static QString defaultManifestUrl();

    bool parseManifestBytes(const QByteArray& bytes,
                            const QString& currentVersion,
                            const QUrl& baseUrl,
                            UpdateInfo& outInfo,
                            QString& errorOut) const;

    void checkForUpdates(const QString& manifestUrlOrPath, const QString& currentVersion);
    void downloadUpdate(const UpdateInfo& info);
    void cancelActiveOperation();

    [[nodiscard]] bool isBusy() const noexcept { return m_activeReply != nullptr; }

    // Launches the downloaded installer detached so it can upgrade SculptForge live.
    static bool launchInstallerAndPrepareExit(const QString& installerPath,
                                              const QStringList& args,
                                              QString& errorOut);

signals:
    void checkCompleted(const UpdateInfo& info);
    void checkFailed(const QString& errorMessage);
    void downloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    void downloadCompleted(const QString& installerFilePath, const UpdateInfo& info);
    void downloadFailed(const QString& errorMessage);

private:
    static QString computeFileSha256(const QString& filePath, QString& errorOut);
    static QUrl normalizeUrlOrPath(const QString& input);

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_activeReply;
    QFile* m_downloadFile = nullptr;
    QString m_downloadPath;
    UpdateInfo m_pendingInfo;
};

}  // namespace sculptforge
