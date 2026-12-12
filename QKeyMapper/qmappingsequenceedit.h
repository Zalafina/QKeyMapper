#ifndef QMAPPINGSEQUENCEEDIT_H
#define QMAPPINGSEQUENCEEDIT_H

#include <QDialog>
#include <QPointer>
#include <QTableWidget>

class QkmUiScale;

namespace Ui {
class QMappingSequenceEdit;
}

// MappingSequenceEditTableWidget: Custom table widget with drag-drop support
class MappingSequenceEditTableWidget : public QTableWidget
{
    Q_OBJECT

public:
    explicit MappingSequenceEditTableWidget(QWidget *parent = nullptr)
        : QTableWidget(parent), m_DraggedTopRow(-1), m_DraggedBottomRow(-1) {}

protected:
    // Override keyPressEvent to handle keyboard shortcuts for the editor.
    void keyPressEvent(QKeyEvent *event) override;
    // Show context menu for mapping sequence table operations.
    void contextMenuEvent(QContextMenuEvent *event) override;
    // Drag and drop support for row reordering
    void startDrag(Qt::DropActions supportedActions) override;
    void dropEvent(QDropEvent *event) override;

private:
    int m_DraggedTopRow;                  // Top row index when dragging multi-selection
    int m_DraggedBottomRow;               // Bottom row index when dragging multi-selection
};

class QMappingSequenceEdit : public QDialog
{
    Q_OBJECT

public:
    explicit QMappingSequenceEdit(QWidget *parent = nullptr);
    ~QMappingSequenceEdit();

    static QMappingSequenceEdit *getInstance()
    {
        return m_instance;
    }

    void setUILanguage(int languageindex);
    static QString normalizedSegmentComment(QString comment);
    void setTitle(const QString &title);
    void setMappingSequence(const QString &mappingsequence);
    void setMappingSequenceWithComments(const QString &mappingsequence, const QStringList &comments);
    void setMappingSequenceEditType(int edit_type);
    void setDirectMacroName(const QString &macroName);
    struct AutomationPreviewSnapshot {
        bool valid = false;
        QString windowTitle;
        QStringList mappingSequenceList;
        QStringList mappingCommentList;
        int editType = 0;
        QString directMacroName;
        QString mappingKeyLineText;
        int mappingKeyComboIndex = 0;
    };
    AutomationPreviewSnapshot captureAutomationPreviewState() const;
    void applyAutomationCleanPreviewState();
    void restoreAutomationPreviewState(const AutomationPreviewSnapshot &snapshot);
    bool isAutomationPreviewActive() const { return m_AutomationPreviewActive; }
    bool isAutomationPreviewTargetless() const { return m_AutomationPreviewNoTarget; }
    bool isAutomationPreviewPristine() const;
    void detachAutomationPreview();
    void refreshMappingSequenceEditTableWidget(MappingSequenceEditTableWidget *mappingSequenceEditTable, const QStringList& mappingSequenceList);
    void updateMappingKeyListComboBox(void);
    QString joinCurentMappingSequenceTable(void);
    void reopenMappingSequenceEditConfirm(void);

    QPushButton* getMapListSelectKeyboardButton(void) const;
    QPushButton* getMapListSelectMouseButton(void) const;
    QPushButton* getMapListSelectGamepadButton(void) const;
    QPushButton* getMapListSelectFunctionButton(void) const;

    int getMappingSequenceEditType(void);

public:
    static QString getEditingMappingKeyText(void);
    static int getEditingMappingKeyCursorPosition(void);
    static void setEditingMappingKeyText(const QString &new_mappingkeytext);
    static QString getCurrentMapKeyListText(void);

    // Mapping sequence item operations (selected range)
    void selectedMappingKeyItemsMoveUp(void);
    void selectedMappingKeyItemsMoveDown(void);
    void selectedMappingKeyItemsMoveToTop(void);
    void selectedMappingKeyItemsMoveToBottom(void);
    void deleteMappingKeySelectedItems(void);

    // Mapping sequence highlight selection operations
    void highlightSelectUp(void);
    void highlightSelectDown(void);
    void highlightSelectExtendUp(void);
    void highlightSelectExtendDown(void);
    void highlightSelectFirst(void);
    void highlightSelectLast(void);
    void clearHighlightSelection(void);
    void highlightSelectLoadData(void);

    // Mapping sequence copy/paste operations
    int copySelectedMappingKeyToCopiedList(void);
    int insertMappingKeyFromCopiedList(int insertMode);
    int insertMappingKeyFromCopiedListAtAbsoluteRow(int insertRow);
    int insertBlankMappingKeyAtAbsoluteRow(int insertRow);
    int pasteMappingKeyFromCopiedList(int insertMode);

    // Mapping sequence undo/redo operations
    void undo(void);
    void redo(void);

public:
    static QStringList s_CopiedMappingSequenceList;
    static QStringList s_CopiedMappingCommentList;

signals:
    // Signal for drag and drop move operation
    void mappingSequenceTableDragDropMove_Signal(int top_row, int bottom_row, int dragged_to);
    void automationPreviewClosed();
    void automationPreviewSuperseded();

protected:
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    // Override keyPressEvent to handle keyboard shortcuts for the editor.
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void MapkeyComboBox_currentTextChangedSlot(const QString &text);
    void insertMappingKeyToTable(int insertMode);

    // Slot for handling mapping sequence table item double click
    void mappingSequenceTableItemDoubleClicked(QTableWidgetItem *item);

    // Slot for handling drag and drop move
    void mappingSequenceTableDragDropMove(int top_row, int bottom_row, int dragged_to);

    // Slot for handling mapping sequence table cell changed
    void mappingSequenceTableCellChanged(int row, int column);

    void mappingSequenceTableItemSelectionChanged();

    void on_insertMappingKeyButton_clicked();

    void on_confirmButton_clicked();

    void on_cancelButton_clicked();

    void on_deleteButton_clicked();

    void on_undoButton_clicked();

    void on_redoButton_clicked();

private:
    void initMappingSequenceEditTable(MappingSequenceEditTableWidget *mappingSequenceEditTable);
    void initKeyListComboBoxes(void);
    void updateMappingSequenceEditTableConnection(MappingSequenceEditTableWidget *mappingSequenceEditTable);

    void updateUndoRedoButtonsEnabled(void);

    int getInsertRowFromSelectionOrAppend(int insertMode) const;
public:
    void reselectionRangeAndScroll(int top_row, int bottom_row);
    void keepSelectionEmptyAndScrollToRow(int row);
private:
    bool validateOrAllowEmptyMappingKey(QString *trimmedMappingKey, QString *popupMessage) const;
    void emitValidationFailurePopup(const QString &popupMessage) const;

private:
    struct MappingSequenceHistorySnapshot {
        QStringList mappingSequenceList;
        QStringList mappingCommentList;
        int selectionTopRow = -1;
        int selectionBottomRow = -1;
        int currentRow = -1;
        int currentColumn = -1;
        int verticalScrollValue = 0;
    };

    void clearHistory(void);
    void ensureBaseSnapshotBeforeListChange(void);
    MappingSequenceHistorySnapshot captureHistorySnapshot(void) const;
    void restoreHistorySnapshot(const MappingSequenceHistorySnapshot &snapshot);
    void commitHistorySnapshotIfNeeded(void);

    void resizeMappingSequenceEditTableColumnWidth(void);
    const QStringList& getMappingCommentList(void) const { return m_MappingCommentList; }

    static QMappingSequenceEdit *m_instance;
    Ui::QMappingSequenceEdit *ui;
    friend class QKeyMapper;
    QPointer<QkmUiScale> m_uiScale;
    QStringList m_MappingSequenceList;
    QStringList m_MappingCommentList;
    int m_MappingSequenceEditType;
    QString m_DirectMacroName;          // Macro name for DIRECT context menu edit

    QVector<MappingSequenceHistorySnapshot> m_HistorySnapshots;
    int m_HistoryIndex;
    bool m_IsRestoringHistory;
    bool m_AutomationPreviewActive = false;
    bool m_AutomationPreviewNoTarget = false;
};

#endif // QMAPPINGSEQUENCEEDIT_H
