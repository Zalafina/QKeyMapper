#ifndef QKM_IBINPUT_CLIENT_H
#define QKM_IBINPUT_CLIENT_H

#include <Windows.h>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QList>
#include <QMutex>
#include <QSet>
#include <QStringList>
#include <atomic>
#include <memory>

class QSettings;

class QkmIbInputClient
{
public:
    enum Capability { RelativeMove=1, Keyboard=2, Buttons=4, VerticalWheel=8, HorizontalWheel=16, AbsoluteMove=32 };
    struct Preferences { QString backend=QStringLiteral("auto"); QString unavailablePolicy=QStringLiteral("block"); };
    struct Requirements { unsigned capabilities=0; QSet<quint16> keys; QSet<quint16> mouseButtons; QString rejection; };
    struct Status {
        bool connected=false;
        bool stopping=false;
        bool fallback=false;
        bool failed=false;
        bool releaseIncomplete=false;
        quint64 generation=0;
        QString backend;
        QString detail;
        QDateTime sampledAt;
    };
    static QkmIbInputClient &instance();
    static Preferences readPreferences(QSettings &settings, QString *diagnostic=nullptr);
    static void writePreferences(QSettings &settings, const Preferences &preferences);
    static QStringList candidates(const QString &preference);
    static bool isSupportedKey(quint16 key);
    static bool isSupportedButton(quint16 button);
    static unsigned capabilities(const QString &backend);
    Preferences preferences() const;
    bool setPreferences(const Preferences &preferences);
    Status statusSnapshot() const;
    quint64 preferencesRevision() const;
    quint64 requestRun();
    void stopAccepting(quint64 generation=0);
    void cancelRun(quint64 generation=0);
    quint64 requestedGeneration() const { return m_requested.load(); }
    bool acceptingInput() const { const auto generation=m_requested.load(); return generation && m_acceptingGeneration.load()==generation; }
    bool prepareRun(quint64 generation, const Requirements &requirements);
    bool sendEvent(const INPUT &input, quint64 generation, bool stopAction=false);
    bool sendAbsoluteEvent(const INPUT &input, POINT screenPoint, quint64 generation, bool stopAction=false);
    bool beginStopAction(quint64 generation);
    bool stopActionAllowed(quint64 generation) const { return generation && generation==m_requested.load() && generation==m_stopGeneration.load(); }
    bool releaseOwnedInputs(quint64 generation);
    bool closeAfterDrain(quint64 generation);
    enum class ProbeGateState : int { Pending = 0, SendAdmitted = 1, Cancelled = 2 };
    struct ProbeAttempt {
        QString backend;
        quint32 errorCode = 0;
        QString errorName;
        bool probeSendSupported = false;
        QString detail;
    };
    struct ProbeResult {
        bool rejected = false;
        QString rejectCode;
        QString rejectMessage;
        bool cancelled = false;
        bool timedOut = false;
        bool connected = false;
        QString requestedBackend;
        QStringList effectiveCandidates;
        QString selectedBackend;
        unsigned capabilities = 0;
        bool probeSendSupported = false;
        QList<ProbeAttempt> attempts;
        bool sendAttempted = false;
        bool sendCallAccepted = false;
        bool cleanupCompleted = true;
        QDateTime sampledAt;
    };
    bool checkConnection();
    bool beginProbe();
    void releaseProbeReservation();
    ProbeResult probeBackend(const QString &requestedBackend, bool sendZeroMoveProbe,
        std::shared_ptr<std::atomic<int>> gate = nullptr, bool alreadyReserved = false,
        QDeadlineTimer deadline = QDeadlineTimer(QDeadlineTimer::Forever));
    bool probeActive() const { return m_probeActive.load(std::memory_order_acquire); }
    bool busy() const;

private:
#ifdef QKM_IBINPUT_OUTPUT_PROBE
    friend struct QkmIbInputDemoTestAccess;
#endif
    void publish();
    bool fail(const QString &detail,quint64 generation=0);
    bool sendOne(const INPUT &input);
    bool releaseLocked();
    enum class MoveResult { Reached, Cancelled, Failed };
    bool runActive(quint64 generation,bool stopAction) const;
    bool sendEventImpl(const INPUT &input,quint64 generation,bool stopAction,const POINT *screenPoint);
    MoveResult moveGHubTo(POINT target,quint64 generation,bool stopAction);
    MoveResult positionFailure(const QString &detail,quint64 generation,bool stopAction);
    bool candidateSupports(const QString &backend, const Requirements &requirements) const;
    mutable QMutex m_statusMutex;
    QMutex m_callMutex;
    QMutex m_mouseMutex;
    Preferences m_preferences;
    quint64 m_preferencesRevision=0;
    Status m_status;
    Status m_published;
    unsigned m_runCapabilities=0;
    QSet<quint16> m_ownedKeys;
    QSet<quint16> m_ownedButtons;
    std::atomic<quint64> m_requested{0};
    std::atomic<quint64> m_acceptingGeneration{0};
    std::atomic<quint64> m_stopGeneration{0};
    std::atomic<bool> m_probeActive{false};
};

#endif
