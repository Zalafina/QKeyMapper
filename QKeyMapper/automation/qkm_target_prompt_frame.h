#ifndef QKEYMAPPER_AUTOMATION_TARGET_PROMPT_FRAME_H
#define QKEYMAPPER_AUTOMATION_TARGET_PROMPT_FRAME_H

#include "../qkeymapper_qt_compat.h"

#include <QColor>
#include <QJsonObject>
#include <QPointer>
#include <QTimer>
#include <QWidget>

namespace QkmAutomation {

class TargetPromptFrame final : public QWidget {
    Q_OBJECT
public:
    static constexpr int BorderWidthLogicalPx = 4;
    static constexpr int BlinkIntervalMs = 500;
    static constexpr const char *BorderColorHex = "#FFD400";

    explicit TargetPromptFrame(QWidget *parent = nullptr);
    ~TargetPromptFrame() override;

    bool startForTarget(QWidget *mainWindow, QWidget *targetWidget, void *targetHwnd, quint64 generation);
    void syncTarget(QWidget *mainWindow, QWidget *targetWidget, void *targetHwnd);
    void clearIfGeneration(quint64 generation);
    void clear();

    bool isActive() const { return m_active; }
    bool isFrameVisible() const { return m_active && m_frameVisible && isVisible(); }
    bool isLit() const { return m_lit; }
    quint64 activeGeneration() const { return m_active ? m_generation : 0; }
    void *overlayHwnd() const;
    void *trackedTargetHwnd() const { return m_targetHwnd; }
    QJsonObject stateJson() const;

    static QJsonObject inactiveStateJson();
    static QRect clampOuterRectForState(const QRect &rawPhysRect,
                                        bool maximized,
                                        const QRect &monitorWorkRect);

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    bool nativeEvent(const QByteArray &eventType, void *message,
                     QKeyMapperQtCompat::NativeEventResult *result) override;

private:
    void installTrackingHooks();
    void uninstallTrackingHooks();
    void detachOverlayOwner();
    void rebindTarget(QWidget *nextMain, QWidget *nextTarget, void *nextHwnd);
    void scheduleSync();
    void applyNativeOverlayStyles(void *targetHwnd);
    void syncGeometryAndVisibility(bool allowRepaint);
    void onBlinkTimeout();
    void handleWinEvent(unsigned long eventType, void *hwnd);

    static void __stdcall winEventThunk(void *hook, unsigned long eventType, void *hwnd,
                                        long idObject, long idChild,
                                        unsigned long eventThread, unsigned long eventTime);

    bool m_active = false;
    bool m_frameVisible = false;
    bool m_lit = true;
    bool m_syncing = false;
    bool m_syncScheduled = false;
    quint64 m_generation = 0;
    QString m_reason;
    QPointer<QWidget> m_mainWindow;
    QPointer<QWidget> m_targetWidget;
    void *m_targetHwnd = nullptr;
    void *m_winEventHook = nullptr;
    QMetaObject::Connection m_mainDestroyedConn;
    QMetaObject::Connection m_targetDestroyedConn;
    QTimer m_blinkTimer;
};

} // namespace QkmAutomation

#endif
