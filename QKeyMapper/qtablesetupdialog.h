#ifndef QTABLESETUPDIALOG_H
#define QTABLESETUPDIALOG_H

#include <QDialog>
#include <QFileDialog>
#include "colorpickerwidget.h"
#include "qfloatingwindowsetupdialog.h"

namespace Ui {
class QTableSetupDialog;
}

class QTableSetupDialog : public QDialog
{
    Q_OBJECT

public:
    explicit QTableSetupDialog(QWidget *parent = nullptr);
    ~QTableSetupDialog();

    static QTableSetupDialog *getInstance()
    {
        return m_instance;
    }

    void setUILanguage(int languageindex);
    void resetFontSize(void);
    void setTabIndex(int tabindex);
    int getTabIndex() const { return m_TabIndex; }
    void setSettingSelectIndex(int index);
    void initSelectImageFileDialog(void);
    void clearTrayIconPixelComboBox(void);
    void updateTrayIconPixelComboBox(
        const QIcon &icon,
        const QSize &targetSize = QSize(),
        const QList<QSize> *explicitAvailableSizes = Q_NULLPTR);
    QSize parseComboBoxTextToSize(const QString &text);
    void updateTrayIconPixelSizeWithCurrentText(void);
    void syncAppendCommonMappingTableCheckBoxState(void);

    int getSettingSelectIndex(void);
    bool isSelectImageFileDialogVisible(void);
    bool isFloatingWindowSetupDialogVisible(void);

protected:
#ifndef CLOSE_SETUPDIALOG_ONDATACHANGED
    bool event(QEvent *event) override;
#endif
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent *event) override;

public slots:
    void onTabFontColorChanged(QColor &color);
    void onTabBackgroundColorChanged(QColor &color);

private slots:
    void on_tabNameUpdateButton_clicked();

    void on_tabHotkeyUpdateButton_clicked();

    void on_exportTableButton_clicked();

    void on_importTableButton_clicked();

    void on_removeTableButton_clicked();

    void on_selectCustomImageButton_clicked();

    void on_customImageShowPositionComboBox_currentIndexChanged(int index);

    void on_customImagePaddingSpinBox_valueChanged(int value);

    void on_customImageShowAsTrayIconCheckBox_stateChanged(int state);

    void on_customImageTrayIconPixelComboBox_currentIndexChanged(int index);

    void on_customImageShowAsFloatingWindowCheckBox_stateChanged(int state);

    void on_floatingWindowSetupButton_clicked();

    void on_hideNotificationCheckBox_stateChanged(int state);

    void on_appendCommonMappingTableCheckBox_stateChanged(int state);

private:
    void restoreDefaultCustomImage();
    void showSelectCustomImageButtonContextMenu(const QPoint &pos);
    void applyCommonTabMode();

    static QTableSetupDialog *m_instance;
    Ui::QTableSetupDialog *ui;
    int m_TabIndex;
    int m_SettingSelectIndex;
    bool m_IsCommonTabMode;
    QFileDialog *m_SelectImageFileDialog = Q_NULLPTR;

public:
    QFloatingWindowSetupDialog *m_FloatingWindowSetupDialog = Q_NULLPTR;
};

#endif // QTABLESETUPDIALOG_H
