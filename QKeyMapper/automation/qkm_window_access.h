#ifndef QKM_WINDOW_ACCESS_H
#define QKM_WINDOW_ACCESS_H

#include <QObject>
#include <QPointer>
#include <QWidget>
#include <QJsonArray>
#include <QJsonObject>
#include <QByteArray>
#include <array>

namespace QkmAutomation {

struct WindowQueryResult {
    QJsonObject page;
    QString errorCode;
    QString message;
    bool ok() const { return errorCode.isEmpty(); }
};

struct MappingEditorArguments {
    QString sourceReference;
    QString sourceRevision;
    int sourceTab = -1;
    int sourceRow = -1;
    bool ok() const { return !sourceReference.isEmpty(); }
};

MappingEditorArguments parseMappingEditorArguments(const QJsonObject &arguments);
MappingEditorArguments parseMappingSettingsArguments(const QJsonObject &arguments);
struct MappingEditorCloseArguments {
    MappingEditorArguments source;
    QString windowReference;
    bool ok() const { return source.ok() && !windowReference.isEmpty(); }
};
MappingEditorCloseArguments parseMappingEditorCloseArguments(const QJsonObject &arguments);
MappingEditorCloseArguments parseMappingSettingsCloseArguments(const QJsonObject &arguments);
bool privateBackgroundDesktopAvailable();
QJsonObject mappingEditorCapability();
QJsonObject mappingEditorCloseCapability();
QJsonObject mappingSettingsCapability(bool closing);
bool isSupportedSettingsWindowRole(const QString &role);
QJsonArray supportedSettingsWindowRoles();
QByteArray windowInputFingerprint(const QWidget *window);

// Tracks only explicitly supplied product window roles; extra roles require an explicit query.
class WindowAccess : public QObject {
public:
    WindowAccess(QWidget *main, QWidget *itemSetup, QWidget *mappingAdvanced = nullptr);
    void trackSettingsWindow(const QString &role, QWidget *window);
    void trackIbInputSettings(QWidget *window);
    WindowQueryResult query(const QString &instance, const QString &pairId, quint64 permissionEpoch,
        const QJsonObject &arguments) const;
    QWidget *resolve(const QString &role, const QString &reference, const QString &instance,
        const QString &pairId, quint64 permissionEpoch) const;
    void rememberEditor(const QString &sourceReference, const QByteArray &draftFingerprint,
        const QString &role = QStringLiteral("item_setup"), const QString &connection = {});
    bool ownsEditor(const QString &sourceReference, const QString &role = QStringLiteral("item_setup"), const QString &connection = {}) const;
    bool hasOwnedEditor(const QString &role) const;
    bool editorDraftMatches(const QByteArray &draftFingerprint) const;
    quint64 mainWindowGeneration() const { return m_generations.at(0); }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    static constexpr int RoleCount = 14;
    QJsonObject describe(int index, const QString &instance, const QString &pairId, quint64 permissionEpoch) const;
    std::array<QPointer<QWidget>, RoleCount> m_windows;
    std::array<quint64, RoleCount> m_generations{{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};
    QString m_editorSourceReference;
    QByteArray m_editorDraftFingerprint;
    QString m_editorConnection;
    int m_editorIndex = 1;
};

QJsonObject windowQueryCapability();

} // namespace QkmAutomation
#endif
