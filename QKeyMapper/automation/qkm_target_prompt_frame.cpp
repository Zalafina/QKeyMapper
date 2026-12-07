#include "qkm_target_prompt_frame.h"

#include <windows.h>
#include <dwmapi.h>

#include <QEvent>
#include <QGuiApplication>
#include <QList>
#include <QPainter>
#include <QPen>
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

    HMONITOR monitor = MonitorFromWindow(targetHwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor) {
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(monitor, &info)) {
            const RECT &clamp = maximizedOut ? info.rcWork : info.rcMonitor;
            RECT clamped{};
            clamped.left = (std::max)(raw.left, clamp.left);
            clamped.top = (std::max)(raw.top, clamp.top);
            clamped.right = (std::min)(raw.right, clamp.right);
            clamped.bottom = (std::min)(raw.bottom, clamp.bottom);
            if (clamped.right > clamped.left && clamped.bottom > clamped.top) {
                rectOut = clamped;
                return true;
            }
        }
    }

    rectOut = raw;
    return rectOut.right > rectOut.left && rectOut.bottom > rectOut.top;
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
    m_mainWindow = mainWindow;
    m_targetWidget = targetWidget ? targetWidget : mainWindow;
    m_targetHwnd = targetHwnd;
    if (!m_targetHwnd && m_targetWidget) {
        m_targetHwnd = reinterpret_cast<void *>(m_targetWidget->internalWinId());
    }

    installTrackingHooks();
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

    if (m_mainWindow != mainWindow || m_targetWidget != nextTarget || m_targetHwnd != nextHwnd) {
        uninstallTrackingHooks();
        m_mainWindow = mainWindow;
        m_targetWidget = nextTarget;
        m_targetHwnd = nextHwnd;
        installTrackingHooks();
    }

    syncGeometryAndVisibility(true);
}

void TargetPromptFrame::clearIfGeneration(quint64 generation)
{
    if (!m_active || generation == 0 || m_generation != generation) return;
    clear();
}

void TargetPromptFrame::clear()
{
    m_blinkTimer.stop();
    uninstallTrackingHooks();

    if (const HWND overlay = reinterpret_cast<HWND>(internalWinId())) {
        if (IsWindow(overlay)) {
            SetWindowLongPtrW(overlay, GWLP_HWNDPARENT, 0);
        }
    }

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
    if (m_targetWidget) {
        m_targetWidget->installEventFilter(this);
    }
    if (m_mainWindow && m_mainWindow != m_targetWidget) {
        m_mainWindow->installEventFilter(this);
    }

    if (!activePromptFrames().contains(this)) {
        activePromptFrames().append(this);
    }

    if (!m_winEventHook) {
        // Process- and GUI-thread-local hook keeps native moves, resizes, hides, and modal transitions in sync.
        m_winEventHook = reinterpret_cast<void *>(SetWinEventHook(
            EVENT_OBJECT_SHOW,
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
    const bool targetTopmost = target && IsWindow(target)
        && ((GetWindowLongPtrW(target, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);

    const LONG_PTR currentEx = GetWindowLongPtrW(overlay, GWL_EXSTYLE);
    LONG_PTR desiredEx = (currentEx | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)
        & ~WS_EX_APPWINDOW;
    if (targetTopmost) {
        desiredEx |= WS_EX_TOPMOST;
    } else {
        desiredEx &= ~WS_EX_TOPMOST;
    }

    if (desiredEx != currentEx) {
        SetWindowLongPtrW(overlay, GWL_EXSTYLE, desiredEx);
    }

    // Bind Win32 owner relationship to follow the target window's Z-order without global topmost.
    if (target && IsWindow(target)) {
        const LONG_PTR currentOwner = GetWindowLongPtrW(overlay, GWLP_HWNDPARENT);
        const LONG_PTR desiredOwner = reinterpret_cast<LONG_PTR>(target);
        if (currentOwner != desiredOwner) {
            SetWindowLongPtrW(overlay, GWLP_HWNDPARENT, desiredOwner);
        }

        // Place immediately above targetHwnd without jumping over foreign windows occluding it.
        const HWND aboveTarget = GetWindow(target, GW_HWNDPREV);
        if (aboveTarget != overlay) {
            HWND insertAfter = aboveTarget ? aboveTarget : (targetTopmost ? HWND_TOPMOST : HWND_TOP);
            SetWindowPos(overlay, insertAfter, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        }
    }
}

void TargetPromptFrame::syncGeometryAndVisibility(bool allowRepaint)
{
    if (!m_active) return;

    HWND target = reinterpret_cast<HWND>(m_targetHwnd);
    if ((!target || !IsWindow(target)) && m_targetWidget) {
        target = reinterpret_cast<HWND>(m_targetWidget->internalWinId());
        m_targetHwnd = reinterpret_cast<void *>(target);
    }

    const HWND mainHwnd = m_mainWindow ? reinterpret_cast<HWND>(m_mainWindow->internalWinId()) : nullptr;
    // If an owned modal target closed or hid while the main window is still visible and enabled,
    // automatically fall back to framing the main window under the same display generation.
    if (mainHwnd && IsWindow(mainHwnd) && target != mainHwnd
        && (!target || !IsWindow(target) || IsWindowVisible(target) == FALSE)
        && IsWindowVisible(mainHwnd) != FALSE && IsWindowEnabled(mainHwnd) != FALSE) {
        m_targetWidget = m_mainWindow;
        m_targetHwnd = reinterpret_cast<void *>(mainHwnd);
        target = mainHwnd;
    }

    if (!target || !IsWindow(target)) {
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
        m_frameVisible = false;
        m_reason = QStringLiteral("target_hidden");
        if (isVisible()) hide();
        return;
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
    switch (event->type()) {
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::WindowStateChange:
    case QEvent::DeferredDelete:
        if (watched == m_targetWidget || watched == m_mainWindow) {
            if (event->type() == QEvent::DeferredDelete && watched == m_mainWindow) {
                clear();
                return false;
            }
            syncGeometryAndVisibility(true);
        }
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
    }
    return QWidget::nativeEvent(eventType, message, result);
}

void TargetPromptFrame::handleWinEvent(unsigned long eventType, void *hwnd)
{
    if (!m_active || !hwnd) return;
    const HWND mainHwnd = m_mainWindow ? reinterpret_cast<HWND>(m_mainWindow->internalWinId()) : nullptr;
    if (hwnd != m_targetHwnd && hwnd != reinterpret_cast<void *>(mainHwnd)) return;

    if (eventType == EVENT_OBJECT_HIDE || eventType == EVENT_OBJECT_SHOW
        || eventType == EVENT_OBJECT_LOCATIONCHANGE || eventType == EVENT_OBJECT_REORDER) {
        syncGeometryAndVisibility(true);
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
