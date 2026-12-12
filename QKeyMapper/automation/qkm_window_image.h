#ifndef QKM_WINDOW_IMAGE_H
#define QKM_WINDOW_IMAGE_H

#include <QByteArray>
#include <QSize>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>

class QTabWidget;
class QWidget;

namespace QkmAutomation {

constexpr qint64 MaxWindowImagePixels = 8 * 1024 * 1024;
constexpr int MaxWindowImageBytes = 2 * 1024 * 1024;
constexpr int MaxTransportWindowImageBytes = 160 * 1024;

struct WindowCaptureArguments {
    QString role;
    QString windowReference;
    QString sourceRevision;
    QString sourceTabReference;
    QString mainSettingTab;
    bool ok() const { return !role.isEmpty(); }
};

QJsonArray supportedMainSettingTabs();
bool isSupportedMainSettingTab(const QString &tab);
WindowCaptureArguments parseWindowCaptureArguments(const QJsonObject &arguments);
QJsonObject windowCaptureCapability();

class MainSettingTabCaptureGuard {
public:
    bool active() const { return m_active; }
    int savedIndex() const { return m_savedIndex; }
    bool dirtyBefore() const { return m_dirtyBefore; }
    quint64 token() const { return m_token; }
    quint64 begin(QTabWidget *tabs, int targetIndex, bool dirtyBefore);
    bool isCurrent(quint64 token) const;
    bool matchesLiveState(const QTabWidget *tabs, int targetIndex, bool dirtyNow) const;
    bool restore(QTabWidget *tabs, quint64 expectedToken = 0);

private:
    bool m_active = false;
    int m_savedIndex = -1;
    bool m_dirtyBefore = false;
    quint64 m_token = 0;
};

struct WindowImage {
    QByteArray png;
    QSize pixelSize;
    qreal devicePixelRatio = 1;
    QString errorCode;
    bool ok() const { return errorCode.isEmpty() && !png.isEmpty(); }
};

// Internal GUI-thread primitive; callers own role selection, source binding and authorization.
WindowImage captureOwnWindow(QWidget *window, int maxBytes = MaxWindowImageBytes);

} // namespace QkmAutomation

#endif
