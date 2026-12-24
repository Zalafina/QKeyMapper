#include "qkm_message_box.h"
#include "qmappingsequenceedit.h"
#include "qkm_ui_scale.h"
#include "ui_qmappingsequenceedit.h"
#include "qkeymapper.h"
#include "qkeymapper_constants.h"
#include "qkeymapper_qt_compat.h"
#include "qstyle_singletons.h"

#include <QHideEvent>
#include <QScrollBar>

using namespace QKeyMapperConstants;

QMappingSequenceEdit *QMappingSequenceEdit::m_instance = Q_NULLPTR;
QStringList QMappingSequenceEdit::s_CopiedMappingSequenceList;
QStringList QMappingSequenceEdit::s_CopiedMappingCommentList;

QMappingSequenceEdit::QMappingSequenceEdit(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::QMappingSequenceEdit)
    , m_MappingSequenceList()
    , m_MappingCommentList()
    , m_MappingSequenceEditType(MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS)
    , m_HistorySnapshots()
    , m_HistoryIndex(-1)
    , m_IsRestoringHistory(false)
{
    m_instance = this;
    ui->setupUi(this);

    initKeyListComboBoxes();
    ui->MappingSequenceEdit_MappingKeyLineEdit->setMaxLength(MAPPINGKEY_LINE_EDIT_MAX_LENGTH);

    if (QStyle *windowsStyle = QKeyMapperStyle::windowsStyle()) {
        ui->mapList_SelectKeyboardButton->setStyle(windowsStyle);
        ui->mapList_SelectMouseButton->setStyle(windowsStyle);
        ui->mapList_SelectGamepadButton->setStyle(windowsStyle);
        ui->mapList_SelectFunctionButton->setStyle(windowsStyle);
    }
    ui->mapList_SelectKeyboardButton->setIcon(QIcon(":/keyboard.svg"));
    ui->mapList_SelectMouseButton->setIcon(QIcon(":/mouse.svg"));
    ui->mapList_SelectGamepadButton->setIcon(QIcon(":/gamepad.svg"));
    ui->mapList_SelectFunctionButton->setIcon(QIcon(":/function.svg"));
    ui->mapList_SelectKeyboardButton->setChecked(true);
    ui->mapList_SelectMouseButton->setChecked(true);
    ui->mapList_SelectGamepadButton->setChecked(true);
    ui->mapList_SelectFunctionButton->setChecked(true);

    QFont customFont(FONTNAME_ENGLISH, 9);
    ui->mappingKeyLabel->setFont(customFont);
    ui->mapkeyListLabel->setFont(customFont);
    ui->MappingSequenceEdit_MappingKeyLineEdit->setFont(customFont);
    ui->MappingSequenceEdit_MappingKeyListComboBox->setFont(customFont);
    ui->confirmButton->setFont(customFont);
    ui->cancelButton->setFont(customFont);
    ui->deleteButton->setFont(customFont);
    ui->undoButton->setFont(customFont);
    ui->redoButton->setFont(customFont);
    ui->mappingSequenceEditTable->setFont(customFont);

    int scale = QKeyMapper::getInstance()->m_UI_Scale;
    if (UI_SCALE_4K_PERCENT_150 == scale) {
        customFont.setPointSize(14);
    }
    else {
        customFont.setPointSize(12);
    }
    ui->insertMappingKeyButton->setFont(customFont);

    initMappingSequenceEditTable(ui->mappingSequenceEditTable);

    QObject::connect(ui->MappingSequenceEdit_MappingKeyLineEdit, &QLineEdit::returnPressed, this, [this]() {
        insertMappingKeyToTable(QKeyMapper::getTableInsertModeIndex());
    });
    QObject::connect(ui->MappingSequenceEdit_MappingKeyListComboBox, &KeyListComboBox::currentTextChanged, this, &QMappingSequenceEdit::MapkeyComboBox_currentTextChangedSlot);

    // Connect drag and drop move signal
    QObject::connect(this, &QMappingSequenceEdit::mappingSequenceTableDragDropMove_Signal,
                     this, &QMappingSequenceEdit::mappingSequenceTableDragDropMove);

    if (QItemSetupDialog::getInstance() != Q_NULLPTR) {
        QItemSetupDialog::getInstance()->syncConnectMappingKeySelectButtons();
    }

    updateUndoRedoButtonsEnabled();
}

QMappingSequenceEdit::~QMappingSequenceEdit()
{
    delete ui;
}

void QMappingSequenceEdit::setUILanguage(int languageindex)
{
    Q_UNUSED(languageindex);

    ui->mappingSequenceEditTable->setHorizontalHeaderLabels(QStringList() << tr("Split Mapping Sequence") << tr("Note"));
    ui->confirmButton->setText(tr(CONFIRMBUTTON_STR));
    ui->cancelButton->setText(tr(CANCELBUTTON_STR));
    ui->deleteButton->setText(tr("Delete"));
    ui->undoButton->setText(tr("Undo"));
    ui->redoButton->setText(tr("Redo"));

    ui->mappingKeyLabel->setText(tr("MappingKey"));
    ui->mapkeyListLabel->setText(tr("MappingKeyList"));
    ui->insertMappingKeyButton->setText(tr("Insert"));

    ui->mapList_SelectKeyboardButton->setToolTip(tr("Keyboard Keys"));
    ui->mapList_SelectMouseButton->setToolTip(tr("Mouse Keys"));
    ui->mapList_SelectGamepadButton->setToolTip(tr("Gamepad Keys"));
    ui->mapList_SelectFunctionButton->setToolTip(tr("Function Keys"));
}

void QMappingSequenceEdit::setTitle(const QString &title)
{
    setWindowTitle(title);
}

void QMappingSequenceEdit::setMappingSequence(const QString &mappingsequence)
{
    m_AutomationPreviewNoTarget = false;
    if (m_AutomationPreviewActive) {
        m_AutomationPreviewActive = false;
        emit automationPreviewSuperseded();
    }
    // New content is being loaded. Reset undo/redo history (Excel-like).
    clearHistory();
    updateUndoRedoButtonsEnabled();

    QString trimmed_mappingsequence = QKeyMapper::getTrimmedMappingKeyString(mappingsequence);

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[" << __func__ << "] MappingKeyText after trimmed -> " << trimmed_mappingsequence;
#endif

    QStringList mappingKeySeqList = splitMappingKeyString(trimmed_mappingsequence, SPLIT_WITH_NEXT);

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QMappingSequenceEdit::setMappingSequence]" << "Split Mapping Sequence List ->" << mappingKeySeqList;
#endif

    // Always update internal list. Empty input means clearing previous state.
    m_MappingSequenceList = mappingKeySeqList;
    m_MappingCommentList.clear();
}

void QMappingSequenceEdit::setMappingSequenceWithComments(const QString &mappingsequence, const QStringList &comments)
{
    m_AutomationPreviewNoTarget = false;
    if (m_AutomationPreviewActive) {
        m_AutomationPreviewActive = false;
        emit automationPreviewSuperseded();
    }
    // New content is being loaded. Reset undo/redo history (Excel-like).
    clearHistory();
    updateUndoRedoButtonsEnabled();

    QString trimmed_mappingsequence = QKeyMapper::getTrimmedMappingKeyString(mappingsequence);

    QStringList mappingKeySeqList = splitMappingKeyString(trimmed_mappingsequence, SPLIT_WITH_NEXT);

    m_MappingSequenceList = mappingKeySeqList;

    // Size-align comments list with segments
    const int segCount = mappingKeySeqList.size();
    QStringList alignedComments = QKeyMapperQtCompat::makeQStringList(segCount);
    for (int i = 0; i < segCount && i < comments.size(); ++i) {
        if (!comments[i].isEmpty()) {
            alignedComments[i] = comments[i];
        }
    }
    m_MappingCommentList = alignedComments;
}

void QMappingSequenceEdit::setMappingSequenceEditType(int edit_type)
{
    if (edit_type == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS
        || edit_type == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS_KEYUP
        || edit_type == MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT
        || edit_type == MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT_DIRECT) {
        m_MappingSequenceEditType = edit_type;
    }
}

void QMappingSequenceEdit::setDirectMacroName(const QString &macroName)
{
    m_DirectMacroName = macroName;
}

QMappingSequenceEdit::AutomationPreviewSnapshot QMappingSequenceEdit::captureAutomationPreviewState() const
{
    AutomationPreviewSnapshot snapshot;
    snapshot.valid = true;
    snapshot.windowTitle = windowTitle();
    snapshot.mappingSequenceList = m_MappingSequenceList;
    snapshot.mappingCommentList = m_MappingCommentList;
    snapshot.editType = m_MappingSequenceEditType;
    snapshot.directMacroName = m_DirectMacroName;
    if (ui && ui->MappingSequenceEdit_MappingKeyLineEdit) {
        snapshot.mappingKeyLineText = ui->MappingSequenceEdit_MappingKeyLineEdit->text();
    }
    if (ui && ui->MappingSequenceEdit_MappingKeyListComboBox) {
        snapshot.mappingKeyComboIndex = ui->MappingSequenceEdit_MappingKeyListComboBox->currentIndex();
    }
    return snapshot;
}

void QMappingSequenceEdit::applyAutomationCleanPreviewState()
{
    setTitle(tr("Mapping Sequence Edit"));
    setMappingSequenceWithComments(QString(), QStringList());
    setMappingSequenceEditType(MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS);
    setDirectMacroName(QString());
    if (ui && ui->MappingSequenceEdit_MappingKeyLineEdit) {
        QSignalBlocker blockEdit(ui->MappingSequenceEdit_MappingKeyLineEdit);
        ui->MappingSequenceEdit_MappingKeyLineEdit->clear();
    }
    if (ui && ui->MappingSequenceEdit_MappingKeyListComboBox) {
        QSignalBlocker blockCombo(ui->MappingSequenceEdit_MappingKeyListComboBox);
        if (ui->MappingSequenceEdit_MappingKeyListComboBox->count() > 0) {
            ui->MappingSequenceEdit_MappingKeyListComboBox->setCurrentIndex(0);
        }
    }
    if (ui && ui->mappingSequenceEditTable) {
        refreshMappingSequenceEditTableWidget(ui->mappingSequenceEditTable, m_MappingSequenceList);
    }
    m_AutomationPreviewActive = true;
    m_AutomationPreviewNoTarget = true;
}

void QMappingSequenceEdit::restoreAutomationPreviewState(const AutomationPreviewSnapshot &snapshot)
{
    m_AutomationPreviewActive = false;
    m_AutomationPreviewNoTarget = false;
    if (!snapshot.valid) {
        return;
    }
    setTitle(snapshot.windowTitle);
    clearHistory();
    m_MappingSequenceList = snapshot.mappingSequenceList;
    m_MappingCommentList = snapshot.mappingCommentList;
    m_MappingSequenceEditType = snapshot.editType;
    m_DirectMacroName = snapshot.directMacroName;
    if (ui && ui->MappingSequenceEdit_MappingKeyLineEdit) {
        QSignalBlocker blockEdit(ui->MappingSequenceEdit_MappingKeyLineEdit);
        ui->MappingSequenceEdit_MappingKeyLineEdit->setText(snapshot.mappingKeyLineText);
    }
    if (ui && ui->MappingSequenceEdit_MappingKeyListComboBox) {
        QSignalBlocker blockCombo(ui->MappingSequenceEdit_MappingKeyListComboBox);
        if (snapshot.mappingKeyComboIndex >= 0
            && snapshot.mappingKeyComboIndex < ui->MappingSequenceEdit_MappingKeyListComboBox->count()) {
            ui->MappingSequenceEdit_MappingKeyListComboBox->setCurrentIndex(snapshot.mappingKeyComboIndex);
        }
    }
    if (ui && ui->mappingSequenceEditTable) {
        refreshMappingSequenceEditTableWidget(ui->mappingSequenceEditTable, m_MappingSequenceList);
    }
    updateUndoRedoButtonsEnabled();
}

bool QMappingSequenceEdit::isAutomationPreviewPristine() const
{
    if (!m_AutomationPreviewActive) {
        return false;
    }
    if (!m_MappingSequenceList.isEmpty() || !m_MappingCommentList.isEmpty()
        || !m_DirectMacroName.isEmpty()
        || m_MappingSequenceEditType != MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS
        || windowTitle() != tr("Mapping Sequence Edit")) {
        return false;
    }
    if (!ui || !ui->mappingSequenceEditTable || ui->mappingSequenceEditTable->rowCount() != 0) {
        return false;
    }
    if (!ui->MappingSequenceEdit_MappingKeyLineEdit
        || !ui->MappingSequenceEdit_MappingKeyLineEdit->text().isEmpty()) {
        return false;
    }
    if (ui->MappingSequenceEdit_MappingKeyListComboBox
        && ui->MappingSequenceEdit_MappingKeyListComboBox->count() > 0
        && ui->MappingSequenceEdit_MappingKeyListComboBox->currentIndex() != 0) {
        return false;
    }
    return true;
}

void QMappingSequenceEdit::detachAutomationPreview()
{
    // Relinquish MCP lifecycle ownership while keeping targetless write-back blocked until
    // a real editor entry binds a target or the dialog closes.
    m_AutomationPreviewActive = false;
}

void QMappingSequenceEdit::refreshMappingSequenceEditTableWidget(MappingSequenceEditTableWidget *mappingSequenceEditTable, const QStringList &mappingSequenceList)
{
    if (!mappingSequenceEditTable) {
        return;
    }

    QSignalBlocker blocker(mappingSequenceEditTable);
    mappingSequenceEditTable->setRowCount(0);

    if (mappingSequenceList.isEmpty()){
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[refreshMappingSequenceEditTableWidget]" << "Empty mappingSequenceList";
#endif
        return;
    }

#ifdef DEBUG_LOGOUT_ON
    QString debugmessage = QString("[refreshMappingSequenceEditTableWidget] mappingSequenceList(%1) Start >>>").arg(mappingSequenceList.size());
    qDebug().nospace().noquote() << debugmessage;
#endif

    int rowindex = 0;
    mappingSequenceEditTable->setRowCount(mappingSequenceList.size());

    for (const QString &mappingkeystr : mappingSequenceList) {
        /* MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN */
        QTableWidgetItem *mappingkey_TableItem = new QTableWidgetItem(mappingkeystr);
        mappingSequenceEditTable->setItem(rowindex, MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN, mappingkey_TableItem);

        /* MAPPINGSEQUENCEEDIT_COMMENT_COLUMN */
        QString commentText;
        if (rowindex < m_MappingCommentList.size()) {
            commentText = m_MappingCommentList[rowindex];
        }
        QTableWidgetItem *comment_TableItem = new QTableWidgetItem(commentText);
        comment_TableItem->setToolTip(commentText.isEmpty() ? QString() : commentText);
        mappingSequenceEditTable->setItem(rowindex, MAPPINGSEQUENCEEDIT_COMMENT_COLUMN, comment_TableItem);

        rowindex += 1;

#ifdef DEBUG_LOGOUT_ON
        QString debugmessage = QString("[refreshMappingSequenceEditTableWidget] row(%1) -> \"%2\" comment=\"%3\"").arg(rowindex).arg(mappingkeystr, commentText);
        qDebug().nospace().noquote() << debugmessage;
#endif
    }

#ifdef DEBUG_LOGOUT_ON
    debugmessage = QString("[refreshMappingSequenceEditTableWidget] mappingSequenceList(%1) End <<<").arg(mappingSequenceList.size());
    qDebug().nospace().noquote() << debugmessage;
#endif

    if (m_uiScale) { m_uiScale->applyWindow(m_uiScale->ratio()); }
    resizeMappingSequenceEditTableColumnWidth();
    // Correct after scrollbar state settles (appear/disappear)
    QTimer::singleShot(0, this, [this]() {
        resizeMappingSequenceEditTableColumnWidth();
    });
}

void QMappingSequenceEdit::updateMappingKeyListComboBox()
{
    const KeyListComboBox *mapkeyComboBox = QKeyMapper::getInstance()->getMapKeyComboBox();

    ui->MappingSequenceEdit_MappingKeyListComboBox->clear();

    ui->MappingSequenceEdit_MappingKeyListComboBox->addItem(QString());
    for(int i = 1; i < mapkeyComboBox->count(); i++) {
        QIcon icon = mapkeyComboBox->itemIcon(i);
        QString text = mapkeyComboBox->itemText(i);
        ui->MappingSequenceEdit_MappingKeyListComboBox->addItem(icon, text);
    }
}

QString QMappingSequenceEdit::joinCurentMappingSequenceTable()
{
    QStringList currentMappingSequenceList = m_MappingSequenceList;
    currentMappingSequenceList.removeAll("");

    QString joined_mappingsequence = currentMappingSequenceList.join(SEPARATOR_NEXTARROW);

    joined_mappingsequence = QKeyMapper::getTrimmedMappingKeyString(joined_mappingsequence);

    return joined_mappingsequence;
}

void QMappingSequenceEdit::resizeMappingSequenceEditTableColumnWidth()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (!table) return;

    table->horizontalHeader()->setStretchLastSection(false);

    const int referenceWidth = table->width();
    int viewportWidth = table->viewport()->width();

    const qreal ratio = m_uiScale ? m_uiScale->ratio() : 1;
    if (m_uiScale) {
        const int rowHeight = qRound(25 * ratio);
        table->verticalHeader()->setDefaultSectionSize(rowHeight);
        for (int row = 0; row < table->rowCount(); ++row) { table->setRowHeight(row, rowHeight); }
    }
    // Reserve scrollbar width to prevent horizontal scrollbar from appearing
    int maxAllowableWidth = viewportWidth;
    if (table->verticalScrollBar() && !table->verticalScrollBar()->isVisible()) {
        maxAllowableWidth -= table->style()->pixelMetric(QStyle::PM_ScrollBarExtent) + qRound(2 * ratio);
    }

    // Comment column: resize to content, clamp between min and max
    const int commentWidthMin = qRound(50 * ratio);
    const int commentWidthMax = referenceWidth / 3;
    const int mappingKeyWidthMin = referenceWidth / 5;
    table->resizeColumnToContents(MAPPINGSEQUENCEEDIT_COMMENT_COLUMN);
    int commentWidth = table->columnWidth(MAPPINGSEQUENCEEDIT_COMMENT_COLUMN);
    commentWidth = qMax(commentWidth, commentWidthMin);
    commentWidth = qMin(commentWidth, commentWidthMax);
    // Ensure comment column doesn't squeeze mapping key column below its minimum
    commentWidth = qMin(commentWidth, maxAllowableWidth - mappingKeyWidthMin);

    // Mapping key column: takes remaining space
    int mappingKeyWidth = maxAllowableWidth - commentWidth;
    mappingKeyWidth = qMax(mappingKeyWidth, mappingKeyWidthMin);

    // Set both column widths first, then apply Stretch (matches resizeMacroListTableColumnWidth pattern)
    table->setColumnWidth(MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN, mappingKeyWidth);
    table->setColumnWidth(MAPPINGSEQUENCEEDIT_COMMENT_COLUMN, commentWidth);
    table->horizontalHeader()->setSectionResizeMode(MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN, QHeaderView::Stretch);

    int mappingKeyWidthFinal = table->columnWidth(MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN);
    table->horizontalHeader()->setSectionResizeMode(MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN, QHeaderView::Interactive);
    Q_UNUSED(mappingKeyWidthFinal);

    table->horizontalHeader()->setStretchLastSection(true);
}

bool QMappingSequenceEdit::reopenMappingSequenceEditConfirm()
{
    QMappingSequenceEdit *mappingSequenceEdit = QKeyMapper::getInstance()->m_MappingSequenceEdit;

    if (mappingSequenceEdit && mappingSequenceEdit->isVisible()) {
        if (m_AutomationPreviewActive || m_AutomationPreviewNoTarget) {
            QKeyMapper::getInstance()->closeMappingSequenceEdit();
            m_DirectMacroName.clear();
            return true;
        }

        /* Show MessageBox confirm whether join current editing mappingsequence back to lineedit */
        QString message = tr("Do you want to update the current mapping sequence to the lineedit before reopening the mapping sequence editor?");
        QMessageBox::StandardButton reply = QkmMessageBox::question(this, PROGRAM_NAME, message,
                                                                  QMessageBox::Yes | QMessageBox::No,
                                                                  QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            // User chose No: discard current edits and allow reopening the editor.
            m_DirectMacroName.clear();
            return true;
        }

        QString joined_mappingsequence = mappingSequenceEdit->joinCurentMappingSequenceTable();
        QStringList comments = mappingSequenceEdit->getMappingCommentList();
        if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT) {
            QMacroListDialog::setEditingMacroText(joined_mappingsequence);
        }
        else if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT_DIRECT) {
            if (joined_mappingsequence.trimmed().isEmpty()) {
                emit QKeyMapper::getInstance()->showPopupMessage_Signal(
                    tr("Macro content cannot be empty."), FAILURE_COLOR, POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
                return false;  // Stay open and abort reopening
            }
            const ValidationResult result = QKeyMapper::validateMacroContentString(joined_mappingsequence);
            if (!result.isValid) {
                emit QKeyMapper::getInstance()->showPopupMessage_Signal(
                    tr("Macro") + " -> " + result.errorMessage, FAILURE_COLOR, POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
                return false;  // Stay open, keep draft, and abort reopening
            }
            QMacroListDialog *macroDlg = QMacroListDialog::getInstance();
            if (macroDlg && !m_DirectMacroName.isEmpty()) {
                OrderedMap<QString, MappingMacroData> *macroDataList = macroDlg->getCurrentMacroDataList();
                if (macroDataList && macroDataList->contains(m_DirectMacroName)) {
                    (*macroDataList)[m_DirectMacroName].MappingMacro = joined_mappingsequence;
                    (*macroDataList)[m_DirectMacroName].MacroComments = comments;
                    macroDlg->refreshMacroListTabWidget(macroDlg->getCurrentMacroDataTable(), *macroDataList);
                    QKeyMapper::getInstance()->requestSaveSettingDirty();
                }
            }
        }
        else if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS) {
            QItemSetupDialog::getInstance()->updateMappingKeyLineEdit(joined_mappingsequence);
        }
        else if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS_KEYUP) {
            QItemSetupDialog::getInstance()->updateMappingKey_KeyUpLineEdit(joined_mappingsequence);
        }
        QKeyMapper::getInstance()->closeMappingSequenceEdit();
    }
    m_DirectMacroName.clear();
    return true;
}

QPushButton *QMappingSequenceEdit::getMapListSelectKeyboardButton() const
{
    return ui->mapList_SelectKeyboardButton;
}

QPushButton *QMappingSequenceEdit::getMapListSelectMouseButton() const
{
    return ui->mapList_SelectMouseButton;
}

QPushButton *QMappingSequenceEdit::getMapListSelectGamepadButton() const
{
    return ui->mapList_SelectGamepadButton;
}

int QMappingSequenceEdit::getMappingSequenceEditType()
{
    return m_MappingSequenceEditType;
}

QPushButton *QMappingSequenceEdit::getMapListSelectFunctionButton() const
{
    return ui->mapList_SelectFunctionButton;
}

QString QMappingSequenceEdit::getEditingMappingKeyText()
{
    return getInstance()->ui->MappingSequenceEdit_MappingKeyLineEdit->text();
}

int QMappingSequenceEdit::getEditingMappingKeyCursorPosition()
{
    return getInstance()->ui->MappingSequenceEdit_MappingKeyLineEdit->cursorPosition();
}

void QMappingSequenceEdit::setEditingMappingKeyText(const QString &new_mappingkeytext)
{
    return getInstance()->ui->MappingSequenceEdit_MappingKeyLineEdit->setText(new_mappingkeytext);
}

QString QMappingSequenceEdit::getCurrentMapKeyListText()
{
    return getInstance()->ui->MappingSequenceEdit_MappingKeyListComboBox->currentText();
}

void QMappingSequenceEdit::showEvent(QShowEvent *event)
{
#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QMappingSequenceEdit::showEvent] EditType:" << m_MappingSequenceEditType;
#endif

    refreshMappingSequenceEditTableWidget(ui->mappingSequenceEditTable, m_MappingSequenceList);
    ui->mappingSequenceEditTable->setCurrentCell(-1, -1);

    updateUndoRedoButtonsEnabled();
    resizeMappingSequenceEditTableColumnWidth();

    QDialog::showEvent(event);
}

void QMappingSequenceEdit::closeEvent(QCloseEvent *event)
{
    const bool wasAutomationPreview = m_AutomationPreviewActive;
    // Dialog instance is reused. Clear history to avoid cross-session undo/redo.
    clearHistory();
    updateUndoRedoButtonsEnabled();
    m_DirectMacroName.clear();
    QDialog::closeEvent(event);
    if (isHidden()) {
        m_AutomationPreviewNoTarget = false;
        if (wasAutomationPreview && m_AutomationPreviewActive) {
            m_AutomationPreviewActive = false;
            emit automationPreviewClosed();
        }
    }
}

void QMappingSequenceEdit::hideEvent(QHideEvent *event)
{
    QDialog::hideEvent(event);
    if (event && event->spontaneous()) {
        return;
    }
    if (isHidden()) {
        m_AutomationPreviewNoTarget = false;
        if (m_AutomationPreviewActive) {
            m_AutomationPreviewActive = false;
            emit automationPreviewClosed();
        }
    }
}

void QMappingSequenceEdit::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    resizeMappingSequenceEditTableColumnWidth();
    // Correct after scrollbar state settles
    QTimer::singleShot(0, this, [this]() {
        resizeMappingSequenceEditTableColumnWidth();
    });
}

void QMappingSequenceEdit::clearHistory()
{
    m_HistorySnapshots.clear();
    m_HistoryIndex = -1;
}

void QMappingSequenceEdit::updateUndoRedoButtonsEnabled()
{
    if (!ui) {
        return;
    }

    const bool canUndo = (!m_HistorySnapshots.isEmpty() && m_HistoryIndex > 0);
    const bool canRedo = (!m_HistorySnapshots.isEmpty() && m_HistoryIndex >= 0 && m_HistoryIndex < (m_HistorySnapshots.size() - 1));

    if (ui->undoButton) {
        ui->undoButton->setEnabled(canUndo);
    }
    if (ui->redoButton) {
        ui->redoButton->setEnabled(canRedo);
    }
}

void QMappingSequenceEdit::ensureBaseSnapshotBeforeListChange()
{
    if (m_IsRestoringHistory) {
        return;
    }

    // Only create a base snapshot when the first list change happens.
    // This keeps Ctrl+Z ineffective right after opening the dialog.
    if (!m_HistorySnapshots.isEmpty()) {
        return;
    }

    const MappingSequenceHistorySnapshot base = captureHistorySnapshot();
    m_HistorySnapshots.append(base);
    m_HistoryIndex = 0;

    updateUndoRedoButtonsEnabled();
}

QMappingSequenceEdit::MappingSequenceHistorySnapshot QMappingSequenceEdit::captureHistorySnapshot() const
{
    MappingSequenceHistorySnapshot snapshot;
    snapshot.mappingSequenceList = m_MappingSequenceList;
    snapshot.mappingCommentList = m_MappingCommentList;

    const MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    const QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (!ranges.isEmpty()) {
        const QTableWidgetSelectionRange range = ranges.first();
        snapshot.selectionTopRow = range.topRow();
        snapshot.selectionBottomRow = range.bottomRow();
    }

    snapshot.currentRow = table->currentRow();
    snapshot.currentColumn = table->currentColumn();
    if (QScrollBar *sb = table->verticalScrollBar()) {
        snapshot.verticalScrollValue = sb->value();
    }
    return snapshot;
}

void QMappingSequenceEdit::restoreHistorySnapshot(const MappingSequenceHistorySnapshot &snapshot)
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    m_IsRestoringHistory = true;
    QSignalBlocker blocker(table);

    m_MappingSequenceList = snapshot.mappingSequenceList;
    m_MappingCommentList = snapshot.mappingCommentList;
    refreshMappingSequenceEditTableWidget(table, m_MappingSequenceList);

    table->clearSelection();

    const int lastRow = table->rowCount() - 1;
    if (lastRow >= 0 && snapshot.selectionTopRow >= 0 && snapshot.selectionBottomRow >= 0) {
        const int top = qBound(0, snapshot.selectionTopRow, lastRow);
        const int bottom = qBound(top, snapshot.selectionBottomRow, lastRow);
        QTableWidgetSelectionRange range(top, 0, bottom, 0);
        table->setRangeSelected(range, true);
    }

    if (lastRow >= 0 && snapshot.currentRow >= 0) {
        const int r = qBound(0, snapshot.currentRow, lastRow);
        const int c = qBound(0, snapshot.currentColumn, table->columnCount() - 1);
        table->setCurrentCell(r, c, QItemSelectionModel::NoUpdate);
    }
    else {
        table->setCurrentCell(-1, -1);
    }

    // Restore scroll after selection/current to avoid scrollToItem overriding it.
    if (QScrollBar *sb = table->verticalScrollBar()) {
        sb->setValue(snapshot.verticalScrollValue);
    }

    m_IsRestoringHistory = false;

    updateUndoRedoButtonsEnabled();
    resizeMappingSequenceEditTableColumnWidth();
}

void QMappingSequenceEdit::commitHistorySnapshotIfNeeded()
{
    if (m_IsRestoringHistory) {
        return;
    }

    const MappingSequenceHistorySnapshot snapshot = captureHistorySnapshot();

    // Skip empty steps: only record when the list content actually changes.
    if (m_HistoryIndex >= 0 && m_HistoryIndex < m_HistorySnapshots.size()) {
        if (m_HistorySnapshots.at(m_HistoryIndex).mappingSequenceList == snapshot.mappingSequenceList
            && m_HistorySnapshots.at(m_HistoryIndex).mappingCommentList == snapshot.mappingCommentList) {
            return;
        }
    }

    // If we have undone some steps, discard redo branch when a new change is committed.
    if (m_HistoryIndex >= 0 && m_HistoryIndex < m_HistorySnapshots.size() - 1) {
        m_HistorySnapshots.resize(m_HistoryIndex + 1);
    }

    m_HistorySnapshots.append(snapshot);
    m_HistoryIndex = m_HistorySnapshots.size() - 1;

    const int maxSnapshots = qMax(2, MAPPINGSEQUENCEEDIT_HISTORY_MAX + 1);
    while (m_HistorySnapshots.size() > maxSnapshots) {
        m_HistorySnapshots.remove(0);
        m_HistoryIndex = qMax(0, m_HistoryIndex - 1);
    }

    updateUndoRedoButtonsEnabled();
}

void QMappingSequenceEdit::undo()
{
    if (m_IsRestoringHistory) {
        return;
    }
    if (m_HistoryIndex <= 0 || m_HistorySnapshots.isEmpty()) {
        return;
    }
    m_HistoryIndex--;
    restoreHistorySnapshot(m_HistorySnapshots.at(m_HistoryIndex));

    updateUndoRedoButtonsEnabled();
}

void QMappingSequenceEdit::redo()
{
    if (m_IsRestoringHistory) {
        return;
    }
    if (m_HistoryIndex < 0 || m_HistorySnapshots.isEmpty()) {
        return;
    }
    if (m_HistoryIndex >= m_HistorySnapshots.size() - 1) {
        return;
    }
    m_HistoryIndex++;
    restoreHistorySnapshot(m_HistorySnapshots.at(m_HistoryIndex));

    updateUndoRedoButtonsEnabled();
}

void QMappingSequenceEdit::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        QWidget *focused = focusWidget();
        if (focused && focused != this) {
            focused->clearFocus();
#ifdef DEBUG_LOGOUT_ON
            qDebug().nospace().noquote() << "[" << __func__ << "] Clear focus by mouse left click";
#endif
        }
    }

    QDialog::mousePressEvent(event);
}

void QMappingSequenceEdit::keyPressEvent(QKeyEvent *event)
{
#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[QMappingSequenceEdit::keyPressEvent]" << "Key:" << (Qt::Key)event->key() << ", Modifiers:" << event->modifiers();
#endif

    switch (event->key()) {
    case Qt::Key_Backspace:
    case Qt::Key_Space:
        if (event->modifiers() == Qt::NoModifier) {
            clearHighlightSelection();
            return;
        }
        break;
    default:
        break;
    }

    QDialog::keyPressEvent(event);
}


void QMappingSequenceEdit::MapkeyComboBox_currentTextChangedSlot(const QString &text)
{
    if (!text.isEmpty()) {
        ui->MappingSequenceEdit_MappingKeyListComboBox->setToolTip(text);
    }
}

void QMappingSequenceEdit::insertMappingKeyToTable(int insertMode)
{
    const MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    const bool hadSelectionBeforeInsert = !table->selectedRanges().isEmpty();

    QString mappingkeystr = ui->MappingSequenceEdit_MappingKeyLineEdit->text();
    mappingkeystr = QKeyMapper::getTrimmedMappingKeyString(mappingkeystr);

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace().noquote() << "[" << __func__ << "] MappingKeyText after trimmed -> " << mappingkeystr;
#endif

    QString popupMessage;
    QString trimmed = mappingkeystr;
    if (!validateOrAllowEmptyMappingKey(&trimmed, &popupMessage)) {
        emitValidationFailurePopup(popupMessage);
        return;
    }

    const int insertRow = getInsertRowFromSelectionOrAppend(insertMode);
    if (insertRow < 0) {
        return;
    }

    ensureBaseSnapshotBeforeListChange();

    if (insertRow >= m_MappingSequenceList.size()) {
        m_MappingSequenceList.append(trimmed);
        m_MappingCommentList.append(QString());
    } else {
        m_MappingSequenceList.insert(insertRow, trimmed);
        m_MappingCommentList.insert(insertRow, QString());
    }

    refreshMappingSequenceEditTableWidget(ui->mappingSequenceEditTable, m_MappingSequenceList);

    if (hadSelectionBeforeInsert) {
        reselectionRangeAndScroll(insertRow, insertRow);
    }
    else {
        keepSelectionEmptyAndScrollToRow(insertRow);
    }

    commitHistorySnapshotIfNeeded();
}

void QMappingSequenceEdit::mappingSequenceTableItemDoubleClicked(QTableWidgetItem *item)
{
    if (item == Q_NULLPTR) {
        return;
    }

    int rowindex = item->row();
    int columnindex = item->column();
    Q_UNUSED(columnindex);

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[mappingSequenceTableItemDoubleClicked]" << "Row" << rowindex << "Column" << columnindex << "DoubleClicked";
#endif

    if (columnindex != MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN) {
        return;
    }

    MappingSequenceEditTableWidget *mappingSequenceTable = ui->mappingSequenceEditTable;

    Qt::MouseButtons buttons = QApplication::mouseButtons();
    Qt::KeyboardModifiers modifiers = QApplication::keyboardModifiers();

    int editmode = QKeyMapper::getTableEditModeTriggerIndex();
    bool load_data = true;
    if (editmode == EDITMODE_LEFT_DOUBLECLICK) {
        if (buttons & Qt::LeftButton && !(buttons & Qt::RightButton)) {
            if (modifiers & Qt::AltModifier) {
                load_data = true;
            }
            else {
                load_data = false;
            }
        }
    }
    else {
        if (buttons & Qt::RightButton && !(buttons & Qt::LeftButton)) {
            load_data = false;
        }
        else if (modifiers & Qt::AltModifier) {
            load_data = false;
        }
    }

    if (load_data) {
        // Temporarily disable edit triggers
        mappingSequenceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

        // load mappingkey data to LineEdit controls
        QTableWidgetItem *mappingkeyItem = mappingSequenceTable->item(rowindex, MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN);

        if (mappingkeyItem) {
            ui->MappingSequenceEdit_MappingKeyLineEdit->setText(mappingkeyItem->text());
        }

        // Restore edit triggers after event processing
        QTimer::singleShot(0, this, [=]() {
            mappingSequenceTable->setEditTriggers(QAbstractItemView::DoubleClicked);
        });

#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[mappingSequenceTableItemDoubleClicked]" << "Loaded mapping key to LineEdit controls";
#endif
    }
    else {
        mappingSequenceTable->editItem(item);

#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[mappingSequenceTableItemDoubleClicked]" << "Entering edit mode";
#endif
    }
}

void MappingSequenceEditTableWidget::keyPressEvent(QKeyEvent *event)
{
    QMappingSequenceEdit *dlg = QMappingSequenceEdit::getInstance();
    if (!dlg || QKeyMapper::KEYMAP_IDLE != QKeyMapper::getInstance()->m_KeyMapStatus) {
        QTableWidget::keyPressEvent(event);
        return;
    }

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[MappingSequenceEditTableWidget::keyPressEvent]" << "Key:" << (Qt::Key)event->key() << ", Modifiers:" << event->modifiers() << ", State:" << this->state();
#endif

    if (this->state() == QAbstractItemView::EditingState) {
        QTableWidget::keyPressEvent(event);
        return;
    }

    // Excel-like undo/redo (table-level only). When editing a cell, Ctrl+Z/Ctrl+Y is handled by the editor.
    const Qt::KeyboardModifiers mods = event->modifiers();
    if ((mods & Qt::ControlModifier) && !(mods & (Qt::AltModifier | Qt::MetaModifier))) {
        if (event->key() == Qt::Key_Z && !(mods & Qt::ShiftModifier)) {
            dlg->undo();
            return;
        }
        if (event->key() == Qt::Key_Y) {
            dlg->redo();
            return;
        }
    }

    switch (event->key()) {
    case Qt::Key_F2: {
        // Enter edit mode for current item when there is an active highlight selection.
        // This matches common Windows table behavior.
        const QList<QTableWidgetSelectionRange> ranges = selectedRanges();
        QTableWidgetItem *cur = currentItem();
        if (!ranges.isEmpty() && cur) {
            const int r = cur->row();
            const int c = cur->column();
            if (r >= 0 && r < rowCount() && c >= 0 && c < columnCount()) {
                dlg->reselectionRangeAndScroll(r, r);
                editItem(cur);
                return;
            }
        }
        break;
    }
    case Qt::Key_Up:
        if (event->modifiers() & Qt::ControlModifier) {
            if ((event->modifiers() & Qt::ShiftModifier)) {
                dlg->selectedMappingKeyItemsMoveToTop();
            }
            else {
                dlg->selectedMappingKeyItemsMoveUp();
            }
        }
        else {
            QTableWidget::keyPressEvent(event);
        }
        return;
    case Qt::Key_Down:
        if (event->modifiers() & Qt::ControlModifier) {
            if ((event->modifiers() & Qt::ShiftModifier)) {
                dlg->selectedMappingKeyItemsMoveToBottom();
            }
            else {
                dlg->selectedMappingKeyItemsMoveDown();
            }
        }
        else {
            QTableWidget::keyPressEvent(event);
        }
        return;
    case Qt::Key_Delete:
        dlg->deleteMappingKeySelectedItems();
        return;
    case Qt::Key_Home:
        if (event->modifiers() & Qt::ControlModifier) {
            dlg->selectedMappingKeyItemsMoveToTop();
        }
        else {
            dlg->highlightSelectFirst();
        }
        return;
    case Qt::Key_End:
        if (event->modifiers() & Qt::ControlModifier) {
            dlg->selectedMappingKeyItemsMoveToBottom();
        }
        else {
            dlg->highlightSelectLast();
        }
        return;
    case Qt::Key_Backspace:
    case Qt::Key_Space:
        if (event->modifiers() == Qt::NoModifier) {
            dlg->clearHighlightSelection();
            return;
        }
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        dlg->highlightSelectLoadData();
        return;
    default:
        break;
    }

    if (event->key() == Qt::Key_C && (event->modifiers() & Qt::ControlModifier)) {
        dlg->copySelectedMappingKeyToCopiedList();
        return;
    }
    if (event->key() == Qt::Key_V && (event->modifiers() & Qt::ControlModifier)) {
        const int currentMode = QKeyMapper::getTableInsertModeIndex();
        const int insertMode = (event->modifiers() & Qt::ShiftModifier)
            ? getOppositeTableInsertMode(currentMode)
            : currentMode;
        dlg->pasteMappingKeyFromCopiedList(insertMode);
        return;
    }
    if (event->key() == Qt::Key_F && (event->modifiers() & Qt::ControlModifier)) {
        const int currentMode = QKeyMapper::getTableInsertModeIndex();
        const int insertMode = (event->modifiers() & Qt::ShiftModifier)
            ? getOppositeTableInsertMode(currentMode)
            : currentMode;
        dlg->insertMappingKeyFromCopiedList(insertMode);
        return;
    }

    QTableWidget::keyPressEvent(event);
}

void MappingSequenceEditTableWidget::contextMenuEvent(QContextMenuEvent *event)
{
    QMappingSequenceEdit *dlg = QMappingSequenceEdit::getInstance();
    if (!dlg || QKeyMapper::KEYMAP_IDLE != QKeyMapper::getInstance()->m_KeyMapStatus) {
        QTableWidget::contextMenuEvent(event);
        return;
    }

    if (state() == QAbstractItemView::EditingState) {
        QTableWidget::contextMenuEvent(event);
        return;
    }

    if (event->modifiers() & Qt::AltModifier) {
        // Suppress the context menu so Alt + double-click can reach the existing trigger flow.
        event->accept();
        return;
    }

    const QList<QTableWidgetSelectionRange> selectionRanges = selectedRanges();
    const bool hasSelection = !selectionRanges.isEmpty();
    const bool hasCopiedItems = !QMappingSequenceEdit::s_CopiedMappingSequenceList.isEmpty();
    const bool hasSingleCopiedItem = (QMappingSequenceEdit::s_CopiedMappingSequenceList.size() == 1);
    QTableWidgetItem *current = currentItem();

    bool hasSingleSelectedRow = false;
    if (selectionRanges.size() == 1) {
        const QTableWidgetSelectionRange range = selectionRanges.first();
        hasSingleSelectedRow = (range.topRow() == range.bottomRow()
                                && range.topRow() >= 0
                                && range.topRow() < rowCount());
    }

    const auto canEditCurrentItem = [this, &selectionRanges, current]() -> bool {
        if (selectionRanges.isEmpty() || !current) {
            return false;
        }

        const int r = current->row();
        const int c = current->column();
        if (r < 0 || r >= rowCount() || c < 0 || c >= columnCount()) {
            return false;
        }

        return current->flags() & Qt::ItemIsEditable;
    };

    const auto canLoadCurrentItem = [this, &selectionRanges, current]() -> bool {
        if (selectionRanges.isEmpty() || !current) {
            return false;
        }

        const int r = current->row();
        const int c = current->column();
        return (r >= 0 && r < rowCount() && c >= 0 && c < columnCount());
    };

    QMenu contextMenu(this);

    // Group 0: Edit current item
    bool hasGroup0Action = false;
    if (canEditCurrentItem()) {
        QAction *editAction = contextMenu.addAction(QObject::tr("Edit"));
        connect(editAction, &QAction::triggered, this, [this, dlg]() {
            // Re-check editable state at trigger time to avoid stale action state.
            const QList<QTableWidgetSelectionRange> ranges = selectedRanges();
            QTableWidgetItem *cur = currentItem();
            if (ranges.isEmpty() || !cur) {
                return;
            }

            const int r = cur->row();
            const int c = cur->column();
            const bool inBounds = (r >= 0 && r < rowCount() && c >= 0 && c < columnCount());
            const bool editable = (cur->flags() & Qt::ItemIsEditable);
            if (!inBounds || !editable) {
                return;
            }

            dlg->reselectionRangeAndScroll(r, r);
            editItem(cur);
        });
        hasGroup0Action = true;
    }

    if (canLoadCurrentItem()) {
        QAction *loadAction = contextMenu.addAction(QObject::tr("Load"));
        connect(loadAction, &QAction::triggered, this, [this, dlg]() {
            // Re-select current row to make row loading deterministic for context-menu action.
            const QList<QTableWidgetSelectionRange> ranges = selectedRanges();
            QTableWidgetItem *cur = currentItem();
            if (ranges.isEmpty() || !cur) {
                return;
            }

            const int r = cur->row();
            const int c = cur->column();
            if (r < 0 || r >= rowCount() || c < 0 || c >= columnCount()) {
                return;
            }

            dlg->reselectionRangeAndScroll(r, r);
            setCurrentCell(r, c, QItemSelectionModel::NoUpdate);
            dlg->highlightSelectLoadData();
        });
        hasGroup0Action = true;
    }

    if (hasGroup0Action) {
        contextMenu.addSeparator();
    }

    bool hasPreviousGroup = false;

    // Group 1: Move selected rows
    if (hasSelection) {
        QAction *moveUpAction = contextMenu.addAction(QObject::tr("Move Up"));
        connect(moveUpAction, &QAction::triggered, this, [dlg]() {
            dlg->selectedMappingKeyItemsMoveUp();
        });

        QAction *moveDownAction = contextMenu.addAction(QObject::tr("Move Down"));
        connect(moveDownAction, &QAction::triggered, this, [dlg]() {
            dlg->selectedMappingKeyItemsMoveDown();
        });

        QAction *moveTopAction = contextMenu.addAction(QObject::tr("Move to Top"));
        connect(moveTopAction, &QAction::triggered, this, [dlg]() {
            dlg->selectedMappingKeyItemsMoveToTop();
        });

        QAction *moveBottomAction = contextMenu.addAction(QObject::tr("Move to Bottom"));
        connect(moveBottomAction, &QAction::triggered, this, [dlg]() {
            dlg->selectedMappingKeyItemsMoveToBottom();
        });

        hasPreviousGroup = true;
    }

    // Group 2: Copy and paste related actions
    if (hasSelection || hasCopiedItems) {
        if (hasPreviousGroup) {
            contextMenu.addSeparator();
        }

        if (hasSelection) {
            QAction *copyAction = contextMenu.addAction(QObject::tr("Copy"));
            connect(copyAction, &QAction::triggered, this, [dlg]() {
                dlg->copySelectedMappingKeyToCopiedList();
            });

            if (hasSingleCopiedItem && hasSingleSelectedRow) {
                QAction *replaceAction = contextMenu.addAction(QObject::tr("Replace"));
                connect(replaceAction, &QAction::triggered, this, [dlg]() {
                    // Reuse Ctrl+V paste path. With single copied row and single highlighted row,
                    // pasteMappingKeyFromCopiedList performs in-place replace.
                    const int insertMode = QKeyMapper::getTableInsertModeIndex();
                    dlg->pasteMappingKeyFromCopiedList(insertMode);
                });
            }
        }

        if (hasCopiedItems) {
            QAction *insertHeaderAction = contextMenu.addAction(QObject::tr("Insert Copied Items at Top"));
            connect(insertHeaderAction, &QAction::triggered, this, [dlg]() {
                dlg->insertMappingKeyFromCopiedListAtAbsoluteRow(0);
            });

            QAction *insertTailAction = contextMenu.addAction(QObject::tr("Insert Copied Items at Bottom"));
            connect(insertTailAction, &QAction::triggered, this, [dlg, this]() {
                dlg->insertMappingKeyFromCopiedListAtAbsoluteRow(rowCount());
            });

            if (hasSelection) {
                const QTableWidgetSelectionRange firstRange = selectionRanges.first();
                const int insertAboveRow = firstRange.topRow();
                const int insertBelowRow = firstRange.bottomRow() + 1;

                QAction *insertAboveAction = contextMenu.addAction(QObject::tr("Insert Copied Items Above"));
                connect(insertAboveAction, &QAction::triggered, this, [dlg, insertAboveRow]() {
                    dlg->insertMappingKeyFromCopiedListAtAbsoluteRow(insertAboveRow);
                });

                QAction *insertBelowAction = contextMenu.addAction(QObject::tr("Insert Copied Items Below"));
                connect(insertBelowAction, &QAction::triggered, this, [dlg, insertBelowRow]() {
                    dlg->insertMappingKeyFromCopiedListAtAbsoluteRow(insertBelowRow);
                });
            }
        }

        hasPreviousGroup = true;
    }

    // Group 2.5: Insert blank item
    {
        if (hasPreviousGroup) {
            contextMenu.addSeparator();
        }

        QAction *insertBlankTopAction = contextMenu.addAction(QObject::tr("Insert Blank Item at Top"));
        connect(insertBlankTopAction, &QAction::triggered, this, [dlg]() {
            dlg->insertBlankMappingKeyAtAbsoluteRow(0);
        });

        QAction *insertBlankBottomAction = contextMenu.addAction(QObject::tr("Insert Blank Item at Bottom"));
        connect(insertBlankBottomAction, &QAction::triggered, this, [dlg, this]() {
            dlg->insertBlankMappingKeyAtAbsoluteRow(rowCount());
        });

        if (hasSelection) {
            const QTableWidgetSelectionRange firstRange = selectionRanges.first();
            const int insertAboveRow = firstRange.topRow();
            const int insertBelowRow = firstRange.bottomRow() + 1;

            QAction *insertBlankAboveAction = contextMenu.addAction(QObject::tr("Insert Blank Item Above"));
            connect(insertBlankAboveAction, &QAction::triggered, this, [dlg, insertAboveRow]() {
                dlg->insertBlankMappingKeyAtAbsoluteRow(insertAboveRow);
            });

            QAction *insertBlankBelowAction = contextMenu.addAction(QObject::tr("Insert Blank Item Below"));
            connect(insertBlankBelowAction, &QAction::triggered, this, [dlg, insertBelowRow]() {
                dlg->insertBlankMappingKeyAtAbsoluteRow(insertBelowRow);
            });
        }

        hasPreviousGroup = true;
    }

    // Group 3: Delete selected rows
    if (hasSelection) {
        if (hasPreviousGroup) {
            contextMenu.addSeparator();
        }

        QAction *deleteAction = contextMenu.addAction(QObject::tr("Delete"));
        connect(deleteAction, &QAction::triggered, this, [dlg]() {
            dlg->deleteMappingKeySelectedItems();
        });
    }

    if (QStyle *windowsStyle = QKeyMapperStyle::windowsStyle()) {
        contextMenu.setStyle(windowsStyle);
    }

    if (!contextMenu.actions().isEmpty()) {
        contextMenu.exec(event->globalPos());
        event->accept();
        return;
    }

    QTableWidget::contextMenuEvent(event);
}

void QMappingSequenceEdit::on_insertMappingKeyButton_clicked()
{
    const int currentMode = QKeyMapper::getTableInsertModeIndex();
    const int insertMode = (QApplication::keyboardModifiers() & Qt::ShiftModifier)
                               ? getOppositeTableInsertMode(currentMode)
                               : currentMode;
    insertMappingKeyToTable(insertMode);
}

QString QMappingSequenceEdit::normalizedSegmentComment(QString comment)
{
    return comment.remove(QChar::LineFeed).remove(QChar::CarriageReturn);
}

void QMappingSequenceEdit::on_confirmButton_clicked()
{
    if (m_AutomationPreviewActive || m_AutomationPreviewNoTarget) {
        close();
        return;
    }

    QString joined_mappingsequence = joinCurentMappingSequenceTable();

    // Filter comments to align with non-empty segments
    // (joinCurentMappingSequenceTable removes empty "" segments via removeAll)
    QStringList nonEmptyComments;
    for (int i = 0; i < m_MappingSequenceList.size(); ++i) {
        if (!m_MappingSequenceList.at(i).isEmpty()) {
            nonEmptyComments.append(
                i < m_MappingCommentList.size() ? m_MappingCommentList.at(i) : QString());
        }
    }
    QStringList comments = nonEmptyComments;

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "[on_confirmButton_clicked] EditType:" << m_MappingSequenceEditType
             << "Comments:" << comments;
#endif

    if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT) {
        QMacroListDialog::setEditingMacroText(joined_mappingsequence);
        QMacroListDialog::setPendingMacroComments(comments);
    }
    else if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_MACROLIST_MACROCONTENT_DIRECT) {
        // Direct write-back from context menu: update OrderedMap directly, bypass lineedits
        if (joined_mappingsequence.trimmed().isEmpty()) {
            emit QKeyMapper::getInstance()->showPopupMessage_Signal(
                tr("Macro content cannot be empty."), FAILURE_COLOR, POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
            return;  // Stay open so user can fix
        }
        ValidationResult result = QKeyMapper::validateMacroContentString(joined_mappingsequence);
        if (!result.isValid) {
            emit QKeyMapper::getInstance()->showPopupMessage_Signal(
                tr("Macro") + " -> " + result.errorMessage, FAILURE_COLOR, POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
            return;  // Stay open so user can fix
        }

        QMacroListDialog *macroDlg = QMacroListDialog::getInstance();
        if (!macroDlg || m_DirectMacroName.isEmpty()) {
            close();
            return;
        }
        OrderedMap<QString, MappingMacroData> *macroDataList = macroDlg->getCurrentMacroDataList();
        if (macroDataList && macroDataList->contains(m_DirectMacroName)) {
            (*macroDataList)[m_DirectMacroName].MappingMacro = joined_mappingsequence;
            (*macroDataList)[m_DirectMacroName].MacroComments = comments;
            macroDlg->refreshMacroListTabWidget(macroDlg->getCurrentMacroDataTable(), *macroDataList);
            QKeyMapper::getInstance()->requestSaveSettingDirty();
        }
        m_DirectMacroName.clear();
    }
    else if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS) {
        QItemSetupDialog::getInstance()->updateMappingKeyLineEdit(joined_mappingsequence);
        QItemSetupDialog::setPendingMappingComments(comments);
    }
    else if (m_MappingSequenceEditType == MAPPINGSEQUENCEEDIT_TYPE_ITEMSETUP_MAPPINGKEYS_KEYUP) {
        QItemSetupDialog::getInstance()->updateMappingKey_KeyUpLineEdit(joined_mappingsequence);
        QItemSetupDialog::setPendingMappingKeyUpComments(comments);
    }

    close();
}

void QMappingSequenceEdit::on_cancelButton_clicked()
{
    close();
}

void QMappingSequenceEdit::on_deleteButton_clicked()
{
    deleteMappingKeySelectedItems();
    updateUndoRedoButtonsEnabled();
}


void QMappingSequenceEdit::on_undoButton_clicked()
{
    undo();
    updateUndoRedoButtonsEnabled();
}


void QMappingSequenceEdit::on_redoButton_clicked()
{
    redo();
    updateUndoRedoButtonsEnabled();
}

void QMappingSequenceEdit::initMappingSequenceEditTable(MappingSequenceEditTableWidget *mappingSequenceEditTable)
{
    mappingSequenceEditTable->setFocusPolicy(Qt::ClickFocus);
    mappingSequenceEditTable->setColumnCount(MAPPINGSEQUENCEEDIT_TABLE_COLUMN_COUNT);

    mappingSequenceEditTable->horizontalHeader()->setStretchLastSection(true);
    mappingSequenceEditTable->horizontalHeader()->setHighlightSections(false);

    mappingSequenceEditTable->verticalHeader()->setDefaultSectionSize(25);
    mappingSequenceEditTable->verticalHeader()->setStyleSheet("QHeaderView::section { color: #1A9EDB; padding-left: 2px; padding-right: 1px;}");
    mappingSequenceEditTable->setSelectionBehavior(QAbstractItemView::SelectRows);;
    mappingSequenceEditTable->setSelectionMode(QAbstractItemView::ContiguousSelection);
    // Enable double-click editing for category column
    mappingSequenceEditTable->setEditTriggers(QAbstractItemView::DoubleClicked);

    /* Support Drag&Drop for macroDataTable Table */
    mappingSequenceEditTable->setDragEnabled(true);
    mappingSequenceEditTable->setDragDropMode(QAbstractItemView::InternalMove);
    mappingSequenceEditTable->setDefaultDropAction(Qt::MoveAction);

    mappingSequenceEditTable->setHorizontalHeaderLabels(QStringList() << tr("Split Mapping Sequence") << tr("Note"));

    QFont customFont(FONTNAME_ENGLISH, 9);
    mappingSequenceEditTable->setFont(customFont);
    mappingSequenceEditTable->horizontalHeader()->setFont(customFont);
    if (QStyle *fusionStyle = QKeyMapperStyle::fusionStyle()) {
        mappingSequenceEditTable->setStyle(fusionStyle);
    }

    // Connect signals for this table
    updateMappingSequenceEditTableConnection(mappingSequenceEditTable);
}

void QMappingSequenceEdit::initKeyListComboBoxes()
{
    ui->MappingSequenceEdit_MappingKeyListComboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    ui->MappingSequenceEdit_MappingKeyListComboBox->setMinimumContentsLength(5);
    updateMappingKeyListComboBox();
}

void QMappingSequenceEdit::updateMappingSequenceEditTableConnection(MappingSequenceEditTableWidget *mappingSequenceEditTable)
{
    if (!mappingSequenceEditTable) {
        return;
    }

    QObject::connect(mappingSequenceEditTable, &QTableWidget::cellChanged,
                     this, &QMappingSequenceEdit::mappingSequenceTableCellChanged, Qt::UniqueConnection);
    QObject::connect(mappingSequenceEditTable, &QTableWidget::itemSelectionChanged,
                     this, &QMappingSequenceEdit::mappingSequenceTableItemSelectionChanged, Qt::UniqueConnection);
    QObject::connect(mappingSequenceEditTable, &QTableWidget::itemDoubleClicked,
                     this, &QMappingSequenceEdit::mappingSequenceTableItemDoubleClicked, Qt::UniqueConnection);
}

int QMappingSequenceEdit::getInsertRowFromSelectionOrAppend(int insertMode) const
{
    const MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return m_MappingSequenceList.size();
    }

    const QTableWidgetSelectionRange range = ranges.first();
    const int topRow = range.topRow();
    const int bottomRow = range.bottomRow();

    const int preferredRow = (insertMode == TABLE_INSERT_MODE_BELOW)
        ? (bottomRow + 1)
        : topRow;

    return qBound(0, preferredRow, m_MappingSequenceList.size());
}

void QMappingSequenceEdit::reselectionRangeAndScroll(int top_row, int bottom_row)
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }

    top_row = qBound(0, top_row, table->rowCount() - 1);
    bottom_row = qBound(0, bottom_row, table->rowCount() - 1);

    table->clearSelection();
    QTableWidgetSelectionRange sel(top_row, 0, bottom_row, MAPPINGSEQUENCEEDIT_TABLE_COLUMN_COUNT - 1);
    table->setRangeSelected(sel, true);

    // Keep current cell aligned to the selection for Ctrl/Shift+Click consistency.
    table->setCurrentCell(top_row, 0, QItemSelectionModel::NoUpdate);

    if (QTableWidgetItem *item = table->item(top_row, 0)) {
        table->scrollToItem(item, QAbstractItemView::EnsureVisible);
    }
}

void QMappingSequenceEdit::keepSelectionEmptyAndScrollToRow(int row)
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }

    row = qBound(0, row, table->rowCount() - 1);

    // Keep selection empty if it was empty before insert.
    table->clearSelection();
    table->setCurrentCell(row, 0, QItemSelectionModel::NoUpdate);
    if (QTableWidgetItem *item = table->item(row, 0)) {
        table->scrollToItem(item, QAbstractItemView::EnsureVisible);
    }
}

bool QMappingSequenceEdit::validateOrAllowEmptyMappingKey(QString *trimmedMappingKey, QString *popupMessage) const
{
    if (!trimmedMappingKey) {
        return false;
    }

    *trimmedMappingKey = QKeyMapper::getTrimmedMappingKeyString(*trimmedMappingKey);
    if (trimmedMappingKey->isEmpty()) {
        // Empty mapping key is allowed in this editor.
        return true;
    }

    ValidationResult result = QKeyMapper::validateMappingKeyString(*trimmedMappingKey);
    if (!result.isValid) {
        if (popupMessage) {
            *popupMessage = tr("MappingKey") + " -> " + result.errorMessage;
        }
        return false;
    }

    return true;
}

void QMappingSequenceEdit::emitValidationFailurePopup(const QString &popupMessage) const
{
    if (popupMessage.isEmpty()) {
        return;
    }
    emit QKeyMapper::getInstance()->showPopupMessage_Signal(popupMessage, FAILURE_COLOR, POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
}

void MappingSequenceEditTableWidget::startDrag(Qt::DropActions supportedActions)
{
    QList<QTableWidgetSelectionRange> ranges = this->selectedRanges();
    if (!ranges.isEmpty()) {
        const QTableWidgetSelectionRange range = ranges.first();
        m_DraggedTopRow = range.topRow();
        m_DraggedBottomRow = range.bottomRow();
    }
    QTableWidget::startDrag(supportedActions);
}

void MappingSequenceEditTableWidget::dropEvent(QDropEvent *event)
{
    if (event->dropAction() == Qt::MoveAction) {
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
        int droppedRow = rowAt(event->position().toPoint().y());
#else
        int droppedRow = rowAt(event->pos().y());
#endif

        if (droppedRow < 0) {
            droppedRow = rowCount() - 1;
        }

        if (QMappingSequenceEdit::getInstance()) {
            emit QMappingSequenceEdit::getInstance()->mappingSequenceTableDragDropMove_Signal(m_DraggedTopRow, m_DraggedBottomRow, droppedRow);
        }
    }
}

void QMappingSequenceEdit::mappingSequenceTableDragDropMove(int top_row, int bottom_row, int dragged_to)
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    const int rowCount = m_MappingSequenceList.size();
    if (rowCount <= 0) {
        return;
    }

    top_row = qBound(0, top_row, rowCount - 1);
    bottom_row = qBound(0, bottom_row, rowCount - 1);
    if (top_row > bottom_row) {
        qSwap(top_row, bottom_row);
    }

    dragged_to = qBound(0, dragged_to, rowCount - 1);

    const int draggedCount = bottom_row - top_row + 1;
    if (draggedCount <= 0) {
        return;
    }

    // If dropping inside the dragged range, no-op.
    if (dragged_to >= top_row && dragged_to <= bottom_row) {
        return;
    }

    ensureBaseSnapshotBeforeListChange();

    const bool isDraggedToBottom = (dragged_to > bottom_row);

    QStringList moved;
    moved.reserve(draggedCount);
    QStringList movedComments;
    movedComments.reserve(draggedCount);
    for (int i = top_row; i <= bottom_row; ++i) {
        moved.append(m_MappingSequenceList.at(i));
        if (i < m_MappingCommentList.size()) {
            movedComments.append(m_MappingCommentList.at(i));
        } else {
            movedComments.append(QString());
        }
    }

    // Remove original block
    for (int i = 0; i < draggedCount; ++i) {
        m_MappingSequenceList.removeAt(top_row);
        if (top_row < m_MappingCommentList.size()) {
            m_MappingCommentList.removeAt(top_row);
        }
    }

    int insertPos = dragged_to;
    if (isDraggedToBottom) {
        // List shrinks above the drop target.
        insertPos = dragged_to - draggedCount + 1;
    }
    insertPos = qBound(0, insertPos, m_MappingSequenceList.size());

    for (int i = 0; i < moved.size(); ++i) {
        m_MappingSequenceList.insert(insertPos + i, moved.at(i));
        const int commentInsertPos = insertPos + i;
        if (commentInsertPos <= m_MappingCommentList.size()) {
            m_MappingCommentList.insert(commentInsertPos, movedComments.at(i));
        }
    }

    refreshMappingSequenceEditTableWidget(table, m_MappingSequenceList);

    const int newTop = insertPos;
    const int newBottom = insertPos + draggedCount - 1;
    reselectionRangeAndScroll(newTop, newBottom);
    table->setCurrentCell(isDraggedToBottom ? newBottom : newTop, 0, QItemSelectionModel::NoUpdate);

    commitHistorySnapshotIfNeeded();
}

void QMappingSequenceEdit::mappingSequenceTableCellChanged(int row, int column)
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    if (row < 0 || row >= table->rowCount()) {
        return;
    }

    QTableWidgetItem *item = table->item(row, column);
    if (!item) {
        return;
    }

    if (column == MAPPINGSEQUENCEEDIT_COMMENT_COLUMN) {
        const QString commentText = normalizedSegmentComment(item->text());
        if (item->text() != commentText) {
            QSignalBlocker blocker(table);
            item->setText(commentText);
        }

        ensureBaseSnapshotBeforeListChange();

        if (row >= m_MappingCommentList.size()) {
            QKeyMapperQtCompat::resizeQList(m_MappingCommentList, row + 1);
        }
        m_MappingCommentList[row] = commentText;

        commitHistorySnapshotIfNeeded();
        resizeMappingSequenceEditTableColumnWidth();
        return;
    }

    if (column != MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN) {
        return;
    }

    QString newText = item->text();
    QString trimmed = newText;

    QString popupMessage;
    if (!validateOrAllowEmptyMappingKey(&trimmed, &popupMessage)) {
        // Roll back UI from the source-of-truth list.
        const QString oldText = (row >= 0 && row < m_MappingSequenceList.size()) ? m_MappingSequenceList.at(row) : QString();
        QSignalBlocker blocker(table);
        item->setText(oldText);
        // item->setToolTip(oldText);
        emitValidationFailurePopup(popupMessage);
        return;
    }

    // Commit into the source-of-truth list (only after validation).
    const QString oldCommitted = (row >= 0 && row < m_MappingSequenceList.size()) ? m_MappingSequenceList.at(row) : QString();
    const bool listWillChange = (row >= m_MappingSequenceList.size()) || (oldCommitted != trimmed);

    if (listWillChange) {
        ensureBaseSnapshotBeforeListChange();
    }

    if (row >= m_MappingSequenceList.size()) {
        QKeyMapperQtCompat::resizeQList(m_MappingSequenceList, row + 1);
    }
    m_MappingSequenceList[row] = trimmed;

    // Keep tooltip in sync for better UX.
    // if (item->toolTip() != trimmed) {
    //     item->setToolTip(trimmed);
    // }

    // Normalize UI text (e.g., remove spaces) without re-triggering cellChanged.
    if (newText != trimmed) {
        QSignalBlocker blocker(table);
        item->setText(trimmed);
        // item->setToolTip(trimmed);
    }

    if (listWillChange) {
        commitHistorySnapshotIfNeeded();
        resizeMappingSequenceEditTableColumnWidth();
    }
}

void QMappingSequenceEdit::mappingSequenceTableItemSelectionChanged()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    // Clear current cell to avoid unexpected Ctrl/Shift+Click selection behavior.
    if (table->selectedRanges().isEmpty()) {
        if (table->currentRow() != -1 || table->currentColumn() != -1) {
            table->setCurrentCell(-1, -1);
        }
    }
}

void QMappingSequenceEdit::selectedMappingKeyItemsMoveUp()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return;
    }
    QTableWidgetSelectionRange range = ranges.first();
    int top = range.topRow();
    int bottom = range.bottomRow();
    if (top <= 0 || top >= m_MappingSequenceList.size()) {
        return;
    }

    ensureBaseSnapshotBeforeListChange();
    bottom = qBound(top, bottom, m_MappingSequenceList.size() - 1);

    const int count = bottom - top + 1;
    QStringList moved;
    QStringList movedComments;
    for (int i = 0; i < count; ++i) {
        moved.append(m_MappingSequenceList.at(top + i));
        if (top + i < m_MappingCommentList.size()) {
            movedComments.append(m_MappingCommentList.at(top + i));
        } else {
            movedComments.append(QString());
        }
    }
    for (int i = 0; i < count; ++i) {
        m_MappingSequenceList.removeAt(top);
        if (top < m_MappingCommentList.size()) {
            m_MappingCommentList.removeAt(top);
        }
    }
    const int insertPos = top - 1;
    for (int i = 0; i < moved.size(); ++i) {
        m_MappingSequenceList.insert(insertPos + i, moved.at(i));
        if (insertPos + i <= m_MappingCommentList.size()) {
            m_MappingCommentList.insert(insertPos + i, movedComments.at(i));
        }
    }

    refreshMappingSequenceEditTableWidget(table, m_MappingSequenceList);
    reselectionRangeAndScroll(insertPos, insertPos + count - 1);
    table->setCurrentCell(insertPos, 0, QItemSelectionModel::NoUpdate);

    commitHistorySnapshotIfNeeded();
}

void QMappingSequenceEdit::selectedMappingKeyItemsMoveDown()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return;
    }
    QTableWidgetSelectionRange range = ranges.first();
    int top = range.topRow();
    int bottom = range.bottomRow();
    const int last = m_MappingSequenceList.size() - 1;
    if (last < 0) {
        return;
    }
    top = qBound(0, top, last);
    bottom = qBound(top, bottom, last);
    if (bottom >= last) {
        return;
    }

    ensureBaseSnapshotBeforeListChange();

    const int count = bottom - top + 1;
    QStringList moved;
    QStringList movedComments;
    for (int i = 0; i < count; ++i) {
        moved.append(m_MappingSequenceList.at(top + i));
        if (top + i < m_MappingCommentList.size()) {
            movedComments.append(m_MappingCommentList.at(top + i));
        } else {
            movedComments.append(QString());
        }
    }
    for (int i = 0; i < count; ++i) {
        m_MappingSequenceList.removeAt(top);
        if (top < m_MappingCommentList.size()) {
            m_MappingCommentList.removeAt(top);
        }
    }
    const int insertPos = top + 1;
    for (int i = 0; i < moved.size(); ++i) {
        m_MappingSequenceList.insert(insertPos + i, moved.at(i));
        if (insertPos + i <= m_MappingCommentList.size()) {
            m_MappingCommentList.insert(insertPos + i, movedComments.at(i));
        }
    }

    refreshMappingSequenceEditTableWidget(table, m_MappingSequenceList);
    reselectionRangeAndScroll(insertPos, insertPos + count - 1);
    table->setCurrentCell(insertPos + count - 1, 0, QItemSelectionModel::NoUpdate);

    commitHistorySnapshotIfNeeded();
}

void QMappingSequenceEdit::selectedMappingKeyItemsMoveToTop()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return;
    }
    QTableWidgetSelectionRange range = ranges.first();
    int top = range.topRow();
    int bottom = range.bottomRow();
    const int last = m_MappingSequenceList.size() - 1;
    if (last < 0) {
        return;
    }
    top = qBound(0, top, last);
    bottom = qBound(top, bottom, last);
    if (top == 0) {
        return;
    }

    ensureBaseSnapshotBeforeListChange();

    const int count = bottom - top + 1;
    QStringList moved;
    QStringList movedComments;
    for (int i = 0; i < count; ++i) {
        moved.append(m_MappingSequenceList.at(top + i));
        if (top + i < m_MappingCommentList.size()) {
            movedComments.append(m_MappingCommentList.at(top + i));
        } else {
            movedComments.append(QString());
        }
    }
    for (int i = 0; i < count; ++i) {
        m_MappingSequenceList.removeAt(top);
        if (top < m_MappingCommentList.size()) {
            m_MappingCommentList.removeAt(top);
        }
    }
    for (int i = 0; i < moved.size(); ++i) {
        m_MappingSequenceList.insert(i, moved.at(i));
        if (i <= m_MappingCommentList.size()) {
            m_MappingCommentList.insert(i, movedComments.at(i));
        }
    }

    refreshMappingSequenceEditTableWidget(table, m_MappingSequenceList);
    reselectionRangeAndScroll(0, count - 1);
    table->setCurrentCell(0, 0, QItemSelectionModel::NoUpdate);

    commitHistorySnapshotIfNeeded();
}

void QMappingSequenceEdit::selectedMappingKeyItemsMoveToBottom()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return;
    }
    QTableWidgetSelectionRange range = ranges.first();
    int top = range.topRow();
    int bottom = range.bottomRow();
    const int last = m_MappingSequenceList.size() - 1;
    if (last < 0) {
        return;
    }
    top = qBound(0, top, last);
    bottom = qBound(top, bottom, last);
    if (bottom == last) {
        return;
    }

    ensureBaseSnapshotBeforeListChange();

    const int count = bottom - top + 1;
    QStringList moved;
    QStringList movedComments;
    for (int i = 0; i < count; ++i) {
        moved.append(m_MappingSequenceList.at(top + i));
        if (top + i < m_MappingCommentList.size()) {
            movedComments.append(m_MappingCommentList.at(top + i));
        } else {
            movedComments.append(QString());
        }
    }
    for (int i = 0; i < count; ++i) {
        m_MappingSequenceList.removeAt(top);
        if (top < m_MappingCommentList.size()) {
            m_MappingCommentList.removeAt(top);
        }
    }

    const int insertPos = m_MappingSequenceList.size();
    for (const QString &s : std::as_const(moved)) {
        m_MappingSequenceList.append(s);
    }
    for (const QString &c : std::as_const(movedComments)) {
        m_MappingCommentList.append(c);
    }

    refreshMappingSequenceEditTableWidget(table, m_MappingSequenceList);
    reselectionRangeAndScroll(insertPos, insertPos + count - 1);
    table->setCurrentCell(insertPos + count - 1, 0, QItemSelectionModel::NoUpdate);

    commitHistorySnapshotIfNeeded();
}

void QMappingSequenceEdit::deleteMappingKeySelectedItems()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return;
    }

    QTableWidgetSelectionRange range = ranges.first();
    int top = range.topRow();
    int bottom = range.bottomRow();
    const int last = m_MappingSequenceList.size() - 1;
    if (last < 0) {
        return;
    }
    top = qBound(0, top, last);
    bottom = qBound(top, bottom, last);

    ensureBaseSnapshotBeforeListChange();

    const int count = bottom - top + 1;
    for (int i = 0; i < count; ++i) {
        m_MappingSequenceList.removeAt(top);
        if (top < m_MappingCommentList.size()) {
            m_MappingCommentList.removeAt(top);
        }
    }

    refreshMappingSequenceEditTableWidget(table, m_MappingSequenceList);

    if (m_MappingSequenceList.isEmpty()) {
        clearHighlightSelection();
        commitHistorySnapshotIfNeeded();
        return;
    }

    const int newRow = qMin(top, m_MappingSequenceList.size() - 1);
    reselectionRangeAndScroll(newRow, newRow);

    commitHistorySnapshotIfNeeded();
}

void QMappingSequenceEdit::highlightSelectUp()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        highlightSelectLast();
        return;
    }
    const QTableWidgetSelectionRange range = ranges.first();
    const int top = range.topRow();
    if (top <= 0) {
        return;
    }
    const int newRow = top - 1;
    reselectionRangeAndScroll(newRow, newRow);
}

void QMappingSequenceEdit::highlightSelectDown()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        highlightSelectFirst();
        return;
    }
    const QTableWidgetSelectionRange range = ranges.first();
    const int bottom = range.bottomRow();
    if (bottom >= table->rowCount() - 1) {
        return;
    }
    const int newRow = bottom + 1;
    reselectionRangeAndScroll(newRow, newRow);
}

void QMappingSequenceEdit::highlightSelectExtendUp()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        highlightSelectUp();
        return;
    }

    QTableWidgetSelectionRange range = ranges.first();
    int topRow = range.topRow();
    int bottomRow = range.bottomRow();
    int currentRow = table->currentRow();
    if (currentRow < 0) {
        currentRow = topRow;
    }

    const bool currentAtTop = (currentRow <= topRow);
    const bool currentAtBottom = (currentRow >= bottomRow);

    int newTop = topRow;
    int newBottom = bottomRow;
    int newCurrent = currentRow;

    if (currentAtTop || (!currentAtTop && !currentAtBottom)) {
        if (topRow <= 0) {
            return;
        }
        newTop = topRow - 1;
        newCurrent = newTop;
    }
    else if (currentAtBottom) {
        if (topRow >= bottomRow) {
            return;
        }
        newBottom = bottomRow - 1;
        newCurrent = newBottom;
    }

    table->clearSelection();
    QTableWidgetSelectionRange sel(newTop, 0, newBottom, MAPPINGSEQUENCEEDIT_TABLE_COLUMN_COUNT - 1);
    table->setRangeSelected(sel, true);
    table->setCurrentCell(newCurrent, 0, QItemSelectionModel::NoUpdate);
    if (QTableWidgetItem *item = table->item(newCurrent, 0)) {
        table->scrollToItem(item, QAbstractItemView::EnsureVisible);
    }
}

void QMappingSequenceEdit::highlightSelectExtendDown()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        highlightSelectDown();
        return;
    }

    QTableWidgetSelectionRange range = ranges.first();
    int topRow = range.topRow();
    int bottomRow = range.bottomRow();
    int currentRow = table->currentRow();
    if (currentRow < 0) {
        currentRow = bottomRow;
    }

    const bool currentAtTop = (currentRow <= topRow);
    const bool currentAtBottom = (currentRow >= bottomRow);

    int newTop = topRow;
    int newBottom = bottomRow;
    int newCurrent = currentRow;

    if (currentAtBottom || (!currentAtTop && !currentAtBottom)) {
        if (bottomRow >= table->rowCount() - 1) {
            return;
        }
        newBottom = bottomRow + 1;
        newCurrent = newBottom;
    }
    else if (currentAtTop) {
        if (topRow >= bottomRow) {
            return;
        }
        newTop = topRow + 1;
        newCurrent = newTop;
    }

    table->clearSelection();
    QTableWidgetSelectionRange sel(newTop, 0, newBottom, MAPPINGSEQUENCEEDIT_TABLE_COLUMN_COUNT - 1);
    table->setRangeSelected(sel, true);
    table->setCurrentCell(newCurrent, 0, QItemSelectionModel::NoUpdate);
    if (QTableWidgetItem *item = table->item(newCurrent, 0)) {
        table->scrollToItem(item, QAbstractItemView::EnsureVisible);
    }
}

void QMappingSequenceEdit::highlightSelectFirst()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }
    reselectionRangeAndScroll(0, 0);
}

void QMappingSequenceEdit::highlightSelectLast()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    if (table->rowCount() <= 0) {
        return;
    }
    const int last = table->rowCount() - 1;
    reselectionRangeAndScroll(last, last);
}

void QMappingSequenceEdit::clearHighlightSelection()
{
    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    table->clearSelection();
    table->setCurrentCell(-1, -1);
}

void QMappingSequenceEdit::highlightSelectLoadData()
{
    const MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return;
    }

    QTableWidgetSelectionRange range = ranges.first();
    if (range.topRow() != range.bottomRow()) {
        return;
    }

    const int row = range.topRow();
    if (row < 0 || row >= table->rowCount()) {
        return;
    }

    if (QTableWidgetItem *item = table->item(row, MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN)) {
        ui->MappingSequenceEdit_MappingKeyLineEdit->setText(item->text());
    }
}

int QMappingSequenceEdit::copySelectedMappingKeyToCopiedList()
{
    int copiedCount = -1;
    const MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (ranges.isEmpty()) {
        return copiedCount;
    }

    QTableWidgetSelectionRange range = ranges.first();
    int top = range.topRow();
    int bottom = range.bottomRow();
    const int last = m_MappingSequenceList.size() - 1;
    if (last < 0) {
        return copiedCount;
    }
    top = qBound(0, top, last);
    bottom = qBound(top, bottom, last);

    s_CopiedMappingSequenceList.clear();
    s_CopiedMappingCommentList.clear();
    for (int row = top; row <= bottom; ++row) {
        s_CopiedMappingSequenceList.append(m_MappingSequenceList.at(row));
        if (row < m_MappingCommentList.size()) {
            s_CopiedMappingCommentList.append(m_MappingCommentList.at(row));
        } else {
            s_CopiedMappingCommentList.append(QString());
        }
    }

    copiedCount = s_CopiedMappingSequenceList.size();
    return copiedCount;
}

int QMappingSequenceEdit::insertMappingKeyFromCopiedList(int insertMode)
{
    const int insertRow = getInsertRowFromSelectionOrAppend(insertMode);
    return insertMappingKeyFromCopiedListAtAbsoluteRow(insertRow);
}

int QMappingSequenceEdit::insertMappingKeyFromCopiedListAtAbsoluteRow(int insertRow)
{
    int insertedCount = 0;
    if (s_CopiedMappingSequenceList.isEmpty() || insertRow < 0) {
        return insertedCount;
    }

    const MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;
    const bool hadSelectionBeforeInsert = !table->selectedRanges().isEmpty();
    const int boundedInsertRow = qBound(0, insertRow, m_MappingSequenceList.size());

    ensureBaseSnapshotBeforeListChange();

    if (boundedInsertRow >= m_MappingSequenceList.size()) {
        for (int i = 0; i < s_CopiedMappingSequenceList.size(); ++i) {
            m_MappingSequenceList.append(s_CopiedMappingSequenceList.at(i));
            if (i < s_CopiedMappingCommentList.size()) {
                m_MappingCommentList.append(s_CopiedMappingCommentList.at(i));
            } else {
                m_MappingCommentList.append(QString());
            }
            insertedCount++;
        }
    }
    else {
        int pos = boundedInsertRow;
        for (int i = 0; i < s_CopiedMappingSequenceList.size(); ++i) {
            m_MappingSequenceList.insert(pos, s_CopiedMappingSequenceList.at(i));
            const QString comment = (i < s_CopiedMappingCommentList.size())
                ? s_CopiedMappingCommentList.at(i) : QString();
            if (pos <= m_MappingCommentList.size()) {
                m_MappingCommentList.insert(pos, comment);
            }
            pos++;
            insertedCount++;
        }
    }

    refreshMappingSequenceEditTableWidget(ui->mappingSequenceEditTable, m_MappingSequenceList);
    if (insertedCount > 0) {
        if (hadSelectionBeforeInsert) {
            reselectionRangeAndScroll(boundedInsertRow, boundedInsertRow + insertedCount - 1);
        }
        else {
            keepSelectionEmptyAndScrollToRow(boundedInsertRow);
        }
        commitHistorySnapshotIfNeeded();
    }

    return insertedCount;
}

int QMappingSequenceEdit::insertBlankMappingKeyAtAbsoluteRow(int insertRow)
{
    if (insertRow < 0 || insertRow > m_MappingSequenceList.size()) {
        return 0;
    }

    ensureBaseSnapshotBeforeListChange();

    m_MappingSequenceList.insert(insertRow, QString());
    m_MappingCommentList.insert(insertRow, QString());

    refreshMappingSequenceEditTableWidget(ui->mappingSequenceEditTable, m_MappingSequenceList);

    // Select and scroll to the newly inserted blank row
    if (insertRow < m_MappingSequenceList.size()) {
        reselectionRangeAndScroll(insertRow, insertRow);
    }

    commitHistorySnapshotIfNeeded();

    return 1;
}

int QMappingSequenceEdit::pasteMappingKeyFromCopiedList(int insertMode)
{
    int pastedCount = 0;

    MappingSequenceEditTableWidget *table = ui->mappingSequenceEditTable;

    QList<QTableWidgetSelectionRange> ranges = table->selectedRanges();
    if (s_CopiedMappingSequenceList.size() != 1 || ranges.isEmpty()) {
        // Fallback to Ctrl+V behavior when copied content is not a single row or selection is empty.
        return insertMappingKeyFromCopiedList(insertMode);
    }

    const QTableWidgetSelectionRange range = ranges.first();
    const int topRow = range.topRow();
    const int bottomRow = range.bottomRow();
    if (topRow != bottomRow) {
        // Fallback to Ctrl+V behavior when selection is not a single row.
        return insertMappingKeyFromCopiedList(insertMode);
    }

    if (topRow < 0 || topRow >= table->rowCount()) {
        return pastedCount;
    }

    QTableWidgetItem *item = table->item(topRow, MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN);
    if (!item) {
        item = new QTableWidgetItem();
        table->setItem(topRow, MAPPINGSEQUENCEEDIT_MAPPINGKEY_COLUMN, item);
    }

    const QString oldText = (topRow >= 0 && topRow < m_MappingSequenceList.size())
        ? m_MappingSequenceList.at(topRow)
        : QString();
    const QString expected = QKeyMapper::getTrimmedMappingKeyString(s_CopiedMappingSequenceList.first());

    // Trigger validation through the existing cellChanged mechanism.
    // On failure: cellChanged will roll back from m_MappingSequenceList and show the popup.
    reselectionRangeAndScroll(topRow, topRow);
    item->setText(s_CopiedMappingSequenceList.first());

    // Also paste the copied comment for this single row
    if (!s_CopiedMappingCommentList.isEmpty()) {
        ensureBaseSnapshotBeforeListChange();
        if (topRow >= m_MappingCommentList.size()) {
            QKeyMapperQtCompat::resizeQList(m_MappingCommentList, topRow + 1);
        }
        m_MappingCommentList[topRow] = s_CopiedMappingCommentList.first();
    }

    const QString committed = (topRow >= 0 && topRow < m_MappingSequenceList.size())
        ? m_MappingSequenceList.at(topRow)
        : QString();
    if (committed != oldText && committed == expected) {
        pastedCount = 1;
    }
    return pastedCount;
}
