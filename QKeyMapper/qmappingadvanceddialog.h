#ifndef QMAPPINGADVANCEDDIALOG_H
#define QMAPPINGADVANCEDDIALOG_H

#include <QDialog>
#include <QMouseEvent>
#include <QStyleFactory>

namespace Ui {
class QMappingAdvancedDialog;
}

class QMappingAdvancedDialog : public QDialog
{
    Q_OBJECT

public:
    explicit QMappingAdvancedDialog(QWidget *parent = nullptr);
    ~QMappingAdvancedDialog();

    static QMappingAdvancedDialog *getInstance()
    {
        return m_instance;
    }

    void setUILanguage(int languageindex);
    QByteArray automationEditorFingerprint() const;

    struct GamepadThresholdSettings {
        int ltPress;
        int ltLightPress;
        int ltRelease;
        int rtPress;
        int rtLightPress;
        int rtRelease;
        int lsPush;
        int lsLightPush;
        int lsRelease;
        int rsPush;
        int rsLightPush;
        int rsRelease;
    };

    void initGamepadThresholdSpinBoxes(void);
    void setGamepadThresholds(const GamepadThresholdSettings &settings);
    void resetGamepadThresholdsToDefaults(void);

    int getMouseXSpeed(void);
    int getMouseYSpeed(void);
    int getMousePollingInterval(void);
    bool getProcessIconAsTrayIcon(void);
    bool isProcessIconAsTrayIconEnabled(void) const;
    bool getAcceptVirtualGamepadInput(void);
    bool getCommonMappingTableEnabled(void);
    QString getShowWindowPointKey(void);
    QString getShowScreenPointKey(void);
    QString getCanonicalShowWindowPointKey(void) const;
    QString getCanonicalShowScreenPointKey(void) const;
    int getLeftTriggerPressThreshold(void);
    int getLeftTriggerLightPressThreshold(void);
    int getLeftTriggerReleaseThreshold(void);
    int getRightTriggerPressThreshold(void);
    int getRightTriggerLightPressThreshold(void);
    int getRightTriggerReleaseThreshold(void);
    int getLeftStickPushThreshold(void);
    int getLeftStickLightPushThreshold(void);
    int getLeftStickReleaseThreshold(void);
    int getRightStickPushThreshold(void);
    int getRightStickLightPushThreshold(void);
    int getRightStickReleaseThreshold(void);
    double getGamepadTouchpadXSpeed(void);
    double getGamepadTouchpadYSpeed(void);
    bool getGamepadTouchpadInvertX(void);
    bool getGamepadTouchpadInvertY(void);
    bool getCustomNotificationEnabled(void);
    int getCustomNotificationPosition(void);

    void setMouseXSpeed(int speed);
    void setMouseYSpeed(int speed);
    void setMousePollingInterval(int interval);
    void setProcessIconAsTrayIcon(bool checked);
    void setAcceptVirtualGamepadInput(bool checked);
    void setCommonMappingTableEnabled(bool enabled);
    void setShowWindowPointKey(const QString &keyname);
    void setShowScreenPointKey(const QString &keyname);
    void setLeftTriggerPressThreshold(int threshold);
    void setLeftTriggerLightPressThreshold(int threshold);
    void setLeftTriggerReleaseThreshold(int threshold);
    void setRightTriggerPressThreshold(int threshold);
    void setRightTriggerLightPressThreshold(int threshold);
    void setRightTriggerReleaseThreshold(int threshold);
    void setLeftStickPushThreshold(int threshold);
    void setLeftStickLightPushThreshold(int threshold);
    void setLeftStickReleaseThreshold(int threshold);
    void setRightStickPushThreshold(int threshold);
    void setRightStickLightPushThreshold(int threshold);
    void setRightStickReleaseThreshold(int threshold);
    void setGamepadTouchpadXSpeed(double speed);
    void setGamepadTouchpadYSpeed(double speed);
    void setGamepadTouchpadInvertX(bool enabled);
    void setGamepadTouchpadInvertY(bool enabled);
    void setCustomNotificationEnabled(bool enabled);
    void setCustomNotificationPosition(int position);

    void setProcessIconAsTrayIconEnabled(bool enabled);

signals:
    void customNotificationSetupRequested(void);
    void customNotificationEnabledChanged(bool enabled);
    void commonMappingFeatureEnabledChanged(bool enabled);
    void gamepadRuntimeConfigChanged(void);

protected:
    bool event(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    void updateCustomNotificationState(void);

    static QMappingAdvancedDialog *m_instance;
    Ui::QMappingAdvancedDialog *ui;
};

#endif // QMAPPINGADVANCEDDIALOG_H
