#ifndef QMACROLISTDIALOG_H
#define QMACROLISTDIALOG_H

#include <QDialog>
#include <QPointer>
#include <QTabWidget>
#include <QTableWidget>
#include <QWidgetAction>
#include <QScrollArea>
#include <QCheckBox>
#include <QVBoxLayout>

#include "qkeymapper_worker.h"

class QkmUiScale;
struct ValidationResult;

namespace Ui {
class QMacroListDialog;
}

// MacroListTabWidget: Custom tab widget to handle keyboard events
class MacroListTabWidget : public QTabWidget
{
    Q_OBJECT

public:
    explicit MacroListTabWidget(QWidget *parent = nullptr) : QTabWidget(parent) {}

protected:
    // Override keyPressEvent to handle Esc key press for closing dialog
    void keyPressEvent(QKeyEvent *event) override;
};

// MacroListDataTableWidget: Custom table widget with drag-drop support and category filtering
class MacroListDataTableWidget : public QTableWidget
{
    Q_OBJECT

public:
    explicit MacroListDataTableWidget(QWidget *parent = nullptr)
        : QTableWidget(parent), m_DraggedTopRow(-1), m_DraggedBottomRow(-1) {}

    // Category filtering methods
    // void setCategoryFilter(const QString &category);
    void setCategoryFilters(const QSet<QString> &categories);
    void clearCategoryFilter();
    void clearCategoryFilters();
    QStringList getAvailableCategories() const;

protected:
    // Override keyPressEvent to handle key press events for the table.
    void keyPressEvent(QKeyEvent *event) override;
    // Show context menu for macro table operations.
    void contextMenuEvent(QContextMenuEvent *event) override;
    // Drag and drop support for row reordering
    void startDrag(Qt::DropActions supportedActions) override;
    void dropEvent(QDropEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;

private:
    void updateRowVisibility();

private:
    int m_DraggedTopRow;                  // Top row index when dragging multi-selection
    int m_DraggedBottomRow;               // Bottom row index when dragging multi-selection
public:
    // Current category filters:
    // - Empty set means "All" (no filtering)
    // - Empty-string element (""), when present, represents the built-in "Blank" option
    QSet<QString> m_CategoryFilters;
};

// QMacroListDialog: Main dialog class for displaying and managing macro lists
class QMacroListDialog : public QDialog
{
    Q_OBJECT

public:
    explicit QMacroListDialog(QWidget *parent = nullptr);
    ~QMacroListDialog() override;

    static QMacroListDialog *getInstance()
    {
        return m_instance;
    }

    void setUILanguage(int languageindex);
    void refreshMacroListTabWidget(MacroListDataTableWidget *macroDataTable, const OrderedMap<QString, MappingMacroData>& mappingMacroDataList);
    void refreshAllMacroListTabWidget(void);
    void updateMappingKeyListComboBox(void);

    QPushButton* getMapListSelectKeyboardButton(void) const;
    QPushButton* getMapListSelectMouseButton(void) const;
    QPushButton* getMapListSelectGamepadButton(void) const;
    QPushButton* getMapListSelectFunctionButton(void) const;

public:
    enum class MacroMoveDirection {
        Up,
        Down,
        Top,
        Bottom
    };

    static QString normalizedMacroText(QString text);
    static ValidationResult validateMacroInput(const QString &name, QString &content);
    static ValidationResult validateMacroRename(const OrderedMap<QString, MappingMacroData> &list,
                                                const QString &oldName, QString &normalizedNewName);
    static QStringList reconcileMacroComments(const MappingMacroData &previous, const QString &content);
    static void removeMacros(OrderedMap<QString, MappingMacroData> &list, const QStringList &names);
    static bool moveContiguousMacroRange(OrderedMap<QString, MappingMacroData> &list,
                                         int topRow, int bottomRow, MacroMoveDirection direction,
                                         int *newTopRowOut = nullptr);
    static OrderedMap<QString, MappingMacroData> buildDuplicatedMacros(
        const OrderedMap<QString, MappingMacroData> &targetList,
        const OrderedMap<QString, MappingMacroData> &sourceEntries,
        const QString &copySuffix);
    static int insertMacrosAtRow(OrderedMap<QString, MappingMacroData> &targetList,
                                 const OrderedMap<QString, MappingMacroData> &entries,
                                 int insertRow);
    static QStringList macroImportConflicts(const OrderedMap<QString, MappingMacroData> &list,
                                            const OrderedMap<QString, MappingMacroData> &incoming);
    static QStringList appendImportedMacros(OrderedMap<QString, MappingMacroData> &list,
                                            const OrderedMap<QString, MappingMacroData> &incoming, bool overwrite);
    static QString getEditingMacroText(void);
    static int getEditingMacroCursorPosition(void);
    static void setEditingMacroText(const QString &new_macrotext);
    static void setPendingMacroComments(const QStringList &comments);
    static QString getCurrentMapKeyListText(void);

    bool isMacroDataTableFiltered(void);
    void updateMacroCategoryFilterComboBox(void);

    // Macro list item operations
    void selectedMacroItemsMoveUp(void);
    void selectedMacroItemsMoveDown(void);
    void selectedMacroItemsMoveToTop(void);
    void selectedMacroItemsMoveToBottom(void);
    void deleteMacroSelectedItems(void);

    // MacroList export and import methods
    void exportMacroListToFile(void);
    void importMacroListFromFile(void);
    bool importMacroListFromFilePath(const QString &importFilename, bool showPopups = true,
                                     int *importedCountOut = Q_NULLPTR, int *rejectedCountOut = Q_NULLPTR);

    // Macro list highlight selection operations
    void highlightSelectUp(void);
    void highlightSelectDown(void);
    void highlightSelectExtendUp(void);
    void highlightSelectExtendDown(void);
    void highlightSelectFirst(void);
    void highlightSelectLast(void);
    void clearHighlightSelection(void);
    void highlightSelectLoadData(void);

    // Macro list copy/paste operations
    int copySelectedMacroDataToCopiedList(void);
    int insertMacroDataFromCopiedList(int insertMode);
    int insertMacroDataFromCopiedListAtAbsoluteRow(int insertRow);

public:
    static OrderedMap<QString, MappingMacroData> s_CopiedMacroData;

signals:
    // Signal for drag and drop move operation
    void macroListTableDragDropMove_Signal(int top_row, int bottom_row, int dragged_to);

protected:
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    // Override resizeEvent to adjust table column widths when window is resized
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void on_addMacroButton_clicked();
    void on_clearButton_clicked();

    // Slot for handling macro table item double click
    void macroTableItemDoubleClicked(QTableWidgetItem *item);
    void macroListTabWidgetCurrentChanged(int index);

    // Slot for handling drag and drop move
    void macroListTableDragDropMove(int top_row, int bottom_row, int dragged_to);

    // Slot for handling macro table cell changed (category editing)
    void macroTableCellChanged(int row, int column);

    void macroTableItemSelectionChanged();

#ifdef DEBUG_LOGOUT_ON
    void macroTableCurrentCellChanged(int currentRow, int currentColumn, int previousRow, int previousColumn);
#endif

private slots:
    void addMacroToList(void);

    void on_macroContent_SequenceEditButton_clicked();

private:
    void addMacroToListInternal(bool allowInsertBySelection);
    void initMacroListTabWidget(void);
    void initMacroListTable(MacroListDataTableWidget *macroDataTable);
    void initKeyListComboBoxes(void);

    // Category filter toolbutton (QToolButton + QMenu + QWidgetAction) helpers
    void initMacroCategoryFilterToolButton(void);
    void rebuildMacroCategoryFilterMenu(void);
    void updateMacroCategoryFilterHeaderAppearance(void);
    void showMacroCategoryFilterPopup(const QPoint &globalAnchorPos, const QRect &anchorGlobalRect);
    void onMacroCategoryColumnHeaderClicked(int logicalIndex);
    void applyMacroCategoryFilterFromUI(void);
    void updateMacroAllCheckStateFromItems(void);
    void resizeMacroListTabWidgetColumnWidth(void);
    void resizeMacroListTableColumnWidth(MacroListDataTableWidget *macroDataTable);
    void updateMacroDataTableConnection(MacroListDataTableWidget *macroDataTable);
    void updateMacroListTableItem(MacroListDataTableWidget *macroDataTable, OrderedMap<QString, MappingMacroData> *macroDataList, int row, int column);

public:
    // Helper methods to get current macro table and data list
    MacroListDataTableWidget* getCurrentMacroDataTable(void);
    OrderedMap<QString, MappingMacroData>* getCurrentMacroDataList(void);

private:
    static QMacroListDialog *m_instance;
    Ui::QMacroListDialog *ui;
    friend class QKeyMapper;
    QPointer<QkmUiScale> m_uiScale;

    // Category filter menu UI (built in C++ only)
    QMenu *m_CategoryFilterMenu = Q_NULLPTR;
    QWidgetAction *m_CategoryFilterWidgetAction = Q_NULLPTR;
    QWidget *m_CategoryFilterPanel = Q_NULLPTR;
    QCheckBox *m_CategoryFilterAllCheckBox = Q_NULLPTR;
    QScrollArea *m_CategoryFilterScrollArea = Q_NULLPTR;
    QWidget *m_CategoryFilterListContainer = Q_NULLPTR;
    QVBoxLayout *m_CategoryFilterListLayout = Q_NULLPTR;
    QHash<QString, QCheckBox*> m_CategoryFilterCheckBoxes;
    QStringList m_CategoryFilterDisplayOrder;
    bool m_CategoryFilterGuard = false;
    QStringList m_PendingMacroComments;
    QStringList m_PendingMacroSegments;     // Segments at time of setPendingMacroComments
};

#endif // QMACROLISTDIALOG_H
