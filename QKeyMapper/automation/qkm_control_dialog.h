#ifndef QKEYMAPPER_AUTOMATION_CONTROL_DIALOG_H
#define QKEYMAPPER_AUTOMATION_CONTROL_DIALOG_H

#include "qkm_session_server.h"
#include <QDialog>
#include <QTimer>
#include <optional>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QGroupBox;

namespace QkmAutomation {

class ControlDialog : public QDialog {
    Q_OBJECT
public:
    explicit ControlDialog(QWidget *parent = nullptr);
    ControlDialog(QString storeDirectory, QByteArray applicationBinding, QWidget *parent = nullptr,
                  QString startupDirectory = {}, QString pairDirectory = {});
    ~ControlDialog() override;
    void restoreStartupChoice();
    void retranslateUi();
    bool hasPendingPairing() const;
    bool hasPendingPairingFor(const QString &requestId) const;
    QString pendingPairingRequestId() const;
    static QString title();
    static QString pairingNotificationText();
    AutomationSessionServer &server() { return m_server; }

signals:
    void pairingPromptReady();
    void pairingPromptCleared();

protected:
    void done(int result) override;
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    ControlDialog(PersistentTarget target, QWidget *parent);
    void refresh();
    void showPending();
    void finishPending();
    void setEnabledByUser(bool enabled);
    void approveWindowPermissions();
    void saveStartupChoice();
    void copyConnectionPath();
    void updateApprovalTitle();
    void stopPairingCountdown();

    QString m_storeDirectory;
    QString m_pairDirectory;
    QString m_startupDirectory;
    QByteArray m_startupBinding;
    std::optional<bool> m_savedStartup;
    QString m_startupError;
    QString m_failureCode;
    bool m_startupAttempted = false;
    bool m_startupRestoreFailed = false;
    AutomationSessionServer m_server;
    PairingRequest m_pending;
    QString m_peerExecutable;
    QString m_windowPairId;
    QString m_activePairId;
    QString m_activeClientName;
    int m_preApprovalHeight = 0;
    int m_expandedApprovalHeight = 0;
    QTimer m_pairingCountdownTimer;
    QTimer m_copyFeedbackTimer;
    bool m_copyFeedbackActive = false;
    bool m_failed = false;
    bool m_windowFailed = false;
    QGroupBox *m_interfaceGroup;
    QCheckBox *m_enabled;
    QLabel *m_notice;
    QLabel *m_startupStatus;
    QPushButton *m_saveStartup;
    QLabel *m_status;
    QLabel *m_connectionLabel;
    QLineEdit *m_connection;
    QPushButton *m_copyConnection;
    QGroupBox *m_pairingsGroup;
    QListWidget *m_pairings;
    QPushButton *m_revoke;
    QPushButton *m_windowPermissions;
    QDialog *m_windowApproval;
    QLabel *m_windowPair;
    QLabel *m_windowNotice;
    QCheckBox *m_windowShow;
    QCheckBox *m_windowCapture;
    QPushButton *m_windowApprove;
    QPushButton *m_windowClose;
    QGroupBox *m_approval;
    QLabel *m_request;
    QLineEdit *m_executable;
    QCheckBox *m_read;
    QCheckBox *m_configure;
    QCheckBox *m_run;
    QCheckBox *m_showWindows;
    QCheckBox *m_captureWindows;
    QPushButton *m_approve;
    QPushButton *m_reject;
    QPushButton *m_close;
};

} // namespace QkmAutomation
#endif
