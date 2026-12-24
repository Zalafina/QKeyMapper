#ifndef QITEMSETUPDIALOG_H
#define QITEMSETUPDIALOG_H

#include <QDialog>
#include <QLineEdit>

#include "qkeyrecord.h"
#include "qcrosshairsetupdialog.h"
#include "qfloatingbuttonsetupdialog.h"

namespace Ui {
class QItemSetupDialog;
}

class KeyListComboBox;
class KeyStringLineEdit;

class QItemSetupDialog : public QDialog
{
    Q_OBJECT
    friend class QkmMappingAdditionTestAccess;

public:
    explicit QItemSetupDialog(QWidget *parent = nullptr);
    ~QItemSetupDialog();

    static QItemSetupDialog *getInstance()
    {
        return m_instance;
    }

    void setUILanguage(int languageindex);
    void resetFontSize(void);
    void setTabIndex(int tabindex);
    int getTabIndex(void) const;
    void setItemRow(int row);
    int getItemRow(void);
    void updateOriginalKeyListComboBox(void);
    void updateMappingKeyListComboBox(void);
    bool isCrosshairSetupDialogVisible(void);
    void updateKeyRecordLineEditWithRealKeyListChanged(const QString &keycodeString, int keyupdown);
    void updateMappingKeyLineEdit(const QString &new_mappingkeystr);
    void updateMappingKey_KeyUpLineEdit(const QString &new_mappingkeystr);
    void syncConnectOriginalKeySelectButtons(void);
    void syncConnectMappingKeySelectButtons(void);
    void refreshFromCurrentItem(void);
    void updateMappingCodeDisplay(void);
    bool matchesSourceKeyText(const QString &original, const QString &mapping, const QString &keyUp) const;
    QByteArray automationEditorFingerprint() const;

    QPushButton* getOriListSelectKeyboardButton(void) const;
    QPushButton* getOriListSelectMouseButton(void) const;
    QPushButton* getOriListSelectGamepadButton(void) const;
    QPushButton* getOriListSelectFunctionButton(void) const;
    QPushButton* getMapListSelectKeyboardButton(void) const;
    QPushButton* getMapListSelectMouseButton(void) const;
    QPushButton* getMapListSelectGamepadButton(void) const;
    QPushButton* getMapListSelectFunctionButton(void) const;

public:
    static QString getOriginalKeyText(void);
    static int getOriginalKeyCursorPosition(void);
    static void setOriginalKeyText(const QString &new_keytext);
    static QString getMappingKeyText(void);
    static int getMappingKeyCursorPosition(void);
    static void setMappingKeyText(const QString &new_keytext);
    static void setMappingKeyLineEditText(const QString &keytext);
    static void setMappingKey_KeyUpLineEditText(const QString &keytext);
    static QString getCurrentOriKeyListText(void);
    static QString getCurrentMapKeyListText(void);
    static void setEditingMappingKeyLineEdit(int editing_lineedit);
    static void setPendingMappingComments(const QStringList &comments);
    static void setPendingMappingKeyUpComments(const QStringList &comments);
    // static QPair<QString, QStringList> extractSendTextWithBracketBalancing(const QString &mappingKey, const QRegularExpression &sendtext_regex);
    static QPair<QString, QStringList> extractSpecialPatternsWithBracketBalancing(
        const QString &mappingKey,
        const QRegularExpression &sendtext_regex,
        const QRegularExpression &run_regex,
        const QRegularExpression &switchtab_regex,
        const QRegularExpression &keysequencebreak_regex,
        const QRegularExpression &keysequencetoggle_regex,
        const QRegularExpression &keysequencepause_regex,
        const QRegularExpression &keysequencecontinue_regex,
        const QRegularExpression &unlock_regex,
        const QRegularExpression &showfbutton_regex = QRegularExpression(),
        const QRegularExpression &hidefbutton_regex = QRegularExpression(),
        const QRegularExpression &setvolume_regex = QRegularExpression(),
        const QRegularExpression &repeat_regex = QRegularExpression(),
        const QRegularExpression &onlyonce_regex = QRegularExpression(),
        const QRegularExpression &macro_regex = QRegularExpression()
    );

    QLineEdit *getKeyRecordLineEdit(void);

protected:
#ifndef CLOSE_SETUPDIALOG_ONDATACHANGED
    bool event(QEvent *event) override;
#endif
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    enum class AxisOverrideUIMode
    {
        Key2MouseSpeed,
        Mouse2vJoySensitivity
    };

    void initKeyListComboBoxes(void);
    void initKeyStringLineEdit(void);
    void refreshOriginalKeyRelatedUI(void);
    bool refreshMappingKeyRelatedUI(void);
    void refreshAllRelatedUI(void);
    void refreshAxisOverrideUI(void);
    void updateKeyUpMappingEnabledState(void);
    static QString normalizeDialogOriginalKeyText(QString originalKey);
    static QString normalizeDialogMappingKeyText(QString mappingKey);
    void resetKeyUpEditSessionBaseline(const QString &displayedKeyUp, const QStringList &keyUpComments);
    bool isKeyUpEditedInSession(const QString &normalizedKeyUp) const;

    // Unified update system helper methods
public:
    static bool updateOriginalKey(QString &originalKey,const QString &mappingKey, int rowindex);
    static bool updateMappingKey(QString &mappingKey, const QString &originalKey, int rowindex);
    static bool updateMappingKeyKeyUp(QString &mappingKey, const QString &originalKey, int rowindex);
private:
    int updateAllMappingInfoFinally(const QString &originalKey, const QString &mappingKey,
                                    const QString &mappingKey_KeyUp, bool didAutoBackfillHiddenKeyUp = false);

private:
    static QItemSetupDialog *m_instance;
    Ui::QItemSetupDialog *ui;
    int m_TabIndex;
    int m_ItemRow;
    QKeyRecord *m_KeyRecordDialog;
    QStringList m_PendingMappingComments;
    QStringList m_PendingMappingKeyUpComments;
    QStringList m_PendingMappingKeysSegments;      // Segments at time of setPendingMappingComments
    QStringList m_PendingMappingKeyUpSegments;     // Segments at time of setPendingMappingKeyUpComments
    QString m_InitialKeyUpNormalized;
    QStringList m_InitialKeyUpComments;
    bool m_KeyUpEditedInSession = false;
    bool m_IsRefreshingPassiveUI = false;
    AxisOverrideUIMode m_AxisOverrideUIMode = AxisOverrideUIMode::Key2MouseSpeed;

public:
    QCrosshairSetupDialog *m_CrosshairSetupDialog;
    QFloatingButtonSetupDialog *m_FloatingButtonSetupDialog;
    static KeyListComboBox* getOriginalKeyListComboBox();
    static KeyListComboBox* getMappingKeyListComboBox();
    QLabel *m_MappingCodeLabel;
    QLineEdit *m_MappingCodeLineEdit;
    QPushButton *m_CopyMappingCodeButton;
    QPushButton *m_ApplyClipboardMappingCodeButton;
    int m_ItemSetupKeyRecordEditMode = QKeyMapperConstants::KEYRECORD_EDITMODE_CAPTURE;
    bool m_isItemSetupKeyRecordLineEdit_CapturingKey = false;

public:
    static QStringList s_valiedOriginalKeyList;
    static QStringList s_valiedMappingKeyList;
    static int s_editingMappingKeyLineEdit;

public slots:
    void keyMappingTableItemCheckStateChanged(int row, int col, bool checked);

private slots:
    void on_burstpressSpinBox_valueChanged(int value);
    void on_burstreleaseSpinBox_valueChanged(int value);
    void on_burstCheckBox_stateChanged(int state);
    void on_lockCheckBox_stateChanged(int state);
    void on_disabledCheckBox_stateChanged(int state);
    void on_sendTimingComboBox_currentIndexChanged(int index);
    void on_pasteTextModeComboBox_currentIndexChanged(int index);
    void on_sendMappingKeyMethodComboBox_currentIndexChanged(int index);
    void on_checkCombKeyOrderCheckBox_stateChanged(int state);
    void on_passThroughCheckBox_stateChanged(int state);
    void on_keySeqHoldDownCheckBox_stateChanged(int state);
    // void on_originalKeyUpdateButton_clicked();
    // void on_mappingKeyUpdateButton_clicked();
    // void on_mappingKey_KeyUpUpdateButton_clicked();
    void on_recordKeysButton_clicked();
    void on_repeatByKeyCheckBox_stateChanged(int state);
    void on_repeatByTimesCheckBox_stateChanged(int state);
    void on_repeatTimesSpinBox_valueChanged(int value);
    // void on_itemNoteUpdateButton_clicked();
    void on_mappingKeyUnlockCheckBox_stateChanged(int state);
    void on_disableOriginalKeyUnlockCheckBox_stateChanged(int state);
    void on_disableFnKeySwitchCheckBox_stateChanged(int state);
    // void on_postMappingKeyCheckBox_stateChanged(int state);
    void on_unbreakableCheckBox_stateChanged(int state);
    void on_crosshairSetupButton_clicked();
    void on_floatingButtonSetupButton_clicked();
    void on_fixedVKeyCodeSpinBox_valueChanged(int value);
    void on_key2MouseXSpeedSpinBox_valueChanged(int value);
    void on_key2MouseYSpeedSpinBox_valueChanged(int value);
    void on_keyRecordEditModeButton_clicked();
    void on_keyRecordCopyButton_clicked();
    void on_keyRecordLineEdit_textChanged(const QString &text);
    void on_itemNoteLineEdit_textChanged(const QString &text);
    void OrikeyComboBox_currentTextChangedSlot(const QString &text);
    void MapkeyComboBox_currentTextChangedSlot(const QString &text);
    void on_mappingKey_SequenceEditButton_clicked();
    void on_mappingKey_KeyUpSequenceEditButton_clicked();
    void updateMappingInfo_OriginalKeyFirst();
    void updateMappingInfo_MappingKeyFirst();
    void updateMappingInfo_MappingKey_KeyUpFirst();
    void updateMappingInfoByOrder(int update_order = QKeyMapperConstants::MAPPING_UPDATE_ORDER_DEFAULT);
    void on_updateMappingInfoButton_clicked();
    void copyMappingCodeToClipboard();
    void applyClipboardMappingCode();
};

class KeyStringLineEdit : public QLineEdit
{
    Q_OBJECT

public:
    explicit KeyStringLineEdit(QWidget *parent = Q_NULLPTR) : QLineEdit(parent)
    {
        if (parent != Q_NULLPTR){
            m_parentWidget_ptr = parent;
        }
    }

protected:
    void focusInEvent(QFocusEvent *event) override;

private:
    QWidget *m_parentWidget_ptr;
};

#endif // QITEMSETUPDIALOG_H
