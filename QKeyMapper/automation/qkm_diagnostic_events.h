#ifndef QKEYMAPPER_AUTOMATION_DIAGNOSTIC_EVENTS_H
#define QKEYMAPPER_AUTOMATION_DIAGNOSTIC_EVENTS_H

#include "qkm_ipc_frame.h"
#include "qkm_pair_store.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <deque>
#ifdef QKM_AUTOMATION_TESTING
#include <functional>
#endif

namespace QkmAutomation {

struct DiagnosticEventOwner {
    QString instance;
    QString pairId;
    quint64 permissionEpoch = 0;
    bool isEmpty() const { return instance.isEmpty() || pairId.isEmpty(); }
    bool matches(const QString &inst, const QString &pair, quint64 epoch) const
    {
        return !isEmpty() && instance == inst && pairId == pair && permissionEpoch == epoch;
    }
};

struct DiagnosticQueryResult {
    QJsonObject page;
    QString errorCode;
    QString message;
    bool ok() const { return errorCode.isEmpty(); }
};

class DiagnosticEventLog {
public:
    static constexpr int DefaultCapacity = 256;
    static constexpr int DefaultLimit = 50;
    static constexpr int MaxLimit = 100;

    explicit DiagnosticEventLog(int capacity = DefaultCapacity);

    void record(const QString &category, const QString &event, const QString &severity,
        const QString &status = {}, const QString &errorCode = {},
        const QJsonObject &details = {}, const QString &operationId = {},
        const DiagnosticEventOwner &owner = {});
    void clear();

    int capacity() const { return m_capacity; }
    quint64 totalRecorded() const { return m_totalRecorded; }
    quint64 droppedCount() const { return m_droppedCount; }
    quint64 oldestSeq() const { return m_entries.empty() ? 0 : m_entries.front().seq; }
    quint64 latestSeq() const { return m_entries.empty() ? 0 : m_entries.back().seq; }

    DiagnosticQueryResult query(const QString &instanceId, const QString &pairId,
        quint64 permissionEpoch, const QJsonObject &arguments) const;

private:
    struct Entry {
        quint64 seq = 0;
        QString timestampUtc;
        QString category;
        QString event;
        QString severity;
        QString status;
        QString errorCode;
        QJsonObject details;
        QString operationId;
        DiagnosticEventOwner owner;
    };

    int m_capacity = DefaultCapacity;
    quint64 m_nextSeq = 1;
    quint64 m_totalRecorded = 0;
    quint64 m_droppedCount = 0;
    std::deque<Entry> m_entries;
};

struct DiagnosticArtifactScanResult {
    static constexpr int DefaultLimit = 10;
    static constexpr int MaxLimit = 20;
    static constexpr int MaxScannedEntriesPerFolder = 256;
    static constexpr int MaxMetadataReads = 64;

    QJsonArray items;
    bool scanTruncated = false;
    bool appDirAccessible = false;
    bool logDirPresent = false;
    bool logDirAccessible = false;
};

DiagnosticArtifactScanResult scanDiagnosticArtifacts(const QString &appDirectory, int limit = DiagnosticArtifactScanResult::DefaultLimit);
#ifdef QKM_AUTOMATION_TESTING
struct DiagnosticScanTestHooks {
    std::function<void(const QString &stage, const QString &location)> onStage;
};
DiagnosticArtifactScanResult scanDiagnosticArtifactsForTest(const QString &appDirectory, int limit,
    const DiagnosticScanTestHooks &hooks);
#endif

bool validateDiagnosticsSnapshotArguments(const QJsonObject &arguments, int &limitOut, QString &errorCodeOut, QString &messageOut);

struct IbInputProbeArguments {
    QString mode = QStringLiteral("connection_check");
    QString backend = QStringLiteral("preferred");
    bool confirmProbeSend = false;
    QString payload;
};

bool validateIbInputProbeArguments(const QJsonObject &arguments, IbInputProbeArguments &parsedOut,
    QString &errorCodeOut, QString &messageOut);

QJsonObject diagnosticEventsCapability();
QJsonObject diagnosticsSnapshotCapability();
QJsonObject ibInputProbeCapability();

} // namespace QkmAutomation

#endif
