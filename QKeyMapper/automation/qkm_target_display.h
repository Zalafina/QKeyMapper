#ifndef QKEYMAPPER_AUTOMATION_TARGET_DISPLAY_H
#define QKEYMAPPER_AUTOMATION_TARGET_DISPLAY_H

#include "qkm_pair_store.h"

#include <QDateTime>
#include <QDeadlineTimer>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <functional>
#include <memory>

class QWidget;

namespace QkmAutomation {

class TargetPromptFrame;

struct TargetDisplayOwner {
    QString connectionId;
    QString pairId;
    quint64 permissionEpoch = 0;

    bool isEmpty() const { return connectionId.isEmpty() || pairId.isEmpty(); }
    bool matches(const TargetDisplayOwner &other) const
    {
        return !isEmpty()
            && connectionId == other.connectionId
            && pairId == other.pairId
            && permissionEpoch == other.permissionEpoch;
    }
};

struct TargetWindowObservation {
    bool windowVisible = false;
    bool windowMinimized = false;
    bool foregroundVerified = false;
    bool foregroundBelongsToInstance = false;
    QString targetRole = QStringLiteral("main_window");
    QString failureReason;
    QPointer<QWidget> targetWidget;
    void *targetHwnd = nullptr;
};

class TargetDisplayController : public QObject {
    Q_OBJECT
public:
    static constexpr int DefaultTtlMs = 300000;

    explicit TargetDisplayController(QObject *parent = nullptr, int ttlMs = DefaultTtlMs);
    ~TargetDisplayController() override;

    bool isActive() const;
    quint64 activeGeneration() const;
    QString activeDisplayId() const;
    bool isActiveForegroundVerified() const;

    static TargetWindowObservation observeWindow(QWidget *mainWindow);

    bool startDisplay(const TargetDisplayOwner &owner,
                      QWidget *mainWindow,
                      const std::function<void()> &activateWindowFn,
                      const QJsonObject &currentConfiguration,
                      QJsonObject &payloadOut,
                      QString &errorCodeOut,
                      QString &messageOut);

    bool showWindowWithoutPrompt(const TargetDisplayOwner &owner,
                                 QWidget *mainWindow,
                                 const std::function<void()> &activateWindowFn,
                                 const QJsonObject &currentConfiguration,
                                 QJsonObject &payloadOut,
                                 QString &errorCodeOut,
                                 QString &messageOut);

    bool observeDisplay(const TargetDisplayOwner &owner,
                        QWidget *mainWindow,
                        const QString &optionalDisplayId,
                        const QJsonObject &currentConfiguration,
                        QJsonObject &payloadOut,
                        QString &errorCodeOut,
                        QString &messageOut);

    bool clearDisplay(const TargetDisplayOwner &owner,
                      const QString &mode,
                      const QString &optionalDisplayId,
                      QJsonObject &payloadOut,
                      QString &errorCodeOut,
                      QString &messageOut);

    void clearForSessionClosed();
    void clearAll();

#ifdef QKM_AUTOMATION_TESTING
    using WindowObserver = std::function<TargetWindowObservation(QWidget *)>;
    void setWindowObserverForTest(WindowObserver observer);
    void setTtlMsForTest(int ttlMs);
    void *promptFrameHwndForTest() const;
    TargetPromptFrame *promptFrameForTest() const { return m_promptFrame.get(); }
    static TargetWindowObservation observeWindowWithForegroundForTest(
        QWidget *mainWindow, void *foregroundHwnd, void *excludedOverlayHwnd = nullptr);
#endif

signals:
    void displayStarted(QWidget *targetWidget, quint64 generation);
    void displayCleared(quint64 generation);

private:
    struct ActiveRecord {
        QString displayId;
        quint64 displayGeneration = 0;
        TargetDisplayOwner owner;
        QDateTime createdAtUtc;
        QDateTime expiresAtUtc;
        QDeadlineTimer deadline;
        bool foregroundVerified = false;
    };

    TargetWindowObservation runObservation(QWidget *mainWindow) const;
    void *activeOverlayHwnd() const;
    void pruneIfExpired();
    void onExpiryTimeout();
    void resetActiveRecord(bool recordExpired);

    int m_ttlMs = DefaultTtlMs;
    quint64 m_nextGeneration = 0;
    bool m_active = false;
    ActiveRecord m_record;
    quint64 m_timerGeneration = 0;
    QTimer m_expiryTimer;
    QString m_lastExpiredDisplayId;
    TargetDisplayOwner m_lastExpiredOwner;
    std::unique_ptr<TargetPromptFrame> m_promptFrame;
#ifdef QKM_AUTOMATION_TESTING
    WindowObserver m_testObserver;
#endif
};

bool isWindowOwnedByMainWindow(void *candidateHwnd, void *mainHwnd);
void resolveEffectiveTargetWindow(QWidget *mainWindow, void *excludedOverlayHwnd,
                                  QWidget *&widgetOut, void *&hwndOut, QString *roleOut = nullptr);

bool isValidTargetDisplayId(const QString &displayId);
bool validateShowTargetWindowArguments(const QJsonObject &arguments, QString &purposeOut,
                                       QString &errorCodeOut, QString &messageOut);
bool validateObserveTargetWindowArguments(const QJsonObject &arguments, QString &displayIdOut,
                                          QString &errorCodeOut, QString &messageOut);
bool validateClearTargetDisplayArguments(const QJsonObject &arguments, QString &modeOut, QString &displayIdOut,
                                         QString &errorCodeOut, QString &messageOut);

QJsonObject targetWindowShowCapability();
QJsonObject targetWindowObserveCapability();

} // namespace QkmAutomation

#endif
