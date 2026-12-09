#include "qkm_target_display.h"
#include "qkm_target_prompt_frame.h"

#include <windows.h>

#include <QApplication>
#include <QByteArray>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QWidget>
#include <limits>
#include <utility>

namespace QkmAutomation {
namespace {

QWidget *activeOwnedModal(QWidget *mainWindow)
{
    if (!mainWindow) return nullptr;
    QWidget *modal = QApplication::activeModalWidget();
    if (!modal || modal == mainWindow) return nullptr;
    for (QWidget *parent = modal->parentWidget(); parent; parent = parent->parentWidget()) {
        if (parent == mainWindow) return modal;
    }
    return nullptr;
}

bool isOwnedByMainWindow(HWND candidate, HWND mainHwnd)
{
    if (!candidate || !mainHwnd) return false;
    if (candidate == mainHwnd) return true;
    HWND current = candidate;
    for (int depth = 0; depth < 16 && current; ++depth) {
        HWND owner = GetWindow(current, GW_OWNER);
        if (!owner) owner = GetParent(current);
        if (owner == mainHwnd) return true;
        if (owner == current) break;
        current = owner;
    }
    return false;
}

QString generateDisplayId()
{
    QByteArray raw(16, Qt::Uninitialized);
    auto *rng = QRandomGenerator::system();
    for (int offset = 0; offset < 16; offset += 4) {
        const quint32 value = rng->generate();
        raw[offset + 0] = static_cast<char>((value >> 24) & 0xFFu);
        raw[offset + 1] = static_cast<char>((value >> 16) & 0xFFu);
        raw[offset + 2] = static_cast<char>((value >> 8) & 0xFFu);
        raw[offset + 3] = static_cast<char>(value & 0xFFu);
    }
    return QString::fromLatin1(raw.toHex());
}

} // namespace

bool isWindowOwnedByMainWindow(void *candidateHwnd, void *mainHwnd)
{
    return isOwnedByMainWindow(reinterpret_cast<HWND>(candidateHwnd),
                               reinterpret_cast<HWND>(mainHwnd));
}

void resolveEffectiveTargetWindow(QWidget *mainWindow, void *excludedOverlayHwnd,
                                  QWidget *&widgetOut, void *&hwndOut, QString *roleOut)
{
    widgetOut = mainWindow;
    hwndOut = nullptr;
    if (roleOut) *roleOut = QStringLiteral("main_window");
    if (!mainWindow) return;

    const HWND mainHwnd = reinterpret_cast<HWND>(mainWindow->internalWinId());
    if (!mainHwnd || !IsWindow(mainHwnd)) return;

    const HWND excludedHwnd = reinterpret_cast<HWND>(excludedOverlayHwnd);
    QWidget *modal = activeOwnedModal(mainWindow);
    HWND effectiveHwnd = mainHwnd;
    if (modal) {
        widgetOut = modal;
        if (roleOut) *roleOut = QStringLiteral("modal_dialog");
        effectiveHwnd = reinterpret_cast<HWND>(modal->internalWinId());
    }

    const DWORD currentPid = GetCurrentProcessId();
    // Only treat an owned popup as a native modal when it actually disables mainHwnd.
    // Modeless owned windows (e.g. show()-opened dialogs) and the prompt overlay must
    // never satisfy foreground confirmation or be mislabeled as modal_dialog.
    if (!modal && !IsWindowEnabled(mainHwnd)) {
        const HWND popup = GetLastActivePopup(mainHwnd);
        if (popup && popup != mainHwnd && popup != excludedHwnd && IsWindow(popup)
            && IsWindowVisible(popup) && IsWindowEnabled(popup)) {
            DWORD popupPid = 0;
            GetWindowThreadProcessId(popup, &popupPid);
            if (popupPid == currentPid && isOwnedByMainWindow(popup, mainHwnd)) {
                effectiveHwnd = popup;
                if (roleOut) *roleOut = QStringLiteral("modal_dialog");
                if (QWidget *popupWidget = QWidget::find(reinterpret_cast<WId>(popup))) {
                    widgetOut = popupWidget;
                } else {
                    widgetOut = nullptr;
                }
            }
        }
    }

    hwndOut = reinterpret_cast<void *>(effectiveHwnd);
}

bool isValidTargetDisplayId(const QString &displayId)
{
    if (displayId.size() != 32) return false;
    for (const QChar ch : displayId) {
        const ushort code = ch.unicode();
        const bool isHexDigit = (code >= u'0' && code <= u'9') || (code >= u'a' && code <= u'f');
        if (!isHexDigit) return false;
    }
    return true;
}

bool validateShowTargetWindowArguments(const QJsonObject &arguments, QString &purposeOut,
                                       QString &errorCodeOut, QString &messageOut)
{
    purposeOut = QStringLiteral("confirm_binding");
    for (auto it = arguments.begin(); it != arguments.end(); ++it) {
        if (it.key() != QLatin1String("purpose")) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("Unsupported argument for qkm_show_target_window.");
            return false;
        }
        if (!it.value().isString()) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("purpose must be \"confirm_binding\" or \"show_only\".");
            return false;
        }
        const QString purpose = it.value().toString();
        if (purpose != QLatin1String("confirm_binding") && purpose != QLatin1String("show_only")) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("purpose must be \"confirm_binding\" or \"show_only\".");
            return false;
        }
        purposeOut = purpose;
    }
    return true;
}

bool validateObserveTargetWindowArguments(const QJsonObject &arguments, QString &displayIdOut,
                                          QString &errorCodeOut, QString &messageOut)
{
    displayIdOut.clear();
    for (auto it = arguments.begin(); it != arguments.end(); ++it) {
        if (it.key() != QLatin1String("display_id")) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("Unsupported argument for qkm_observe_target_window.");
            return false;
        }
        if (!it.value().isString() || !isValidTargetDisplayId(it.value().toString())) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("display_id must be a 32-character lowercase hex string.");
            return false;
        }
        displayIdOut = it.value().toString();
    }
    return true;
}

bool validateClearTargetDisplayArguments(const QJsonObject &arguments, QString &modeOut, QString &displayIdOut,
                                         QString &errorCodeOut, QString &messageOut)
{
    modeOut.clear();
    displayIdOut.clear();
    for (auto it = arguments.begin(); it != arguments.end(); ++it) {
        if (it.key() == QLatin1String("mode")) {
            if (!it.value().isString()) {
                errorCodeOut = QStringLiteral("invalid_arguments");
                messageOut = QStringLiteral("mode must be a string.");
                return false;
            }
            modeOut = it.value().toString();
        } else if (it.key() == QLatin1String("display_id")) {
            if (!it.value().isString() || !isValidTargetDisplayId(it.value().toString())) {
                errorCodeOut = QStringLiteral("invalid_arguments");
                messageOut = QStringLiteral("display_id must be a 32-character lowercase hex string.");
                return false;
            }
            displayIdOut = it.value().toString();
        } else {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("Unsupported argument for qkm_clear_target_display.");
            return false;
        }
    }
    if (modeOut != QLatin1String("consume_confirm") && modeOut != QLatin1String("cancel")) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("mode must be either consume_confirm or cancel.");
        return false;
    }
    if (modeOut == QLatin1String("consume_confirm") && displayIdOut.isEmpty()) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("display_id is required when mode is consume_confirm.");
        return false;
    }
    return true;
}

TargetDisplayController::TargetDisplayController(QObject *parent, int ttlMs)
    : QObject(parent),
      m_ttlMs(ttlMs > 0 ? ttlMs : DefaultTtlMs)
{
    m_expiryTimer.setSingleShot(true);
    m_expiryTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_expiryTimer, &QTimer::timeout, this, &TargetDisplayController::onExpiryTimeout);
}

TargetDisplayController::~TargetDisplayController()
{
    blockSignals(true);
    clearAll();
}

bool TargetDisplayController::isActive() const
{
    if (!m_active) return false;
    return !m_record.deadline.hasExpired();
}

quint64 TargetDisplayController::activeGeneration() const
{
    return isActive() ? m_record.displayGeneration : 0;
}

QString TargetDisplayController::activeDisplayId() const
{
    return isActive() ? m_record.displayId : QString();
}

bool TargetDisplayController::isActiveForegroundVerified() const
{
    return isActive() && m_record.foregroundVerified;
}

namespace {

TargetWindowObservation observeWindowInternal(QWidget *mainWindow, HWND foregroundHwnd, HWND excludedOverlayHwnd)
{
    TargetWindowObservation obs;
    obs.targetWidget = mainWindow;
    if (!mainWindow) {
        obs.failureReason = QStringLiteral("hidden");
        return obs;
    }

    const HWND mainHwnd = reinterpret_cast<HWND>(mainWindow->internalWinId());
    if (!mainHwnd || !IsWindow(mainHwnd)) {
        obs.windowVisible = false;
        obs.windowMinimized = mainWindow->isMinimized();
        obs.failureReason = QStringLiteral("hidden");
        return obs;
    }

    QWidget *resolvedWidget = mainWindow;
    void *resolvedHwndPtr = nullptr;
    resolveEffectiveTargetWindow(mainWindow, reinterpret_cast<void *>(excludedOverlayHwnd),
                                 resolvedWidget, resolvedHwndPtr, &obs.targetRole);
    obs.targetWidget = resolvedWidget;
    const HWND effectiveHwnd = reinterpret_cast<HWND>(resolvedHwndPtr);
    const DWORD currentPid = GetCurrentProcessId();

    obs.targetHwnd = resolvedHwndPtr;
    obs.windowVisible = effectiveHwnd != nullptr && IsWindow(effectiveHwnd) && IsWindowVisible(effectiveHwnd) != FALSE;
    obs.windowMinimized = IsIconic(mainHwnd) != FALSE
        || (effectiveHwnd != nullptr && effectiveHwnd != mainHwnd && IsIconic(effectiveHwnd) != FALSE);

    if (foregroundHwnd != nullptr && foregroundHwnd != excludedOverlayHwnd && IsWindow(foregroundHwnd)) {
        DWORD fgPid = 0;
        GetWindowThreadProcessId(foregroundHwnd, &fgPid);
        if (fgPid == currentPid) {
            obs.foregroundBelongsToInstance = true;
            if (obs.windowVisible && !obs.windowMinimized && foregroundHwnd == effectiveHwnd) {
                obs.foregroundVerified = true;
            }
        }
    }

    if (!obs.foregroundVerified) {
        if (!obs.windowVisible) obs.failureReason = QStringLiteral("hidden");
        else if (obs.windowMinimized) obs.failureReason = QStringLiteral("minimized");
        else obs.failureReason = QStringLiteral("not_foreground");
    }
    return obs;
}

} // namespace

TargetWindowObservation TargetDisplayController::observeWindow(QWidget *mainWindow)
{
    return observeWindowInternal(mainWindow, GetForegroundWindow(), nullptr);
}

void *TargetDisplayController::activeOverlayHwnd() const
{
    return m_promptFrame ? m_promptFrame->overlayHwnd() : nullptr;
}

TargetWindowObservation TargetDisplayController::runObservation(QWidget *mainWindow) const
{
#ifdef QKM_AUTOMATION_TESTING
    if (m_testObserver) return m_testObserver(mainWindow);
#endif
    return observeWindowInternal(mainWindow, GetForegroundWindow(),
                                 reinterpret_cast<HWND>(activeOverlayHwnd()));
}

void TargetDisplayController::pruneIfExpired()
{
    if (m_active && m_record.deadline.hasExpired()) {
        resetActiveRecord(true);
    }
}

void TargetDisplayController::onExpiryTimeout()
{
    if (!m_active || m_timerGeneration != m_record.displayGeneration) return;
    const qint64 remainingMs = m_record.deadline.remainingTime();
    if (remainingMs > 0) {
        m_expiryTimer.start(static_cast<int>(qMin<qint64>(remainingMs, (std::numeric_limits<int>::max)())));
        return;
    }
    resetActiveRecord(true);
}

void TargetDisplayController::resetActiveRecord(bool recordExpired)
{
    if (!m_active) return;
    const quint64 clearedGeneration = m_record.displayGeneration;
    if (recordExpired) {
        m_lastExpiredDisplayId = m_record.displayId;
        m_lastExpiredOwner = m_record.owner;
    }
    m_expiryTimer.stop();
    m_timerGeneration = 0;
    m_active = false;
    m_record = {};
    if (m_promptFrame) {
        m_promptFrame->clearIfGeneration(clearedGeneration);
    }
    emit displayCleared(clearedGeneration);
}

bool TargetDisplayController::startDisplay(const TargetDisplayOwner &owner,
                                           QWidget *mainWindow,
                                           const std::function<void()> &activateWindowFn,
                                           const QJsonObject &currentConfiguration,
                                           QJsonObject &payloadOut,
                                           QString &errorCodeOut,
                                           QString &messageOut)
{
    if (owner.isEmpty()) {
        errorCodeOut = QStringLiteral("invalid_context");
        messageOut = QStringLiteral("Target display requires an authenticated session owner.");
        return false;
    }
    pruneIfExpired();

    if (m_active && !m_record.owner.matches(owner)) {
        errorCodeOut = QStringLiteral("context_busy");
        messageOut = QStringLiteral("Another automation session currently holds the target confirmation display.");
        return false;
    }
    if (m_active) {
        resetActiveRecord(false);
    }

    if (activateWindowFn) activateWindowFn();

    const TargetWindowObservation obs = runObservation(mainWindow);
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();

    m_lastExpiredDisplayId.clear();
    m_lastExpiredOwner = {};

    ActiveRecord record;
    record.displayId = generateDisplayId();
    record.displayGeneration = ++m_nextGeneration;
    record.owner = owner;
    record.createdAtUtc = nowUtc;
    record.expiresAtUtc = nowUtc.addMSecs(m_ttlMs);
    record.deadline = QDeadlineTimer(m_ttlMs, Qt::PreciseTimer);
    record.foregroundVerified = obs.foregroundVerified;

    m_record = std::move(record);
    m_active = true;
    m_timerGeneration = m_record.displayGeneration;
    m_expiryTimer.start(m_ttlMs);

    QJsonObject promptFrameState = TargetPromptFrame::inactiveStateJson();
    if (mainWindow) {
        if (!m_promptFrame) {
            m_promptFrame = std::make_unique<TargetPromptFrame>();
        }
        m_promptFrame->startForTarget(mainWindow, obs.targetWidget.data(), obs.targetHwnd, m_record.displayGeneration);
        promptFrameState = m_promptFrame->stateJson();
    }

    emit displayStarted(obs.targetWidget.data(), m_record.displayGeneration);

    payloadOut = {
        {QStringLiteral("request_accepted"), true},
        {QStringLiteral("purpose"), QStringLiteral("confirm_binding")},
        {QStringLiteral("display_active"), true},
        {QStringLiteral("display_state"), QStringLiteral("active")},
        {QStringLiteral("display_id"), m_record.displayId},
        {QStringLiteral("display_generation"), double(m_record.displayGeneration)},
        {QStringLiteral("created_at_utc"), m_record.createdAtUtc.toString(Qt::ISODateWithMs)},
        {QStringLiteral("expires_at_utc"), m_record.expiresAtUtc.toString(Qt::ISODateWithMs)},
        {QStringLiteral("ttl_ms"), m_ttlMs},
        {QStringLiteral("window_visible"), obs.windowVisible},
        {QStringLiteral("window_minimized"), obs.windowMinimized},
        {QStringLiteral("foreground_verified"), obs.foregroundVerified},
        {QStringLiteral("display_foreground_verified"), m_record.foregroundVerified},
        {QStringLiteral("foreground_belongs_to_instance"), obs.foregroundBelongsToInstance},
        {QStringLiteral("target_role"), obs.targetRole},
        {QStringLiteral("failure_reason"), obs.failureReason.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                       : QJsonValue(obs.failureReason)},
        {QStringLiteral("prompt_frame"), promptFrameState},
        {QStringLiteral("observed_at_utc"), nowUtc.toString(Qt::ISODateWithMs)},
    };
    if (!currentConfiguration.isEmpty()) {
        payloadOut.insert(QStringLiteral("current_configuration"), currentConfiguration);
    }
    return true;
}

bool TargetDisplayController::showWindowWithoutPrompt(const TargetDisplayOwner &owner,
                                                      QWidget *mainWindow,
                                                      const std::function<void()> &activateWindowFn,
                                                      const QJsonObject &currentConfiguration,
                                                      QJsonObject &payloadOut,
                                                      QString &errorCodeOut,
                                                      QString &messageOut)
{
    if (owner.isEmpty()) {
        errorCodeOut = QStringLiteral("invalid_context");
        messageOut = QStringLiteral("Target display requires an authenticated session owner.");
        return false;
    }
    pruneIfExpired();

    if (m_active && !m_record.owner.matches(owner)) {
        errorCodeOut = QStringLiteral("context_busy");
        messageOut = QStringLiteral("Another automation session currently holds the target confirmation display.");
        return false;
    }
    if (m_active) {
        resetActiveRecord(false);
    }

    if (activateWindowFn) activateWindowFn();

    const TargetWindowObservation obs = runObservation(mainWindow);
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();

    payloadOut = {
        {QStringLiteral("request_accepted"), true},
        {QStringLiteral("purpose"), QStringLiteral("show_only")},
        {QStringLiteral("display_active"), false},
        {QStringLiteral("display_state"), QStringLiteral("shown_without_prompt")},
        {QStringLiteral("window_visible"), obs.windowVisible},
        {QStringLiteral("window_minimized"), obs.windowMinimized},
        {QStringLiteral("foreground_verified"), obs.foregroundVerified},
        {QStringLiteral("foreground_belongs_to_instance"), obs.foregroundBelongsToInstance},
        {QStringLiteral("target_role"), obs.targetRole},
        {QStringLiteral("failure_reason"), obs.failureReason.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                       : QJsonValue(obs.failureReason)},
        {QStringLiteral("prompt_frame"), TargetPromptFrame::inactiveStateJson()},
        {QStringLiteral("observed_at_utc"), nowUtc.toString(Qt::ISODateWithMs)},
    };
    if (!currentConfiguration.isEmpty()) {
        payloadOut.insert(QStringLiteral("current_configuration"), currentConfiguration);
    }
    return true;
}

bool TargetDisplayController::observeDisplay(const TargetDisplayOwner &owner,
                                             QWidget *mainWindow,
                                             const QString &optionalDisplayId,
                                             const QJsonObject &currentConfiguration,
                                             QJsonObject &payloadOut,
                                             QString &errorCodeOut,
                                             QString &messageOut)
{
    if (owner.isEmpty()) {
        errorCodeOut = QStringLiteral("invalid_context");
        messageOut = QStringLiteral("Target observation requires an authenticated session owner.");
        return false;
    }
    if (!optionalDisplayId.isEmpty() && !isValidTargetDisplayId(optionalDisplayId)) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("display_id must be a 32-character lowercase hex string.");
        return false;
    }

    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    pruneIfExpired();

    // Pure read-only observation: never activates the window or extends the active TTL.
    const TargetWindowObservation obs = runObservation(mainWindow);

    bool displayActive = false;
    QString displayState = QStringLiteral("inactive");
    QString reportedDisplayId;
    quint64 reportedGeneration = 0;
    bool displayForegroundVerified = false;
    QString expiresAtIso;

    if (m_active && m_record.owner.matches(owner)) {
        if (optionalDisplayId.isEmpty() || optionalDisplayId == m_record.displayId) {
            if (obs.foregroundVerified) {
                // Latch foreground proof for this display generation without extending expiresAtUtc.
                m_record.foregroundVerified = true;
            }
            displayActive = true;
            displayState = QStringLiteral("active");
            reportedDisplayId = m_record.displayId;
            reportedGeneration = m_record.displayGeneration;
            displayForegroundVerified = m_record.foregroundVerified;
            expiresAtIso = m_record.expiresAtUtc.toString(Qt::ISODateWithMs);
        } else {
            displayState = QStringLiteral("mismatch");
        }
    } else if (!m_active && !optionalDisplayId.isEmpty()
               && m_lastExpiredDisplayId == optionalDisplayId
               && m_lastExpiredOwner.matches(owner)) {
        displayState = QStringLiteral("expired");
    } else if (m_active && !m_record.owner.matches(owner)) {
        displayState = QStringLiteral("other_owner");
    }

    QJsonObject promptFrameState = TargetPromptFrame::inactiveStateJson();
    if (displayActive && m_promptFrame) {
        m_promptFrame->syncTarget(mainWindow, obs.targetWidget.data(), obs.targetHwnd);
        promptFrameState = m_promptFrame->stateJson();
    }

    payloadOut = {
        {QStringLiteral("display_active"), displayActive},
        {QStringLiteral("display_state"), displayState},
        {QStringLiteral("display_id"), reportedDisplayId.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                   : QJsonValue(reportedDisplayId)},
        {QStringLiteral("display_generation"), displayActive ? QJsonValue(double(reportedGeneration))
                                                             : QJsonValue(QJsonValue::Null)},
        {QStringLiteral("display_foreground_verified"), displayForegroundVerified},
        {QStringLiteral("expires_at_utc"), expiresAtIso.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                  : QJsonValue(expiresAtIso)},
        {QStringLiteral("window_visible"), obs.windowVisible},
        {QStringLiteral("window_minimized"), obs.windowMinimized},
        {QStringLiteral("foreground_verified"), obs.foregroundVerified},
        {QStringLiteral("foreground_belongs_to_instance"), obs.foregroundBelongsToInstance},
        {QStringLiteral("target_role"), obs.targetRole},
        {QStringLiteral("failure_reason"), obs.failureReason.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                       : QJsonValue(obs.failureReason)},
        {QStringLiteral("prompt_frame"), promptFrameState},
        {QStringLiteral("observed_at_utc"), nowUtc.toString(Qt::ISODateWithMs)},
    };
    if (!currentConfiguration.isEmpty()) {
        payloadOut.insert(QStringLiteral("current_configuration"), currentConfiguration);
    }
    return true;
}

bool TargetDisplayController::clearDisplay(const TargetDisplayOwner &owner,
                                           const QString &mode,
                                           const QString &optionalDisplayId,
                                           QJsonObject &payloadOut,
                                           QString &errorCodeOut,
                                           QString &messageOut)
{
    if (owner.isEmpty()) {
        errorCodeOut = QStringLiteral("invalid_context");
        messageOut = QStringLiteral("Target display clear requires an authenticated session owner.");
        return false;
    }

    pruneIfExpired();

    if (mode == QLatin1String("consume_confirm")) {
        if (!isValidTargetDisplayId(optionalDisplayId)) {
            errorCodeOut = QStringLiteral("invalid_arguments");
            messageOut = QStringLiteral("display_id must be a 32-character lowercase hex string.");
            return false;
        }
        if (!m_active) {
            if (m_lastExpiredDisplayId == optionalDisplayId && m_lastExpiredOwner.matches(owner)) {
                errorCodeOut = QStringLiteral("display_expired");
                messageOut = QStringLiteral("The target confirmation display expired after its 5-minute window.");
            } else {
                errorCodeOut = QStringLiteral("display_not_active");
                messageOut = QStringLiteral("No active target confirmation display exists for this session.");
            }
            return false;
        }
        if (!m_record.owner.matches(owner) || m_record.displayId != optionalDisplayId) {
            errorCodeOut = QStringLiteral("display_not_active");
            messageOut = QStringLiteral("The specified display_id is not active for this session.");
            return false;
        }
        if (!m_record.foregroundVerified) {
            errorCodeOut = QStringLiteral("foreground_not_verified");
            messageOut = QStringLiteral("Target window foreground has not been verified for this display generation. Bring this QKeyMapper window to the foreground and observe it before confirming.");
            return false;
        }

        const QString consumedId = m_record.displayId;
        const quint64 consumedGeneration = m_record.displayGeneration;
        resetActiveRecord(false);
        payloadOut = {
            {QStringLiteral("cleared"), true},
            {QStringLiteral("consumed"), true},
            {QStringLiteral("mode"), QStringLiteral("consume_confirm")},
            {QStringLiteral("display_id"), consumedId},
            {QStringLiteral("display_generation"), double(consumedGeneration)},
            {QStringLiteral("foreground_verified"), true},
        };
        return true;
    }

    if (mode == QLatin1String("cancel")) {
        if (m_active && m_record.owner.matches(owner)
            && (optionalDisplayId.isEmpty() || m_record.displayId == optionalDisplayId)) {
            const QString clearedId = m_record.displayId;
            const quint64 clearedGeneration = m_record.displayGeneration;
            resetActiveRecord(false);
            payloadOut = {
                {QStringLiteral("cleared"), true},
                {QStringLiteral("consumed"), false},
                {QStringLiteral("mode"), QStringLiteral("cancel")},
                {QStringLiteral("display_id"), clearedId},
                {QStringLiteral("display_generation"), double(clearedGeneration)},
            };
        } else {
            payloadOut = {
                {QStringLiteral("cleared"), false},
                {QStringLiteral("consumed"), false},
                {QStringLiteral("mode"), QStringLiteral("cancel")},
                {QStringLiteral("display_id"), optionalDisplayId.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                           : QJsonValue(optionalDisplayId)},
            };
        }
        return true;
    }

    errorCodeOut = QStringLiteral("invalid_arguments");
    messageOut = QStringLiteral("Unsupported clear mode.");
    return false;
}

void TargetDisplayController::clearForSessionClosed()
{
    m_lastExpiredDisplayId.clear();
    m_lastExpiredOwner = {};
    resetActiveRecord(false);
}

void TargetDisplayController::clearAll()
{
    clearForSessionClosed();
}

#ifdef QKM_AUTOMATION_TESTING
void TargetDisplayController::setWindowObserverForTest(WindowObserver observer)
{
    m_testObserver = std::move(observer);
}

void TargetDisplayController::setTtlMsForTest(int ttlMs)
{
    m_ttlMs = ttlMs > 0 ? ttlMs : DefaultTtlMs;
}

void *TargetDisplayController::promptFrameHwndForTest() const
{
    return activeOverlayHwnd();
}

TargetWindowObservation TargetDisplayController::observeWindowWithForegroundForTest(
    QWidget *mainWindow, void *foregroundHwnd, void *excludedOverlayHwnd)
{
    return observeWindowInternal(mainWindow,
                                 reinterpret_cast<HWND>(foregroundHwnd),
                                 reinterpret_cast<HWND>(excludedOverlayHwnd));
}
#endif

QJsonObject targetWindowShowCapability()
{
    return {
        {QStringLiteral("id"), QStringLiteral("target.window.show")},
        {QStringLiteral("method"), QStringLiteral("qkm_show_target_window")},
        {QStringLiteral("required_scopes"), int(Read | ShowWindows)},
        {QStringLiteral("read_only"), false},
        {QStringLiteral("arguments_schema"), QJsonObject{
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("purpose"), QJsonObject{
                    {QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("enum"), QJsonArray{
                        QStringLiteral("confirm_binding"),
                        QStringLiteral("show_only"),
                    }},
                }},
            }},
            {QStringLiteral("additionalProperties"), false},
        }},
        {QStringLiteral("limitations"), QJsonArray{
            QStringLiteral("requires_show_windows_scope"),
            QStringLiteral("single_active_display_per_instance"),
            QStringLiteral("absolute_5_minute_ttl"),
            QStringLiteral("show_only_requires_bound_target_and_skips_prompt_frame"),
            QStringLiteral("foreground_verified_uses_os_observation_only"),
            QStringLiteral("prompt_frame_not_foreground_proof"),
        }},
    };
}

QJsonObject targetWindowObserveCapability()
{
    return {
        {QStringLiteral("id"), QStringLiteral("target.window.observe")},
        {QStringLiteral("method"), QStringLiteral("qkm_observe_target_window")},
        {QStringLiteral("required_scopes"), int(Read | ShowWindows)},
        {QStringLiteral("read_only"), true},
        {QStringLiteral("arguments_schema"), QJsonObject{
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("additionalProperties"), false},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("display_id"), QJsonObject{
                    {QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("pattern"), QStringLiteral("^[0-9a-f]{32}$")},
                }},
            }},
        }},
        {QStringLiteral("limitations"), QJsonArray{
            QStringLiteral("requires_show_windows_scope"),
            QStringLiteral("read_only_no_activation_no_ttl_extension"),
            QStringLiteral("no_foreign_application_window_information"),
        }},
    };
}

} // namespace QkmAutomation
