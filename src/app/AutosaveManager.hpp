#pragma once

#include "core/Document.hpp"

#include <QObject>
#include <QString>
#include <QTimer>

#include <cstdint>

namespace sculptforge {

class AutosaveManager final : public QObject {
    Q_OBJECT

public:
    explicit AutosaveManager(Document& document, QObject* parent = nullptr);

    void start(int intervalMs = 30000);
    void stop();
    bool writeRecoverySnapshotNow();
    void clearRecoverySnapshot();

    [[nodiscard]] bool hasRecoverySnapshot() const;
    [[nodiscard]] QString recoveryFilePath() const;

private:
    Document& m_document;
    QTimer m_timer;
    std::uint64_t m_lastSavedRevision = 0;
};

}  // namespace sculptforge
