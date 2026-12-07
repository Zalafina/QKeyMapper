#include "qkm_target_prompt_frame.h"
#include "qkm_target_display.h"

#include <windows.h>
#include <dwmapi.h>

#include <QEvent>
#include <QGuiApplication>
#include <QList>
#include <QPainter>
#include <QPen>
#include <QScopeGuard>
#include <QScreen>
#include <QtMath>
#include <algorithm>

namespace QkmAutomation {
namespace {

QList<TargetPromptFrame *> &activePromptFrames()
{
    static QList<TargetPromptFrame *> frames;
    return frames;
}

bool queryVisibleOuterRect(HWND targetHwnd, RECT &rectOut, bool &maximizedOut)
{
    maximizedOut = false;
    if (!targetHwnd || !IsWindow(targetHwnd)) return false;

    maximizedOut = (IsZoomed(targetHwnd) != FALSE);

    // Prefer DWM extended frame bounds so the yellow border hugs the visible outer frame
    // including the native title bar without wrapping the invisible Win10/11 DWM drop shadow.
    RECT raw{};
    const HRESULT hr = DwmGetWindowAttribute(targetHwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &raw, sizeof(raw));
    if (FAILED(hr) || raw.right <= raw.left || raw.bottom <= raw.top) {
        if (!GetWindowRect(targetHwnd, &raw) || raw.right <= raw.left || raw.bottom <= raw.top) {
            return false;
        }
    }

    QRect workRect;
    if (maximizedOut) {
        HMONITOR monitor = MonitorFromWindow(targetHwnd, MONITOR_DEFAULTTONEAREST);
        if (monitor) {
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (GetMonitorInfoW(monitor, &info)) {
                workRect = QRect(info.rcWork.left, info.rcWork.top,
                                 info.rcWork.right - info.rcWork.left,
                                 info.rcWork.bottom - info.rcWork.top);
            }
        }
    }

    const QRect rawRect(raw.left, raw.top, raw.right - raw.left, raw.bottom - raw.top);
    const QRect finalRect = TargetPromptFrame::clampOuterRectForState(rawRect, maximizedOut, workRect);
    if (!finalRect.isValid() || finalRect.isEmpty()) {
        return false;
    }

    rectOut.left = finalRect.left();
    rectOut.top = finalRect.top();
    rectOut.right = finalRect.left() + finalRect.width();
    rectOut.bottom = finalRect.top() + finalRect.height();
    return rectOut.right > rectOut.left && rectOut.bottom > rectOut.top;
}

void applyOverlayZOrder(HWND overlay, HWND target)
{
    if (!overlay || !IsWindow(overlay) || !target || !IsWindow(target)) return;

    const bool targetTopmost = ((GetWindowLongPtrW(target, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
    bool overlayTopmost = ((GetWindowLongPtrW(overlay, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
    constexpr UINT zFlags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER;

    // Inspect the nearest sibling immediately above target, skipping overlay itself.
    HWND prevSibling = GetWindow(target, GW_HWNDPREV);
    while (prevSibling == overlay) {
        prevSibling = GetWindow(prevSibling, GW_HWNDPREV);
    }

    if (!targetTopmost) {
        if (overlayTopmost) {
            // Demote explicitly via HWND_NOTOPMOST; SetWindowLongPtrW cannot switch Z-order bands.
            SetWindowPos(overlay, HWND_NOTOPMOST, 0, 0, 0, 0, zFlags);
        }
        const bool prevIsNormal = prevSibling && IsWindow(prevSibling)
            && ((GetWindowLongPtrW(prevSibling, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0);
        if (prevIsNormal) {
            if (GetWindow(target, GW_HWNDPREV) != overlay) {
                SetWindowPos(overlay, prevSibling, 0, 0, 0, 0, zFlags);
            }
        } else {
            // Target sits at the top of the normal (non-topmost) band (no predecessor or predecessor is TOPMOST).
            // Never pass a TOPMOST HWND as hWndInsertAfter, or Windows promotes overlay into the TOPMOST band.
            if (GetWindow(target, GW_HWNDPREV) != overlay) {
                SetWindowPos(overlay, HWND_TOP, 0, 0, 0, 0, zFlags);
            }
        }
        if ((GetWindowLongPtrW(overlay, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0) {
            SetWindowPos(overlay, HWND_NOTOPMOST, 0, 0, 0, 0, zFlags);
        }
    } else {
        if (!overlayTopmost) {
            // Promote explicitly via HWND_TOPMOST before inserting behind any higher topmost sibling.
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, zFlags);
        }
        const bool prevIsTopmost = prevSibling && IsWindow(prevSibling)
            && ((GetWindowLongPtrW(prevSibling, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
        if (prevIsTopmost) {
            if (GetWindow(target, GW_HWNDPREV) != overlay) {
                SetWindowPos(overlay, prevSibling, 0, 0, 0, 0, zFlags);
            }
        } else if (GetWindow(target, GW_HWNDPREV) != overlay) {
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, zFlags);
        }
    }
}

QRect physicalRectToQtLogical(HWND targetHwnd, const RECT &physRect, QWidget *fallbackWidget)
{
    HMONITOR monitor = MonitorFromWindow(targetHwnd, MONITOR_DEFAULTTONEAREST);
    QScreen *matchedScreen = nullptr;
    RECT monitorPhys{};
    bool hasMonitorRect = false;

    if (monitor) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(monitor, &mi)) {
            monitorPhys = mi.rcMonitor;
            hasMonitorRect = true;
            const QString deviceName = QString::fromWCharArray(mi.szDevice);
            const auto screens = QGuiApplication::screens();
            for (QScreen *scr : screens) {
                if (scr && scr->name().compare(deviceName, Qt::CaseInsensitive) == 0) {
                    matchedScreen = scr;
                    break;
                }
            }
        }
    }

    if (!matchedScreen && fallbackWidget) {
        matchedScreen = fallbackWidget->screen();
    }
    if (!matchedScreen) {
        matchedScreen = QGuiApplication::primaryScreen();
    }

    qreal dpr = matchedScreen ? matchedScreen->devicePixelRatio() : 1.0;
    if (dpr <= 0.0) {
        const UINT dpi = GetDpiForWindow(targetHwnd);
        dpr = dpi > 0 ? static_cast<qreal>(dpi) / 96.0 : 1.0;
    }

    if (matchedScreen && hasMonitorRect) {
        const QRect scrGeom = matchedScreen->geometry();
        const int x = scrGeom.x() + qRound((physRect.left - monitorPhys.left) / dpr);
        const int y = scrGeom.y() + qRound((physRect.top - monitorPhys.top) / dpr);
        const int w = (std::max)(1, qRound((physRect.right - physRect.left) / dpr));
        const int h = (std::max)(1, qRound((physRect.bottom - physRect.top) / dpr));
        return QRect(x, y, w, h);
    }

    const int x = qRound(physRect.left / dpr);
    const int y = qRound(physRect.top / dpr);
    const int w = (std::max)(1, qRound((physRect.right - physRect.left) / dpr));
    const int h = (std::max)(1, qRound((physRect.bottom - physRect.top) / dpr));
    return QRect(x, y, w, h);
}

} // namespace

TargetPromptFrame::TargetPromptFrame(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput)
{
    setObjectName(QStringLiteral("mcpTargetPromptFrame"));
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_DeleteOnClose, false);
    setFocusPolicy(Qt::NoFocus);

    m_blinkTimer.setInterval(BlinkIntervalMs);
    connect(&m_blinkTimer, &QTimer::timeout, this, &TargetPromptFrame::onBlinkTimeout);
}

TargetPromptFrame::~TargetPromptFrame()
{
    clear();
}

void *TargetPromptFrame::overlayHwnd() const
{
    return reinterpret_cast<void *>(internalWinId());
}

QRect TargetPromptFrame::clampOuterRectForState(const QRect &rawPhysRect,
                                                bool maximized,
                                                const QRect &monitorWorkRect)
{
    if (!rawPhysRect.isValid() || rawPhysRect.isEmpty()) {
        return {};
    }
    // Only clamp maximized windows to their monitor work area so invisible Win10/11
    // maximized border overhang is trimmed. Normal windows keep their full physical
    // outer bounds so cross-monitor spanning never paints a false seam across the window.
    if (maximized && monitorWorkRect.isValid() && !monitorWorkRect.isEmpty()) {
        const QRect clamped = rawPhysRect.intersected(monitorWorkRect);
        if (clamped.isValid() && !clamped.isEmpty()) {
            return clamped;
        }
    }
    return rawPhysRect;
}

QJsonObject TargetPromptFrame::inactiveStateJson()
{
    return {
        {QStringLiteral("supported"), true},
        {QStringLiteral("active"), false},
        {QStringLiteral("visible"), false},
        {QStringLiteral("phase"), QStringLiteral("inactive")},
        {QStringLiteral("color"), QString::fromLatin1(BorderColorHex)},
        {QStringLiteral("border_width_logical_px"), BorderWidthLogicalPx},
        {QStringLiteral("blink_interval_ms"), BlinkIntervalMs},
        {QStringLiteral("display_generation"), QJsonValue(QJsonValue::Null)},
        {QStringLiteral("reason"), QJsonValue(QJsonValue::Null)},
    };
}

QJsonObject TargetPromptFrame::stateJson() const
{
    if (!m_active) {
        return inactiveStateJson();
    }
    const bool vis = isFrameVisible();
    const QString phase = !vis ? QStringLiteral("hidden_target")
                               : (m_lit ? QStringLiteral("lit") : QStringLiteral("dim"));
    return {
        {QStringLiteral("supported"), true},
        {QStringLiteral("active"), true},
        {QStringLiteral("visible"), vis},
        {QStringLiteral("phase"), phase},
        {QStringLiteral("color"), QString::fromLatin1(BorderColorHex)},
        {QStringLiteral("border_width_logical_px"), BorderWidthLogicalPx},
        {QStringLiteral("blink_interval_ms"), BlinkIntervalMs},
        {QStringLiteral("display_generation"), double(m_generation)},
        {QStringLiteral("reason"), m_reason.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                      : QJsonValue(m_reason)},
    };
}

bool TargetPromptFrame::startForTarget(QWidget *mainWindow, QWidget *targetWidget, void *targetHwnd, quint64 generation)
{
    clear();
    if (generation == 0 || (!mainWindow && !targetWidget && !targetHwnd)) {
        return false;
    }

    m_active = true;
    m_generation = generation;
    m_lit = true;
    m_reason.clear();
    m_syncScheduled = false;

    QWidget *initialTarget = targetWidget ? targetWidget : mainWindow;
    void *initialHwnd = targetHwnd;
    if (!initialHwnd && initialTarget) {
        initialHwnd = reinterpret_cast<void *>(initialTarget->internalWinId());
    }
    rebindTarget(mainWindow, initialTarget, initialHwnd);
    syncGeometryAndVisibility(true);
    m_blinkTimer.start();
    return m_frameVisible;
}

void TargetPromptFrame::syncTarget(QWidget *mainWindow, QWidget *targetWidget, void *targetHwnd)
{
    if (!m_active) return;

    QWidget *nextTarget = targetWidget ? targetWidget : mainWindow;
    void *nextHwnd = targetHwnd;
    if (!nextHwnd && nextTarget) {
        nextHwnd = reinterpret_cast<void *>(nextTarget->internalWinId());
    }

    rebindTarget(mainWindow, nextTarget, nextHwnd);
    syncGeometryAndVisibility(true);
}

void TargetPromptFrame::clearIfGeneration(quint64 generation)
{
    if (!m_active || generation == 0 || m_generation != generation) return;
    clear();
}

void TargetPromptFrame::detachOverlayOwner()
{
    if (const HWND overlay = reinterpret_cast<HWND>(internalWinId())) {
        if (IsWindow(overlay) && GetWindowLongPtrW(overlay, GWLP_HWNDPARENT) != 0) {
            SetWindowLongPtrW(overlay, GWLP_HWNDPARENT, 0);
        }
    }
}

void TargetPromptFrame::rebindTarget(QWidget *nextMain, QWidget *nextTarget, void *nextHwnd)
{
    const bool sameMain = (m_mainWindow == nextMain);
    const bool sameTarget = (m_targetWidget == nextTarget);
    const bool sameHwnd = (m_targetHwnd == nextHwnd);
    if (sameMain && sameTarget && sameHwnd && m_winEventHook != nullptr) {
        return;
    }

    if (!sameHwnd) {
        detachOverlayOwner();
    }

    // Remove old per-widget filters/signals while keeping the process/thread WinEvent hook live.
    if (m_mainDestroyedConn) {
        disconnect(m_mainDestroyedConn);
    }
    if (m_targetDestroyedConn) {
        disconnect(m_targetDestroyedConn);
    }
    if (m_targetWidget) {
        m_targetWidget->removeEventFilter(this);
    }
    if (m_mainWindow) {
        m_mainWindow->removeEventFilter(this);
    }

    m_mainWindow = nextMain;
    m_targetWidget = nextTarget;
    m_targetHwnd = nextHwnd;

    installTrackingHooks();
}

void TargetPromptFrame::scheduleSync()
{
    if (!m_active || m_syncScheduled) return;
    m_syncScheduled = true;
    const quint64 expectedGen = m_generation;
    QTimer::singleShot(0, this, [this, expectedGen]() {
        m_syncScheduled = false;
        if (!m_active || m_generation != expectedGen) return;
        syncGeometryAndVisibility(true);
    });
}

void TargetPromptFrame::clear()
{
    m_blinkTimer.stop();
    m_syncScheduled = false;
    uninstallTrackingHooks();
    detachOverlayOwner();

    hide();
    m_active = false;
    m_frameVisible = false;
    m_lit = false;
    m_generation = 0;
    m_reason.clear();
    m_mainWindow.clear();
    m_targetWidget.clear();
    m_targetHwnd = nullptr;
}

void TargetPromptFrame::installTrackingHooks()
{
    if (m_mainWindow) {
        m_mainWindow->installEventFilter(this);
        m_mainDestroyedConn = connect(m_mainWindow, &QObject::destroyed, this, [this]() {
            clear();
        });
    }
    if (m_targetWidget && m_targetWidget != m_mainWindow) {
        m_targetWidget->installEventFilter(this);
        m_targetDestroyedConn = connect(m_targetWidget, &QObject::destroyed, this, [this]() {
            if (!m_active) return;
            detachOverlayOwner();
            m_targetWidget.clear();
            m_targetHwnd = nullptr;
            scheduleSync();
        });
    }

    if (!activePromptFrames().contains(this)) {
        activePromptFrames().append(this);
    }

    if (!m_winEventHook) {
        // Process- and GUI-thread-local hook tracks native moves, resizes, hides,
        // destroy notifications, enable-state transitions, and newly opened owned modals.
        m_winEventHook = reinterpret_cast<void *>(SetWinEventHook(
            EVENT_OBJECT_CREATE,
            EVENT_OBJECT_LOCATIONCHANGE,
            nullptr,
            reinterpret_cast<WINEVENTPROC>(&TargetPromptFrame::winEventThunk),
            GetCurrentProcessId(),
            GetCurrentThreadId(),
            WINEVENT_OUTOFCONTEXT));
    }
}

void TargetPromptFrame::uninstallTrackingHooks()
{
    if (m_winEventHook) {
        UnhookWinEvent(reinterpret_cast<HWINEVENTHOOK>(m_winEventHook));
        m_winEventHook = nullptr;
    }
    activePromptFrames().removeAll(this);
    if (m_mainDestroyedConn) {
        disconnect(m_mainDestroyedConn);
    }
    if (m_targetDestroyedConn) {
        disconnect(m_targetDestroyedConn);
    }
    if (m_targetWidget) {
        m_targetWidget->removeEventFilter(this);
    }
    if (m_mainWindow) {
        m_mainWindow->removeEventFilter(this);
    }
}

void TargetPromptFrame::applyNativeOverlayStyles(void *targetHwndPtr)
{
    const HWND overlay = reinterpret_cast<HWND>(winId());
    if (!overlay || !IsWindow(overlay)) return;

    const HWND target = reinterpret_cast<HWND>(targetHwndPtr);

    // Keep WS_EX_TOPMOST untouched here; Z-order band transitions must go through SetWindowPos.
    const LONG_PTR currentEx = GetWindowLongPtrW(overlay, GWL_EXSTYLE);
    const LONG_PTR desiredEx = (currentEx | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)
        & ~WS_EX_APPWINDOW;
    if (desiredEx != currentEx) {
        SetWindowLongPtrW(overlay, GWL_EXSTYLE, desiredEx);
    }

    // Bind Win32 owner relationship so overlay follows target without promoting to global topmost.
    if (target && IsWindow(target)) {
        const LONG_PTR currentOwner = GetWindowLongPtrW(overlay, GWLP_HWNDPARENT);
        const LONG_PTR desiredOwner = reinterpret_cast<LONG_PTR>(target);
        if (currentOwner != desiredOwner) {
            SetWindowLongPtrW(overlay, GWLP_HWNDPARENT, desiredOwner);
        }
        applyOverlayZOrder(overlay, target);
    }
}

void TargetPromptFrame::syncGeometryAndVisibility(bool allowRepaint)
{
    if (!m_active || m_syncing) return;
    m_syncing = true;
    const auto resetSyncing = qScopeGuard([this]() { m_syncing = false; });

    // Re-resolve the authoritative effective target (main window vs active owned modal)
    // and transition strictly through rebindTarget() so old event filters and Win32 owners are cleaned up.
    if (m_mainWindow) {
        const HWND probeMain = reinterpret_cast<HWND>(m_mainWindow->internalWinId());
        if (probeMain && IsWindow(probeMain)) {
            QWidget *resolvedWidget = nullptr;
            void *resolvedHwnd = nullptr;
            resolveEffectiveTargetWindow(m_mainWindow.data(), overlayHwnd(), resolvedWidget, resolvedHwnd);
            if (resolvedWidget != m_targetWidget || resolvedHwnd != m_targetHwnd) {
                rebindTarget(m_mainWindow.data(), resolvedWidget, resolvedHwnd);
            }
        }
    }

    HWND target = reinterpret_cast<HWND>(m_targetHwnd);
    if ((!target || !IsWindow(target)) && m_targetWidget) {
        target = reinterpret_cast<HWND>(m_targetWidget->internalWinId());
        if (reinterpret_cast<void *>(target) != m_targetHwnd) {
            rebindTarget(m_mainWindow.data(), m_targetWidget.data(), reinterpret_cast<void *>(target));
        }
    }

    const HWND mainHwnd = m_mainWindow ? reinterpret_cast<HWND>(m_mainWindow->internalWinId()) : nullptr;

    if (!target || !IsWindow(target)) {
        detachOverlayOwner();
        m_frameVisible = false;
        m_reason = QStringLiteral("target_hidden");
        if (isVisible()) hide();
        return;
    }

    if (IsIconic(target) != FALSE || (mainHwnd && IsWindow(mainHwnd) && IsIconic(mainHwnd) != FALSE)) {
        m_frameVisible = false;
        m_reason = QStringLiteral("target_minimized");
        if (isVisible()) hide();
        return;
    }

    if (IsWindowVisible(target) == FALSE) {
        detachOverlayOwner();
        m_frameVisible = false;
        m_reason = QStringLiteral("target_hidden");
        if (isVisible()) hide();
        return;
    }

    // If an owned native target was externally destroyed via DestroyWindow() and Windows tore down
    // our native HWND, recreate Qt's native handle cleanly without altering the active display generation.
    if (const HWND existingOverlay = reinterpret_cast<HWND>(internalWinId())) {
        if (!IsWindow(existingOverlay)) {
            destroy(false, false);
        }
    }

    RECT physRect{};
    bool maximized = false;
    if (!queryVisibleOuterRect(target, physRect, maximized)) {
        m_frameVisible = false;
        m_reason = QStringLiteral("empty_bounds");
        if (isVisible()) hide();
        return;
    }

    const QRect logicalRect = physicalRectToQtLogical(target, physRect, m_targetWidget.data());
    if (!logicalRect.isValid() || logicalRect.isEmpty()) {
        m_frameVisible = false;
        m_reason = QStringLiteral("empty_bounds");
        if (isVisible()) hide();
        return;
    }

    if (geometry() != logicalRect) {
        setGeometry(logicalRect);
    }

    if (!isVisible()) {
        setAttribute(Qt::WA_ShowWithoutActivating, true);
        show();
    }

    applyNativeOverlayStyles(reinterpret_cast<void *>(target));

    const HWND overlay = reinterpret_cast<HWND>(internalWinId());
    if (!overlay || !IsWindow(overlay) || IsWindowVisible(overlay) == FALSE) {
        m_frameVisible = false;
        m_reason = QStringLiteral("frame_creation_failed");
        return;
    }

    m_frameVisible = true;
    m_reason.clear();
    if (allowRepaint) {
        update();
    }
}

void TargetPromptFrame::onBlinkTimeout()
{
    if (!m_active) return;
    // Blink only toggles repaint state and keeps geometry/visibility truthful; never activates or raises focus.
    m_lit = !m_lit;
    syncGeometryAndVisibility(true);
}

void TargetPromptFrame::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), Qt::transparent);

    if (!m_active || !m_frameVisible || !m_lit) {
        return;
    }

    painter.setRenderHint(QPainter::Antialiasing, false);
    const QColor borderColor(QString::fromLatin1(BorderColorHex));
    QPen pen(borderColor, BorderWidthLogicalPx, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    // Draw the BorderWidthLogicalPx border inset inside the overlay rect so it stays crisp and unclipped.
    const qreal inset = BorderWidthLogicalPx / 2.0;
    const QRectF drawRect = QRectF(rect()).adjusted(inset, inset, -inset, -inset);
    if (drawRect.width() > 0.0 && drawRect.height() > 0.0) {
        painter.drawRect(drawRect);
    }
}

bool TargetPromptFrame::eventFilter(QObject *watched, QEvent *event)
{
    if (!m_active || !event) return false;
    if (watched != m_targetWidget && watched != m_mainWindow) return false;

    switch (event->type()) {
    case QEvent::DeferredDelete:
        detachOverlayOwner();
        if (watched == m_mainWindow) {
            clear();
        } else {
            scheduleSync();
        }
        break;
    case QEvent::Close:
        // Detach Win32 owner before DestroyWindow() can cascade into our overlay HWND;
        // defer re-sync so an accepted close does not re-attach the closing window first.
        if (watched == m_targetWidget) {
            detachOverlayOwner();
        }
        scheduleSync();
        break;
    case QEvent::Hide:
        if (watched == m_targetWidget) {
            detachOverlayOwner();
            m_frameVisible = false;
            m_reason = QStringLiteral("target_hidden");
            if (isVisible()) hide();
            scheduleSync();
        } else {
            syncGeometryAndVisibility(true);
        }
        break;
    case QEvent::WindowBlocked:
    case QEvent::WindowUnblocked:
    case QEvent::EnabledChange:
        syncGeometryAndVisibility(true);
        scheduleSync();
        break;
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::WindowStateChange:
        syncGeometryAndVisibility(true);
        break;
    default:
        break;
    }
    return false;
}

bool TargetPromptFrame::nativeEvent(const QByteArray &eventType, void *message,
                                    QKeyMapperQtCompat::NativeEventResult *result)
{
    if (eventType == "windows_generic_MSG" && message && result) {
        const auto *msg = static_cast<const MSG *>(message);
        if (msg->message == WM_MOUSEACTIVATE) {
            *result = MA_NOACTIVATE;
            return true;
        }
        if (msg->message == WM_NCHITTEST) {
            *result = HTTRANSPARENT;
            return true;
        }
        if (msg->message == WM_DESTROY && m_active) {
            // If an owned native modal was destroyed externally, recover the overlay on the next tick.
            m_frameVisible = false;
            m_reason = QStringLiteral("target_hidden");
            scheduleSync();
        }
    }
    return QWidget::nativeEvent(eventType, message, result);
}

void TargetPromptFrame::handleWinEvent(unsigned long eventType, void *hwnd)
{
    if (!m_active || !hwnd || hwnd == overlayHwnd()) return;
    void *mainHwnd = m_mainWindow ? reinterpret_cast<void *>(m_mainWindow->internalWinId()) : nullptr;
    const bool isTracked = (hwnd == m_targetHwnd || (mainHwnd && hwnd == mainHwnd));

    if (eventType == EVENT_OBJECT_DESTROY) {
        if (!isTracked) return;
        detachOverlayOwner();
        if (hwnd == m_targetHwnd && hwnd != mainHwnd) {
            rebindTarget(m_mainWindow.data(), m_mainWindow.data(), mainHwnd);
        }
        scheduleSync();
        return;
    }

    if (eventType == EVENT_OBJECT_LOCATIONCHANGE) {
        if (isTracked) {
            syncGeometryAndVisibility(true);
        }
        return;
    }

    if (eventType == EVENT_OBJECT_SHOW || eventType == EVENT_OBJECT_HIDE
        || eventType == EVENT_OBJECT_REORDER || eventType == EVENT_OBJECT_STATECHANGE) {
        if (isTracked || (mainHwnd && isWindowOwnedByMainWindow(hwnd, mainHwnd))) {
            syncGeometryAndVisibility(true);
        }
    }
}

void __stdcall TargetPromptFrame::winEventThunk(void *hook, unsigned long eventType, void *hwnd,
                                                long idObject, long idChild,
                                                unsigned long eventThread, unsigned long eventTime)
{
    Q_UNUSED(hook);
    Q_UNUSED(eventThread);
    Q_UNUSED(eventTime);
    if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || !hwnd) return;
    const auto snapshot = activePromptFrames();
    for (TargetPromptFrame *frame : snapshot) {
        if (frame) frame->handleWinEvent(eventType, hwnd);
    }
}

} // namespace QkmAutomation
