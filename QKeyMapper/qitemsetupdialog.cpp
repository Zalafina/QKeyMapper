#include "qkeymapper.h"
#include "qitemsetupdialog.h"
#include "ui_qitemsetupdialog.h"
#include "qkeymapper_qt_compat.h"
#include "qstyle_singletons.h"
#include "automation/qkm_window_access.h"
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonArray>
#include <QScopeGuard>

namespace {
void notifySaveSettingDirty()
{
    if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
        keyMapper->requestSaveSettingDirty();
    }

    if (QItemSetupDialog *itemSetupDialog = QItemSetupDialog::getInstance()) {
        itemSetupDialog->updateMappingCodeDisplay();
    }
}

void refreshItemSourceCellOrAffectedTabs(int tabIndex, int row, int column)
{
    if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
        if (QKeyMapper::isCommonMappingTabIndex(tabIndex)) {
            keyMapper->refreshTabsForSourceTabChange(tabIndex);
        }
        else {
            keyMapper->updateTableWidgetItem(tabIndex, row, column);
        }
    }
}

void refreshItemSourceTableOrAffectedTabs(int tabIndex)
{
    if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
        if (QKeyMapper::isCommonMappingTabIndex(tabIndex)) {
            keyMapper->refreshTabsForSourceTabChange(tabIndex);
        }
        else {
            keyMapper->refreshKeyMappingDataTableByTabIndex(tabIndex);
        }
    }
}

QString formatItemIndexValueText(int tabIndex, int row)
{
    if (QKeyMapper::isCommonMappingTabIndex(tabIndex)) {
        return QStringLiteral("C%1").arg(row + 1);
    }

    return QString::number(row + 1);
}
}

using namespace QKeyMapperConstants;

QItemSetupDialog *QItemSetupDialog::m_instance = Q_NULLPTR;
QStringList QItemSetupDialog::s_valiedOriginalKeyList;
QStringList QItemSetupDialog::s_valiedMappingKeyList;
int QItemSetupDialog::s_editingMappingKeyLineEdit = ITEMSETUP_EDITING_MAPPINGKEY;

QItemSetupDialog::QItemSetupDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::QItemSetupDialog)
    , m_TabIndex(-1)
    , m_ItemRow(-1)
    , m_KeyRecordDialog(Q_NULLPTR)
    , m_CrosshairSetupDialog(Q_NULLPTR)
    , m_FloatingButtonSetupDialog(Q_NULLPTR)
    , m_MappingCodeLabel(Q_NULLPTR)
    , m_MappingCodeLineEdit(Q_NULLPTR)
    , m_CopyMappingCodeButton(Q_NULLPTR)
    , m_ApplyClipboardMappingCodeButton(Q_NULLPTR)
{
    m_instance = this;
    ui->setupUi(this);
    connect(ui->ibInputSettingsButton,&QPushButton::clicked,this,[this] {
        QKeyMapper::getInstance()->showIbInputSettings(ui->ibInputSettingsButton);
    });

    m_MappingCodeLabel = ui->mappingCodeLabel;
    m_MappingCodeLineEdit = ui->mappingCodeLineEdit;
    m_CopyMappingCodeButton = ui->copyMappingCodeButton;
    m_ApplyClipboardMappingCodeButton = ui->applyClipboardMappingCodeButton;

    ui->keyRecordLineEdit->installEventFilter(this);

    m_KeyRecordDialog = new QKeyRecord(this);
    m_CrosshairSetupDialog = new QCrosshairSetupDialog(this);
    m_FloatingButtonSetupDialog = new QFloatingButtonSetupDialog(this);

    initKeyListComboBoxes();
    initKeyStringLineEdit();

    if (QStyle *windowsStyle = QKeyMapperStyle::windowsStyle()) {
        ui->oriList_SelectKeyboardButton->setStyle(windowsStyle);
        ui->oriList_SelectMouseButton->setStyle(windowsStyle);
        ui->oriList_SelectGamepadButton->setStyle(windowsStyle);
        ui->oriList_SelectFunctionButton->setStyle(windowsStyle);
        ui->mapList_SelectKeyboardButton->setStyle(windowsStyle);
        ui->mapList_SelectMouseButton->setStyle(windowsStyle);
        ui->mapList_SelectGamepadButton->setStyle(windowsStyle);
        ui->mapList_SelectFunctionButton->setStyle(windowsStyle);
    }
    ui->oriList_SelectKeyboardButton->setIcon(QIcon(":/keyboard.svg"));
    ui->oriList_SelectMouseButton->setIcon(QIcon(":/mouse.svg"));
    ui->oriList_SelectGamepadButton->setIcon(QIcon(":/gamepad.svg"));
    ui->oriList_SelectFunctionButton->setIcon(QIcon(":/function.svg"));
    ui->mapList_SelectKeyboardButton->setIcon(QIcon(":/keyboard.svg"));
    ui->mapList_SelectMouseButton->setIcon(QIcon(":/mouse.svg"));
    ui->mapList_SelectGamepadButton->setIcon(QIcon(":/gamepad.svg"));
    ui->mapList_SelectFunctionButton->setIcon(QIcon(":/function.svg"));
    ui->oriList_SelectKeyboardButton->setChecked(true);
    ui->oriList_SelectMouseButton->setChecked(true);
    ui->oriList_SelectGamepadButton->setChecked(true);
    ui->oriList_SelectFunctionButton->setChecked(true);
    ui->mapList_SelectKeyboardButton->setChecked(true);
    ui->mapList_SelectMouseButton->setChecked(true);
    ui->mapList_SelectGamepadButton->setChecked(true);
    ui->mapList_SelectFunctionButton->setChecked(true);

    ui->originalKeyLineEdit->setFocusPolicy(Qt::ClickFocus);
    ui->SetupDialog_MappingKeyLineEdit->setFocusPolicy(Qt::ClickFocus);
    ui->SetupDialog_MappingKey_KeyUpLineEdit->setFocusPolicy(Qt::ClickFocus);
    ui->itemNoteLineEdit->setFocusPolicy(Qt::ClickFocus);

    ui->originalKeyLineEdit->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->SetupDialog_MappingKeyLineEdit->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->SetupDialog_MappingKey_KeyUpLineEdit->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->itemNoteLineEdit->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->burstpressSpinBox->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->burstreleaseSpinBox->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->repeatTimesSpinBox->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->SetupDialog_OriginalKeyListComboBox->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->SetupDialog_MappingKeyListComboBox->setFont(QFont(FONTNAME_ENGLISH, 9));

    ui->burstpressSpinBox->setRange(BURST_TIME_MIN, BURST_TIME_MAX);
    ui->burstreleaseSpinBox->setRange(BURST_TIME_MIN, BURST_TIME_MAX);
    ui->repeatTimesSpinBox->setRange(REPEAT_TIMES_MIN, REPEAT_TIMES_MAX);
    ui->repeatTimesSpinBox->setSpecialValueText(tr("Unlimited"));

    ui->fixedVKeyCodeSpinBox->setRange(FIXED_VIRTUAL_KEY_CODE_MIN, FIXED_VIRTUAL_KEY_CODE_MAX);
    ui->fixedVKeyCodeSpinBox->setPrefix("0x");
    ui->fixedVKeyCodeSpinBox->setDisplayIntegerBase(16);
    ui->fixedVKeyCodeSpinBox->setValue(FIXED_VIRTUAL_KEY_CODE_NONE);

    ui->key2MouseXSpeedSpinBox->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->key2MouseYSpeedSpinBox->setFont(QFont(FONTNAME_ENGLISH, 9));
    ui->key2MouseXSpeedSpinBox->setRange(MOUSE_SPEED_INHERIT, MOUSE_SPEED_MAX);
    ui->key2MouseYSpeedSpinBox->setRange(MOUSE_SPEED_INHERIT, MOUSE_SPEED_MAX);
    ui->key2MouseXSpeedSpinBox->setSpecialValueText(tr("Follow Profile"));
    ui->key2MouseYSpeedSpinBox->setSpecialValueText(tr("Follow Profile"));
    ui->key2MouseXSpeedSpinBox->setValue(MOUSE_SPEED_INHERIT);
    ui->key2MouseYSpeedSpinBox->setValue(MOUSE_SPEED_INHERIT);

    QStringList sendtiming_list = QStringList() \
                                  << tr("Normal")
                                  << tr("KeyDown")
                                  << tr("KeyUp")
                                  << tr("KeyDown+KeyUp")
                                  << tr("Normal+KeyUp")
        ;
    ui->sendTimingComboBox->addItems(sendtiming_list);
    ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);

    // ui->originalKeyLineEdit->setReadOnly(true);
    // ui->SetupDialog_MappingKeyLineEdit->setReadOnly(true);
    // ui->originalKeyUpdateButton->setVisible(false);
    // ui->mappingKeyUpdateButton->setVisible(false);

    ui->keyRecordLineEdit->setReadOnly(true);
    ui->keyRecordLineEdit->setFocusPolicy(Qt::ClickFocus);
    ui->keyRecordEditModeButton->setText(tr("Edit"));

    if (m_MappingCodeLineEdit != Q_NULLPTR) {
        m_MappingCodeLineEdit->setFocusPolicy(Qt::ClickFocus);
    }
    if (m_CopyMappingCodeButton != Q_NULLPTR) {
        m_CopyMappingCodeButton->setAutoDefault(false);
        m_CopyMappingCodeButton->setDefault(false);
        m_CopyMappingCodeButton->setFocusPolicy(Qt::NoFocus);
        connect(m_CopyMappingCodeButton, &QPushButton::clicked, this, &QItemSetupDialog::copyMappingCodeToClipboard);
    }
    if (m_ApplyClipboardMappingCodeButton != Q_NULLPTR) {
        m_ApplyClipboardMappingCodeButton->setAutoDefault(false);
        m_ApplyClipboardMappingCodeButton->setDefault(false);
        m_ApplyClipboardMappingCodeButton->setFocusPolicy(Qt::NoFocus);
        connect(m_ApplyClipboardMappingCodeButton, &QPushButton::clicked, this, &QItemSetupDialog::applyClipboardMappingCode);
    }

    QObject::connect(ui->SetupDialog_OriginalKeyListComboBox, &KeyListComboBox::currentTextChanged, this, &QItemSetupDialog::OrikeyComboBox_currentTextChangedSlot);
    QObject::connect(ui->SetupDialog_MappingKeyListComboBox, &KeyListComboBox::currentTextChanged, this, &QItemSetupDialog::MapkeyComboBox_currentTextChangedSlot);
    QObject::connect(ui->originalKeyLineEdit, &QLineEdit::returnPressed, this, &QItemSetupDialog::updateMappingInfo_OriginalKeyFirst);
    QObject::connect(ui->SetupDialog_MappingKeyLineEdit, &QLineEdit::returnPressed, this, &QItemSetupDialog::updateMappingInfo_MappingKeyFirst);
    QObject::connect(ui->SetupDialog_MappingKey_KeyUpLineEdit, &QLineEdit::returnPressed, this, &QItemSetupDialog::updateMappingInfo_MappingKey_KeyUpFirst);
    QObject::connect(ui->SetupDialog_MappingKey_KeyUpLineEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (m_IsRefreshingPassiveUI) {
            return;
        }
        m_KeyUpEditedInSession = isKeyUpEditedInSession(normalizeDialogMappingKeyText(text));
    });
    // QObject::connect(ui->itemNoteLineEdit, &QLineEdit::returnPressed, this, &QItemSetupDialog::on_itemNoteUpdateButton_clicked);

    // Synchronize button states between main window and sub window:
    // Use bidirectional connect to ensure the four category buttons (Keyboard, Mouse, Gamepad, Function) in both windows always have the same checked state.
    // Any change in one window will be immediately reflected in the other, achieving full linkage.
    syncConnectOriginalKeySelectButtons();
}

QItemSetupDialog::~QItemSetupDialog()
{
    delete ui;
}

void QItemSetupDialog::setUILanguage(int languageindex)
{
    setWindowTitle(tr(ITEMSETUPDIALOG_WINDOWTITLE_STR));
    ui->indexLabel->setText(QObject::tr("No."));
    ui->disabledCheckBox->setText(tr("Disabled"));
    ui->burstCheckBox->setText(tr(BURSTCHECKBOX_STR));
    ui->lockCheckBox->setText(tr(LOCKCHECKBOX_STR));
    ui->mappingKeyUnlockCheckBox->setText(tr(MAPPINGKEYUNLOCKCHECKBOX_STR));
    ui->disableOriginalKeyUnlockCheckBox->setText(tr("DisableOriKeyUnlock"));
    ui->disableFnKeySwitchCheckBox->setText(tr("DisableFnKeySwitch"));
    ui->sendMappingKeyMethodLabel->setText(tr("SendMethod"));
    ui->checkCombKeyOrderCheckBox->setText(tr(CHECKCOMBKEYORDERCHECKBOX_STR));
    ui->unbreakableCheckBox->setText(tr(UNBREAKABLECHECKBOX_STR));
    ui->passThroughCheckBox->setText(tr(PASSTHROUGHCHECKBOX_STR));
    ui->keySeqHoldDownCheckBox->setText(tr(KEYSEQHOLDDOWNCHECKBOX_STR));
    ui->repeatByKeyCheckBox->setText(tr(REPEATBYKEYCHECKBOX_STR));
    ui->repeatByTimesCheckBox->setText(tr(REPEATBYTIMESCHECKBOX_STR));
    ui->burstpressLabel->setText(tr(BURSTPRESSLABEL_STR));
    ui->burstreleaseLabel->setText(tr(BURSTRELEASE_STR));
    ui->originalKeyLabel->setText(tr(ORIGINALKEYLABEL_STR));
    ui->mappingKeyLabel->setText(tr(MAPPINGKEYLABEL_STR));
    ui->mappingKey_KeyUpLabel->setText(tr(KEYUPMAPPINGLABEL_STR));
    ui->itemNoteLabel->setText(tr(ITEMNOTELABEL_STR));
    ui->orikeyListLabel->setText(tr(ORIKEYLISTLABEL_STR));
    ui->mapkeyListLabel->setText(tr(MAPKEYLISTLABEL_STR));
    ui->keyRecordLabel->setText(tr("KeyRecord"));
    ui->oriList_SelectKeyboardButton->setToolTip(tr("Keyboard Keys"));
    ui->oriList_SelectMouseButton->setToolTip(tr("Mouse Keys"));
    ui->oriList_SelectGamepadButton->setToolTip(tr("Gamepad Keys"));
    ui->oriList_SelectFunctionButton->setToolTip(tr("Function Keys"));
    ui->mapList_SelectKeyboardButton->setToolTip(tr("Keyboard Keys"));
    ui->mapList_SelectMouseButton->setToolTip(tr("Mouse Keys"));
    ui->mapList_SelectGamepadButton->setToolTip(tr("Gamepad Keys"));
    ui->mapList_SelectFunctionButton->setToolTip(tr("Function Keys"));
    // ui->originalKeyUpdateButton->setText(tr(UPDATEBUTTON_STR));
    // ui->mappingKeyUpdateButton->setText(tr(UPDATEBUTTON_STR));
    // ui->mappingKey_KeyUpUpdateButton->setText(tr(UPDATEBUTTON_STR));
    // ui->itemNoteUpdateButton->setText(tr(UPDATEBUTTON_STR));
    ui->updateMappingInfoButton->setText(tr("Mapping\nUpdate"));
    ui->mappingKey_SequenceEditButton->setText(tr("SeqEdit"));
    ui->mappingKey_KeyUpSequenceEditButton->setText(tr("SeqEdit"));
    ui->recordKeysButton->setText(tr(RECORDKEYSBUTTON_STR));
    ui->crosshairSetupButton->setText(tr(CROSSHAIRSETUPBUTTON_STR));
    ui->floatingButtonSetupButton->setText(tr("FloatingButton"));
    ui->sendTimingLabel->setText(tr(SENDTIMINGLABEL_STR));
    ui->fixedVKeyCodeLabel->setText(tr("FixedVKeyCode"));
    ui->pasteTextModeLabel->setText(tr("PasteTextMode"));
    ui->repeatTimesSpinBox->setSpecialValueText(tr("Unlimited"));
    ui->mouseMoveSpeedLabel->setText(tr("Mouse Move Speed"));
    ui->key2MouseXSpeedLabel->setText(tr("X Speed"));
    ui->key2MouseYSpeedLabel->setText(tr("Y Speed"));
    ui->key2MouseXSpeedSpinBox->setSpecialValueText(tr("Follow Profile"));
    ui->key2MouseYSpeedSpinBox->setSpecialValueText(tr("Follow Profile"));
    refreshAxisOverrideUI();
    if (m_MappingCodeLabel != Q_NULLPTR) {
        m_MappingCodeLabel->setText(tr("MappingCode"));
    }
    if (m_CopyMappingCodeButton != Q_NULLPTR) {
        m_CopyMappingCodeButton->setText(tr("Copy KMC"));
    }
    if (m_ApplyClipboardMappingCodeButton != Q_NULLPTR) {
        m_ApplyClipboardMappingCodeButton->setText(tr("Apply KMC"));
    }

    if (m_ItemSetupKeyRecordEditMode == KEYRECORD_EDITMODE_MANUALEDIT) {
        ui->keyRecordEditModeButton->setText(tr("Capture"));
    }
    else {
        ui->keyRecordEditModeButton->setText(tr("Edit"));
    }
    ui->keyRecordCopyButton->setText(tr("Copy"));
    if (!ui->keyRecordLineEdit->placeholderText().isEmpty()) {
        ui->keyRecordLineEdit->setPlaceholderText(tr("Press any key to record..."));
    }

    ui->burstpressSpinBox->setSuffix(tr(" ms"));
    ui->burstreleaseSpinBox->setSuffix(tr(" ms"));

    ui->sendTimingComboBox->setItemText(SENDTIMING_NORMAL,              tr("Normal"));
    ui->sendTimingComboBox->setItemText(SENDTIMING_KEYDOWN,             tr("KeyDown"));
    ui->sendTimingComboBox->setItemText(SENDTIMING_KEYUP,               tr("KeyUp"));
    ui->sendTimingComboBox->setItemText(SENDTIMING_KEYDOWN_AND_KEYUP,   tr("KeyDown+KeyUp"));
    ui->sendTimingComboBox->setItemText(SENDTIMING_NORMAL_AND_KEYUP,    tr("Normal+KeyUp"));

    if (m_KeyRecordDialog != Q_NULLPTR) {
        m_KeyRecordDialog->setUILanguage(languageindex);
    }
    if (m_CrosshairSetupDialog != Q_NULLPTR) {
        m_CrosshairSetupDialog->setUILanguage(languageindex);
    }
    if (m_FloatingButtonSetupDialog != Q_NULLPTR) {
        m_FloatingButtonSetupDialog->setUILanguage(languageindex);
    }
    ui->ibInputSettingsButton->setText(QStringLiteral("IbInput..."));
}

void QItemSetupDialog::resetFontSize()
{
    // int scale = QKeyMapper::getInstance()->m_UI_Scale;
    QFont customFont;
    if (LANGUAGE_ENGLISH == QKeyMapper::getLanguageIndex()) {
        customFont.setFamily(FONTNAME_ENGLISH);
        customFont.setPointSize(9);
    }
    else if (LANGUAGE_JAPANESE == QKeyMapper::getLanguageIndex()) {
        customFont.setFamily(FONTNAME_ENGLISH);
        customFont.setPointSize(9);
    }
    else {
        customFont.setFamily(FONTNAME_ENGLISH);
        customFont.setPointSize(9);

        // customFont.setFamily(FONTNAME_CHINESE);
        // customFont.setBold(true);

        // if (UI_SCALE_4K_PERCENT_150 == scale) {
        //     customFont.setPointSize(11);
        // }
        // else {
        //     customFont.setPointSize(9);
        // }
    }

    ui->indexLabel->setFont(customFont);
    ui->disabledCheckBox->setFont(customFont);
    ui->burstCheckBox->setFont(customFont);
    ui->lockCheckBox->setFont(customFont);
    ui->mappingKeyUnlockCheckBox->setFont(customFont);
    ui->disableOriginalKeyUnlockCheckBox->setFont(customFont);
    ui->disableFnKeySwitchCheckBox->setFont(customFont);
    ui->sendMappingKeyMethodComboBox->setFont(customFont);
    ui->checkCombKeyOrderCheckBox->setFont(customFont);
    ui->unbreakableCheckBox->setFont(customFont);
    ui->passThroughCheckBox->setFont(customFont);
    ui->keySeqHoldDownCheckBox->setFont(customFont);
    ui->repeatByKeyCheckBox->setFont(customFont);
    ui->repeatByTimesCheckBox->setFont(customFont);
    ui->burstpressLabel->setFont(customFont);
    ui->burstreleaseLabel->setFont(customFont);
    ui->originalKeyLabel->setFont(customFont);
    ui->mappingKeyLabel->setFont(customFont);
    ui->mappingKey_KeyUpLabel->setFont(customFont);
    ui->itemNoteLabel->setFont(customFont);
    ui->orikeyListLabel->setFont(customFont);
    ui->mapkeyListLabel->setFont(customFont);
    // ui->originalKeyUpdateButton->setFont(customFont);
    // ui->mappingKeyUpdateButton->setFont(customFont);
    // ui->mappingKey_KeyUpUpdateButton->setFont(customFont);
    ui->updateMappingInfoButton->setFont(customFont);
    ui->mappingKey_SequenceEditButton->setFont(customFont);
    ui->mappingKey_KeyUpSequenceEditButton->setFont(customFont);
    ui->recordKeysButton->setFont(customFont);
    ui->crosshairSetupButton->setFont(customFont);
    ui->floatingButtonSetupButton->setFont(customFont);
    // ui->itemNoteUpdateButton->setFont(customFont);
    ui->sendTimingLabel->setFont(customFont);
    ui->sendTimingComboBox->setFont(customFont);
    ui->pasteTextModeLabel->setFont(customFont);
    ui->pasteTextModeComboBox->setFont(customFont);
    ui->mouseMoveSpeedLabel->setFont(customFont);
    ui->key2MouseXSpeedLabel->setFont(customFont);
    ui->key2MouseYSpeedLabel->setFont(customFont);
    ui->key2MouseXSpeedSpinBox->setFont(customFont);
    ui->key2MouseYSpeedSpinBox->setFont(customFont);
    if (m_MappingCodeLabel != Q_NULLPTR) {
        m_MappingCodeLabel->setFont(customFont);
    }
    if (m_MappingCodeLineEdit != Q_NULLPTR) {
        m_MappingCodeLineEdit->setFont(QFont(FONTNAME_ENGLISH, 9));
    }
    if (m_CopyMappingCodeButton != Q_NULLPTR) {
        m_CopyMappingCodeButton->setFont(customFont);
    }
    if (m_ApplyClipboardMappingCodeButton != Q_NULLPTR) {
        m_ApplyClipboardMappingCodeButton->setFont(customFont);
    }

    if (m_KeyRecordDialog != Q_NULLPTR) {
        m_KeyRecordDialog->resetFontSize();
    }

    if (m_FloatingButtonSetupDialog != Q_NULLPTR) {
        m_FloatingButtonSetupDialog->setFont(customFont);
    }
}

void QItemSetupDialog::setTabIndex(int tabindex)
{
#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QItemSetupDialog::setTabIndex]" << "Tab Index =" << tabindex;
#endif

    if (m_TabIndex != tabindex) {
        m_PendingMappingComments.clear();
        m_PendingMappingKeyUpComments.clear();
        m_PendingMappingKeysSegments.clear();
        m_PendingMappingKeyUpSegments.clear();
        m_InitialKeyUpNormalized.clear();
        m_InitialKeyUpComments.clear();
        m_KeyUpEditedInSession = false;
    }
    m_TabIndex = tabindex;
}

int QItemSetupDialog::getTabIndex(void) const
{
    return m_TabIndex;
}

void QItemSetupDialog::setItemRow(int row)
{
#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QItemSetupDialog::setItemRow]" << "Item Row =" << row;
#endif

    const bool rowChanged = (m_ItemRow != row);
    m_ItemRow = row;
    if (rowChanged) {
        m_PendingMappingComments.clear();
        m_PendingMappingKeyUpComments.clear();
        m_PendingMappingKeysSegments.clear();
        m_PendingMappingKeyUpSegments.clear();
        m_InitialKeyUpNormalized.clear();
        m_InitialKeyUpComments.clear();
        m_KeyUpEditedInSession = false;
        if (QKeyMapper::KeyMappingDataList != Q_NULLPTR
            && m_ItemRow >= 0
            && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
            const MAP_KEYDATA &sourceRow = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
            const QString displayedKeyUp = sourceRow.MappingKeys_KeyUp.isEmpty()
                ? sourceRow.Mapping_Keys.join(SEPARATOR_NEXTARROW)
                : sourceRow.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW);
            resetKeyUpEditSessionBaseline(displayedKeyUp, sourceRow.MappingKeys_KeyUp_Comments);
        }
    }
}

int QItemSetupDialog::getItemRow()
{
    return m_ItemRow;
}

void QItemSetupDialog::updateOriginalKeyListComboBox()
{
    const KeyListComboBox *orikeyComboBox = QKeyMapper::getInstance()->getOriKeyComboBox();

    ui->SetupDialog_OriginalKeyListComboBox->clear();

    const QIcon &common_icon = QKeyMapper::s_Icon_Blank;
    ui->SetupDialog_OriginalKeyListComboBox->addItem(QString());
    ui->SetupDialog_OriginalKeyListComboBox->addItem(common_icon, SEPARATOR_LONGPRESS);
    ui->SetupDialog_OriginalKeyListComboBox->addItem(common_icon, SEPARATOR_DOUBLEPRESS);
    for(int i = 1; i < orikeyComboBox->count(); i++) {
        QIcon icon = orikeyComboBox->itemIcon(i);
        QString text = orikeyComboBox->itemText(i);
        ui->SetupDialog_OriginalKeyListComboBox->addItem(icon, text);
    }
}

void QItemSetupDialog::updateMappingKeyListComboBox()
{
    const KeyListComboBox *mapkeyComboBox = QKeyMapper::getInstance()->getMapKeyComboBox();

    ui->SetupDialog_MappingKeyListComboBox->clear();

    ui->SetupDialog_MappingKeyListComboBox->addItem(QString());
    for(int i = 1; i < mapkeyComboBox->count(); i++) {
        QIcon icon = mapkeyComboBox->itemIcon(i);
        QString text = mapkeyComboBox->itemText(i);
        ui->SetupDialog_MappingKeyListComboBox->addItem(icon, text);
    }
}

bool QItemSetupDialog::isCrosshairSetupDialogVisible()
{
    if (m_CrosshairSetupDialog != Q_NULLPTR
        && m_CrosshairSetupDialog->isVisible()) {
        return true;
    }
    else {
        return false;
    }
}

void QItemSetupDialog::updateKeyRecordLineEditWithRealKeyListChanged(const QString &keycodeString, int keyupdown)
{
    // Ignore mouse left clicks when cursor is over originalKeyEditModeButton to prevent unwanted input
    if (!m_isItemSetupKeyRecordLineEdit_CapturingKey
        && (keycodeString.contains("Mouse-L") || keycodeString.contains("Mouse-R"))
        && keyupdown == KEY_DOWN) {

        // Get current mouse cursor position
        QPoint globalMousePos = QCursor::pos();

        // Get originalKeyEditModeButton's global position and size
        QPoint lineEditGlobalPos = ui->keyRecordLineEdit->mapToGlobal(QPoint(0, 0));
        QRect lineEditGlobalRect(lineEditGlobalPos, ui->keyRecordLineEdit->size());

        // Check if mouse cursor is within lineedit area
        if (!lineEditGlobalRect.contains(globalMousePos)) {
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[QKeyMapper::updateKeyLineEditWithRealKeyListChanged] Ignoring Mouse-L & Mouse-R click outside keyRecordLineEdit area";
            qDebug() << "[QKeyMapper::updateKeyLineEditWithRealKeyListChanged] Mouse pos:" << globalMousePos << "Button rect:" << lineEditGlobalRect;
#endif
            return;
        }
    }

    const QStringList pressedRealKeysSnapshot = QKeyMapper_Worker::getPressedRealKeysListRemoveMultiInputSnapshot();

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QKeyMapper::updateKeyLineEditWithRealKeyListChanged]" << keycodeString << (keyupdown == KEY_DOWN?"KeyDown":"KeyUp");
    qDebug() << "[QKeyMapper::updateKeyLineEditWithRealKeyListChanged]" << "pressedRealKeysListRemoveMultiInput ->" << pressedRealKeysSnapshot;
#endif

    // Start capturing when first key is pressed
    if (!m_isItemSetupKeyRecordLineEdit_CapturingKey && keyupdown == KEY_DOWN) {
        ui->keyRecordLineEdit->clear();
        m_isItemSetupKeyRecordLineEdit_CapturingKey = true;
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[QKeyMapper::updateKeyLineEditWithRealKeyListChanged] Start capturing keys";
#endif
    }

    if (keyupdown == KEY_DOWN) {
        // Handle key press - update the OriginalKey LineEdit display
        if (m_isItemSetupKeyRecordLineEdit_CapturingKey) {
            QStringList pressedRealKeys = pressedRealKeysSnapshot;
            pressedRealKeys.removeAll(GAMEPAD_HOME_STR);
            QString updatedOriginalKeyString = pressedRealKeys.join(SEPARATOR_PLUS);
            ui->keyRecordLineEdit->setText(updatedOriginalKeyString);

#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[QKeyMapper::updateKeyLineEditWithRealKeyListChanged] Updated OriginalKeyString :" << updatedOriginalKeyString;
#endif
        }
    }
    else { /* keyupdown == KEY_UP */
        if (m_isItemSetupKeyRecordLineEdit_CapturingKey && pressedRealKeysSnapshot.isEmpty()) {
            m_isItemSetupKeyRecordLineEdit_CapturingKey = false;
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[QKeyMapper::updateKeyLineEditWithRealKeyListChanged] End capturing keys, final OriginalKeyString:" << ui->keyRecordLineEdit->text();
#endif
        }
    }
}

void QItemSetupDialog::updateMappingKeyLineEdit(const QString &new_mappingkeystr)
{
    ui->SetupDialog_MappingKeyLineEdit->setText(new_mappingkeystr);
}

void QItemSetupDialog::updateMappingKey_KeyUpLineEdit(const QString &new_mappingkeystr)
{
    ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(new_mappingkeystr);
}

void QItemSetupDialog::syncConnectOriginalKeySelectButtons()
{
    /* OriginalKeys List Category Buttons */
    QPushButton* oriSelectKeyboardButton    = QKeyMapper::getInstance()->getOriListSelectKeyboardButton();
    QPushButton* oriSelectMouseButton       = QKeyMapper::getInstance()->getOriListSelectMouseButton();
    QPushButton* oriSelectGamepadButton     = QKeyMapper::getInstance()->getOriListSelectGamepadButton();
    QPushButton* oriSelectFunctionButton    = QKeyMapper::getInstance()->getOriListSelectFunctionButton();
    QObject::connect(oriSelectKeyboardButton,           &QPushButton::toggled, ui->oriList_SelectKeyboardButton,    &QPushButton::setChecked);
    QObject::connect(ui->oriList_SelectKeyboardButton,  &QPushButton::toggled, oriSelectKeyboardButton,             &QPushButton::setChecked);
    QObject::connect(oriSelectMouseButton,              &QPushButton::toggled, ui->oriList_SelectMouseButton,       &QPushButton::setChecked);
    QObject::connect(ui->oriList_SelectMouseButton,     &QPushButton::toggled, oriSelectMouseButton,                &QPushButton::setChecked);
    QObject::connect(oriSelectGamepadButton,            &QPushButton::toggled, ui->oriList_SelectGamepadButton,     &QPushButton::setChecked);
    QObject::connect(ui->oriList_SelectGamepadButton,   &QPushButton::toggled, oriSelectGamepadButton,              &QPushButton::setChecked);
    QObject::connect(oriSelectFunctionButton,           &QPushButton::toggled, ui->oriList_SelectFunctionButton,    &QPushButton::setChecked);
    QObject::connect(ui->oriList_SelectFunctionButton,  &QPushButton::toggled, oriSelectFunctionButton,             &QPushButton::setChecked);
}

void QItemSetupDialog::syncConnectMappingKeySelectButtons()
{
    /* MappingKeys List Category Buttons - QKeyMapper Main Window */
    QPushButton* mapSelectKeyboardButton    = QKeyMapper::getInstance()->getMapListSelectKeyboardButton();
    QPushButton* mapSelectMouseButton       = QKeyMapper::getInstance()->getMapListSelectMouseButton();
    QPushButton* mapSelectGamepadButton     = QKeyMapper::getInstance()->getMapListSelectGamepadButton();
    QPushButton* mapSelectFunctionButton    = QKeyMapper::getInstance()->getMapListSelectFunctionButton();

    /* MappingKeys List Category Buttons - QMacroListDialog Window */
    QPushButton* macroMapSelectKeyboardButton   = QMacroListDialog::getInstance()->getMapListSelectKeyboardButton();
    QPushButton* macroMapSelectMouseButton      = QMacroListDialog::getInstance()->getMapListSelectMouseButton();
    QPushButton* macroMapSelectGamepadButton    = QMacroListDialog::getInstance()->getMapListSelectGamepadButton();
    QPushButton* macroMapSelectFunctionButton   = QMacroListDialog::getInstance()->getMapListSelectFunctionButton();

    /* MappingKeys List Category Buttons - QMappingSequenceEdit Window (optional) */
    QMappingSequenceEdit *mappingSequenceEdit = QMappingSequenceEdit::getInstance();
    QPushButton* seqMapSelectKeyboardButton = mappingSequenceEdit ? mappingSequenceEdit->getMapListSelectKeyboardButton() : Q_NULLPTR;
    QPushButton* seqMapSelectMouseButton    = mappingSequenceEdit ? mappingSequenceEdit->getMapListSelectMouseButton() : Q_NULLPTR;
    QPushButton* seqMapSelectGamepadButton  = mappingSequenceEdit ? mappingSequenceEdit->getMapListSelectGamepadButton() : Q_NULLPTR;
    QPushButton* seqMapSelectFunctionButton = mappingSequenceEdit ? mappingSequenceEdit->getMapListSelectFunctionButton() : Q_NULLPTR;

    /* Sync QKeyMapper Main Window <-> QItemSetupDialog Window */
    QObject::connect(mapSelectKeyboardButton,           &QPushButton::toggled, ui->mapList_SelectKeyboardButton,    &QPushButton::setChecked);
    QObject::connect(ui->mapList_SelectKeyboardButton,  &QPushButton::toggled, mapSelectKeyboardButton,             &QPushButton::setChecked);
    QObject::connect(mapSelectMouseButton,              &QPushButton::toggled, ui->mapList_SelectMouseButton,       &QPushButton::setChecked);
    QObject::connect(ui->mapList_SelectMouseButton,     &QPushButton::toggled, mapSelectMouseButton,                &QPushButton::setChecked);
    QObject::connect(mapSelectGamepadButton,            &QPushButton::toggled, ui->mapList_SelectGamepadButton,     &QPushButton::setChecked);
    QObject::connect(ui->mapList_SelectGamepadButton,   &QPushButton::toggled, mapSelectGamepadButton,              &QPushButton::setChecked);
    QObject::connect(mapSelectFunctionButton,           &QPushButton::toggled, ui->mapList_SelectFunctionButton,    &QPushButton::setChecked);
    QObject::connect(ui->mapList_SelectFunctionButton,  &QPushButton::toggled, mapSelectFunctionButton,             &QPushButton::setChecked);

    /* Sync QKeyMapper Main Window <-> QMacroListDialog Window */
    QObject::connect(mapSelectKeyboardButton,               &QPushButton::toggled, macroMapSelectKeyboardButton,    &QPushButton::setChecked);
    QObject::connect(macroMapSelectKeyboardButton,          &QPushButton::toggled, mapSelectKeyboardButton,         &QPushButton::setChecked);
    QObject::connect(mapSelectMouseButton,                  &QPushButton::toggled, macroMapSelectMouseButton,       &QPushButton::setChecked);
    QObject::connect(macroMapSelectMouseButton,             &QPushButton::toggled, mapSelectMouseButton,            &QPushButton::setChecked);
    QObject::connect(mapSelectGamepadButton,                &QPushButton::toggled, macroMapSelectGamepadButton,     &QPushButton::setChecked);
    QObject::connect(macroMapSelectGamepadButton,           &QPushButton::toggled, mapSelectGamepadButton,          &QPushButton::setChecked);
    QObject::connect(mapSelectFunctionButton,               &QPushButton::toggled, macroMapSelectFunctionButton,    &QPushButton::setChecked);
    QObject::connect(macroMapSelectFunctionButton,          &QPushButton::toggled, mapSelectFunctionButton,         &QPushButton::setChecked);

    /* Sync QItemSetupDialog Window <-> QMacroListDialog Window */
    QObject::connect(ui->mapList_SelectKeyboardButton,      &QPushButton::toggled, macroMapSelectKeyboardButton,    &QPushButton::setChecked);
    QObject::connect(macroMapSelectKeyboardButton,          &QPushButton::toggled, ui->mapList_SelectKeyboardButton,&QPushButton::setChecked);
    QObject::connect(ui->mapList_SelectMouseButton,         &QPushButton::toggled, macroMapSelectMouseButton,       &QPushButton::setChecked);
    QObject::connect(macroMapSelectMouseButton,             &QPushButton::toggled, ui->mapList_SelectMouseButton,   &QPushButton::setChecked);
    QObject::connect(ui->mapList_SelectGamepadButton,       &QPushButton::toggled, macroMapSelectGamepadButton,     &QPushButton::setChecked);
    QObject::connect(macroMapSelectGamepadButton,           &QPushButton::toggled, ui->mapList_SelectGamepadButton, &QPushButton::setChecked);
    QObject::connect(ui->mapList_SelectFunctionButton,      &QPushButton::toggled, macroMapSelectFunctionButton,    &QPushButton::setChecked);
    QObject::connect(macroMapSelectFunctionButton,          &QPushButton::toggled, ui->mapList_SelectFunctionButton,&QPushButton::setChecked);

    // Sync with QMappingSequenceEdit if it exists. Use UniqueConnection because this function can be called multiple times.
    if (seqMapSelectKeyboardButton && seqMapSelectMouseButton && seqMapSelectGamepadButton && seqMapSelectFunctionButton) {
        /* Sync QKeyMapper Main Window <-> QMappingSequenceEdit Window */
        QObject::connect(mapSelectKeyboardButton,        &QPushButton::toggled, seqMapSelectKeyboardButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectKeyboardButton,     &QPushButton::toggled, mapSelectKeyboardButton,    &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(mapSelectMouseButton,           &QPushButton::toggled, seqMapSelectMouseButton,    &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectMouseButton,        &QPushButton::toggled, mapSelectMouseButton,       &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(mapSelectGamepadButton,         &QPushButton::toggled, seqMapSelectGamepadButton,  &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectGamepadButton,      &QPushButton::toggled, mapSelectGamepadButton,     &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(mapSelectFunctionButton,        &QPushButton::toggled, seqMapSelectFunctionButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectFunctionButton,     &QPushButton::toggled, mapSelectFunctionButton,    &QPushButton::setChecked, Qt::UniqueConnection);

        /* Sync QItemSetupDialog Window <-> QMappingSequenceEdit Window */
        QObject::connect(ui->mapList_SelectKeyboardButton,   &QPushButton::toggled, seqMapSelectKeyboardButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectKeyboardButton,         &QPushButton::toggled, ui->mapList_SelectKeyboardButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(ui->mapList_SelectMouseButton,      &QPushButton::toggled, seqMapSelectMouseButton,    &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectMouseButton,            &QPushButton::toggled, ui->mapList_SelectMouseButton,   &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(ui->mapList_SelectGamepadButton,    &QPushButton::toggled, seqMapSelectGamepadButton,  &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectGamepadButton,          &QPushButton::toggled, ui->mapList_SelectGamepadButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(ui->mapList_SelectFunctionButton,   &QPushButton::toggled, seqMapSelectFunctionButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectFunctionButton,         &QPushButton::toggled, ui->mapList_SelectFunctionButton,&QPushButton::setChecked, Qt::UniqueConnection);

        /* Sync QMacroListDialog Window <-> QMappingSequenceEdit Window */
        QObject::connect(macroMapSelectKeyboardButton,   &QPushButton::toggled, seqMapSelectKeyboardButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectKeyboardButton,     &QPushButton::toggled, macroMapSelectKeyboardButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(macroMapSelectMouseButton,      &QPushButton::toggled, seqMapSelectMouseButton,    &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectMouseButton,        &QPushButton::toggled, macroMapSelectMouseButton,  &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(macroMapSelectGamepadButton,    &QPushButton::toggled, seqMapSelectGamepadButton,  &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectGamepadButton,      &QPushButton::toggled, macroMapSelectGamepadButton,&QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(macroMapSelectFunctionButton,   &QPushButton::toggled, seqMapSelectFunctionButton, &QPushButton::setChecked, Qt::UniqueConnection);
        QObject::connect(seqMapSelectFunctionButton,     &QPushButton::toggled, macroMapSelectFunctionButton,&QPushButton::setChecked, Qt::UniqueConnection);
    }
}

QPushButton *QItemSetupDialog::getOriListSelectKeyboardButton() const
{
    return ui->oriList_SelectKeyboardButton;
}

QPushButton *QItemSetupDialog::getOriListSelectMouseButton() const
{
    return ui->oriList_SelectMouseButton;
}

QPushButton *QItemSetupDialog::getOriListSelectGamepadButton() const
{
    return ui->oriList_SelectGamepadButton;
}

QPushButton *QItemSetupDialog::getOriListSelectFunctionButton() const
{
    return ui->oriList_SelectFunctionButton;
}

QPushButton *QItemSetupDialog::getMapListSelectKeyboardButton() const
{
    return ui->mapList_SelectKeyboardButton;
}

QPushButton *QItemSetupDialog::getMapListSelectMouseButton() const
{
    return ui->mapList_SelectMouseButton;
}

QPushButton *QItemSetupDialog::getMapListSelectGamepadButton() const
{
    return ui->mapList_SelectGamepadButton;
}

QPushButton *QItemSetupDialog::getMapListSelectFunctionButton() const
{
    return ui->mapList_SelectFunctionButton;
}

bool QItemSetupDialog::matchesSourceKeyText(const QString &original, const QString &mapping, const QString &keyUp) const
{
    return ui->originalKeyLineEdit->text() == original && ui->SetupDialog_MappingKeyLineEdit->text() == mapping
        && ui->SetupDialog_MappingKey_KeyUpLineEdit->text() == keyUp;
}

QByteArray QItemSetupDialog::automationEditorFingerprint() const
{
    const QByteArray controls = QkmAutomation::windowInputFingerprint(this);
    if (controls.isEmpty() || m_isItemSetupKeyRecordLineEdit_CapturingKey) return {};
    const QJsonObject pending{{QStringLiteral("controls"), QString::fromLatin1(controls.toHex())},
        {QStringLiteral("tab"), m_TabIndex}, {QStringLiteral("row"), m_ItemRow},
        {QStringLiteral("comments"), QJsonArray::fromStringList(m_PendingMappingComments)},
        {QStringLiteral("key_up_comments"), QJsonArray::fromStringList(m_PendingMappingKeyUpComments)},
        {QStringLiteral("segments"), QJsonArray::fromStringList(m_PendingMappingKeysSegments)},
        {QStringLiteral("key_up_segments"), QJsonArray::fromStringList(m_PendingMappingKeyUpSegments)},
        {QStringLiteral("record_mode"), m_ItemSetupKeyRecordEditMode}};
    return QCryptographicHash::hash(QJsonDocument(pending).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256);
}

QString QItemSetupDialog::getOriginalKeyText()
{
    return getInstance()->ui->originalKeyLineEdit->text();
}

int QItemSetupDialog::getOriginalKeyCursorPosition()
{
    return getInstance()->ui->originalKeyLineEdit->cursorPosition();
}

void QItemSetupDialog::setOriginalKeyText(const QString &new_keytext)
{
    return getInstance()->ui->originalKeyLineEdit->setText(new_keytext);
}

QString QItemSetupDialog::getMappingKeyText()
{
    if (ITEMSETUP_EDITING_KEYUPMAPPINGKEY == s_editingMappingKeyLineEdit) {
        return getInstance()->ui->SetupDialog_MappingKey_KeyUpLineEdit->text();
    }
    else {
        return getInstance()->ui->SetupDialog_MappingKeyLineEdit->text();
    }
}

int QItemSetupDialog::getMappingKeyCursorPosition()
{
    if (ITEMSETUP_EDITING_KEYUPMAPPINGKEY == s_editingMappingKeyLineEdit) {
        return getInstance()->ui->SetupDialog_MappingKey_KeyUpLineEdit->cursorPosition();
    }
    else {
        return getInstance()->ui->SetupDialog_MappingKeyLineEdit->cursorPosition();
    }
}

void QItemSetupDialog::setMappingKeyText(const QString &new_keytext)
{
    if (ITEMSETUP_EDITING_KEYUPMAPPINGKEY == s_editingMappingKeyLineEdit) {
        return getInstance()->ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(new_keytext);
    }
    else {
        return getInstance()->ui->SetupDialog_MappingKeyLineEdit->setText(new_keytext);
    }
}

void QItemSetupDialog::setMappingKeyLineEditText(const QString &keytext)
{
    return getInstance()->ui->SetupDialog_MappingKeyLineEdit->setText(keytext);
}

void QItemSetupDialog::setMappingKey_KeyUpLineEditText(const QString &keytext)
{
    return getInstance()->ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(keytext);
}

QString QItemSetupDialog::getCurrentOriKeyListText()
{
    return getInstance()->ui->SetupDialog_OriginalKeyListComboBox->currentText();
}

QString QItemSetupDialog::getCurrentMapKeyListText()
{
    return getInstance()->ui->SetupDialog_MappingKeyListComboBox->currentText();
}

KeyListComboBox* QItemSetupDialog::getOriginalKeyListComboBox()
{
    return getInstance()->ui->SetupDialog_OriginalKeyListComboBox;
}

KeyListComboBox* QItemSetupDialog::getMappingKeyListComboBox()
{
    return getInstance()->ui->SetupDialog_MappingKeyListComboBox;
}

void QItemSetupDialog::setEditingMappingKeyLineEdit(int editing_lineedit)
{
    if (ITEMSETUP_EDITING_KEYUPMAPPINGKEY == editing_lineedit) {
        s_editingMappingKeyLineEdit = ITEMSETUP_EDITING_KEYUPMAPPINGKEY;

        getInstance()->ui->SetupDialog_MappingKey_KeyUpLineEdit->setStyleSheet("QLineEdit { border: 2px solid #546de5; }");
        getInstance()->ui->SetupDialog_MappingKeyLineEdit->setStyleSheet("");
    }
    else {
        s_editingMappingKeyLineEdit = ITEMSETUP_EDITING_MAPPINGKEY;

        getInstance()->ui->SetupDialog_MappingKeyLineEdit->setStyleSheet("QLineEdit { border: 2px solid #546de5; }");
        getInstance()->ui->SetupDialog_MappingKey_KeyUpLineEdit->setStyleSheet("");
    }
}

void QItemSetupDialog::setPendingMappingComments(const QStringList &comments)
{
    if (QItemSetupDialog *inst = getInstance()) {
        // Reconcile with current segments before storing
        QStringList currentSegs = splitMappingKeyString(
            QKeyMapper::getTrimmedMappingKeyString(inst->ui->SetupDialog_MappingKeyLineEdit->text()), SPLIT_WITH_NEXT);
        inst->m_PendingMappingComments = QKeyMapper::reconcileMappingKeyComments(currentSegs, comments, currentSegs);
        inst->m_PendingMappingKeysSegments = currentSegs;  // Save for later reconciliation
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[setPendingMappingComments] Received" << comments << "-> Reconciled:" << inst->m_PendingMappingComments
                 << "segments:" << inst->m_PendingMappingKeysSegments;
#endif
    }
}

void QItemSetupDialog::setPendingMappingKeyUpComments(const QStringList &comments)
{
    if (QItemSetupDialog *inst = getInstance()) {
        // Reconcile with current segments before storing
        QStringList currentSegs = splitMappingKeyString(
            QKeyMapper::getTrimmedMappingKeyString(inst->ui->SetupDialog_MappingKey_KeyUpLineEdit->text()), SPLIT_WITH_NEXT);
        inst->m_PendingMappingKeyUpComments = QKeyMapper::reconcileMappingKeyComments(currentSegs, comments, currentSegs);
        inst->m_PendingMappingKeyUpSegments = currentSegs;  // Save for later reconciliation
        inst->m_KeyUpEditedInSession = inst->isKeyUpEditedInSession(
            normalizeDialogMappingKeyText(inst->ui->SetupDialog_MappingKey_KeyUpLineEdit->text()));
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[setPendingMappingKeyUpComments] Received" << comments << "-> Reconciled:" << inst->m_PendingMappingKeyUpComments
                 << "segments:" << inst->m_PendingMappingKeyUpSegments;
#endif
    }
}

QLineEdit *QItemSetupDialog::getKeyRecordLineEdit()
{
    return ui->keyRecordLineEdit;
}

#if 0
QPair<QString, QStringList> QItemSetupDialog::extractSendTextWithBracketBalancing(const QString &mappingKey, const QRegularExpression &sendtext_regex)
{
    QStringList sendTextParts;
    QString tempMappingKey = mappingKey;
    int currentPos = 0;
    int replacementIndex = 0;

    while (currentPos < mappingKey.length()) {
        QRegularExpressionMatch match = sendtext_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        // Check if brackets are balanced in the captured content
        QString functionName = match.captured(1);   // "SendText" or "PasteText"
        QString captured = match.captured(2);       // Text content
        int bracketCount = 0;
        bool isBalanced = true;

        for (const QChar &ch : std::as_const(captured)) {
            if (ch == '(') bracketCount++;
            else if (ch == ')') bracketCount--;
            if (bracketCount < 0) {
                isBalanced = false;
                break;
            }
        }
        isBalanced = isBalanced && (bracketCount == 0);

        if (isBalanced) {
            // Brackets are balanced, use this match
            QString placeholder = QString("__SENDTEXT_PLACEHOLDER_%1__").arg(replacementIndex++);
            sendTextParts.append(match.captured(0)); // Store the entire SendText(...) or PasteText(...) part
            tempMappingKey.replace(match.captured(0), placeholder);
            currentPos = match.capturedEnd();
        } else {
            // Brackets not balanced, try to find the correct closing bracket
            int startPos = match.capturedStart();
            // Skip function name length: "SendText" = 8, "PasteText" = 9
            int skipLength = functionName.length();
            int openPos = mappingKey.indexOf('(', startPos + skipLength);
            if (openPos != -1) {
                int closePos = openPos + 1;
                int depth = 1;

                while (closePos < mappingKey.length() && depth > 0) {
                    if (mappingKey[closePos] == '(') depth++;
                    else if (mappingKey[closePos] == ')') depth--;
                    closePos++;
                }

                if (depth == 0) {
                    // Found balanced brackets
                    QString fullMatch = mappingKey.mid(startPos, closePos - startPos);
                    QString placeholder = QString("__SENDTEXT_PLACEHOLDER_%1__").arg(replacementIndex++);
                    sendTextParts.append(fullMatch);
                    tempMappingKey.replace(fullMatch, placeholder);
                    currentPos = closePos;
                } else {
                    // Still unbalanced, move past this match
                    currentPos = match.capturedEnd();
                }
            } else {
                currentPos = match.capturedEnd();
            }
        }
    }

    return qMakePair(tempMappingKey, sendTextParts);
}
#endif

QPair<QString, QStringList> QItemSetupDialog::extractSpecialPatternsWithBracketBalancing(const QString &mappingKey, const QRegularExpression &sendtext_regex, const QRegularExpression &run_regex, const QRegularExpression &switchtab_regex, const QRegularExpression &keysequencebreak_regex, const QRegularExpression &keysequencetoggle_regex, const QRegularExpression &keysequencepause_regex, const QRegularExpression &keysequencecontinue_regex, const QRegularExpression &unlock_regex, const QRegularExpression &showfbutton_regex, const QRegularExpression &hidefbutton_regex, const QRegularExpression &setvolume_regex, const QRegularExpression &repeat_regex, const QRegularExpression &onlyonce_regex, const QRegularExpression &macro_regex)
{
    QStringList preservedParts;
    QString tempMappingKey = mappingKey;

    // Create a list of all matches (SendText, Run, SwitchTab, KeySequence controls, Unlock, SetVolume, Repeat, and Macro) with their positions
    struct MatchInfo {
        int start;
        int end;
        QString content;
        QString type; // "sendtext", "run", "switchtab", "switchtab_save", "keysequencebreak", "keysequencetoggle", "keysequencepause", "keysequencecontinue", "unlock", "setvolume", "repeat", "onlyonce", "macro", or "universalmacro"
    };

    QList<MatchInfo> allMatches;

    // Find all SendText matches
    int currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (sendtext_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = sendtext_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        // Check if brackets are balanced in the captured content for SendText/PasteText
        QString functionName = match.captured(1);   // "SendText" or "PasteText"
        QString captured = match.captured(2);       // Text content
        int bracketCount = 0;
        bool isBalanced = true;

        for (const QChar &ch : std::as_const(captured)) {
            if (ch == '(') bracketCount++;
            else if (ch == ')') bracketCount--;
            if (bracketCount < 0) {
                isBalanced = false;
                break;
            }
        }
        isBalanced = isBalanced && (bracketCount == 0);

        if (isBalanced) {
            // Brackets are balanced, use this match
            MatchInfo info;
            info.start = match.capturedStart();
            info.end = match.capturedEnd();
            info.content = match.captured(0);
            info.type = "sendtext";  // Keep type as "sendtext" for both SendText and PasteText
            allMatches.append(info);
            currentPos = match.capturedEnd();
        } else {
            // Brackets not balanced, try to find the correct closing bracket
            int startPos = match.capturedStart();
            // Skip function name length: "SendText" = 8, "PasteText" = 9
            int skipLength = functionName.length();
            int openPos = mappingKey.indexOf('(', startPos + skipLength);
            if (openPos != -1) {
                int closePos = openPos + 1;
                int depth = 1;

                while (closePos < mappingKey.length() && depth > 0) {
                    if (mappingKey[closePos] == '(') depth++;
                    else if (mappingKey[closePos] == ')') depth--;
                    closePos++;
                }

                if (depth == 0) {
                    // Found balanced brackets
                    MatchInfo info;
                    info.start = startPos;
                    info.end = closePos;
                    info.content = mappingKey.mid(startPos, closePos - startPos);
                    info.type = "sendtext";
                    allMatches.append(info);
                    currentPos = closePos;
                } else {
                    // Still unbalanced, move past this match
                    currentPos = match.capturedEnd();
                }
            } else {
                currentPos = match.capturedEnd();
            }
        }
    }

    // Find all Run matches (need bracket balancing like SendText)
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (run_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = run_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        // Check if brackets are balanced in the captured content for Run
        QString captured = match.captured(1);
        int bracketCount = 0;
        bool isBalanced = true;

        for (const QChar &ch : std::as_const(captured)) {
            if (ch == '(') bracketCount++;
            else if (ch == ')') bracketCount--;
            if (bracketCount < 0) {
                isBalanced = false;
                break;
            }
        }
        isBalanced = isBalanced && (bracketCount == 0);

        if (isBalanced) {
            // Brackets are balanced, use this match
            MatchInfo info;
            info.start = match.capturedStart();
            info.end = match.capturedEnd();
            info.content = match.captured(0);
            info.type = "run";
            allMatches.append(info);
            currentPos = match.capturedEnd();
        } else {
            // Brackets not balanced, try to find the correct closing bracket
            int startPos = match.capturedStart();
            int openPos = mappingKey.indexOf('(', startPos + 3); // Skip "Run"
            if (openPos != -1) {
                int closePos = openPos + 1;
                int depth = 1;

                while (closePos < mappingKey.length() && depth > 0) {
                    if (mappingKey[closePos] == '(') depth++;
                    else if (mappingKey[closePos] == ')') depth--;
                    closePos++;
                }

                if (depth == 0) {
                    // Found balanced brackets
                    MatchInfo info;
                    info.start = startPos;
                    info.end = closePos;
                    info.content = mappingKey.mid(startPos, closePos - startPos);
                    info.type = "run";
                    allMatches.append(info);
                    currentPos = closePos;
                } else {
                    // Still unbalanced, move past this match
                    currentPos = match.capturedEnd();
                }
            } else {
                currentPos = match.capturedEnd();
            }
        }
    }

    // Find all SwitchTab matches (need bracket balancing like Run)
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (switchtab_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = switchtab_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        // Check if brackets are balanced in the captured content for SwitchTab
        // Note: For new pattern SwitchTab(💾)?\((.+?)\), captured(1) is optional 💾, captured(2) is content
        QString captured = match.captured(2);
        int bracketCount = 0;
        bool isBalanced = true;

        for (const QChar &ch : std::as_const(captured)) {
            if (ch == '(') bracketCount++;
            else if (ch == ')') bracketCount--;
            if (bracketCount < 0) {
                isBalanced = false;
                break;
            }
        }
        isBalanced = isBalanced && (bracketCount == 0);

        if (isBalanced) {
            // Brackets are balanced, use this match
            MatchInfo info;
            info.start = match.capturedStart();
            info.end = match.capturedEnd();
            info.content = match.captured(0);
            // Distinguish between SwitchTab(...) and SwitchTab💾(...) to preserve original format
            if (!match.captured(1).isEmpty()) {
                info.type = "switchtab_save"; // SwitchTab💾(...) format
            } else {
                info.type = "switchtab"; // SwitchTab(...) format
            }
            allMatches.append(info);
            currentPos = match.capturedEnd();
        } else {
            // Brackets not balanced, try to find the correct closing bracket
            int startPos = match.capturedStart();
            // Find the first opening bracket in the matched text (after "SwitchTab" with or without 💾)
            QString matchedText = match.captured(0);
            int openPos = matchedText.indexOf('(');
            if (openPos != -1) {
                openPos += startPos; // Convert to absolute position
                int closePos = openPos + 1;
                int depth = 1;

                while (closePos < mappingKey.length() && depth > 0) {
                    if (mappingKey[closePos] == '(') depth++;
                    else if (mappingKey[closePos] == ')') depth--;
                    closePos++;
                }

                if (depth == 0) {
                    // Found balanced brackets
                    MatchInfo info;
                    info.start = startPos;
                    info.end = closePos;
                    info.content = mappingKey.mid(startPos, closePos - startPos);
                    // Distinguish between SwitchTab(...) and SwitchTab💾(...) to preserve original format
                    if (!match.captured(1).isEmpty()) {
                        info.type = "switchtab_save"; // SwitchTab💾(...) format
                    } else {
                        info.type = "switchtab"; // SwitchTab(...) format
                    }
                    allMatches.append(info);
                    currentPos = closePos;
                } else {
                    // Still unbalanced, move past this match
                    currentPos = match.capturedEnd();
                }
            } else {
                currentPos = match.capturedEnd();
            }
        }
    }

    // Find all Unlock matches (simple pattern without bracket balancing issues)
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (unlock_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = unlock_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        // Unlock pattern is simple: Unlock(...) with no nested brackets expected
        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "unlock";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    // Find all ShowFButton matches (simple pattern without bracket balancing issues)
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (showfbutton_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = showfbutton_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "showfbutton";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    // Find all HideFButton matches (simple pattern without bracket balancing issues)
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (hidefbutton_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = hidefbutton_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "hidefbutton";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    // Find all targeted KeySequence control matches (simple pattern without bracket balancing issues)
    // Note: only the bracket forms are handled here; bare control keywords are intentionally not preserved.
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (keysequencebreak_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = keysequencebreak_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "keysequencebreak";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (keysequencetoggle_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = keysequencetoggle_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "keysequencetoggle";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (keysequencepause_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = keysequencepause_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "keysequencepause";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (keysequencecontinue_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = keysequencecontinue_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "keysequencecontinue";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    // Find all SetVolume matches (simple pattern without bracket balancing issues)
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (setvolume_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = setvolume_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        // SetVolume pattern is simple: SetVolume(...) with no nested brackets expected
        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        info.type = "setvolume";
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    // Find all Repeat{...}x... matches with brace balancing
    // Note: Unlike SendText/Run, we don't modify the content, just preserve the whole pattern during splitting
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (repeat_regex.pattern().isEmpty()) {
            break;
        }

        // Find "Repeat{" pattern start
        int repeatStart = mappingKey.indexOf("Repeat{", currentPos);
        if (repeatStart == -1) {
            break;
        }

        // Find the matching closing brace with balance checking
        int bracePos = repeatStart + 7; // Position after "Repeat{"
        int depth = 1;
        while (bracePos < mappingKey.length() && depth > 0) {
            if (mappingKey[bracePos] == '{') depth++;
            else if (mappingKey[bracePos] == '}') depth--;
            bracePos++;
        }

        if (depth == 0) {
            // Found balanced braces, now look for the "x<count>" part
            // Note: Don't use ^ anchor because we're matching from an offset position
            static const QRegularExpression countPattern(R"(x(\d+))");
            QRegularExpressionMatch countMatch = countPattern.match(mappingKey, bracePos);

            if (countMatch.hasMatch()) {
                // Complete Repeat{...}x<count> pattern found
                MatchInfo info;
                info.start = repeatStart;
                info.end = countMatch.capturedEnd();
                info.content = mappingKey.mid(repeatStart, info.end - repeatStart);
                info.type = "repeat";
                allMatches.append(info);
                currentPos = info.end;
            } else {
                // No valid "x<count>" found, move past this Repeat{
                currentPos = bracePos;
            }
        } else {
            // Unbalanced braces, move past this Repeat{
            currentPos = repeatStart + 7;
        }
    }

    // Find all OnlyOnce{...}x... matches with brace balancing
    // Note: Unlike SendText/Run, we don't modify the content, just preserve the whole pattern during splitting
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (onlyonce_regex.pattern().isEmpty()) {
            break;
        }

        // Find "OnlyOnce{" pattern start
        int onlyonceStart = mappingKey.indexOf("OnlyOnce{", currentPos);
        if (onlyonceStart == -1) {
            break;
        }

        // Find the matching closing brace with balance checking
        int bracePos = onlyonceStart + 9; // Position after "OnlyOnce{"
        int depth = 1;
        while (bracePos < mappingKey.length() && depth > 0) {
            if (mappingKey[bracePos] == '{') depth++;
            else if (mappingKey[bracePos] == '}') depth--;
            bracePos++;
        }

        if (depth == 0) {
            // Found balanced braces, now look for the optional "x<count>" part
            static const QRegularExpression countPattern(R"(x(\d+))");
            QRegularExpressionMatch countMatch = countPattern.match(mappingKey, bracePos);

            MatchInfo info;
            info.start = onlyonceStart;
            if (countMatch.hasMatch()) {
                info.end = countMatch.capturedEnd();
            }
            else {
                info.end = bracePos;
            }
            info.content = mappingKey.mid(onlyonceStart, info.end - onlyonceStart);
            info.type = "onlyonce";
            allMatches.append(info);
            currentPos = info.end;
        } else {
            // Unbalanced braces, move past this OnlyOnce{
            currentPos = onlyonceStart + 9;
        }
    }

    // Find all Macro(...) and UniversalMacro(...) matches
    // Pattern: Macro(name) or Macro(name)x<count> or UniversalMacro(name) or UniversalMacro(name)x<count>
    currentPos = 0;
    while (currentPos < mappingKey.length()) {
        if (macro_regex.pattern().isEmpty()) {
            break;
        }

        QRegularExpressionMatch match = macro_regex.match(mappingKey, currentPos);
        if (!match.hasMatch()) {
            break;
        }

        // Macro/UniversalMacro pattern is simple with no nested brackets expected
        MatchInfo info;
        info.start = match.capturedStart();
        info.end = match.capturedEnd();
        info.content = match.captured(0);
        // Determine if it's Macro or UniversalMacro based on the captured group(1)
        if (!match.captured(1).isEmpty()) {
            info.type = "universalmacro"; // UniversalMacro(...) format
        } else {
            info.type = "macro"; // Macro(...) format
        }
        allMatches.append(info);
        currentPos = match.capturedEnd();
    }

    // Sort matches by start position
    std::sort(allMatches.begin(), allMatches.end(), [](const MatchInfo &a, const MatchInfo &b) {
        return a.start < b.start;
    });

    // Remove overlapping matches (keep the outermost/first match)
    // This handles cases like: Repeat{Run(...)»SendText(...)»A}x2
    // where Run(...) and SendText(...) are inside Repeat{...}
    QList<MatchInfo> filteredMatches;
    for (int i = 0; i < allMatches.size(); ++i) {
        bool isOverlapped = false;
        for (int j = 0; j < filteredMatches.size(); ++j) {
            // Check if current match is completely inside a previously added match
            if (allMatches[i].start >= filteredMatches[j].start && allMatches[i].end <= filteredMatches[j].end) {
                isOverlapped = true;
                break;
            }
            // Check if current match overlaps with a previously added match
            if (allMatches[i].start < filteredMatches[j].end && allMatches[i].end > filteredMatches[j].start) {
                isOverlapped = true;
                break;
            }
        }
        if (!isOverlapped) {
            filteredMatches.append(allMatches[i]);
        }
    }
    allMatches = filteredMatches;

    // Store content in order and create a map for placeholder-to-content mapping
    static QRegularExpression simplified_regex(R"([\r\n]+)");
    static QRegularExpression whitespace_reg(R"(\s+)");
    preservedParts.clear();
    for (int i = 0; i < allMatches.size(); ++i) {
        QString content = allMatches[i].content;

        // Apply custom simplified() to Run(...) and SwitchTab(...) content only, keep SendText(...) unchanged
        if (allMatches[i].type == "run") {
            // Extract the content inside Run(...) and apply custom simplified()
            // Format: Run(content) -> find content between first ( and last )
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent.replace(simplified_regex, " ");
                QString simplifiedInnerContent = innerContent.trimmed();
                content = QString("%1(%2)").arg(RUN_STR, simplifiedInnerContent);
            }
        }
        else if (allMatches[i].type == "switchtab") {
            // Extract the content inside SwitchTab(...) and apply custom simplified()
            // Format: SwitchTab(content) -> find content between first ( and last )
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent.replace(simplified_regex, " ");
                // Don't trim to preserve user's spacing - only replace line breaks
                content = QString("%1(%2)").arg(SWITCHTAB_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "switchtab_save") {
            // Extract the content inside SwitchTab💾(...) and apply custom simplified()
            // Format: SwitchTab💾(content) -> find content between first ( and last )
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent.replace(simplified_regex, " ");
                // Don't trim to preserve user's spacing - only replace line breaks
                content = QString("%1(%2)").arg(SWITCHTAB_SAVE_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "unlock") {
            // Extract the content inside Unlock(...) and apply custom simplified()
            // Format: Unlock(content) -> find content between first ( and last )
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent = innerContent.simplified();
                innerContent.remove(whitespace_reg);
                content = QString("%1(%2)").arg(UNLOCK_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "showfbutton") {
            // Extract the content inside ShowFButton(...) and apply Unlock-aligned normalization
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent = innerContent.simplified();
                innerContent.remove(whitespace_reg);
                content = QString("%1(%2)").arg(SHOWFBUTTON_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "hidefbutton") {
            // Extract the content inside HideFButton(...) and apply Unlock-aligned normalization
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent = innerContent.simplified();
                innerContent.remove(whitespace_reg);
                content = QString("%1(%2)").arg(HIDEFBUTTON_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "keysequencebreak") {
            // Extract the content inside KeySequenceBreak(...) and apply Unlock-aligned normalization
            // Format: KeySequenceBreak(content) -> simplified + remove whitespace
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent = innerContent.simplified();
                innerContent.remove(whitespace_reg);
                content = QString("%1(%2)").arg(KEYSEQUENCEBREAK_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "keysequencetoggle") {
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent = innerContent.simplified();
                innerContent.remove(whitespace_reg);
                content = QString("%1(%2)").arg(KEYSEQUENCETOGGLE_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "keysequencepause") {
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent = innerContent.simplified();
                innerContent.remove(whitespace_reg);
                content = QString("%1(%2)").arg(KEYSEQUENCEPAUSE_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "keysequencecontinue") {
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            if (firstParen != -1 && lastParen != -1 && firstParen < lastParen) {
                QString innerContent = content.mid(firstParen + 1, lastParen - firstParen - 1);
                innerContent = innerContent.simplified();
                innerContent.remove(whitespace_reg);
                content = QString("%1(%2)").arg(KEYSEQUENCECONTINUE_STR, innerContent);
            }
        }
        else if (allMatches[i].type == "setvolume") {
            // SetVolume(...) content remains unchanged as it has strict format validation
            // Format: SetVolume(numeric_value) - no whitespace manipulation needed
        }
        else if (allMatches[i].type == "repeat") {
            // Repeat{...}x... needs recursive processing to remove whitespace from inner mapping keys
            // Extract the pattern: Repeat{inner_content}x<count>
            static QRegularExpression repeatPattern(REGEX_PATTERN_REPEAT);
            QRegularExpressionMatch repeatMatch = repeatPattern.match(content);

            if (repeatMatch.hasMatch()) {
                QString innerContent = repeatMatch.captured(1);  // Extract {...} content
                QString repeatCount = repeatMatch.captured(2);   // Extract x<count>

#if 0
                // Normalize whitespace between keywords and their brackets before recursive processing
                // This ensures regex patterns can match correctly: "SendText  (" -> "SendText("
                static QRegularExpression keywordSpacesRegex(R"((SendText|Run|SwitchTab💾|SwitchTab|Unlock|SetVolume|Repeat)\s+([({]))");
                innerContent.replace(keywordSpacesRegex, R"(\1\2)");
#endif

                // Recursively process inner content to handle nested Repeat and remove whitespace
                QPair<QString, QStringList> innerResult = extractSpecialPatternsWithBracketBalancing(
                    innerContent, sendtext_regex, run_regex, switchtab_regex, keysequencebreak_regex,
                    keysequencetoggle_regex, keysequencepause_regex, keysequencecontinue_regex, unlock_regex,
                    showfbutton_regex, hidefbutton_regex, setvolume_regex, repeat_regex, onlyonce_regex, macro_regex
                );
                QString processedInner = innerResult.first;
                QStringList innerPreservedParts = innerResult.second;

                // Remove whitespace from the processed inner content
                static QRegularExpression whitespace_reg(R"(\s+)");
                processedInner.remove(whitespace_reg);

                // Restore preserved parts in inner content
                for (int j = 0; j < innerPreservedParts.size(); ++j) {
                    QString innerPlaceholder = QString("__PRESERVED_PLACEHOLDER_%1__").arg(j);
                    processedInner.replace(innerPlaceholder, innerPreservedParts[j]);
                }

                // Reconstruct the Repeat pattern with processed inner content
                content = QString("Repeat{%1}x%2").arg(processedInner, repeatCount);
            }
            // If pattern doesn't match, keep original content unchanged
        }
        else if (allMatches[i].type == "onlyonce") {
            // OnlyOnce{...}x... needs recursive processing to remove whitespace from inner mapping keys
            // Extract the pattern: OnlyOnce{inner_content}x<count>
            static QRegularExpression onlyoncePattern(REGEX_PATTERN_ONLYONCE);
            QRegularExpressionMatch onlyonceMatch = onlyoncePattern.match(content);

            if (onlyonceMatch.hasMatch()) {
                QString innerContent = onlyonceMatch.captured(1);  // Extract {...} content
                QString repeatCount = onlyonceMatch.captured(2);   // Optional x<count>

                // Recursively process inner content to handle nested Repeat/OnlyOnce and remove whitespace
                QPair<QString, QStringList> innerResult = extractSpecialPatternsWithBracketBalancing(
                    innerContent, sendtext_regex, run_regex, switchtab_regex, keysequencebreak_regex,
                    keysequencetoggle_regex, keysequencepause_regex, keysequencecontinue_regex, unlock_regex,
                    showfbutton_regex, hidefbutton_regex, setvolume_regex, repeat_regex, onlyonce_regex, macro_regex
                );
                QString processedInner = innerResult.first;
                QStringList innerPreservedParts = innerResult.second;

                // Remove whitespace from the processed inner content
                static QRegularExpression whitespace_reg(R"(\s+)");
                processedInner.remove(whitespace_reg);

                // Restore preserved parts in inner content
                for (int j = 0; j < innerPreservedParts.size(); ++j) {
                    QString innerPlaceholder = QString("__PRESERVED_PLACEHOLDER_%1__").arg(j);
                    processedInner.replace(innerPlaceholder, innerPreservedParts[j]);
                }

                // Reconstruct the OnlyOnce pattern with processed inner content
                if (repeatCount.isEmpty()) {
                    content = QString("OnlyOnce{%1}").arg(processedInner);
                }
                else {
                    content = QString("OnlyOnce{%1}x%2").arg(processedInner, repeatCount);
                }
            }
            // If pattern doesn't match, keep original content unchanged
        }
        else if (allMatches[i].type == "macro") {
            // Macro(...) content - remove whitespace from macro name
            // Format: Macro(macroName) or Macro(macroName)x<count>
            static QRegularExpression macroPattern(REGEX_PATTERN_MACRO);
            QRegularExpressionMatch macroMatch = macroPattern.match(content);
            if (macroMatch.hasMatch()) {
                QString macroName = macroMatch.captured(2).simplified();
                macroName.remove(whitespace_reg);
                QString repeatCount = macroMatch.captured(3);
                if (repeatCount.isEmpty()) {
                    content = QString("%1(%2)").arg(MACRO_STR, macroName);
                } else {
                    content = QString("%1(%2)x%3").arg(MACRO_STR, macroName, repeatCount);
                }
            }
        }
        else if (allMatches[i].type == "universalmacro") {
            // UniversalMacro(...) content - remove whitespace from macro name
            // Format: UniversalMacro(macroName) or UniversalMacro(macroName)x<count>
            static QRegularExpression macroPattern(REGEX_PATTERN_MACRO);
            QRegularExpressionMatch macroMatch = macroPattern.match(content);
            if (macroMatch.hasMatch()) {
                QString macroName = macroMatch.captured(2).simplified();
                macroName.remove(whitespace_reg);
                QString repeatCount = macroMatch.captured(3);
                if (repeatCount.isEmpty()) {
                    content = QString("%1(%2)").arg(UNIVERSAL_MACRO_STR, macroName);
                } else {
                    content = QString("%1(%2)x%3").arg(UNIVERSAL_MACRO_STR, macroName, repeatCount);
                }
            }
        }
        // SendText(...) content remains completely unchanged

        preservedParts.append(content);
    }

    // Replace all matches with placeholders (from end to start to maintain positions)
    for (int i = allMatches.size() - 1; i >= 0; --i) {
        const MatchInfo &info = allMatches[i];
        QString placeholder = QString("__PRESERVED_PLACEHOLDER_%1__").arg(i);
        tempMappingKey.replace(info.start, info.end - info.start, placeholder);
    }

    return qMakePair(tempMappingKey, preservedParts);
}

#ifndef CLOSE_SETUPDIALOG_ONDATACHANGED
bool QItemSetupDialog::event(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange) {
        if (!isActiveWindow()) {
            if (isCrosshairSetupDialogVisible()
                || QKeyMapper::isSelectColorDialogVisible()) {
            }
            else {
                close();
            }
        }
    }
    return QDialog::event(event);
}
#endif

void QItemSetupDialog::closeEvent(QCloseEvent *event)
{
    m_ItemSetupKeyRecordEditMode = QKeyMapperConstants::KEYRECORD_EDITMODE_CAPTURE;
    m_isItemSetupKeyRecordLineEdit_CapturingKey = false;
    ui->keyRecordLineEdit->clear();
    ui->keyRecordLineEdit->setReadOnly(true);

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QItemSetupDialog::closeEvent]" << "Item Row initialize to -1, Tab Index initialize to -1";
#endif
    m_ItemRow = -1;
    m_TabIndex = -1;
    m_PendingMappingComments.clear();
    m_PendingMappingKeyUpComments.clear();
    m_PendingMappingKeysSegments.clear();
    m_PendingMappingKeyUpSegments.clear();
    m_InitialKeyUpNormalized.clear();
    m_InitialKeyUpComments.clear();
    m_KeyUpEditedInSession = false;

    QWidget *focusedWidget = focusWidget();
    if (focusedWidget && focusedWidget != this) {
        focusedWidget->clearFocus();
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[QItemSetupDialog::closeEvent]" << "Clear current Focus on closed.";
#endif
    }

    int mappingsequence_edittype = QMappingSequenceEdit::getInstance()->getMappingSequenceEditType();
    if (mappingsequence_edittype == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS
        || mappingsequence_edittype == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS_KEYUP) {
        QKeyMapper::getInstance()->closeMappingSequenceEdit();
    }

    emit QKeyMapper::getInstance()->setupDialogClosed_Signal();

    QDialog::closeEvent(event);
}

void QItemSetupDialog::showEvent(QShowEvent *event)
{
    if (m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
        m_IsRefreshingPassiveUI = true;
        const auto restoreRefreshing = qScopeGuard([this]() {
            m_IsRefreshingPassiveUI = false;
        });

        const MAP_KEYDATA &sourceRow = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
        const bool isSpecialVJoySource = QKeyMapper_Worker::parseSpecialVJoyOriginalKey(sourceRow.Original_Key);
        MAP_KEYDATA keymapdata = sourceRow;
        if (isSpecialVJoySource) {
            QKeyMapper::normalizeSpecialVJoyIneligibleRowAttributes(keymapdata);
        }
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[QItemSetupDialog::showEvent]" << "Load Key Mapping Data[" << m_ItemRow << "] ->" << keymapdata;
#endif

        /* Load Index String */
        ui->indexValueLineEdit->setText(formatItemIndexValueText(m_TabIndex, m_ItemRow));

        /* Load Original Key String */
        QString originalkey_str = keymapdata.Original_Key;
        ui->originalKeyLineEdit->setText(originalkey_str);

        /* Load Mapping Keys String */
        QString mappingkeys_str = keymapdata.Mapping_Keys.join(SEPARATOR_NEXTARROW);
        ui->SetupDialog_MappingKeyLineEdit->setText(mappingkeys_str);

        /* Load KeyUp MappingKeys String */
        QString displayedKeyUpStr;
        if (keymapdata.MappingKeys_KeyUp.isEmpty()) {
            keymapdata.MappingKeys_KeyUp = keymapdata.Mapping_Keys;
            displayedKeyUpStr = mappingkeys_str;
            ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(mappingkeys_str);
        }
        else {
            displayedKeyUpStr = keymapdata.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW);
            ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(displayedKeyUpStr);
        }
        resetKeyUpEditSessionBaseline(displayedKeyUpStr, sourceRow.MappingKeys_KeyUp_Comments);

        /* Load Note String */
        ui->itemNoteLineEdit->setText(keymapdata.Note);

        /* Load Disabled */
        if (true == keymapdata.Disabled) {
            ui->disabledCheckBox->setChecked(true);
        }
        else {
            ui->disabledCheckBox->setChecked(false);
        }

        /* Load Burst */
        if (true == keymapdata.Burst) {
            ui->burstCheckBox->setChecked(true);
        }
        else {
            ui->burstCheckBox->setChecked(false);
        }

        /* Load Burst press time */
        if (BURST_TIME_MIN <= keymapdata.BurstPressTime && keymapdata.BurstPressTime <= BURST_TIME_MAX) {
            ui->burstpressSpinBox->setValue(keymapdata.BurstPressTime);
        }
        else {
            ui->burstpressSpinBox->setValue(BURST_PRESS_TIME_DEFAULT);
        }

        /* Load Burst release time */
        if (BURST_TIME_MIN <= keymapdata.BurstReleaseTime && keymapdata.BurstReleaseTime <= BURST_TIME_MAX) {
            ui->burstreleaseSpinBox->setValue(keymapdata.BurstReleaseTime);
        }
        else {
            ui->burstreleaseSpinBox->setValue(BURST_RELEASE_TIME_DEFAULT);
        }

        /* Load Lock */
        if (true == keymapdata.Lock) {
            ui->lockCheckBox->setChecked(true);
            ui->mappingKeyUnlockCheckBox->setEnabled(true);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(true);
        }
        else {
            ui->lockCheckBox->setChecked(false);
            ui->mappingKeyUnlockCheckBox->setEnabled(false);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
        }

        /* Load MappingKeyUnlock */
        if (true == keymapdata.MappingKeyUnlock) {
            ui->mappingKeyUnlockCheckBox->setChecked(true);
        }
        else {
            ui->mappingKeyUnlockCheckBox->setChecked(false);
        }

        /* Load DisableOriginalKeyUnlock */
        if (true == keymapdata.DisableOriginalKeyUnlock) {
            ui->disableOriginalKeyUnlockCheckBox->setChecked(true);
        }
        else {
            ui->disableOriginalKeyUnlockCheckBox->setChecked(false);
        }

        /* Load DisableFnKeySwitchCheckBox */
        if (true == keymapdata.DisableFnKeySwitch) {
            ui->disableFnKeySwitchCheckBox->setChecked(true);
        }
        else {
            ui->disableFnKeySwitchCheckBox->setChecked(false);
        }

        /* Load SendMappingKeyMethod State */
        if (SENDMAPPINGKEY_METHOD_SENDMESSAGE == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDMESSAGE);
        }
        else if (SENDMAPPINGKEY_METHOD_FAKERINPUT == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_FAKERINPUT);
        }
        else if (SENDMAPPINGKEY_METHOD_IBINPUT == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_IBINPUT);
        }
        else {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDINPUT);
        }

        /* Load FixedVKeyCode */
        if (FIXED_VIRTUAL_KEY_CODE_MIN <= keymapdata.FixedVKeyCode && keymapdata.FixedVKeyCode <= FIXED_VIRTUAL_KEY_CODE_MAX) {
            ui->fixedVKeyCodeSpinBox->setValue(keymapdata.FixedVKeyCode);
        }
        else {
            ui->fixedVKeyCodeSpinBox->setValue(FIXED_VIRTUAL_KEY_CODE_NONE);
        }

        /* Load Axis Override (Mouse Move Speed / Mouse2vJoy Sensitivity) */
        refreshAxisOverrideUI();

        /* Load PasteTextMode State */
        if (PASTETEXT_MODE_CTRLV == keymapdata.PasteTextMode) {
            ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_CTRLV);
        }
        else {
            ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_SHIFTINSERT);
        }

        /* Load SendTiming State */
        if (SENDTIMING_KEYDOWN == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN);
        }
        else if (SENDTIMING_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYUP);
        }
        else if (SENDTIMING_KEYDOWN_AND_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN_AND_KEYUP);
        }
        else if (SENDTIMING_NORMAL_AND_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL_AND_KEYUP);
        }
        else {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
        }

        bool isSendTimingValid = QKeyMapper::validateSendTimingByKeyMapData(keymapdata);
        if (!isSendTimingValid) {
            if (!isSpecialVJoySource) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].SendTiming = SENDTIMING_NORMAL;
            }
            keymapdata.SendTiming = SENDTIMING_NORMAL;
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
            ui->sendTimingComboBox->setEnabled(false);
        }
        else {
            ui->sendTimingComboBox->setEnabled(true);
        }

        updateKeyUpMappingEnabledState();

        /* Only SENDTIMING_NORMAL enable KeySeqHoldDown */
        if (!isSpecialVJoySource && SENDTIMING_NORMAL == keymapdata.SendTiming) {
            if (isKeySequence(keymapdata.Mapping_Keys)) {
                ui->keySeqHoldDownCheckBox->setEnabled(true);
            }
            else {
                ui->keySeqHoldDownCheckBox->setEnabled(false);
                keymapdata.KeySeqHoldDown = false;
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
            }
        }
        else {
            ui->keySeqHoldDownCheckBox->setEnabled(false);
            keymapdata.KeySeqHoldDown = false;
            if (!isSpecialVJoySource) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
            }
        }

        /* Update CheckCombKeyOrder Enable Status & Load CheckCombKeyOrder Status */
        if (keymapdata.Original_Key.contains(SEPARATOR_PLUS)) {
            ui->checkCombKeyOrderCheckBox->setEnabled(true);
        }
        else {
            ui->checkCombKeyOrderCheckBox->setEnabled(false);
        }
        if (true == keymapdata.CheckCombKeyOrder) {
            ui->checkCombKeyOrderCheckBox->setChecked(true);
        }
        else {
            ui->checkCombKeyOrderCheckBox->setChecked(false);
        }

        /* Load Unbreakable */
        if (true == keymapdata.Unbreakable) {
            ui->unbreakableCheckBox->setChecked(true);
        }
        else {
            ui->unbreakableCheckBox->setChecked(false);
        }

        /* Load PassThrough Status */
        if (true == keymapdata.PassThrough) {
            ui->passThroughCheckBox->setChecked(true);
        }
        else {
            ui->passThroughCheckBox->setChecked(false);
        }

        /* Load KeySequenceHoldDown Status */
        if (true == keymapdata.KeySeqHoldDown) {
            ui->keySeqHoldDownCheckBox->setChecked(true);
        }
        else {
            ui->keySeqHoldDownCheckBox->setChecked(false);
        }

        /* Load RepeatMode Status */
        if (REPEAT_MODE_BYKEY == keymapdata.RepeatMode) {
            ui->repeatByKeyCheckBox->setChecked(true);
            ui->repeatByTimesCheckBox->setChecked(false);
        }
        else if (REPEAT_MODE_BYTIMES == keymapdata.RepeatMode) {
            ui->repeatByKeyCheckBox->setChecked(false);
            ui->repeatByTimesCheckBox->setChecked(true);
        }
        else {
            ui->repeatByKeyCheckBox->setChecked(false);
            ui->repeatByTimesCheckBox->setChecked(false);
        }

        /* Load RepeatTimes */
        if (REPEAT_TIMES_MIN <= keymapdata.RepeatTimes && keymapdata.RepeatTimes <= REPEAT_TIMES_MAX) {
            ui->repeatTimesSpinBox->setValue(keymapdata.RepeatTimes);
        }
        else {
            ui->repeatTimesSpinBox->setValue(REPEAT_TIMES_DEFAULT);
        }

        m_ItemSetupKeyRecordEditMode = QKeyMapperConstants::KEYRECORD_EDITMODE_CAPTURE;
        m_isItemSetupKeyRecordLineEdit_CapturingKey = false;
        ui->keyRecordLineEdit->clear();
        ui->keyRecordLineEdit->setReadOnly(true);

//         QTimer::singleShot(100, this, [=]() {
//             QWidget *focused = focusWidget();
//             if (focused && focused != this) {
//                 focused->clearFocus();
// #ifdef DEBUG_LOGOUT_ON
//                 qDebug() << "[QItemSetupDialog::showEvent]" << "Clear initial Focus.";
// #endif
//             }
//         });

        bool burstEnabled = QKeyMapper::getKeyMappingDataTableItemBurstStatus(m_ItemRow);
        bool lockEnabled = QKeyMapper::getKeyMappingDataTableItemLockStatus(m_ItemRow);

#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[QItemSetupDialog::showEvent] Burst item in row" << m_ItemRow << " enabled =" << burstEnabled;
        qDebug() << "[QItemSetupDialog::showEvent] Lock item in row" << m_ItemRow << " enabled =" << lockEnabled;
#endif

        if (burstEnabled) {
            ui->burstCheckBox->setEnabled(true);
            ui->burstpressSpinBox->setEnabled(true);
            ui->burstreleaseSpinBox->setEnabled(true);
        }
        else {
            ui->burstCheckBox->setEnabled(false);
            ui->burstpressSpinBox->setEnabled(false);
            ui->burstreleaseSpinBox->setEnabled(false);
        }

        if (lockEnabled) {
            ui->lockCheckBox->setEnabled(true);
        }
        else {
            ui->lockCheckBox->setEnabled(false);
            ui->mappingKeyUnlockCheckBox->setEnabled(false);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
        }

        if (!isSpecialVJoySource && isKeySequence(keymapdata.Mapping_Keys)) {
            ui->repeatByKeyCheckBox->setEnabled(true);
            ui->repeatByTimesCheckBox->setEnabled(true);
            ui->repeatTimesSpinBox->setEnabled(true);
        }
        else {
            ui->repeatByKeyCheckBox->setEnabled(false);
            ui->repeatByTimesCheckBox->setEnabled(false);
            ui->repeatTimesSpinBox->setEnabled(false);
        }

        if (keymapdata.KeySeqHoldDown) {
            ui->repeatByKeyCheckBox->setEnabled(false);
            ui->repeatByTimesCheckBox->setEnabled(false);
            ui->repeatTimesSpinBox->setEnabled(false);
        }

        updateMappingCodeDisplay();
    }
    else {
        updateMappingCodeDisplay();
    }

    QDialog::showEvent(event);
}

void QItemSetupDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[QItemSetupDialog::keyPressEvent]" << "ESC Key Pressed, Item Row & Tab Index initialize to -1 and close SetupDialog.";
#endif
        m_ItemRow = -1;
        m_TabIndex = -1;
        emit QKeyMapper::getInstance()->setupDialogClosed_Signal();
    }

    QDialog::keyPressEvent(event);
}

void QItemSetupDialog::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        QWidget *focused = focusWidget();
        if (focused && focused != this) {
            focused->clearFocus();
        }
    }
    else if (event->button() == Qt::RightButton) {
        // Mouse position in dialog coordinates
        QPoint localPos = QKeyMapperQtCompat::mouseEventLocalPos(event);

        // Map button's rect to dialog coordinates
        QRect buttonRectInParent = QRect(
            ui->keyRecordEditModeButton->mapTo(this, QPoint(0, 0)),
            ui->keyRecordEditModeButton->size()
            );

        if (buttonRectInParent.contains(localPos)) {
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[QItemSetupDialog::mousePressEvent] Mouse-R click inside keyRecordEditModeButton area";
#endif
            QString currentKeyRecordText = ui->keyRecordLineEdit->text();
            if (!currentKeyRecordText.isEmpty()) {
                if ((GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0) {
                    if (s_editingMappingKeyLineEdit == ITEMSETUP_EDITING_KEYUPMAPPINGKEY) {
                        QString currentMappingKey_KeyUpText = ui->SetupDialog_MappingKey_KeyUpLineEdit->text();
                        QString newKeyText;
                        if (currentMappingKey_KeyUpText.isEmpty()) {
                            newKeyText = currentKeyRecordText;
                        }
                        else {
                            newKeyText = currentMappingKey_KeyUpText + QString(SEPARATOR_PLUS) + currentKeyRecordText;
                        }
                        ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(newKeyText);

#ifdef DEBUG_LOGOUT_ON
                        qDebug() << "[QItemSetupDialog::mousePressEvent]" << "Set new MappingKey_KeyUp Text ->" << newKeyText;
#endif
                    }
                    else {
                        QString currentMappingKeyText = ui->SetupDialog_MappingKeyLineEdit->text();
                        QString newKeyText;
                        if (currentMappingKeyText.isEmpty()) {
                            newKeyText = currentKeyRecordText;
                        }
                        else {
                            newKeyText = currentMappingKeyText + QString(SEPARATOR_PLUS) + currentKeyRecordText;
                        }
                        ui->SetupDialog_MappingKeyLineEdit->setText(newKeyText);

#ifdef DEBUG_LOGOUT_ON
                        qDebug() << "[QItemSetupDialog::mousePressEvent]" << "Set new MappingKey Text ->" << newKeyText;
#endif
                    }
                }
                else {
                    QString currentOriginalKeyText = ui->originalKeyLineEdit->text();
                    QString newKeyText;
                    if (currentOriginalKeyText.isEmpty()) {
                        newKeyText = currentKeyRecordText;
                    }
                    else {
                        newKeyText = currentOriginalKeyText + QString(SEPARATOR_PLUS) + currentKeyRecordText;
                    }
                    ui->originalKeyLineEdit->setText(newKeyText);

#ifdef DEBUG_LOGOUT_ON
                    qDebug() << "[QItemSetupDialog::mousePressEvent]" << "Set new OriginalKeyText ->" << newKeyText;
#endif
                }
            }

            return;
        }
    }

    QDialog::mousePressEvent(event);
}

bool QItemSetupDialog::eventFilter(QObject *object, QEvent *event)
{
    if (object == ui->keyRecordLineEdit) {
        if (event->type() == QEvent::FocusIn) {
            if (m_ItemSetupKeyRecordEditMode == KEYRECORD_EDITMODE_CAPTURE) {
                ui->keyRecordLineEdit->setPlaceholderText(tr("Press any key to record..."));
            }
            else {
                ui->keyRecordLineEdit->setPlaceholderText(QString());
            }
        }
        else if (event->type() == QEvent::FocusOut) {
            ui->keyRecordLineEdit->setPlaceholderText(QString());
        }
        else if (event->type() == QEvent::ReadOnlyChange
                 && ui->keyRecordLineEdit->hasFocus()) {
            if (m_ItemSetupKeyRecordEditMode == KEYRECORD_EDITMODE_CAPTURE) {
                ui->keyRecordLineEdit->setPlaceholderText(tr("Press any key to record..."));
            }
            else {
                ui->keyRecordLineEdit->setPlaceholderText(QString());
            }
        }
        else if (event->type() == QEvent::KeyPress) {
            QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
            if (keyEvent->key() == Qt::Key_Tab || keyEvent->key() == Qt::Key_Backtab) {
                return true;
            }
        }
    }

    return QDialog::eventFilter(object, event);
}

void QItemSetupDialog::initKeyListComboBoxes()
{
    // Ensure combo boxes do not artificially inflate layout minimum width when populated with long item text
    ui->SetupDialog_OriginalKeyListComboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    ui->SetupDialog_OriginalKeyListComboBox->setMinimumContentsLength(5);
    ui->SetupDialog_MappingKeyListComboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    ui->SetupDialog_MappingKeyListComboBox->setMinimumContentsLength(5);

    updateOriginalKeyListComboBox();
    updateMappingKeyListComboBox();

    const KeyListComboBox *orikeyComboBox = QKeyMapper::getInstance()->getOriKeyComboBox();
    const KeyListComboBox *mapkeyComboBox = QKeyMapper::getInstance()->getMapKeyComboBox();

    for(int i = 1; i < orikeyComboBox->count(); i++) {
        QString text = orikeyComboBox->itemText(i);
        s_valiedOriginalKeyList.append(text);
    }

    for(int i = 1; i < mapkeyComboBox->count(); i++) {
        QString text = mapkeyComboBox->itemText(i);
        s_valiedMappingKeyList.append(text);
    }
    s_valiedMappingKeyList.append(QKeyMapper_Worker::SpecialOriginalKeysList);

    s_valiedMappingKeyList.removeOne(SEPARATOR_WAITTIME);
    s_valiedMappingKeyList.removeOne(SEPARATOR_NEXTARROW);
    s_valiedMappingKeyList.removeOne(PREFIX_SEND_DOWN);
    s_valiedMappingKeyList.removeOne(PREFIX_SEND_UP);
    s_valiedMappingKeyList.removeOne(PREFIX_SEND_TOGGLE);
    s_valiedMappingKeyList.removeOne(PREFIX_SEND_FORCE_UP);
    s_valiedMappingKeyList.removeOne(PREFIX_SEND_FORCE_TOGGLE);
    s_valiedMappingKeyList.removeOne(PREFIX_SEND_BOTH);
    s_valiedMappingKeyList.removeOne(PREFIX_SEND_EXCLUSION);

    s_valiedMappingKeyList.removeOne(SENDTEXT_STR);
    s_valiedMappingKeyList.removeOne(PASTETEXT_STR);
    s_valiedMappingKeyList.removeOne(RUN_STR);
    s_valiedMappingKeyList.removeOne(SWITCHTAB_STR);
    s_valiedMappingKeyList.removeOne(SWITCHTAB_SAVE_STR);
    s_valiedMappingKeyList.removeOne(MACRO_STR);
    s_valiedMappingKeyList.removeOne(UNIVERSAL_MACRO_STR);
    s_valiedMappingKeyList.removeOne(REPEAT_STR);
    s_valiedMappingKeyList.removeOne(ONLYONCE_STR);
    s_valiedMappingKeyList.removeOne(UNLOCK_STR);
    s_valiedMappingKeyList.removeOne(SHOWFBUTTON_STR);
    s_valiedMappingKeyList.removeOne(HIDEFBUTTON_STR);
    s_valiedMappingKeyList.removeOne(SETVOLUME_STR);
    s_valiedMappingKeyList.removeOne(SETVOLUME_NOTIFY_STR);
    s_valiedMappingKeyList.removeOne(SETMICVOLUME_STR);
    s_valiedMappingKeyList.removeOne(SETMICVOLUME_NOTIFY_STR);
    s_valiedMappingKeyList.removeOne(VJOY_LT_BRAKE_TEMPLATE_STR);
    s_valiedMappingKeyList.removeOne(VJOY_RT_BRAKE_TEMPLATE_STR);
    s_valiedMappingKeyList.removeOne(VJOY_LT_ACCEL_TEMPLATE_STR);
    s_valiedMappingKeyList.removeOne(VJOY_RT_ACCEL_TEMPLATE_STR);

    s_valiedMappingKeyList.removeOne(MOUSE_L_WINDOWPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_R_WINDOWPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_M_WINDOWPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_X1_WINDOWPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_X2_WINDOWPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_MOVE_WINDOWPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_L_SCREENPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_R_SCREENPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_M_SCREENPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_X1_SCREENPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_X2_SCREENPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_MOVE_SCREENPOINT_STR);
    s_valiedMappingKeyList.removeOne(MOUSE_MOVE_RELATIVE_STR);
    s_valiedMappingKeyList.removeOne(KEY2MOUSE_SPEED_STR);
    s_valiedMappingKeyList.removeOne(MOUSE2VJOY_SPEED_STR);

}

void QItemSetupDialog::initKeyStringLineEdit()
{
    // SetupDialog_MappingKeyLineEdit/SetupDialog_MappingKey_KeyUpLineEdit are created and positioned in Qt Designer.
    // Keep objectName consistent with legacy logic (KeyStringLineEdit::focusInEvent relies on it).
    // ui->SetupDialog_MappingKeyLineEdit->setObjectName(SETUPDIALOG_MAPKEY_LINEEDIT_NAME);
    // ui->SetupDialog_MappingKey_KeyUpLineEdit->setObjectName(SETUPDIALOG_MAPKEY_KEYUP_LINEEDIT_NAME);

    ui->SetupDialog_MappingKeyLineEdit->setMaxLength(MAPPINGKEY_LINE_EDIT_MAX_LENGTH);
    ui->SetupDialog_MappingKey_KeyUpLineEdit->setMaxLength(MAPPINGKEY_LINE_EDIT_MAX_LENGTH);

    setEditingMappingKeyLineEdit(ITEMSETUP_EDITING_MAPPINGKEY);
}

void QItemSetupDialog::refreshOriginalKeyRelatedUI()
{
    if (m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
        m_IsRefreshingPassiveUI = true;
        const auto restoreRefreshing = qScopeGuard([this]() {
            m_IsRefreshingPassiveUI = false;
        });

        const MAP_KEYDATA previousKeymapData = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
        const bool isSpecialVJoySource = QKeyMapper_Worker::parseSpecialVJoyOriginalKey(previousKeymapData.Original_Key);
        MAP_KEYDATA keymapdata = previousKeymapData;
        if (isSpecialVJoySource) {
            QKeyMapper::normalizeSpecialVJoyIneligibleRowAttributes(keymapdata);
        }
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[QItemSetupDialog::refreshOriginalKeyRelatedUI]" << "Load Key Mapping Data[" << m_ItemRow << "] ->" << keymapdata;
#endif
        /* Load Original Key String */
        QString originalkey_str = keymapdata.Original_Key;
        ui->originalKeyLineEdit->setText(originalkey_str);

        /* Load Disabled */
        if (true == keymapdata.Disabled) {
            ui->disabledCheckBox->setChecked(true);
        }
        else {
            ui->disabledCheckBox->setChecked(false);
        }

        /* Load Burst */
        if (true == keymapdata.Burst) {
            ui->burstCheckBox->setChecked(true);
        }
        else {
            ui->burstCheckBox->setChecked(false);
        }

        /* Load Burst press time */
        if (BURST_TIME_MIN <= keymapdata.BurstPressTime && keymapdata.BurstPressTime <= BURST_TIME_MAX) {
            ui->burstpressSpinBox->setValue(keymapdata.BurstPressTime);
        }
        else {
            ui->burstpressSpinBox->setValue(BURST_PRESS_TIME_DEFAULT);
        }

        /* Load Burst release time */
        if (BURST_TIME_MIN <= keymapdata.BurstReleaseTime && keymapdata.BurstReleaseTime <= BURST_TIME_MAX) {
            ui->burstreleaseSpinBox->setValue(keymapdata.BurstReleaseTime);
        }
        else {
            ui->burstreleaseSpinBox->setValue(BURST_RELEASE_TIME_DEFAULT);
        }

        /* Load Lock */
        if (true == keymapdata.Lock) {
            ui->lockCheckBox->setChecked(true);
            ui->mappingKeyUnlockCheckBox->setEnabled(true);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(true);
        }
        else {
            ui->lockCheckBox->setChecked(false);
            ui->mappingKeyUnlockCheckBox->setEnabled(false);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
        }

        /* Load MappingKeyUnlock */
        if (true == keymapdata.MappingKeyUnlock) {
            ui->mappingKeyUnlockCheckBox->setChecked(true);
        }
        else {
            ui->mappingKeyUnlockCheckBox->setChecked(false);
        }

        /* Load DisableOriginalKeyUnlock */
        if (true == keymapdata.DisableOriginalKeyUnlock) {
            ui->disableOriginalKeyUnlockCheckBox->setChecked(true);
        }
        else {
            ui->disableOriginalKeyUnlockCheckBox->setChecked(false);
        }

        /* Load DisableFnKeySwitchCheckBox */
        if (true == keymapdata.DisableFnKeySwitch) {
            ui->disableFnKeySwitchCheckBox->setChecked(true);
        }
        else {
            ui->disableFnKeySwitchCheckBox->setChecked(false);
        }

        /* Load SendMappingKeyMethod State */
        if (SENDMAPPINGKEY_METHOD_SENDMESSAGE == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDMESSAGE);
        }
        else if (SENDMAPPINGKEY_METHOD_FAKERINPUT == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_FAKERINPUT);
        }
        else if (SENDMAPPINGKEY_METHOD_IBINPUT == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_IBINPUT);
        }
        else {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDINPUT);
        }

        /* Load FixedVKeyCode */
        if (FIXED_VIRTUAL_KEY_CODE_MIN <= keymapdata.FixedVKeyCode && keymapdata.FixedVKeyCode <= FIXED_VIRTUAL_KEY_CODE_MAX) {
            ui->fixedVKeyCodeSpinBox->setValue(keymapdata.FixedVKeyCode);
        }
        else {
            ui->fixedVKeyCodeSpinBox->setValue(FIXED_VIRTUAL_KEY_CODE_NONE);
        }

        /* Load Axis Override (Mouse Move Speed / Mouse2vJoy Sensitivity) */
        refreshAxisOverrideUI();

        /* Load PasteTextMode State */
        if (PASTETEXT_MODE_CTRLV == keymapdata.PasteTextMode) {
            ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_CTRLV);
        }
        else {
            ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_SHIFTINSERT);
        }

        /* Load SendTiming State */
        if (SENDTIMING_KEYDOWN == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN);
        }
        else if (SENDTIMING_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYUP);
        }
        else if (SENDTIMING_KEYDOWN_AND_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN_AND_KEYUP);
        }
        else if (SENDTIMING_NORMAL_AND_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL_AND_KEYUP);
        }
        else {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
        }

        bool isSendTimingValid = QKeyMapper::validateSendTimingByKeyMapData(keymapdata);
        if (!isSendTimingValid) {
            if (!isSpecialVJoySource) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].SendTiming = SENDTIMING_NORMAL;
            }
            keymapdata.SendTiming = SENDTIMING_NORMAL;
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
            ui->sendTimingComboBox->setEnabled(false);
        }
        else {
            ui->sendTimingComboBox->setEnabled(true);
        }

        updateKeyUpMappingEnabledState();

        /* Only SENDTIMING_NORMAL enable KeySeqHoldDown */
        if (!isSpecialVJoySource && SENDTIMING_NORMAL == keymapdata.SendTiming) {
            if (isKeySequence(keymapdata.Mapping_Keys)) {
                ui->keySeqHoldDownCheckBox->setEnabled(true);
            }
            else {
                ui->keySeqHoldDownCheckBox->setEnabled(false);
                keymapdata.KeySeqHoldDown = false;
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
            }
        }
        else {
            ui->keySeqHoldDownCheckBox->setEnabled(false);
            keymapdata.KeySeqHoldDown = false;
            if (!isSpecialVJoySource) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
            }
        }

        /* Update CheckCombKeyOrder Enable Status & Load CheckCombKeyOrder Status */
        if (keymapdata.Original_Key.contains(SEPARATOR_PLUS)) {
            ui->checkCombKeyOrderCheckBox->setEnabled(true);
        }
        else {
            ui->checkCombKeyOrderCheckBox->setEnabled(false);
        }
        if (true == keymapdata.CheckCombKeyOrder) {
            ui->checkCombKeyOrderCheckBox->setChecked(true);
        }
        else {
            ui->checkCombKeyOrderCheckBox->setChecked(false);
        }

        /* Load Unbreakable */
        if (true == keymapdata.Unbreakable) {
            ui->unbreakableCheckBox->setChecked(true);
        }
        else {
            ui->unbreakableCheckBox->setChecked(false);
        }

        /* Load PassThrough Status */
        if (true == keymapdata.PassThrough) {
            ui->passThroughCheckBox->setChecked(true);
        }
        else {
            ui->passThroughCheckBox->setChecked(false);
        }

        /* Load KeySequenceHoldDown Status */
        if (true == keymapdata.KeySeqHoldDown) {
            ui->keySeqHoldDownCheckBox->setChecked(true);
        }
        else {
            ui->keySeqHoldDownCheckBox->setChecked(false);
        }

        /* Load RepeatMode Status */
        if (REPEAT_MODE_BYKEY == keymapdata.RepeatMode) {
            ui->repeatByKeyCheckBox->setChecked(true);
            ui->repeatByTimesCheckBox->setChecked(false);
        }
        else if (REPEAT_MODE_BYTIMES == keymapdata.RepeatMode) {
            ui->repeatByKeyCheckBox->setChecked(false);
            ui->repeatByTimesCheckBox->setChecked(true);
        }
        else {
            ui->repeatByKeyCheckBox->setChecked(false);
            ui->repeatByTimesCheckBox->setChecked(false);
        }

        /* Load RepeatTimes */
        if (REPEAT_TIMES_MIN <= keymapdata.RepeatTimes && keymapdata.RepeatTimes <= REPEAT_TIMES_MAX) {
            ui->repeatTimesSpinBox->setValue(keymapdata.RepeatTimes);
        }
        else {
            ui->repeatTimesSpinBox->setValue(REPEAT_TIMES_DEFAULT);
        }

//         QWidget *focused = focusWidget();
//         if (focused && focused != this) {
//             focused->clearFocus();
// #ifdef DEBUG_LOGOUT_ON
//             qDebug() << "[QItemSetupDialog::refreshOriginalKeyRelatedUI]" << "Clear initial Focus.";
// #endif
//         }

        bool burstEnabled = QKeyMapper::getKeyMappingDataTableItemBurstStatus(m_ItemRow);
        bool lockEnabled = QKeyMapper::getKeyMappingDataTableItemLockStatus(m_ItemRow);

#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[QItemSetupDialog::refreshOriginalKeyRelatedUI] Burst item in row" << m_ItemRow << " enabled =" << burstEnabled;
        qDebug() << "[QItemSetupDialog::refreshOriginalKeyRelatedUI] Lock item in row" << m_ItemRow << " enabled =" << lockEnabled;
#endif

        if (burstEnabled) {
            ui->burstCheckBox->setEnabled(true);
            ui->burstpressSpinBox->setEnabled(true);
            ui->burstreleaseSpinBox->setEnabled(true);
        }
        else {
            ui->burstCheckBox->setEnabled(false);
            ui->burstpressSpinBox->setEnabled(false);
            ui->burstreleaseSpinBox->setEnabled(false);
        }

        if (lockEnabled) {
            ui->lockCheckBox->setEnabled(true);
        }
        else {
            ui->lockCheckBox->setEnabled(false);
            ui->mappingKeyUnlockCheckBox->setEnabled(false);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
        }

        if (!isSpecialVJoySource && isKeySequence(keymapdata.Mapping_Keys)) {
            ui->repeatByKeyCheckBox->setEnabled(true);
            ui->repeatByTimesCheckBox->setEnabled(true);
            ui->repeatTimesSpinBox->setEnabled(true);
        }
        else {
            ui->repeatByKeyCheckBox->setEnabled(false);
            ui->repeatByTimesCheckBox->setEnabled(false);
            ui->repeatTimesSpinBox->setEnabled(false);
        }

        if (keymapdata.KeySeqHoldDown) {
            ui->repeatByKeyCheckBox->setEnabled(false);
            ui->repeatByTimesCheckBox->setEnabled(false);
            ui->repeatTimesSpinBox->setEnabled(false);
        }

        if (!isSpecialVJoySource && !(QKeyMapper::KeyMappingDataList->at(m_ItemRow) == previousKeymapData)) {
            notifySaveSettingDirty();
        }
    }
}

bool QItemSetupDialog::refreshMappingKeyRelatedUI()
{
    bool value_changed = false;
    if (m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
        m_IsRefreshingPassiveUI = true;
        const auto restoreRefreshing = qScopeGuard([this]() {
            m_IsRefreshingPassiveUI = false;
        });

        const MAP_KEYDATA previousKeymapData = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
        const bool isSpecialVJoySource = QKeyMapper_Worker::parseSpecialVJoyOriginalKey(previousKeymapData.Original_Key);
        MAP_KEYDATA keymapdata = previousKeymapData;
        if (isSpecialVJoySource) {
            QKeyMapper::normalizeSpecialVJoyIneligibleRowAttributes(keymapdata);
        }
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[QItemSetupDialog::refreshMappingKeyRelatedUI]" << "Load Key Mapping Data[" << m_ItemRow << "] ->" << keymapdata;
#endif

        bool burstEnabled = QKeyMapper::getKeyMappingDataTableItemBurstStatus(m_ItemRow);
        bool lockEnabled = QKeyMapper::getKeyMappingDataTableItemLockStatus(m_ItemRow);

#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[QItemSetupDialog::refreshMappingKeyRelatedUI] Burst item in row" << m_ItemRow << " enabled =" << burstEnabled;
        qDebug() << "[QItemSetupDialog::refreshMappingKeyRelatedUI] Lock item in row" << m_ItemRow << " enabled =" << lockEnabled;
#endif

        if (burstEnabled) {
            ui->burstCheckBox->setEnabled(true);
            ui->burstpressSpinBox->setEnabled(true);
            ui->burstreleaseSpinBox->setEnabled(true);
        }
        else {
            if (!isSpecialVJoySource && keymapdata.Burst) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Burst = false;
                keymapdata.Burst = false;
                value_changed = true;
            }
            ui->burstCheckBox->setEnabled(false);
            ui->burstpressSpinBox->setEnabled(false);
            ui->burstreleaseSpinBox->setEnabled(false);
        }

        if (lockEnabled) {
            ui->lockCheckBox->setEnabled(true);
        }
        else {
            if (!isSpecialVJoySource && keymapdata.Lock) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Lock = false;
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].LockState = LOCK_STATE_LOCKOFF;
                keymapdata.Lock = false;
                value_changed = true;
            }
            ui->lockCheckBox->setEnabled(false);
            ui->mappingKeyUnlockCheckBox->setEnabled(false);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
        }

        if (!isSpecialVJoySource && isKeySequence(keymapdata.Mapping_Keys)) {
            ui->keySeqHoldDownCheckBox->setEnabled(true);
            ui->repeatByKeyCheckBox->setEnabled(true);
            ui->repeatByTimesCheckBox->setEnabled(true);
            ui->repeatTimesSpinBox->setEnabled(true);
        }
        else {
            if (!isSpecialVJoySource && keymapdata.RepeatMode != REPEAT_MODE_NONE) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].RepeatMode = REPEAT_MODE_NONE;
                keymapdata.RepeatMode = REPEAT_MODE_NONE;
                value_changed = true;
            }
            if (!isSpecialVJoySource && keymapdata.KeySeqHoldDown) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
                keymapdata.KeySeqHoldDown = false;
                value_changed = true;
            }
            ui->keySeqHoldDownCheckBox->setEnabled(false);
            ui->repeatByKeyCheckBox->setEnabled(false);
            ui->repeatByTimesCheckBox->setEnabled(false);
            ui->repeatTimesSpinBox->setEnabled(false);
        }

        if (keymapdata.KeySeqHoldDown) {
            if (!isSpecialVJoySource && keymapdata.RepeatMode != REPEAT_MODE_NONE) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].RepeatMode = REPEAT_MODE_NONE;
                keymapdata.RepeatMode = REPEAT_MODE_NONE;
                value_changed = true;
            }
            ui->repeatByKeyCheckBox->setEnabled(false);
            ui->repeatByTimesCheckBox->setEnabled(false);
            ui->repeatTimesSpinBox->setEnabled(false);
        }

        Q_UNUSED(value_changed);
        if (!isSpecialVJoySource) {
            keymapdata = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
        }

#if 0
        /* Load Mapping Keys String */
        QString mappingkeys_str = keymapdata.Mapping_Keys.join(SEPARATOR_NEXTARROW);
        ui->SetupDialog_MappingKeyLineEdit->setText(mappingkeys_str);

        /* Load KeyUp MappingKeys String */
        if (keymapdata.MappingKeys_KeyUp.isEmpty()) {
            keymapdata.MappingKeys_KeyUp = keymapdata.Mapping_Keys;
            ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(mappingkeys_str);
        }
        else {
            QString keyup_mappingkeys_str = keymapdata.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW);
            ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(keyup_mappingkeys_str);
        }
#endif

        /* Load Disabled */
        if (true == keymapdata.Disabled) {
            ui->disabledCheckBox->setChecked(true);
        }
        else {
            ui->disabledCheckBox->setChecked(false);
        }

        /* Load Burst */
        if (true == keymapdata.Burst) {
            ui->burstCheckBox->setChecked(true);
        }
        else {
            ui->burstCheckBox->setChecked(false);
        }

        /* Load Burst press time */
        if (BURST_TIME_MIN <= keymapdata.BurstPressTime && keymapdata.BurstPressTime <= BURST_TIME_MAX) {
            ui->burstpressSpinBox->setValue(keymapdata.BurstPressTime);
        }
        else {
            ui->burstpressSpinBox->setValue(BURST_PRESS_TIME_DEFAULT);
        }

        /* Load Burst release time */
        if (BURST_TIME_MIN <= keymapdata.BurstReleaseTime && keymapdata.BurstReleaseTime <= BURST_TIME_MAX) {
            ui->burstreleaseSpinBox->setValue(keymapdata.BurstReleaseTime);
        }
        else {
            ui->burstreleaseSpinBox->setValue(BURST_RELEASE_TIME_DEFAULT);
        }

        /* Load Lock */
        if (true == keymapdata.Lock) {
            ui->lockCheckBox->setChecked(true);
            ui->mappingKeyUnlockCheckBox->setEnabled(true);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(true);
        }
        else {
            ui->lockCheckBox->setChecked(false);
            ui->mappingKeyUnlockCheckBox->setEnabled(false);
            ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
        }

        /* Load MappingKeyUnlock */
        if (true == keymapdata.MappingKeyUnlock) {
            ui->mappingKeyUnlockCheckBox->setChecked(true);
        }
        else {
            ui->mappingKeyUnlockCheckBox->setChecked(false);
        }

        /* Load DisableOriginalKeyUnlock */
        if (true == keymapdata.DisableOriginalKeyUnlock) {
            ui->disableOriginalKeyUnlockCheckBox->setChecked(true);
        }
        else {
            ui->disableOriginalKeyUnlockCheckBox->setChecked(false);
        }

        /* Load DisableFnKeySwitchCheckBox */
        if (true == keymapdata.DisableFnKeySwitch) {
            ui->disableFnKeySwitchCheckBox->setChecked(true);
        }
        else {
            ui->disableFnKeySwitchCheckBox->setChecked(false);
        }

        /* Load SendMappingKeyMethod State */
        if (SENDMAPPINGKEY_METHOD_SENDMESSAGE == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDMESSAGE);
        }
        else if (SENDMAPPINGKEY_METHOD_FAKERINPUT == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_FAKERINPUT);
        }
        else if (SENDMAPPINGKEY_METHOD_IBINPUT == keymapdata.SendMappingKeyMethod) {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_IBINPUT);
        }
        else {
            ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDINPUT);
        }

        /* Load FixedVKeyCode */
        if (FIXED_VIRTUAL_KEY_CODE_MIN <= keymapdata.FixedVKeyCode && keymapdata.FixedVKeyCode <= FIXED_VIRTUAL_KEY_CODE_MAX) {
            ui->fixedVKeyCodeSpinBox->setValue(keymapdata.FixedVKeyCode);
        }
        else {
            ui->fixedVKeyCodeSpinBox->setValue(FIXED_VIRTUAL_KEY_CODE_NONE);
        }

        /* Load Axis Override (Mouse Move Speed / Mouse2vJoy Sensitivity) */
        refreshAxisOverrideUI();

        /* Load PasteTextMode State */
        if (PASTETEXT_MODE_CTRLV == keymapdata.PasteTextMode) {
            ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_CTRLV);
        }
        else {
            ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_SHIFTINSERT);
        }

        /* Load SendTiming State */
        if (SENDTIMING_KEYDOWN == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN);
        }
        else if (SENDTIMING_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYUP);
        }
        else if (SENDTIMING_KEYDOWN_AND_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN_AND_KEYUP);
        }
        else if (SENDTIMING_NORMAL_AND_KEYUP == keymapdata.SendTiming) {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL_AND_KEYUP);
        }
        else {
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
        }

        bool isSendTimingValid = QKeyMapper::validateSendTimingByKeyMapData(keymapdata);
        if (!isSendTimingValid) {
            if (!isSpecialVJoySource) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].SendTiming = SENDTIMING_NORMAL;
            }
            keymapdata.SendTiming = SENDTIMING_NORMAL;
            ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
            ui->sendTimingComboBox->setEnabled(false);
        }
        else {
            ui->sendTimingComboBox->setEnabled(true);
        }

        updateKeyUpMappingEnabledState();

        /* Only SENDTIMING_NORMAL enable KeySeqHoldDown */
        if (!isSpecialVJoySource && SENDTIMING_NORMAL == keymapdata.SendTiming) {
            if (isKeySequence(keymapdata.Mapping_Keys)) {
                ui->keySeqHoldDownCheckBox->setEnabled(true);
            }
            else {
                ui->keySeqHoldDownCheckBox->setEnabled(false);
                keymapdata.KeySeqHoldDown = false;
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
            }
        }
        else {
            ui->keySeqHoldDownCheckBox->setEnabled(false);
            keymapdata.KeySeqHoldDown = false;
            if (!isSpecialVJoySource) {
                (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
            }
        }

        /* Update CheckCombKeyOrder Enable Status & Load CheckCombKeyOrder Status */
        if (keymapdata.Original_Key.contains(SEPARATOR_PLUS)) {
            ui->checkCombKeyOrderCheckBox->setEnabled(true);
        }
        else {
            ui->checkCombKeyOrderCheckBox->setEnabled(false);
        }
        if (true == keymapdata.CheckCombKeyOrder) {
            ui->checkCombKeyOrderCheckBox->setChecked(true);
        }
        else {
            ui->checkCombKeyOrderCheckBox->setChecked(false);
        }

        /* Load Unbreakable */
        if (true == keymapdata.Unbreakable) {
            ui->unbreakableCheckBox->setChecked(true);
        }
        else {
            ui->unbreakableCheckBox->setChecked(false);
        }

        /* Load PassThrough Status */
        if (true == keymapdata.PassThrough) {
            ui->passThroughCheckBox->setChecked(true);
        }
        else {
            ui->passThroughCheckBox->setChecked(false);
        }

        /* Load KeySequenceHoldDown Status */
        if (true == keymapdata.KeySeqHoldDown) {
            ui->keySeqHoldDownCheckBox->setChecked(true);
        }
        else {
            ui->keySeqHoldDownCheckBox->setChecked(false);
        }

        /* Load RepeatMode Status */
        if (REPEAT_MODE_BYKEY == keymapdata.RepeatMode) {
            ui->repeatByKeyCheckBox->setChecked(true);
            ui->repeatByTimesCheckBox->setChecked(false);
        }
        else if (REPEAT_MODE_BYTIMES == keymapdata.RepeatMode) {
            ui->repeatByKeyCheckBox->setChecked(false);
            ui->repeatByTimesCheckBox->setChecked(true);
        }
        else {
            ui->repeatByKeyCheckBox->setChecked(false);
            ui->repeatByTimesCheckBox->setChecked(false);
        }

        /* Load RepeatTimes */
        if (REPEAT_TIMES_MIN <= keymapdata.RepeatTimes && keymapdata.RepeatTimes <= REPEAT_TIMES_MAX) {
            ui->repeatTimesSpinBox->setValue(keymapdata.RepeatTimes);
        }
        else {
            ui->repeatTimesSpinBox->setValue(REPEAT_TIMES_DEFAULT);
        }

//         QWidget *focused = focusWidget();
//         if (focused && focused != this) {
//             focused->clearFocus();
// #ifdef DEBUG_LOGOUT_ON
//             qDebug() << "[QItemSetupDialog::refreshMappingKeyRelatedUI]" << "Clear initial Focus.";
// #endif
//         }

        value_changed = !isSpecialVJoySource && !(QKeyMapper::KeyMappingDataList->at(m_ItemRow) == previousKeymapData);
        if (value_changed) {
            notifySaveSettingDirty();
        }
    }

    return value_changed;
}

void QItemSetupDialog::refreshFromCurrentItem()
{
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        updateMappingCodeDisplay();
        return;
    }

    {
        m_IsRefreshingPassiveUI = true;
        const auto restoreRefreshing = qScopeGuard([this]() {
            m_IsRefreshingPassiveUI = false;
        });
        ui->indexValueLineEdit->setText(formatItemIndexValueText(m_TabIndex, m_ItemRow));
        ui->itemNoteLineEdit->setText(QKeyMapper::KeyMappingDataList->at(m_ItemRow).Note);
    }
    m_PendingMappingComments.clear();
    m_PendingMappingKeyUpComments.clear();
    m_PendingMappingKeysSegments.clear();
    m_PendingMappingKeyUpSegments.clear();
    refreshAllRelatedUI();
    if (m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
        const MAP_KEYDATA &sourceRow = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
        const QString displayedKeyUp = sourceRow.MappingKeys_KeyUp.isEmpty()
            ? sourceRow.Mapping_Keys.join(SEPARATOR_NEXTARROW)
            : sourceRow.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW);
        resetKeyUpEditSessionBaseline(displayedKeyUp, sourceRow.MappingKeys_KeyUp_Comments);
    }

    if (m_FloatingButtonSetupDialog != Q_NULLPTR
        && m_FloatingButtonSetupDialog->isVisible()
        && m_FloatingButtonSetupDialog->getItemRow() == m_ItemRow) {
        m_FloatingButtonSetupDialog->refreshFromCurrentItem();
    }

    updateMappingCodeDisplay();
}

void QItemSetupDialog::updateMappingCodeDisplay()
{
    if (m_MappingCodeLineEdit == Q_NULLPTR) {
        return;
    }

    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        m_MappingCodeLineEdit->clear();
        m_MappingCodeLineEdit->setToolTip(QString());
        return;
    }

    const QString mappingCode = QKeyMapper::generateMappingCode(QKeyMapper::KeyMappingDataList->at(m_ItemRow));
    m_MappingCodeLineEdit->setText(mappingCode);
    m_MappingCodeLineEdit->setCursorPosition(0);
    m_MappingCodeLineEdit->setToolTip(tr("Generated automatically from the current mapping item settings"));
}

void QItemSetupDialog::refreshAllRelatedUI()
{
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return;
    }

    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    m_IsRefreshingPassiveUI = true;
    const auto restoreRefreshing = qScopeGuard([this]() {
        m_IsRefreshingPassiveUI = false;
    });

    const MAP_KEYDATA previousKeymapData = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
    const bool isSpecialVJoySource = QKeyMapper_Worker::parseSpecialVJoyOriginalKey(previousKeymapData.Original_Key);
    MAP_KEYDATA keymapdata = previousKeymapData;
    if (isSpecialVJoySource) {
        QKeyMapper::normalizeSpecialVJoyIneligibleRowAttributes(keymapdata);
    }
#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[QItemSetupDialog::refreshAllRelatedUI]" << "Load Key Mapping Data[" << m_ItemRow << "] ->" << keymapdata;
#endif

    /* Load Original Key String */
    QString originalkey_str = keymapdata.Original_Key;
    ui->originalKeyLineEdit->setText(originalkey_str);

    /* Load Mapping Keys String */
    QString mappingkeys_str = keymapdata.Mapping_Keys.join(SEPARATOR_NEXTARROW);
    ui->SetupDialog_MappingKeyLineEdit->setText(mappingkeys_str);

    /* Load KeyUp MappingKeys String */
    if (keymapdata.MappingKeys_KeyUp.isEmpty()) {
        keymapdata.MappingKeys_KeyUp = keymapdata.Mapping_Keys;
        ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(mappingkeys_str);
    }
    else {
        QString keyup_mappingkeys_str = keymapdata.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW);
        ui->SetupDialog_MappingKey_KeyUpLineEdit->setText(keyup_mappingkeys_str);
    }

    bool burstEnabled = QKeyMapper::getKeyMappingDataTableItemBurstStatus(m_ItemRow);
    bool lockEnabled = QKeyMapper::getKeyMappingDataTableItemLockStatus(m_ItemRow);

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QItemSetupDialog::refreshAllRelatedUI] Burst item in row" << m_ItemRow << " enabled =" << burstEnabled;
    qDebug() << "[QItemSetupDialog::refreshAllRelatedUI] Lock item in row" << m_ItemRow << " enabled =" << lockEnabled;
#endif

    if (burstEnabled) {
        ui->burstCheckBox->setEnabled(true);
        ui->burstpressSpinBox->setEnabled(true);
        ui->burstreleaseSpinBox->setEnabled(true);
    }
    else {
        if (!isSpecialVJoySource && keymapdata.Burst) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Burst = false;
            keymapdata.Burst = false;
            refreshItemSourceCellOrAffectedTabs(m_TabIndex, m_ItemRow, BURST_MODE_COLUMN);
        }
        ui->burstCheckBox->setEnabled(false);
        ui->burstpressSpinBox->setEnabled(false);
        ui->burstreleaseSpinBox->setEnabled(false);
    }

    if (lockEnabled) {
        ui->lockCheckBox->setEnabled(true);
    }
    else {
        if (!isSpecialVJoySource && keymapdata.Lock) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Lock = false;
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].LockState = LOCK_STATE_LOCKOFF;
            keymapdata.Lock = false;
            refreshItemSourceCellOrAffectedTabs(m_TabIndex, m_ItemRow, LOCK_COLUMN);
        }
        ui->lockCheckBox->setEnabled(false);
        ui->mappingKeyUnlockCheckBox->setEnabled(false);
        ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
    }

    if (!isSpecialVJoySource && isKeySequence(keymapdata.Mapping_Keys)) {
        ui->keySeqHoldDownCheckBox->setEnabled(true);
        ui->repeatByKeyCheckBox->setEnabled(true);
        ui->repeatByTimesCheckBox->setEnabled(true);
        ui->repeatTimesSpinBox->setEnabled(true);
    }
    else {
        if (!isSpecialVJoySource && keymapdata.RepeatMode != REPEAT_MODE_NONE) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].RepeatMode = REPEAT_MODE_NONE;
            keymapdata.RepeatMode = REPEAT_MODE_NONE;
        }
        if (!isSpecialVJoySource && keymapdata.KeySeqHoldDown) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
            keymapdata.KeySeqHoldDown = false;
        }
        ui->keySeqHoldDownCheckBox->setEnabled(false);
        ui->repeatByKeyCheckBox->setEnabled(false);
        ui->repeatByTimesCheckBox->setEnabled(false);
        ui->repeatTimesSpinBox->setEnabled(false);
    }

    if (keymapdata.KeySeqHoldDown) {
        if (!isSpecialVJoySource && keymapdata.RepeatMode != REPEAT_MODE_NONE) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].RepeatMode = REPEAT_MODE_NONE;
            keymapdata.RepeatMode = REPEAT_MODE_NONE;
        }
        ui->repeatByKeyCheckBox->setEnabled(false);
        ui->repeatByTimesCheckBox->setEnabled(false);
        ui->repeatTimesSpinBox->setEnabled(false);
    }

    if (!isSpecialVJoySource) {
        keymapdata = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
    }

    /* Load Disabled */
    if (true == keymapdata.Disabled) {
        ui->disabledCheckBox->setChecked(true);
    }
    else {
        ui->disabledCheckBox->setChecked(false);
    }

    /* Load Burst */
    if (true == keymapdata.Burst) {
        ui->burstCheckBox->setChecked(true);
    }
    else {
        ui->burstCheckBox->setChecked(false);
    }

    /* Load Burst press time */
    if (BURST_TIME_MIN <= keymapdata.BurstPressTime && keymapdata.BurstPressTime <= BURST_TIME_MAX) {
        ui->burstpressSpinBox->setValue(keymapdata.BurstPressTime);
    }
    else {
        ui->burstpressSpinBox->setValue(BURST_PRESS_TIME_DEFAULT);
    }

    /* Load Burst release time */
    if (BURST_TIME_MIN <= keymapdata.BurstReleaseTime && keymapdata.BurstReleaseTime <= BURST_TIME_MAX) {
        ui->burstreleaseSpinBox->setValue(keymapdata.BurstReleaseTime);
    }
    else {
        ui->burstreleaseSpinBox->setValue(BURST_RELEASE_TIME_DEFAULT);
    }

    /* Load Lock */
    if (true == keymapdata.Lock) {
        ui->lockCheckBox->setChecked(true);
        ui->mappingKeyUnlockCheckBox->setEnabled(true);
        ui->disableOriginalKeyUnlockCheckBox->setEnabled(true);
    }
    else {
        ui->lockCheckBox->setChecked(false);
        ui->mappingKeyUnlockCheckBox->setEnabled(false);
        ui->disableOriginalKeyUnlockCheckBox->setEnabled(false);
    }

    /* Load MappingKeyUnlock */
    if (true == keymapdata.MappingKeyUnlock) {
        ui->mappingKeyUnlockCheckBox->setChecked(true);
    }
    else {
        ui->mappingKeyUnlockCheckBox->setChecked(false);
    }

    /* Load DisableOriginalKeyUnlock */
    if (true == keymapdata.DisableOriginalKeyUnlock) {
        ui->disableOriginalKeyUnlockCheckBox->setChecked(true);
    }
    else {
        ui->disableOriginalKeyUnlockCheckBox->setChecked(false);
    }

    /* Load DisableFnKeySwitchCheckBox */
    if (true == keymapdata.DisableFnKeySwitch) {
        ui->disableFnKeySwitchCheckBox->setChecked(true);
    }
    else {
        ui->disableFnKeySwitchCheckBox->setChecked(false);
    }

    /* Load SendMappingKeyMethod State */
    if (SENDMAPPINGKEY_METHOD_SENDMESSAGE == keymapdata.SendMappingKeyMethod) {
        ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDMESSAGE);
    }
    else if (SENDMAPPINGKEY_METHOD_FAKERINPUT == keymapdata.SendMappingKeyMethod) {
        ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_FAKERINPUT);
    }
    else if (SENDMAPPINGKEY_METHOD_IBINPUT == keymapdata.SendMappingKeyMethod) {
        ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_IBINPUT);
    }
    else {
        ui->sendMappingKeyMethodComboBox->setCurrentIndex(SENDMAPPINGKEY_METHOD_SENDINPUT);
    }

    /* Load FixedVKeyCode */
    if (FIXED_VIRTUAL_KEY_CODE_MIN <= keymapdata.FixedVKeyCode && keymapdata.FixedVKeyCode <= FIXED_VIRTUAL_KEY_CODE_MAX) {
        ui->fixedVKeyCodeSpinBox->setValue(keymapdata.FixedVKeyCode);
    }
    else {
        ui->fixedVKeyCodeSpinBox->setValue(FIXED_VIRTUAL_KEY_CODE_NONE);
    }

    /* Load Axis Override (Mouse Move Speed / Mouse2vJoy Sensitivity) */
    refreshAxisOverrideUI();

    /* Load PasteTextMode State */
    if (PASTETEXT_MODE_CTRLV == keymapdata.PasteTextMode) {
        ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_CTRLV);
    }
    else {
        ui->pasteTextModeComboBox->setCurrentIndex(PASTETEXT_MODE_SHIFTINSERT);
    }

    /* Load SendTiming State */
    if (SENDTIMING_KEYDOWN == keymapdata.SendTiming) {
        ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN);
    }
    else if (SENDTIMING_KEYUP == keymapdata.SendTiming) {
        ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYUP);
    }
    else if (SENDTIMING_KEYDOWN_AND_KEYUP == keymapdata.SendTiming) {
        ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_KEYDOWN_AND_KEYUP);
    }
    else if (SENDTIMING_NORMAL_AND_KEYUP == keymapdata.SendTiming) {
        ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL_AND_KEYUP);
    }
    else {
        ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
    }

    bool isSendTimingValid = QKeyMapper::validateSendTimingByKeyMapData(keymapdata);
    if (!isSendTimingValid) {
        if (!isSpecialVJoySource) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].SendTiming = SENDTIMING_NORMAL;
        }
        keymapdata.SendTiming = SENDTIMING_NORMAL;
        ui->sendTimingComboBox->setCurrentIndex(SENDTIMING_NORMAL);
        ui->sendTimingComboBox->setEnabled(false);
    }
    else {
        ui->sendTimingComboBox->setEnabled(true);
    }

    updateKeyUpMappingEnabledState();

    /* Only SENDTIMING_NORMAL enable KeySeqHoldDown */
    if (!isSpecialVJoySource && SENDTIMING_NORMAL == keymapdata.SendTiming) {
        if (isKeySequence(keymapdata.Mapping_Keys)) {
            ui->keySeqHoldDownCheckBox->setEnabled(true);
        }
        else {
            ui->keySeqHoldDownCheckBox->setEnabled(false);
            keymapdata.KeySeqHoldDown = false;
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
        }
    }
    else {
        ui->keySeqHoldDownCheckBox->setEnabled(false);
        keymapdata.KeySeqHoldDown = false;
        if (!isSpecialVJoySource) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].KeySeqHoldDown = false;
        }
    }

    /* Update CheckCombKeyOrder Enable Status & Load CheckCombKeyOrder Status */
    if (keymapdata.Original_Key.contains(SEPARATOR_PLUS)) {
        ui->checkCombKeyOrderCheckBox->setEnabled(true);
    }
    else {
        ui->checkCombKeyOrderCheckBox->setEnabled(false);
    }
    if (true == keymapdata.CheckCombKeyOrder) {
        ui->checkCombKeyOrderCheckBox->setChecked(true);
    }
    else {
        ui->checkCombKeyOrderCheckBox->setChecked(false);
    }

    /* Load Unbreakable */
    if (true == keymapdata.Unbreakable) {
        ui->unbreakableCheckBox->setChecked(true);
    }
    else {
        ui->unbreakableCheckBox->setChecked(false);
    }

    /* Load PassThrough Status */
    if (true == keymapdata.PassThrough) {
        ui->passThroughCheckBox->setChecked(true);
    }
    else {
        ui->passThroughCheckBox->setChecked(false);
    }

    /* Load KeySequenceHoldDown Status */
    if (true == keymapdata.KeySeqHoldDown) {
        ui->keySeqHoldDownCheckBox->setChecked(true);
    }
    else {
        ui->keySeqHoldDownCheckBox->setChecked(false);
    }

    /* Load RepeatMode Status */
    if (REPEAT_MODE_BYKEY == keymapdata.RepeatMode) {
        ui->repeatByKeyCheckBox->setChecked(true);
        ui->repeatByTimesCheckBox->setChecked(false);
    }
    else if (REPEAT_MODE_BYTIMES == keymapdata.RepeatMode) {
        ui->repeatByKeyCheckBox->setChecked(false);
        ui->repeatByTimesCheckBox->setChecked(true);
    }
    else {
        ui->repeatByKeyCheckBox->setChecked(false);
        ui->repeatByTimesCheckBox->setChecked(false);
    }

    /* Load RepeatTimes */
    if (REPEAT_TIMES_MIN <= keymapdata.RepeatTimes && keymapdata.RepeatTimes <= REPEAT_TIMES_MAX) {
        ui->repeatTimesSpinBox->setValue(keymapdata.RepeatTimes);
    }
    else {
        ui->repeatTimesSpinBox->setValue(REPEAT_TIMES_DEFAULT);
    }

    if (!isSpecialVJoySource && !(QKeyMapper::KeyMappingDataList->at(m_ItemRow) == previousKeymapData)) {
        notifySaveSettingDirty();
    }

    updateMappingCodeDisplay();
}

QString QItemSetupDialog::normalizeDialogOriginalKeyText(QString originalKey)
{
    static QRegularExpression simplified_regex(R"([\r\n]+)");
    static QRegularExpression whitespace_reg(R"(\s+)");
    originalKey.replace(simplified_regex, " ");
    originalKey.remove(whitespace_reg);
    return originalKey;
}

QString QItemSetupDialog::normalizeDialogMappingKeyText(QString mappingKey)
{
    static QRegularExpression simplified_regex(R"([\r\n]+)");
    static QRegularExpression whitespace_reg(R"(\s+)");
    static QRegularExpression sendtext_regex(REGEX_PATTERN_SENDTEXT_FIND, QRegularExpression::MultilineOption);
    static QRegularExpression run_regex(REGEX_PATTERN_RUN_FIND);
    static QRegularExpression switchtab_regex(REGEX_PATTERN_SWITCHTAB_FIND);
    static QRegularExpression keysequencebreak_regex(REGEX_PATTERN_KEYSEQUENCEBREAK_FIND);
    static QRegularExpression keysequencetoggle_regex(REGEX_PATTERN_KEYSEQUENCETOGGLE_FIND);
    static QRegularExpression keysequencepause_regex(REGEX_PATTERN_KEYSEQUENCEPAUSE_FIND);
    static QRegularExpression keysequencecontinue_regex(REGEX_PATTERN_KEYSEQUENCECONTINUE_FIND);
    static QRegularExpression unlock_regex(REGEX_PATTERN_UNLOCK_FIND);
    static QRegularExpression showfbutton_regex(REGEX_PATTERN_SHOWFBUTTON_FIND);
    static QRegularExpression hidefbutton_regex(REGEX_PATTERN_HIDEFBUTTON_FIND);
    static QRegularExpression repeat_regex(REGEX_PATTERN_REPEAT_FIND);
    static QRegularExpression onlyonce_regex(REGEX_PATTERN_ONLYONCE_FIND);
    static QRegularExpression macro_regex(REGEX_PATTERN_MACRO_FIND);

    QPair<QString, QStringList> extractResult = extractSpecialPatternsWithBracketBalancing(
        mappingKey,
        sendtext_regex,
        run_regex,
        switchtab_regex,
        keysequencebreak_regex,
        keysequencetoggle_regex,
        keysequencepause_regex,
        keysequencecontinue_regex,
        unlock_regex,
        showfbutton_regex,
        hidefbutton_regex,
        QRegularExpression(),
        repeat_regex,
        onlyonce_regex,
        macro_regex
    );
    QString tempMappingKey = extractResult.first;
    QStringList preservedParts = extractResult.second;

    tempMappingKey.replace(simplified_regex, " ");
    tempMappingKey.remove(whitespace_reg);

    for (int i = 0; i < preservedParts.size(); ++i) {
        QString placeholder = QString("__PRESERVED_PLACEHOLDER_%1__").arg(i);
        tempMappingKey.replace(placeholder, preservedParts[i]);
    }
    return tempMappingKey;
}

void QItemSetupDialog::resetKeyUpEditSessionBaseline(const QString &displayedKeyUp, const QStringList &keyUpComments)
{
    m_InitialKeyUpNormalized = normalizeDialogMappingKeyText(displayedKeyUp);
    m_InitialKeyUpComments = keyUpComments;
    m_KeyUpEditedInSession = false;
}

bool QItemSetupDialog::isKeyUpEditedInSession(const QString &normalizedKeyUp) const
{
    if (normalizedKeyUp != m_InitialKeyUpNormalized) {
        return true;
    }
    if (!m_PendingMappingKeyUpSegments.isEmpty() && m_PendingMappingKeyUpComments != m_InitialKeyUpComments) {
        return true;
    }
    return false;
}

void QItemSetupDialog::updateMappingInfoByOrder(int update_order)
{
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return;
    }

    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    // Define update priorities based on focus or specified order
    QList<int> updatePriorities;
    if (update_order != MAPPING_UPDATE_ORDER_DEFAULT) {
        if (update_order == MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST) {
            updatePriorities << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST;
        }
        else if (update_order == MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST) {
            updatePriorities << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST;
        }
        else {
            updatePriorities << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST;
        }
    }
    else {
        // Determine focus-based priority if available
        QWidget* focusWidget = QApplication::focusWidget();
        if (focusWidget) {
            if (focusWidget == ui->originalKeyLineEdit) {
                updatePriorities << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST;
            }
            else if (focusWidget == ui->SetupDialog_MappingKeyLineEdit) {
                updatePriorities << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST;
            }
            else if (focusWidget == ui->SetupDialog_MappingKey_KeyUpLineEdit) {
                updatePriorities << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST;
            }
            else {
                // Default priority order if no relevant widget has focus
                updatePriorities << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST;
            }
        }
        else {
            // No focus widget, use defaults order
            updatePriorities << MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST << MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST;
        }
    }

    const MAP_KEYDATA sourceRow = QKeyMapper::KeyMappingDataList->at(m_ItemRow);

    // Pre-normalize all three local copies BEFORE running the focus-priority validation loop
    // so cross-field checks (e.g. focus in OriginalKey while MappingKey contains whitespace) see normalized peers.
    QString originalKeytoUpdate = normalizeDialogOriginalKeyText(ui->originalKeyLineEdit->text());
    QString mappingKeytoUpdate = normalizeDialogMappingKeyText(ui->SetupDialog_MappingKeyLineEdit->text());
    QString mappingKey_KeyUptoUpdate = normalizeDialogMappingKeyText(ui->SetupDialog_MappingKey_KeyUpLineEdit->text());

    const QString sourceOriginalNormalized = normalizeDialogOriginalKeyText(sourceRow.Original_Key);
    const QString sourceMappingNormalized = normalizeDialogMappingKeyText(sourceRow.Mapping_Keys.join(SEPARATOR_NEXTARROW));
    const bool originalKeyChanged = (originalKeytoUpdate != sourceOriginalNormalized);
    const bool pressKeyChanged = (mappingKeytoUpdate != sourceMappingNormalized);
    const bool keyUpEditedByUser = isKeyUpEditedInSession(mappingKey_KeyUptoUpdate);
    const bool pendingPressCommentsChanged = !m_PendingMappingComments.isEmpty();
    const bool pendingKeyUpCommentsChanged = !m_PendingMappingKeyUpComments.isEmpty();

    // If none of the three keys changed, skip hidden KeyUp backfill and avoid blocking on legacy KeyUp.
    if (!originalKeyChanged && !pressKeyChanged && !keyUpEditedByUser) {
        if (pendingPressCommentsChanged || pendingKeyUpCommentsChanged) {
            MAP_KEYDATA &liveRow = (*QKeyMapper::KeyMappingDataList)[m_ItemRow];
            const MAP_KEYDATA previousRow = liveRow;
            if (pendingPressCommentsChanged) {
                QStringList oldSegs = m_PendingMappingKeysSegments.isEmpty() ? liveRow.Mapping_Keys : m_PendingMappingKeysSegments;
                liveRow.MappingKeys_Comments = QKeyMapper::reconcileMappingKeyComments(oldSegs, m_PendingMappingComments, liveRow.Mapping_Keys);
                m_PendingMappingComments.clear();
                m_PendingMappingKeysSegments.clear();
            }
            if (pendingKeyUpCommentsChanged) {
                QStringList oldKeyUpSegs = m_PendingMappingKeyUpSegments.isEmpty() ? liveRow.MappingKeys_KeyUp : m_PendingMappingKeyUpSegments;
                liveRow.MappingKeys_KeyUp_Comments = QKeyMapper::reconcileMappingKeyComments(oldKeyUpSegs, m_PendingMappingKeyUpComments, liveRow.MappingKeys_KeyUp);
                m_PendingMappingKeyUpComments.clear();
                m_PendingMappingKeyUpSegments.clear();
            }
            refreshItemSourceTableOrAffectedTabs(m_TabIndex);
            refreshAllRelatedUI();
            const QString displayedKeyUp = liveRow.MappingKeys_KeyUp.isEmpty()
                ? liveRow.Mapping_Keys.join(SEPARATOR_NEXTARROW)
                : liveRow.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW);
            resetKeyUpEditSessionBaseline(displayedKeyUp, liveRow.MappingKeys_KeyUp_Comments);
            if (!(liveRow == previousRow)) {
                notifySaveSettingDirty();
            }
        }
        emit QKeyMapper::getInstance()->showPopupMessage_Signal(tr("Key mapping updated successfully"), SUCCESS_COLOR, 3000);
        return;
    }

    // Decoupled hidden KeyUp auto-backfill BEFORE per-field validation (candidate copy only).
    bool didAutoBackfillHiddenKeyUp = false;
    const QStringList candidatePressSeqList = mappingKeytoUpdate.isEmpty()
        ? QStringList{}
        : splitMappingKeyString(mappingKeytoUpdate, SPLIT_WITH_NEXT);
    const QStringList candidateKeyUpSeqList = mappingKey_KeyUptoUpdate.isEmpty()
        ? QStringList{}
        : splitMappingKeyString(mappingKey_KeyUptoUpdate, SPLIT_WITH_NEXT);
    // Use the actual source row SendTiming at transaction start (not passively grayed-out combobox text)
    // so dialog and main-table inline edits follow identical hidden KeyUp backfill rules.
    const int effectiveSendTiming = sourceRow.SendTiming;
    if ((originalKeyChanged || pressKeyChanged) && !keyUpEditedByUser
        && QKeyMapper::shouldAutoBackfillHiddenKeyUp(originalKeytoUpdate,
                                                     candidatePressSeqList,
                                                     candidateKeyUpSeqList,
                                                     effectiveSendTiming)) {
        mappingKey_KeyUptoUpdate = mappingKeytoUpdate;
        didAutoBackfillHiddenKeyUp = true;
    }

    // Execute validation in priority order, stopping on first validation error
    bool allUpdatesSuccessful = true;
    for (int priority : std::as_const(updatePriorities)) {
        bool success = false;

        switch (priority) {
            case MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST:
                // Validate original key without updating UI
                success = updateOriginalKey(originalKeytoUpdate, mappingKeytoUpdate, m_ItemRow);
                break;
            case MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST:
                // Validate mapping key without updating UI
                success = updateMappingKey(mappingKeytoUpdate, originalKeytoUpdate, m_ItemRow);
                break;
            case MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST:
                // Validate mapping key key-up without updating UI
                success = updateMappingKeyKeyUp(mappingKey_KeyUptoUpdate, originalKeytoUpdate, m_ItemRow);
                break;
            default:
                continue; // Skip unknown priorities
        }

        // Stop on first validation error - error message already shown by update functions
        if (!success) {
            allUpdatesSuccessful = false;
            break;
        }
    }

    // Apply UI updates only if all validations passed
    if (allUpdatesSuccessful && !updatePriorities.isEmpty()) {
        // Update LineEdit controls with validated and potentially modified content
        QKeyMapper::ExclusiveGroupConflictResolutionResult updateResult = static_cast<QKeyMapper::ExclusiveGroupConflictResolutionResult>(
            updateAllMappingInfoFinally(originalKeytoUpdate, mappingKeytoUpdate, mappingKey_KeyUptoUpdate, didAutoBackfillHiddenKeyUp));
        if (updateResult == QKeyMapper::ExclusiveGroupConflictResolutionResult::ChangeCancelled) {
            return;
        }

        // Show success message
        QString popupMessage;
        QString popupMessageColor;
        int popupMessageDisplayTime = 3000;

        if (updateResult == QKeyMapper::ExclusiveGroupConflictResolutionResult::CurrentRowDisabledAndOtherRowsDisabled) {
            popupMessageColor = WARNING_COLOR;
            popupMessage = tr("Key mapping updated successfully")
                         + tr(". Conflicting mappings in other mapping tables were disabled, and this mapping was disabled due to a conflict.");
        }
        else if (updateResult == QKeyMapper::ExclusiveGroupConflictResolutionResult::CurrentRowDisabled) {
            popupMessageColor = WARNING_COLOR;
            popupMessage = tr("Key mapping updated successfully") + tr(". But the mapping was disabled due to a conflict.");
        }
        else if (updateResult == QKeyMapper::ExclusiveGroupConflictResolutionResult::OtherRowsDisabled) {
            popupMessageColor = WARNING_COLOR;
            popupMessage = tr("Key mapping updated successfully")
                         + tr(". Conflicting mappings in other mapping tables were disabled.");
        }
        else {
            popupMessageColor = SUCCESS_COLOR;
            popupMessage = tr("Key mapping updated successfully");
        }
        emit QKeyMapper::getInstance()->showPopupMessage_Signal(popupMessage, popupMessageColor, popupMessageDisplayTime);
    }
}

bool QItemSetupDialog::updateOriginalKey(QString &originalKey, const QString &mappingKey, int rowindex)
{
    originalKey = normalizeDialogOriginalKeyText(originalKey);

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[" << __func__ << "] OriginalKeyText remove whitespace -> " << originalKey;
#endif

    ValidationResult result = QKeyMapper::validateOriginalKeyString(originalKey, rowindex, mappingKey);

    QString popupMessage;
    QString popupMessageColor;
    int popupMessageDisplayTime = 3000;
    if (result.isValid) {
        return true;
    }
    else {
        popupMessageColor = FAILURE_COLOR;
        popupMessage = tr(ORIGINALKEYLABEL_STR) + " -> " + result.errorMessage;
        emit QKeyMapper::getInstance()->showPopupMessage_Signal(popupMessage, popupMessageColor, popupMessageDisplayTime);
        return false;
    }
}

bool QItemSetupDialog::updateMappingKey(QString &mappingKey, const QString &originalKey, int rowindex)
{
    mappingKey = normalizeDialogMappingKeyText(mappingKey);

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[" << __func__ << "] MappingKeyText after preserving Run(...) and SendText(...) and removing whitespace -> " << mappingKey;
#endif

    QStringList mappingKeySeqList = mappingKey.isEmpty() ? QStringList{} : splitMappingKeyString(mappingKey, SPLIT_WITH_NEXT);
    ValidationResult result = QKeyMapper::validateMappingKeyString(mappingKey, mappingKeySeqList, rowindex, originalKey);

    QString popupMessage;
    QString popupMessageColor;
    int popupMessageDisplayTime = 3000;
    if (result.isValid) {
        return true;
    }
    else {
        popupMessageColor = FAILURE_COLOR;
        popupMessage = tr(MAPPINGKEYLABEL_STR) + " -> " + result.errorMessage;
        emit QKeyMapper::getInstance()->showPopupMessage_Signal(popupMessage, popupMessageColor, popupMessageDisplayTime);
        return false;
    }
}

bool QItemSetupDialog::updateMappingKeyKeyUp(QString &mappingKey, const QString &originalKey, int rowindex)
{
    mappingKey = normalizeDialogMappingKeyText(mappingKey);

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[" << __func__ << "] KeyUp MappingKeyText after preserving Run(...) and SendText(...) and removing whitespace -> " << mappingKey;
#endif

    ValidationResult result;
    if (mappingKey.isEmpty()) {
        result.isValid = true;
    }
    else {
        QStringList mappingKeySeqList = splitMappingKeyString(mappingKey, SPLIT_WITH_NEXT);
        result = QKeyMapper::validateMappingKeyString(mappingKey, mappingKeySeqList, rowindex, originalKey);
    }

    QString popupMessage;
    QString popupMessageColor;
    int popupMessageDisplayTime = 3000;
    if (result.isValid) {
        return true;
    }
    else {
        popupMessageColor = FAILURE_COLOR;
        popupMessage = tr(KEYUPMAPPINGLABEL_STR) + " -> " + result.errorMessage;
        emit QKeyMapper::getInstance()->showPopupMessage_Signal(popupMessage, popupMessageColor, popupMessageDisplayTime);
        return false;
    }
}

int QItemSetupDialog::updateAllMappingInfoFinally(const QString &originalKey, const QString &mappingKey,
                                                  const QString &mappingKey_KeyUp, bool didAutoBackfillHiddenKeyUp)
{
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return static_cast<int>(QKeyMapper::ExclusiveGroupConflictResolutionResult::NoConflict);
    }

    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return static_cast<int>(QKeyMapper::ExclusiveGroupConflictResolutionResult::NoConflict);
    }

    const MAP_KEYDATA previousKeymapData = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
    MAP_KEYDATA candidate = previousKeymapData;
    candidate.Original_Key = originalKey;

    /* Candidate MappingKey Update */
    const QStringList oldMappingKeys = candidate.Mapping_Keys;
    candidate.Mapping_Keys = mappingKey.isEmpty() ? QStringList{} : splitMappingKeyString(mappingKey, SPLIT_WITH_NEXT);
    const QStringList &newSegs = candidate.Mapping_Keys;
    bool consumePendingPressComments = false;

    /* Candidate MappingKey Comments Update */
    if (!m_PendingMappingComments.isEmpty()) {
        QStringList oldSegs = m_PendingMappingKeysSegments;
        if (oldSegs.isEmpty()) {
            oldSegs = newSegs;
        }
        candidate.MappingKeys_Comments =
            QKeyMapper::reconcileMappingKeyComments(oldSegs, m_PendingMappingComments, newSegs);
        consumePendingPressComments = true;
    } else if (oldMappingKeys != newSegs) {
        candidate.MappingKeys_Comments =
            QKeyMapper::reconcileMappingKeyComments(oldMappingKeys, candidate.MappingKeys_Comments, newSegs);
    }

    /* Candidate KeyUp MappingKey Update */
    const QStringList oldKeyUpMappingKeys = candidate.MappingKeys_KeyUp;
    bool consumePendingKeyUpComments = false;
    QKeyMapper::syncMappingRowPureKeys(candidate);

    if (didAutoBackfillHiddenKeyUp) {
        QKeyMapper::applyKeyUpBackfillFromPressMapping(candidate);
        consumePendingKeyUpComments = true;
    }
    else if (mappingKey_KeyUp.isEmpty()) {
        candidate.MappingKeys_KeyUp = candidate.Mapping_Keys;
        candidate.Pure_MappingKeys_KeyUp = candidate.Pure_MappingKeys;
        candidate.MappingKeys_KeyUp_Comments.clear();
        consumePendingKeyUpComments = true;
    }
    else {
        candidate.MappingKeys_KeyUp = splitMappingKeyString(mappingKey_KeyUp, SPLIT_WITH_NEXT);
        const QStringList &newKeyUpSegs = candidate.MappingKeys_KeyUp;

        if (!m_PendingMappingKeyUpComments.isEmpty()) {
            QStringList oldKeyUpSegs = m_PendingMappingKeyUpSegments;
            if (oldKeyUpSegs.isEmpty()) {
                oldKeyUpSegs = newKeyUpSegs;
            }
            candidate.MappingKeys_KeyUp_Comments =
                QKeyMapper::reconcileMappingKeyComments(oldKeyUpSegs, m_PendingMappingKeyUpComments, newKeyUpSegs);
            consumePendingKeyUpComments = true;
        } else if (oldKeyUpMappingKeys != newKeyUpSegs) {
            candidate.MappingKeys_KeyUp_Comments =
                QKeyMapper::reconcileMappingKeyComments(oldKeyUpMappingKeys, candidate.MappingKeys_KeyUp_Comments, newKeyUpSegs);
        }
    }

    // Synchronize all three pure-key lists before complete-row safety validation and conflict resolution.
    QKeyMapper::syncMappingRowPureKeys(candidate);

    const ValidationResult completeValidation = QKeyMapper::validateCompleteMappingRowKeys(
        candidate.Original_Key, candidate.Mapping_Keys, candidate.MappingKeys_KeyUp, INITIAL_ROW_INDEX, false);
    if (!completeValidation.isValid) {
        emit QKeyMapper::getInstance()->showPopupMessage_Signal(
            tr(MAPPINGKEYLABEL_STR) + " -> " + completeValidation.errorMessage, FAILURE_COLOR, 3000);
        return static_cast<int>(QKeyMapper::ExclusiveGroupConflictResolutionResult::ChangeCancelled);
    }

    if (QKeyMapper_Worker::parseSpecialVJoyOriginalKey(candidate.Original_Key)) {
        QKeyMapper::normalizeSpecialVJoyIneligibleRowAttributes(candidate);
    }

    // Candidate-aware atomic commit: live table stays untouched until modal confirmation passes.
    const QKeyMapper::ExclusiveGroupConflictResolutionResult conflictResult =
        QKeyMapper::getInstance()->commitCandidateRowWithConflictResolution(m_TabIndex, m_ItemRow, candidate, false, false);
    if (conflictResult == QKeyMapper::ExclusiveGroupConflictResolutionResult::ChangeCancelled) {
        return static_cast<int>(conflictResult);
    }

    if (consumePendingPressComments) {
        m_PendingMappingComments.clear();
        m_PendingMappingKeysSegments.clear();
    }
    if (consumePendingKeyUpComments) {
        m_PendingMappingKeyUpComments.clear();
        m_PendingMappingKeyUpSegments.clear();
    }

    refreshItemSourceTableOrAffectedTabs(m_TabIndex);
    refreshAllRelatedUI();

    if (m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
        const MAP_KEYDATA &committedRow = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
        const QString displayedKeyUp = committedRow.MappingKeys_KeyUp.isEmpty()
            ? committedRow.Mapping_Keys.join(SEPARATOR_NEXTARROW)
            : committedRow.MappingKeys_KeyUp.join(SEPARATOR_NEXTARROW);
        resetKeyUpEditSessionBaseline(displayedKeyUp, committedRow.MappingKeys_KeyUp_Comments);
    }

    if (!(QKeyMapper::KeyMappingDataList->at(m_ItemRow) == previousKeymapData)
        || conflictResult == QKeyMapper::ExclusiveGroupConflictResolutionResult::OtherRowsDisabled
        || conflictResult == QKeyMapper::ExclusiveGroupConflictResolutionResult::CurrentRowDisabledAndOtherRowsDisabled) {
        notifySaveSettingDirty();
    }

    return static_cast<int>(conflictResult);
}

void QItemSetupDialog::keyMappingTableItemCheckStateChanged(int row, int col, bool checked)
{
    Q_UNUSED(checked);
    if (row < 0 || row >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    if (row != m_ItemRow) {
        return;
    }

    m_IsRefreshingPassiveUI = true;
    const auto restoreRefreshing = qScopeGuard([this]() {
        m_IsRefreshingPassiveUI = false;
    });

    const MAP_KEYDATA &sourceRow = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
    const bool isSpecialVJoySource = QKeyMapper_Worker::parseSpecialVJoyOriginalKey(sourceRow.Original_Key);

    if (col == BURST_MODE_COLUMN) {
        const bool displayedBurst = isSpecialVJoySource ? false : sourceRow.Burst;
        bool burst = ui->burstCheckBox->isChecked();
        if (burst != displayedBurst) {
            ui->burstCheckBox->setChecked(displayedBurst);

#ifdef DEBUG_LOGOUT_ON
            qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Sync Burst check state -> " << displayedBurst;
#endif
        }
    }
    else if (col == LOCK_COLUMN) {
        const bool displayedLock = isSpecialVJoySource ? false : sourceRow.Lock;
        bool lock = ui->lockCheckBox->isChecked();
        if (lock != displayedLock) {
            ui->lockCheckBox->setChecked(displayedLock);

#ifdef DEBUG_LOGOUT_ON
            qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Sync Lock checkstate -> " << displayedLock;
#endif
        }
    }
    else if (col == DISABLED_COLUMN) {
        bool disabled = ui->disabledCheckBox->isChecked();
        if (disabled != sourceRow.Disabled) {
            ui->disabledCheckBox->setChecked(sourceRow.Disabled);

#ifdef DEBUG_LOGOUT_ON
            qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Sync Disabled checkstate -> " << QKeyMapper::KeyMappingDataList->at(m_ItemRow).Disabled;
#endif
        }
    }
    else if (col == FLOATING_COLUMN) {
        if (m_FloatingButtonSetupDialog != Q_NULLPTR
            && m_FloatingButtonSetupDialog->getItemRow() == m_ItemRow) {
            m_FloatingButtonSetupDialog->refreshFromCurrentItem();

#ifdef DEBUG_LOGOUT_ON
            qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Sync FloatingButton checkstate -> " << QKeyMapper::KeyMappingDataList->at(m_ItemRow).FloatingButton_Enable;
#endif
        }
    }

    updateMappingCodeDisplay();
}

void QItemSetupDialog::copyMappingCodeToClipboard()
{
    updateMappingCodeDisplay();

    const QString mappingCode = m_MappingCodeLineEdit->text().trimmed();
    QKeyMapper *keyMapper = QKeyMapper::getInstance();
    if (mappingCode.isEmpty()) {
        if (keyMapper != Q_NULLPTR) {
            keyMapper->showFailurePopup(tr("Failed to generate mapping code."));
        }
        return;
    }

    QKeyMapper::copyStringToClipboard(mappingCode);
    if (keyMapper != Q_NULLPTR) {
        keyMapper->showInformationPopup(tr("Mapping code copied to clipboard."));
    }
}

void QItemSetupDialog::applyClipboardMappingCode()
{
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return;
    }

    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    QString clipboardText;
    QKeyMapper *keyMapper = QKeyMapper::getInstance();
    if (keyMapper == Q_NULLPTR) {
        return;
    }

    if (!QKeyMapper::readClipboardText(clipboardText) || clipboardText.trimmed().isEmpty()) {
        keyMapper->showFailurePopup(tr("Clipboard does not contain a mapping code."));
        return;
    }

    const QKeyMapper::MappingCodeApplyResult result = keyMapper->applyMappingCodeToSourceRow(m_TabIndex, m_ItemRow, clipboardText);
    if (!result.success) {
        keyMapper->showFailurePopup(result.errorMessage);
        return;
    }

    keyMapper->showInformationPopup(QKeyMapper::mappingCodeApplySuccessMessage(result));
}

void QItemSetupDialog::on_burstpressSpinBox_valueChanged(int value)
{
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (auto *mapper = QKeyMapper::getInstance(); mapper && mapper->setMappingSourceRowBurstTiming(m_ItemRow, value, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "] Burst Press Time -> " << value;
#endif
    }
}

void QItemSetupDialog::on_burstreleaseSpinBox_valueChanged(int value)
{
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (auto *mapper = QKeyMapper::getInstance(); mapper && mapper->setMappingSourceRowBurstTiming(m_ItemRow, std::nullopt, value)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "] Burst Release Time -> " << value;
#endif
    }
}

void QItemSetupDialog::on_burstCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return;
    }

    bool burst = ui->burstCheckBox->isChecked();
    if (burst != QKeyMapper::KeyMappingDataList->at(m_ItemRow).Burst) {
        (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Burst = burst;
        refreshItemSourceCellOrAffectedTabs(m_TabIndex, m_ItemRow, BURST_MODE_COLUMN);
        notifySaveSettingDirty();

#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Burst -> " << burst;
#endif
    }
}


void QItemSetupDialog::on_lockCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return;
    }

    bool lock = ui->lockCheckBox->isChecked();
    if (lock != QKeyMapper::KeyMappingDataList->at(m_ItemRow).Lock) {
        (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Lock = lock;
        refreshItemSourceCellOrAffectedTabs(m_TabIndex, m_ItemRow, LOCK_COLUMN);
        notifySaveSettingDirty();

#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Lock -> " << lock;
#endif
    }

    refreshMappingKeyRelatedUI();
}

void QItemSetupDialog::on_disabledCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    const bool previousDisabled = QKeyMapper::KeyMappingDataList->at(m_ItemRow).Disabled;
    bool disabled = ui->disabledCheckBox->isChecked();
    if (disabled != previousDisabled) {
        (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Disabled = disabled;
        refreshItemSourceCellOrAffectedTabs(m_TabIndex, m_ItemRow, DISABLED_COLUMN);

        // Keep behavior consistent with the table: enabling an item will auto-disable
        // other enabled items in the same normalized OriginalKey group.
        int autoDisabledCount = 0;
        if (!disabled) {
            autoDisabledCount = QKeyMapper::getInstance()->applyExclusiveEnableMutualExclusion(m_TabIndex, m_ItemRow, true);
        }

        if (QKeyMapper::KeyMappingDataList->at(m_ItemRow).Disabled != previousDisabled || autoDisabledCount > 0) {
            notifySaveSettingDirty();
        }
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Disabled -> " << QKeyMapper::KeyMappingDataList->at(m_ItemRow).Disabled;
#endif
    }
}

void QItemSetupDialog::on_sendTimingComboBox_currentIndexChanged(int index)
{
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (auto *mapper = QKeyMapper::getInstance(); mapper && mapper->setMappingSourceRowSendTiming(m_ItemRow, index)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "] SendTiming -> " << index;
#endif
    }
    if (QKeyMapper::KeyMappingDataList && m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
        refreshMappingKeyRelatedUI();
        updateKeyUpMappingEnabledState();
    }
}

void QItemSetupDialog::updateKeyUpMappingEnabledState()
{
    const int timing = ui->sendTimingComboBox->currentIndex();
    const bool needKeyUp = (timing == SENDTIMING_KEYUP
        || timing == SENDTIMING_KEYDOWN_AND_KEYUP
        || timing == SENDTIMING_NORMAL_AND_KEYUP);
    ui->mappingKey_KeyUpLabel->setEnabled(needKeyUp);
    ui->SetupDialog_MappingKey_KeyUpLineEdit->setEnabled(needKeyUp);
    ui->mappingKey_KeyUpSequenceEditButton->setEnabled(needKeyUp);
}

void QItemSetupDialog::on_pasteTextModeComboBox_currentIndexChanged(int index)
{
    Q_UNUSED(index);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    const int pastetextmode_index = ui->pasteTextModeComboBox->currentIndex();
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowAdvancedOptions(m_ItemRow, std::nullopt, pastetextmode_index, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] PasteTextMode -> " << pastetextmode_index;
#endif
    }
}

void QItemSetupDialog::on_sendMappingKeyMethodComboBox_currentIndexChanged(int index)
{
    Q_UNUSED(index);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    int sendmappingkeymethod_index = ui->sendMappingKeyMethodComboBox->currentIndex();
    if (sendmappingkeymethod_index != QKeyMapper::KeyMappingDataList->at(m_ItemRow).SendMappingKeyMethod) {
        (*QKeyMapper::KeyMappingDataList)[m_ItemRow].SendMappingKeyMethod = sendmappingkeymethod_index;
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] SendMappingKeyMethod -> " << sendmappingkeymethod_index;
#endif
    }
}

void QItemSetupDialog::on_checkCombKeyOrderCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    const bool checkcombkeyorder = ui->checkCombKeyOrderCheckBox->isChecked();
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowInputOptions(m_TabIndex, m_ItemRow, std::nullopt, checkcombkeyorder, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] CheckCombKeyOrder -> " << checkcombkeyorder;
#endif
    }
}

void QItemSetupDialog::on_passThroughCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    const bool passthrough = ui->passThroughCheckBox->isChecked();
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowInputOptions(m_TabIndex, m_ItemRow, passthrough, std::nullopt, std::nullopt)) {
        notifySaveSettingDirty();

#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] PassThrough -> " << passthrough;
#endif
    }
}


void QItemSetupDialog::on_keySeqHoldDownCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    const bool keyseqholddown = ui->keySeqHoldDownCheckBox->isChecked();
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowSequenceOptions(m_ItemRow, keyseqholddown, std::nullopt, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] KeySequenceHoldDown -> " << keyseqholddown;
#endif
    }

    (void)refreshMappingKeyRelatedUI();
}

#if 0
void QItemSetupDialog::on_originalKeyUpdateButton_clicked()
{
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return;
    }

    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    static QRegularExpression whitespace_reg(R"(\s+)");
    QString originalKey = ui->originalKeyLineEdit->text();
    originalKey.remove(whitespace_reg);

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[" << __func__ << "] OriginalKeyText remove whitespace -> " << originalKey;
#endif

    ValidationResult result = QKeyMapper::validateOriginalKeyString(originalKey, m_ItemRow);

    QString popupMessage;
    QString popupMessageColor;
    int popupMessageDisplayTime = 3000;
    if (result.isValid) {
        popupMessageColor = SUCCESS_COLOR;
        popupMessage = tr("OriginalKey update success");

        if ((*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key != originalKey) {
            (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key = originalKey;
        }

        QKeyMapper::getInstance()->updateTableWidgetItem(m_TabIndex, m_ItemRow, ORIGINAL_KEY_COLUMN);

        refreshOriginalKeyRelatedUI();
    }
    else {
        popupMessageColor = FAILURE_COLOR;
        popupMessage = result.errorMessage;
    }
    emit QKeyMapper::getInstance()->showPopupMessage_Signal(popupMessage, popupMessageColor, popupMessageDisplayTime);
}

void QItemSetupDialog::on_mappingKeyUpdateButton_clicked()
{
    updateMappingInfoByOrder(MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST);
}

void QItemSetupDialog::on_mappingKey_KeyUpUpdateButton_clicked()
{
    updateMappingInfoByOrder(MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST);
}
#endif

void QItemSetupDialog::on_recordKeysButton_clicked()
{
    if (Q_NULLPTR == m_KeyRecordDialog) {
        return;
    }

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[on_recordKeysButton_clicked] Show Record Keys Dialog Window";
#endif

    if (!m_KeyRecordDialog->isVisible()) {
        m_KeyRecordDialog->show();
    }
}

void QItemSetupDialog::on_repeatByKeyCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    int repeatmode = REPEAT_MODE_NONE;
    bool repeatbykey = ui->repeatByKeyCheckBox->isChecked();
    ui->repeatByTimesCheckBox->blockSignals(true);
    if (repeatbykey) {
        repeatmode = REPEAT_MODE_BYKEY;
        ui->repeatByTimesCheckBox->setChecked(false);
    }
    else {
        repeatmode = REPEAT_MODE_NONE;
        ui->repeatByTimesCheckBox->setChecked(false);
    }
    ui->repeatByTimesCheckBox->blockSignals(false);
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowSequenceOptions(m_ItemRow, std::nullopt, repeatmode, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]("<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << ") RepeatMode -> " << repeatmode;
#endif
    }
}


void QItemSetupDialog::on_repeatByTimesCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    int repeatmode = REPEAT_MODE_NONE;
    bool repeatbykey = ui->repeatByTimesCheckBox->isChecked();
    ui->repeatByKeyCheckBox->blockSignals(true);
    if (repeatbykey) {
        repeatmode = REPEAT_MODE_BYTIMES;
        ui->repeatByKeyCheckBox->setChecked(false);
    }
    else {
        repeatmode = REPEAT_MODE_NONE;
        ui->repeatByKeyCheckBox->setChecked(false);
    }
    ui->repeatByKeyCheckBox->blockSignals(false);
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowSequenceOptions(m_ItemRow, std::nullopt, repeatmode, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]("<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << ") RepeatMode -> " << repeatmode;
#endif
    }
}

void QItemSetupDialog::on_repeatTimesSpinBox_valueChanged(int value)
{
    Q_UNUSED(value);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    const int current_value = ui->repeatTimesSpinBox->value();
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowSequenceOptions(m_ItemRow, std::nullopt, std::nullopt, current_value)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[on_repeatTimesSpinBox_valueChanged]" << " Row[" << m_ItemRow << "]("<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << ") Repeat Times -> " << current_value;
#endif
    }
}

#if 0
void QItemSetupDialog::on_itemNoteUpdateButton_clicked()
{
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()) {
        return;
    }

    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    QString note_str = ui->itemNoteLineEdit->text();

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[" << __func__ << "] Item note -> " << note_str;
#endif

    QString popupMessage;
    QString popupMessageColor;
    int popupMessageDisplayTime = 3000;

    popupMessageColor = SUCCESS_COLOR;
    popupMessage = tr("Mapping item note update success");

    if ((*QKeyMapper::KeyMappingDataList)[m_ItemRow].Note != note_str) {
        (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Note = note_str;
    }

    QKeyMapper::getInstance()->updateTableWidgetItem(m_TabIndex, m_ItemRow, ORIGINAL_KEY_COLUMN);

    emit QKeyMapper::getInstance()->showPopupMessage_Signal(popupMessage, popupMessageColor, popupMessageDisplayTime);
}
#endif

void QItemSetupDialog::on_mappingKeyUnlockCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    const bool enabled = ui->mappingKeyUnlockCheckBox->isChecked();
    if (auto *mapper = QKeyMapper::getInstance(); mapper && mapper->setMappingSourceRowLockOptions(m_ItemRow, enabled, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "] MappingKeyUnlock -> " << enabled;
#endif
    }
}

void QItemSetupDialog::on_disableOriginalKeyUnlockCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    const bool disabled = ui->disableOriginalKeyUnlockCheckBox->isChecked();
    if (auto *mapper = QKeyMapper::getInstance(); mapper && mapper->setMappingSourceRowLockOptions(m_ItemRow, std::nullopt, disabled)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "] DisableOriginalKeyUnlock -> " << disabled;
#endif
    }
}

void QItemSetupDialog::on_disableFnKeySwitchCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    const bool disablefnkeyswitch = ui->disableFnKeySwitchCheckBox->isChecked();
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowAdvancedOptions(m_ItemRow, std::nullopt, std::nullopt, disablefnkeyswitch)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] DisableFnKeySwitch -> " << disablefnkeyswitch;
#endif
    }
}

#if 0
void QItemSetupDialog::on_postMappingKeyCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    bool postmappingkey = ui->postMappingKeyCheckBox->isChecked();
    if (postmappingkey != QKeyMapper::KeyMappingDataList->at(m_ItemRow).PostMappingKey) {
        (*QKeyMapper::KeyMappingDataList)[m_ItemRow].PostMappingKey = postmappingkey;
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] PostMappingKey -> " << postmappingkey;
#endif
    }
}
#endif

void QItemSetupDialog::on_unbreakableCheckBox_stateChanged(int state)
{
    Q_UNUSED(state);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    const bool unbreakable = ui->unbreakableCheckBox->isChecked();
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowInputOptions(m_TabIndex, m_ItemRow, std::nullopt, std::nullopt, unbreakable)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Unbreakable -> " << unbreakable;
#endif
    }
}

void QItemSetupDialog::on_crosshairSetupButton_clicked()
{
    if (Q_NULLPTR == m_CrosshairSetupDialog) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[on_crosshairConfigButton_clicked] Show Crosshait Config Dialog Window";
#endif

    if (!m_CrosshairSetupDialog->isVisible()) {
        m_CrosshairSetupDialog->setItemRow(m_ItemRow);
        m_CrosshairSetupDialog->show();
    }
}

void QItemSetupDialog::on_floatingButtonSetupButton_clicked()
{
#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[on_floatingButtonSetupButton_clicked]" << "Show Floating Button Setup Dialog Window, row =" << m_ItemRow;
#endif

    QKeyMapper::getInstance()->showFloatingButtonSetupDialog(m_ItemRow);
}

void KeyStringLineEdit::focusInEvent(QFocusEvent *event)
{
    QLineEdit::focusInEvent(event);

    if (objectName() == SETUPDIALOG_MAPKEY_KEYUP_LINEEDIT_NAME) {
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[KeyStringLineEdit::focusInEvent]" << "MappingKey_KeyUp LineEdit focus in, set editing boarder to it.";
#endif
        QItemSetupDialog::setEditingMappingKeyLineEdit(ITEMSETUP_EDITING_KEYUPMAPPINGKEY);
    }
    else if (objectName() == SETUPDIALOG_MAPKEY_LINEEDIT_NAME) {
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[KeyStringLineEdit::focusInEvent]" << "MappingKey LineEdit focus in, set editing boarder to it.";
#endif
        QItemSetupDialog::setEditingMappingKeyLineEdit(ITEMSETUP_EDITING_MAPPINGKEY);
    }
}

void QItemSetupDialog::on_fixedVKeyCodeSpinBox_valueChanged(int value)
{
    Q_UNUSED(value);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    int fixedvkeycode = ui->fixedVKeyCodeSpinBox->value();
    if (fixedvkeycode < FIXED_VIRTUAL_KEY_CODE_MIN || fixedvkeycode > FIXED_VIRTUAL_KEY_CODE_MAX) {
        fixedvkeycode = FIXED_VIRTUAL_KEY_CODE_NONE;
        ui->fixedVKeyCodeSpinBox->setValue(fixedvkeycode);
        return;
    }
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowAdvancedOptions(m_ItemRow, fixedvkeycode, std::nullopt, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        QString fixedvkeycodeStr = QString("0x%1").arg(QString::number(fixedvkeycode, 16).toUpper(), 2, '0');
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "]["<< (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] FixedVKeyCode -> " << fixedvkeycodeStr;
#endif
    }
}

void QItemSetupDialog::refreshAxisOverrideUI()
{
    AxisOverrideUIMode targetMode = AxisOverrideUIMode::Key2MouseSpeed;
    bool supported = false;
    int xValue = MOUSE_SPEED_INHERIT;
    int yValue = MOUSE_SPEED_INHERIT;

    if (QKeyMapper::KeyMappingDataList != Q_NULLPTR
        && m_ItemRow >= 0
        && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
        const MAP_KEYDATA &keymapdata = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
#ifdef VIGEM_CLIENT_SUPPORT
        if (QKeyMapper_Worker::rowSupportsMouse2vJoySensitivityOverride(keymapdata)) {
            targetMode = AxisOverrideUIMode::Mouse2vJoySensitivity;
            supported = true;
            xValue = (VIRTUAL_JOYSTICK_SENSITIVITY_MIN <= keymapdata.Mouse2vJoy_XSensitivity
                      && keymapdata.Mouse2vJoy_XSensitivity <= VIRTUAL_JOYSTICK_SENSITIVITY_MAX)
                ? keymapdata.Mouse2vJoy_XSensitivity
                : MOUSE2VJOY_SENSITIVITY_INHERIT;
            yValue = (VIRTUAL_JOYSTICK_SENSITIVITY_MIN <= keymapdata.Mouse2vJoy_YSensitivity
                      && keymapdata.Mouse2vJoy_YSensitivity <= VIRTUAL_JOYSTICK_SENSITIVITY_MAX)
                ? keymapdata.Mouse2vJoy_YSensitivity
                : MOUSE2VJOY_SENSITIVITY_INHERIT;
        }
        else
#endif
        {
            targetMode = AxisOverrideUIMode::Key2MouseSpeed;
            supported = QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(keymapdata);
            if (MOUSE_SPEED_MIN <= keymapdata.Key2Mouse_XSpeed && keymapdata.Key2Mouse_XSpeed <= MOUSE_SPEED_MAX) {
                xValue = keymapdata.Key2Mouse_XSpeed;
            }
            if (MOUSE_SPEED_MIN <= keymapdata.Key2Mouse_YSpeed && keymapdata.Key2Mouse_YSpeed <= MOUSE_SPEED_MAX) {
                yValue = keymapdata.Key2Mouse_YSpeed;
            }
        }
    }

    QString tooltip;
    int minVal = MOUSE_SPEED_INHERIT;
    int maxVal = MOUSE_SPEED_MAX;
    if (targetMode == AxisOverrideUIMode::Mouse2vJoySensitivity) {
#ifdef VIGEM_CLIENT_SUPPORT
        const int profileX = QKeyMapper::getvJoyXSensitivity();
        const int profileY = QKeyMapper::getvJoyYSensitivity();
        tooltip = tr("Follow Profile uses Virtual Gamepad setting (current: X=%1, Y=%2); 0 ignores mouse movement on that axis")
                      .arg(profileX)
                      .arg(profileY);
#endif
        ui->mouseMoveSpeedLabel->setText(tr("Virtual Stick Sens"));
        ui->key2MouseXSpeedLabel->setText(tr("X Sens"));
        ui->key2MouseYSpeedLabel->setText(tr("Y Sens"));
        minVal = MOUSE2VJOY_SENSITIVITY_INHERIT;
        maxVal = VIRTUAL_JOYSTICK_SENSITIVITY_MAX;
    }
    else {
        const int profileX = QKeyMapper::getJoystick2MouseSpeedX();
        const int profileY = QKeyMapper::getJoystick2MouseSpeedY();
        tooltip = tr("Follow Profile uses Mapping Advanced Setting (current: X=%1, Y=%2)")
                      .arg(profileX)
                      .arg(profileY);
        ui->mouseMoveSpeedLabel->setText(tr("Mouse Move Speed"));
        ui->key2MouseXSpeedLabel->setText(tr("X Speed"));
        ui->key2MouseYSpeedLabel->setText(tr("Y Speed"));
    }

    {
        const QSignalBlocker blockX(ui->key2MouseXSpeedSpinBox);
        const QSignalBlocker blockY(ui->key2MouseYSpeedSpinBox);
        ui->key2MouseXSpeedSpinBox->setRange(minVal, maxVal);
        ui->key2MouseYSpeedSpinBox->setRange(minVal, maxVal);
        ui->key2MouseXSpeedSpinBox->setSingleStep(1);
        ui->key2MouseYSpeedSpinBox->setSingleStep(1);
        ui->key2MouseXSpeedSpinBox->setSpecialValueText(tr("Follow Profile"));
        ui->key2MouseYSpeedSpinBox->setSpecialValueText(tr("Follow Profile"));
        ui->key2MouseXSpeedSpinBox->setValue(xValue);
        ui->key2MouseYSpeedSpinBox->setValue(yValue);
    }

    m_AxisOverrideUIMode = targetMode;

    ui->mouseMoveSpeedLabel->setToolTip(tooltip);
    ui->key2MouseXSpeedLabel->setToolTip(tooltip);
    ui->key2MouseXSpeedSpinBox->setToolTip(tooltip);
    ui->key2MouseYSpeedLabel->setToolTip(tooltip);
    ui->key2MouseYSpeedSpinBox->setToolTip(tooltip);

    ui->mouseMoveSpeedLabel->setEnabled(supported);
    ui->key2MouseXSpeedLabel->setEnabled(supported);
    ui->key2MouseXSpeedSpinBox->setEnabled(supported);
    ui->key2MouseYSpeedLabel->setEnabled(supported);
    ui->key2MouseYSpeedSpinBox->setEnabled(supported);
}

void QItemSetupDialog::on_key2MouseXSpeedSpinBox_valueChanged(int value)
{
    Q_UNUSED(value);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (QKeyMapper::KeyMappingDataList == Q_NULLPTR
        || m_ItemRow < 0
        || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    const MAP_KEYDATA &rowData = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
    if (m_AxisOverrideUIMode == AxisOverrideUIMode::Mouse2vJoySensitivity) {
        if (!QKeyMapper_Worker::rowSupportsMouse2vJoySensitivityOverride(rowData)) {
            return;
        }
        int sens = ui->key2MouseXSpeedSpinBox->value();
        if (sens < MOUSE2VJOY_SENSITIVITY_INHERIT || sens > VIRTUAL_JOYSTICK_SENSITIVITY_MAX) {
            sens = MOUSE2VJOY_SENSITIVITY_INHERIT;
            const QSignalBlocker blocker(ui->key2MouseXSpeedSpinBox);
            ui->key2MouseXSpeedSpinBox->setValue(sens);
            return;
        }
        if (auto *mapper = QKeyMapper::getInstance();
            mapper && mapper->setMappingSourceRowAdvancedOptions(
                m_ItemRow, std::nullopt, std::nullopt, std::nullopt,
                std::nullopt, std::nullopt, sens, std::nullopt)) {
            notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
            qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "][" << (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Mouse2vJoy_XSensitivity -> " << sens;
#endif
        }
        return;
    }

    if (!QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(rowData)) {
        return;
    }
    int speed = ui->key2MouseXSpeedSpinBox->value();
    if (speed < MOUSE_SPEED_INHERIT || speed > MOUSE_SPEED_MAX) {
        speed = MOUSE_SPEED_INHERIT;
        const QSignalBlocker blocker(ui->key2MouseXSpeedSpinBox);
        ui->key2MouseXSpeedSpinBox->setValue(speed);
        return;
    }
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowAdvancedOptions(m_ItemRow, std::nullopt, std::nullopt, std::nullopt, speed, std::nullopt)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "][" << (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Key2Mouse_XSpeed -> " << speed;
#endif
    }
}

void QItemSetupDialog::on_key2MouseYSpeedSpinBox_valueChanged(int value)
{
    Q_UNUSED(value);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (QKeyMapper::KeyMappingDataList == Q_NULLPTR
        || m_ItemRow < 0
        || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) {
        return;
    }

    const MAP_KEYDATA &rowData = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
    if (m_AxisOverrideUIMode == AxisOverrideUIMode::Mouse2vJoySensitivity) {
        if (!QKeyMapper_Worker::rowSupportsMouse2vJoySensitivityOverride(rowData)) {
            return;
        }
        int sens = ui->key2MouseYSpeedSpinBox->value();
        if (sens < MOUSE2VJOY_SENSITIVITY_INHERIT || sens > VIRTUAL_JOYSTICK_SENSITIVITY_MAX) {
            sens = MOUSE2VJOY_SENSITIVITY_INHERIT;
            const QSignalBlocker blocker(ui->key2MouseYSpeedSpinBox);
            ui->key2MouseYSpeedSpinBox->setValue(sens);
            return;
        }
        if (auto *mapper = QKeyMapper::getInstance();
            mapper && mapper->setMappingSourceRowAdvancedOptions(
                m_ItemRow, std::nullopt, std::nullopt, std::nullopt,
                std::nullopt, std::nullopt, std::nullopt, sens)) {
            notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
            qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "][" << (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Mouse2vJoy_YSensitivity -> " << sens;
#endif
        }
        return;
    }

    if (!QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(rowData)) {
        return;
    }
    int speed = ui->key2MouseYSpeedSpinBox->value();
    if (speed < MOUSE_SPEED_INHERIT || speed > MOUSE_SPEED_MAX) {
        speed = MOUSE_SPEED_INHERIT;
        const QSignalBlocker blocker(ui->key2MouseYSpeedSpinBox);
        ui->key2MouseYSpeedSpinBox->setValue(speed);
        return;
    }
    if (auto *mapper = QKeyMapper::getInstance();
        mapper && mapper->setMappingSourceRowAdvancedOptions(m_ItemRow, std::nullopt, std::nullopt, std::nullopt, std::nullopt, speed)) {
        notifySaveSettingDirty();
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Row[" << m_ItemRow << "][" << (*QKeyMapper::KeyMappingDataList)[m_ItemRow].Original_Key << "] Key2Mouse_YSpeed -> " << speed;
#endif
    }
}

void QItemSetupDialog::on_keyRecordEditModeButton_clicked()
{
    m_isItemSetupKeyRecordLineEdit_CapturingKey = false;
    if ((GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0) {
        ui->keyRecordLineEdit->clear();
        return;
    }

    if (m_ItemSetupKeyRecordEditMode == KEYRECORD_EDITMODE_MANUALEDIT) {
        m_ItemSetupKeyRecordEditMode = KEYRECORD_EDITMODE_CAPTURE;
        ui->keyRecordLineEdit->setPlaceholderText(tr("Press any key to record..."));
        ui->keyRecordLineEdit->clear();
        ui->keyRecordLineEdit->setReadOnly(true);
        ui->keyRecordLineEdit->setFocus();
        ui->keyRecordEditModeButton->setText(tr("Edit"));
    }
    else {
        m_ItemSetupKeyRecordEditMode = KEYRECORD_EDITMODE_MANUALEDIT;
        ui->keyRecordLineEdit->setPlaceholderText(QString());
        ui->keyRecordLineEdit->setReadOnly(false);
        ui->keyRecordLineEdit->setFocus();
        ui->keyRecordLineEdit->setCursorPosition(ui->keyRecordLineEdit->text().length());
        ui->keyRecordEditModeButton->setText(tr("Capture"));
    }

    ui->keyRecordCopyButton->setEnabled(m_ItemSetupKeyRecordEditMode == KEYRECORD_EDITMODE_CAPTURE);
}

void QItemSetupDialog::on_keyRecordCopyButton_clicked()
{
    if (m_ItemSetupKeyRecordEditMode != KEYRECORD_EDITMODE_CAPTURE) {
        return;
    }

    const QString recordText = ui->keyRecordLineEdit->text();
    if (recordText.isEmpty()) {
        return;
    }

    QKeyMapper::copyStringToClipboard(recordText);

    constexpr int popupTextElideWidth = 320;
    const QString displayText = ui->keyRecordLineEdit->fontMetrics().elidedText(recordText, Qt::ElideMiddle, popupTextElideWidth);
    if (QKeyMapper *keyMapper = QKeyMapper::getInstance()) {
        keyMapper->showInformationPopup(tr("%1 copied to clipboard.").arg(QString("\"%1\"").arg(displayText)));
    }
}

void QItemSetupDialog::on_keyRecordLineEdit_textChanged(const QString &text)
{
    Q_UNUSED(text);
    bool set_place_holder = false;
    if (QKeyMapper::getInstance()->m_KeyMapStatus == QKeyMapper::KEYMAP_IDLE) {
        if (m_ItemSetupKeyRecordEditMode == KEYRECORD_EDITMODE_CAPTURE) {
            if (ui->keyRecordLineEdit->hasFocus()) {
                set_place_holder = true;
            }
        }
    }

    if (set_place_holder) {
        ui->keyRecordLineEdit->setPlaceholderText(tr("Press any key to record..."));
    }
    else {
        ui->keyRecordLineEdit->setPlaceholderText(QString());
    }

    ui->keyRecordLineEdit->setToolTip(ui->keyRecordLineEdit->text());
}

void QItemSetupDialog::on_itemNoteLineEdit_textChanged(const QString &text)
{
    Q_UNUSED(text);
    if (m_IsRefreshingPassiveUI) {
        return;
    }
    if (m_TabIndex < 0 || m_TabIndex >= QKeyMapper::s_KeyMappingTabInfoList.size()
        || !QKeyMapper::KeyMappingDataList || m_ItemRow < 0 || m_ItemRow >= QKeyMapper::KeyMappingDataList->size()) return;
    const QString note = ui->itemNoteLineEdit->text();
    if (auto *mapper = QKeyMapper::getInstance(); mapper && mapper->setMappingSourceRowNote(m_TabIndex, m_ItemRow, note)) {
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace().noquote() << "[" << __func__ << "] Item note -> " << note;
#endif
        notifySaveSettingDirty();
    }
}

void QItemSetupDialog::OrikeyComboBox_currentTextChangedSlot(const QString &text)
{
    if (!text.isEmpty()) {
        ui->SetupDialog_OriginalKeyListComboBox->setToolTip(text);
    }
}

void QItemSetupDialog::MapkeyComboBox_currentTextChangedSlot(const QString &text)
{
    if (!text.isEmpty()) {
        ui->SetupDialog_MappingKeyListComboBox->setToolTip(text);
    }
}

void QItemSetupDialog::on_mappingKey_SequenceEditButton_clicked()
{
    QMappingSequenceEdit *mappingSequenceEdit = QKeyMapper::getInstance()->m_MappingSequenceEdit;

    if (mappingSequenceEdit) {
        if (!mappingSequenceEdit->reopenMappingSequenceEditConfirm()) {
            return;
        }

        QString title =  tr("Mapping Sequence Edit") + " : " + tr("MappingKey");
        mappingSequenceEdit->setTitle(title);

        // Use pending comments from last confirm if available, otherwise fall back to stored comments
        QStringList comments;
        if (!m_PendingMappingComments.isEmpty()) {
            // Pending: comments from recent "confirm" not yet committed via "Update"
            QStringList currentSegs = splitMappingKeyString(
                QKeyMapper::getTrimmedMappingKeyString(ui->SetupDialog_MappingKeyLineEdit->text()), SPLIT_WITH_NEXT);
            // Use the exact segment list that was saved alongside the pending comments
            QStringList oldSegs = m_PendingMappingKeysSegments;
            if (oldSegs.isEmpty()) {
                oldSegs = currentSegs;
            }
            comments = QKeyMapper::reconcileMappingKeyComments(
                oldSegs, m_PendingMappingComments, currentSegs);
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[on_mappingKey_SequenceEditButton_clicked] Using pending comments:" << m_PendingMappingComments
                     << "oldSegs:" << oldSegs << "->" << comments;
#endif
        } else if (m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
            // Fallback: stored comments in MAP_KEYDATA
            const MAP_KEYDATA &keymapdata = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
            QStringList oldSegs = splitMappingKeyString(
                QKeyMapper::getTrimmedMappingKeyString(ui->SetupDialog_MappingKeyLineEdit->text()), SPLIT_WITH_NEXT);
            comments = QKeyMapper::reconcileMappingKeyComments(
                keymapdata.Mapping_Keys, keymapdata.MappingKeys_Comments, oldSegs);
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[on_mappingKey_SequenceEditButton_clicked] Using stored comments:" << comments;
#endif
        }
        mappingSequenceEdit->setMappingSequenceWithComments(ui->SetupDialog_MappingKeyLineEdit->text(), comments);
        mappingSequenceEdit->setMappingSequenceEditType(MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS);

        QKeyMapper::getInstance()->showMappingSequenceEdit();
    }
}


void QItemSetupDialog::on_mappingKey_KeyUpSequenceEditButton_clicked()
{
    QMappingSequenceEdit *mappingSequenceEdit = QKeyMapper::getInstance()->m_MappingSequenceEdit;

    if (mappingSequenceEdit) {
        if (!mappingSequenceEdit->reopenMappingSequenceEditConfirm()) {
            return;
        }

        QString title = tr("Mapping Sequence Edit") + " : " + tr("KeyUpMapping");
        mappingSequenceEdit->setTitle(title);

        // Use pending comments from last confirm if available, otherwise fall back to stored comments
        QStringList comments;
        if (!m_PendingMappingKeyUpComments.isEmpty()) {
            QStringList currentSegs = splitMappingKeyString(
                QKeyMapper::getTrimmedMappingKeyString(ui->SetupDialog_MappingKey_KeyUpLineEdit->text()), SPLIT_WITH_NEXT);
            // Use the exact segment list that was saved alongside the pending comments
            QStringList oldSegs = m_PendingMappingKeyUpSegments;
            if (oldSegs.isEmpty()) {
                oldSegs = currentSegs;
            }
            comments = QKeyMapper::reconcileMappingKeyComments(
                oldSegs, m_PendingMappingKeyUpComments, currentSegs);
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[on_mappingKey_KeyUpSequenceEditButton_clicked] Using pending KeyUp comments:" << m_PendingMappingKeyUpComments
                     << "oldSegs:" << oldSegs << "->" << comments;
#endif
        } else if (m_ItemRow >= 0 && m_ItemRow < QKeyMapper::KeyMappingDataList->size()) {
            const MAP_KEYDATA &keymapdata = QKeyMapper::KeyMappingDataList->at(m_ItemRow);
            QStringList oldSegs = splitMappingKeyString(
                QKeyMapper::getTrimmedMappingKeyString(ui->SetupDialog_MappingKey_KeyUpLineEdit->text()), SPLIT_WITH_NEXT);
            comments = QKeyMapper::reconcileMappingKeyComments(
                keymapdata.MappingKeys_KeyUp, keymapdata.MappingKeys_KeyUp_Comments, oldSegs);
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "[on_mappingKey_KeyUpSequenceEditButton_clicked] Using stored KeyUp comments:" << comments;
#endif
        }
        mappingSequenceEdit->setMappingSequenceWithComments(ui->SetupDialog_MappingKey_KeyUpLineEdit->text(), comments);
        mappingSequenceEdit->setMappingSequenceEditType(MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS_KEYUP);

        QKeyMapper::getInstance()->showMappingSequenceEdit();
    }
}

void QItemSetupDialog::updateMappingInfo_OriginalKeyFirst()
{
    updateMappingInfoByOrder(MAPPING_UPDATE_ORDER_ORIGINAL_KEY_FIRST);
}

void QItemSetupDialog::updateMappingInfo_MappingKeyFirst()
{
    updateMappingInfoByOrder(MAPPING_UPDATE_ORDER_MAPPING_KEY_FIRST);
}

void QItemSetupDialog::updateMappingInfo_MappingKey_KeyUpFirst()
{
    updateMappingInfoByOrder(MAPPING_UPDATE_ORDER_MAPPING_KEY_KEYUP_FIRST);
}

void QItemSetupDialog::on_updateMappingInfoButton_clicked()
{
    updateMappingInfoByOrder();
}
