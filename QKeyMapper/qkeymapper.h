#ifndef QKEYMAPPER_H
#define QKEYMAPPER_H

#include <QMainWindow>
#include <QDebug>
#include <QMetaEnum>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QScreen>
#include <QStackedWidget>
#include <QWindow>
#include <QTimer>
#include <QTimerEvent>
#include <QThread>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QFileInfo>
#include <QListWidget>
#include <QFileIconProvider>
#include <QHash>
#include <QActionGroup>
#include <QWidgetAction>
#include <QScrollArea>
#include <QColor>
#include <QPointer>
#include <QJsonObject>
#include <QDeadlineTimer>
#include <atomic>
#include <memory>
#include <optional>
#include <functional>
#include "automation/qkm_safe_image_asset.h"
#include "automation/qkm_window_image.h"
#include "gamepad/qkm_gamepad_types.h"

class QkmUiScale;
class InputOwnerFence;
class QkmIbInputPopup;

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
#include <QtWin>
#endif
#include <QOperatingSystemVersion>
#include <QStyleFactory>
#include <QProxyStyle>
#include <QFontDatabase>
#include <QStyledItemDelegate>
#include <QMenu>
#include <QTableWidget>
#include <QToolButton>
#include <QPropertyAnimation>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCheckBox>
#include <QPaintEvent>
#include <QSpinBox>
#include <QKeyEvent>
#include <QDialogButtonBox>
// #include <QKeySequenceEdit>
#include <QStandardItemModel>
#include <QValidator>
#include <QDir>
#include <QProcess>
#include <QFileDialog>
#include <QDateTime>
#include <QTranslator>
#include <QLibraryInfo>
#include <QPainter>
#include <windows.h>
#ifndef max
#define max(a,b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef min
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif
#include <Gdiplus.h>
#include <process.h>
#include <tlhelp32.h>
#include <wtsapi32.h>
#include <Psapi.h>
#include <tchar.h>
#include <string.h>
#include <dwmapi.h>
// #include <objbase.h>
#include <Shlobj.h>
#include <powrprof.h>
#include <setupapi.h>
#include <interception.h>
#include <libusb.h>
#include <QSimpleUpdater.h>
//#include <QKeyEvent>
//#include <QProcess>
//#include <QTextCodec>

#include "qkeymapper_worker.h"
#include "qinputdevicelistwindow.h"
#include "qgyro2mouseoptiondialog.h"
#include "qitemsetupdialog.h"
#include "qtablesetupdialog.h"
#include "qtrayiconselectdialog.h"
#include "qnotificationsetupdialog.h"
#include "qgeneraladvanceddialog.h"
#include "qmappingadvanceddialog.h"
#include "qignorewindowinfolistdialog.h"
#include "qmacrolistdialog.h"
#include "qvbuttonpanel.h"
#include "qvbuttonpanelsetupdialog.h"
#include "qmappingsequenceedit.h"
#include "qpointpickerdialog.h"

namespace QkmAutomation { class ControlDialog; class DiagnosticEventLog; class MappingChangeStore; class TargetDisplayController; class WindowAccess; struct AutomationRequest;
struct ConfigurationSaveBinding; struct DiagnosticEventOwner; struct MappingChangeOwner; struct MappingChangePreview; struct MappingChangeRequest; }
namespace QkmDiagnostics { struct Result; }

namespace Ui {
class QKeyMapper;
}

// class QFrame;
// class QLabel;
class QSplitterHandle;
enum class OriginalKeyTriggerType {
    Normal = 0,
    LongPress,
    DoublePress,
};

struct MAP_PROCESSINFO
{
    HWND WindowHandle = NULL;
    QString FileName;
    QString PID;
    QString WindowTitle;
    QString ClassName;
    QString FilePath;
    QString CustomIconPath;
    QIcon   WindowIcon;
};

struct IgnoreWindowInfo
{
    QString ruleName;
    QString processName;
    QString windowTitle;
    QString className;
    QString description;

    QKeyMapperConstants::WindowInfoMatchType processNameMatchType = QKeyMapperConstants::WindowInfoMatchType::Contains;
    QKeyMapperConstants::WindowInfoMatchType windowTitleMatchType = QKeyMapperConstants::WindowInfoMatchType::Contains;
    QKeyMapperConstants::WindowInfoMatchType classNameMatchType   = QKeyMapperConstants::WindowInfoMatchType::Ignore;

    bool disabled = false;
};

struct MousePoint_Info
{
    QString ori_key;
    QString map_key;
    int x;
    int y;

    MousePoint_Info() : ori_key(), map_key(), x(-1), y(-1) {}

#ifdef DEBUG_LOGOUT_ON
    friend QDebug operator<<(QDebug debug, const MousePoint_Info& info)
    {
        QDebugStateSaver saver(debug);
        debug.nospace() << "\nMousePoint_Info[" << "Ori:"<< info.ori_key << ", Map:" << info.map_key << ", X:" << info.x << ", Y:" << info.y << "]";
        return debug;
    }
#endif
};

struct ValidationResult
{
    bool isValid;
    QString errorMessage;
};

struct PopupNotificationOptions {
    QString color = QKeyMapperConstants::NOTIFICATION_COLOR_NORMAL_DEFAULT_STR;             // Text color
    int displayDuration = QKeyMapperConstants::NOTIFICATION_DISPLAY_DURATION_DEFAULT;       // Display duration (ms)
    int position = QKeyMapperConstants::NOTIFICATION_POSITION_DEFAULT;                      // Display position (Default: NOTIFICATION_POSITION_TOP_RIGHT)
    QString fontFamily;                                                                     // Font family
    int size = QKeyMapperConstants::NOTIFICATION_FONT_SIZE_DEFAULT;                         // Font size
    QColor backgroundColor = QKeyMapperConstants::NOTIFICATION_BACKGROUND_COLOR_DEFAULT;    // Background color
    double windowOpacity = QKeyMapperConstants::NOTIFICATION_OPACITY_DEFAULT;               // Window opacity (0.0~1.0)
    int padding = QKeyMapperConstants::NOTIFICATION_PADDING_DEFAULT;                        // Padding
    int borderRadius = QKeyMapperConstants::NOTIFICATION_BORDER_RADIUS_DEFAULT;             // Border radius
    int fontWeight = QFont::Bold;                                                           // Font weight
    bool fontItalic = false;                                                                // Italic font
    int fadeInDuration = QKeyMapperConstants::NOTIFICATION_FADEIN_DURATION_DEFAULT;         // Fade-in animation duration (ms)
    int fadeOutDuration = QKeyMapperConstants::NOTIFICATION_FADEOUT_DURATION_DEFAULT;       // Fade-out animation duration (ms)
    int xOffset = QKeyMapperConstants::NOTIFICATION_X_OFFSET_DEFAULT;                       // X offset
    int yOffset = QKeyMapperConstants::NOTIFICATION_Y_OFFSET_DEFAULT;                       // Y offset

    QString iconPath;                                                                       // Optional icon path (PNG/ICO)
    QIcon preloadedIcon;                                                                    // Optional verified icon instance
    int iconPosition = QKeyMapperConstants::TAB_CUSTOMIMAGE_POSITION_DEFAULT;               // Icon position
    int iconPadding = 0;                                                                    // Padding between icon and text
};

struct FloatingWindowOptions {
    QPoint position = QKeyMapperConstants::FLOATINGWINDOW_POSITION_DEFAULT;                 // Window position
    int referencePoint = QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_DEFAULT;        // Window position reference point
    QSize size = QKeyMapperConstants::FLOATINGWINDOW_SIZE_DEFAULT;                          // Window size (square)
    QColor backgroundColor = QKeyMapperConstants::FLOATINGWINDOW_BACKGROUND_COLOR_DEFAULT;  // Background color
    double windowOpacity = QKeyMapperConstants::FLOATINGWINDOW_OPACITY_DEFAULT;             // Window opacity (0.1~1.0)
    bool mousePassThrough = QKeyMapperConstants::FLOATINGWINDOW_MOUSE_PASSTHROUGH_DEFAULT;  // Mouse pass-through
    int borderRadius = QKeyMapperConstants::FLOATINGWINDOW_RADIUS_DEFAULT;                  // Border radius
    QString iconPath;                                                                       // Icon file path (.ico/.png)
    QIcon preloadedIcon;                                                                    // Optional verified icon instance
    int iconPadding = 0;                                                                    // Padding between icon and window border
};

struct Gamepad_Info
{
    quint32 instance_id;
    QString name;
    ushort vendorid;
    ushort productid;
    QString serial;
    bool isvirtual;
    int gyro_enabled;
    QString info_string;
    QkmGamepadPowerLevel powerlevel;

    Gamepad_Info()
        : instance_id(QKeyMapperConstants::JOYSTICK_INVALID_INSTANCE_ID)
        , name()
        , vendorid(0)
        , productid(0)
        , serial()
        , isvirtual(false)
        , gyro_enabled(QKeyMapperConstants::GAMEPADINFO_GYRO_NONE)
        , info_string()
        , powerlevel(QkmGamepadPowerLevel::Unknown)
    {}

#ifdef DEBUG_LOGOUT_ON
    friend QDebug operator<<(QDebug debug, const Gamepad_Info& info)
    {
        QDebugStateSaver saver(debug);
        debug.nospace() << "\nGamepad_Info["
                        << "InstanceID:" << info.instance_id
                        << ", Name:" << info.name
                        << ", VendorID:" << info.vendorid
                        << ", ProductID:" << info.productid
                        << ", Serial:" << info.serial
                        << ", IsVirtual:" << (info.isvirtual ? "true" : "false")
                        << "]";
        return debug;
    }
#endif
};

class KeyMappingTabWidget : public QTabWidget
{
    Q_OBJECT

public:
    explicit KeyMappingTabWidget(QWidget *parent = Q_NULLPTR);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onTabMoved(int from, int to);

signals:
    void tabOrderChanged(int from, int to);
};

class KeyMappingTabBar : public QTabBar
{
public:
    explicit KeyMappingTabBar(QWidget *parent = Q_NULLPTR)
        : QTabBar(parent) {}

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    bool shouldRejectDragMove(const QPoint &pos) const;

private:
    int m_DraggedTabIndex = -1;
    bool m_DraggedTabAdjacentToCommon = false;
    QPoint m_DraggedTabPressPos = QPoint(-1, -1);
    QRect m_DraggedTabPressRect;
    QPoint m_LastAcceptedDragPos = QPoint(-1, -1);
    int m_LastAcceptedTargetIndex = -1;
};

class MappingStartToolButton : public QToolButton
{
    Q_OBJECT

public:
    explicit MappingStartToolButton(QWidget *parent = Q_NULLPTR)
        : QToolButton(parent) {}

    void setMenu(QMenu *menu);
    void setMenuButtonEnabled(bool enabled);
    bool isMenuButtonEnabled(void) const { return m_MenuButtonEnabled; }

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    QRect menuSubControlRect(void) const;
    QPoint manualPopupPos(const QSize &popupSize) const;
    void popupManualMenu(void);
    void clearMenuButtonDownState(void);

private:
    bool m_MenuButtonDown = false;
    bool m_MenuButtonEnabled = true;
    bool m_SwallowMenuButtonRelease = false;
    QMetaObject::Connection m_MenuAboutToHideConnection;
    QMetaObject::Connection m_MenuDestroyedConnection;
};

class FloatingButtonWidget : public QPushButton
{
    Q_OBJECT
    // Animation-only property; no binding or notification consumers.
    Q_PROPERTY(qreal hoverProgress READ hoverProgress WRITE setHoverProgress) // clazy:exclude=qproperty-without-notify

public:
    explicit FloatingButtonWidget(QWidget *parent = Q_NULLPTR);

    qreal hoverProgress() const { return m_HoverProgress; }
    void setHoverProgress(qreal progress);
    void setVisualState(const QColor &normalColor,
                        const QColor &pressedColor,
                        const QColor &lockedColor,
                        const QColor &textColor,
                        const QColor &borderColor,
                        int borderWidth,
                        int radius,
                        bool pressed,
                        bool locked,
                        bool mousePassThrough,
                        bool enableGradientFill,
                        bool enableHoverAnimation,
                        int hoverEffectStrength,
                        int hoverGlowStrength,
                        int hoverContrastMode,
                        int hoverAnimationDuration,
                        const QColor &hoverCustomColor);

protected:
    bool event(QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    void enterEvent(QEnterEvent *event) override;
#else
    void enterEvent(QEvent *event) override;
#endif
    void leaveEvent(QEvent *event) override;
    void hideEvent(QHideEvent *event) override;
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#else
    bool nativeEvent(const QByteArray &eventType, void *message, long *result) override;
#endif

private:
    void animateHoverTo(qreal targetProgress);
    void resetHoverState();
    void applyNoActivateWindowStyle();
    QColor currentBaseColor() const;
    qreal effectiveHoverProgress() const;
    QRectF contentRectF() const;

private:
    QColor m_NormalColor;
    QColor m_PressedColor;
    QColor m_LockedColor;
    QColor m_TextColor;
    QColor m_BorderColor;
    int m_BorderWidth = 0;
    int m_Radius = 0;
    bool m_PressedState = false;
    bool m_LockedState = false;
    bool m_MousePassThrough = false;
    bool m_EnableGradientFill = true;
    bool m_EnableHoverAnimation = true;
    int m_HoverEffectStrength = QKeyMapperConstants::FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_DEFAULT;
    int m_HoverGlowStrength = QKeyMapperConstants::FLOATINGBUTTON_HOVER_GLOW_STRENGTH_DEFAULT;
    int m_HoverContrastMode = QKeyMapperConstants::FLOATINGBUTTON_HOVER_CONTRASTMODE_DEFAULT;
    int m_HoverAnimationDuration = QKeyMapperConstants::FLOATINGBUTTON_HOVER_ANIMATION_DURATION_DEFAULT;
    QColor m_HoverCustomColor;
    qreal m_HoverProgress = 0.0;
    QPropertyAnimation *m_HoverAnimation = Q_NULLPTR;
};

class ProcessInfoTableWidget : public QTableWidget
{
    Q_OBJECT

public:
    explicit ProcessInfoTableWidget(QWidget *parent = Q_NULLPTR)
        : QTableWidget(parent) {}

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    bool copyCellContentToClipboard(const QTableWidgetItem *item);
};

class KeyMappingDataTableWidget : public QTableWidget
{
    Q_OBJECT

public:
    explicit KeyMappingDataTableWidget(QWidget *parent = Q_NULLPTR)
        : QTableWidget(parent), m_DraggedTopRow(-1), m_DraggedBottomRow(-1) {}

    bool hasActiveEditor() const { return state() == QAbstractItemView::EditingState; }

    // Category filtering methods
    void setCategoryFilters(const std::optional<QSet<QString>> &categories);
    void clearCategoryFilter();
    void clearCategoryFilters();
    void setFloatingColumnVisible(bool visible);
    bool isFloatingColumnVisible() const;
    void setCategoryColumnVisible(bool visible);
    bool isCategoryColumnVisible() const;
    void setHideDisabledFilter(bool enabled);
    bool isHideDisabledFilterEnabled() const;
    bool hasHiddenRows() const;
    void reapplyRowVisibility();

protected:
    // Override keyPressEvent to handle key press events for the table.
    void keyPressEvent(QKeyEvent *event) override;
    // Show context menu for mapping table operations.
    void contextMenuEvent(QContextMenuEvent *event) override;
    // Block selection from crossing the common mapping separator row.
    QItemSelectionModel::SelectionFlags selectionCommand(const QModelIndex &index, const QEvent *event) const override;
    // Block Shift+click mouse events from crossing the separator row (also prevents currentIndex change).
    void mousePressEvent(QMouseEvent *event) override;
    // Drag and drop support for row reordering
    void startDrag(Qt::DropActions supportedActions) override;
    void dropEvent(QDropEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;

private:
    void updateRowVisibility();

private:
    int m_DraggedTopRow;
    int m_DraggedBottomRow;
    bool m_FloatingColumnVisible = false;
    bool m_CategoryColumnVisible = false;  // Category column visibility
    bool m_HideDisabledFilterEnabled = false;
    bool m_HasHiddenRows = false;
    int m_CommonSeparatorDisplayRow = -1;
    bool m_CommonRowsCollapsed = false;
public:
    // Current category filters:
    // An unset filter shows all categories. An empty set shows none.
    // An empty string in the set matches blank categories.
    std::optional<QSet<QString>> m_CategoryFilters;

    int commonSeparatorDisplayRow() const { return m_CommonSeparatorDisplayRow; }
    void setCommonSeparatorDisplayRow(int row) { m_CommonSeparatorDisplayRow = row; }
    bool hasCommonSeparator() const { return m_CommonSeparatorDisplayRow >= 0; }
    bool isCommonRowsCollapsed() const { return m_CommonRowsCollapsed; }
    void setCommonRowsCollapsed(bool collapsed) { m_CommonRowsCollapsed = collapsed; }
};

struct KeyMappingTab_Info
{
    QString TabName;
    QString TabInternalName;
    QString TabHotkey;
    QColor TabFontColor;
    QColor TabBackgroundColor;
    bool IncludeCommonMappingTable = QKeyMapperConstants::MAPPINGTABLE_INCLUDE_COMMON_DEFAULT;
    bool CommonMappingCollapsed = QKeyMapperConstants::MAPPINGTABLE_COMMON_COLLAPSED_DEFAULT;
    bool IsCommonTab = false;
    Qt::CheckState TabHideNotification;
    QString TabCustomImage_Path;
    QIcon TabCustomImage_Icon;
    QList<QSize> TabCustomImage_AvailableSizes;
    int TabCustomImage_ShowPosition;
    int TabCustomImage_Padding;
    bool TabCustomImage_ShowAsTrayIcon;
    bool TabCustomImage_ShowAsFloatingWindow;
    QSize TabCustomImage_TrayIconPixel;
    QPoint FloatingWindow_Position;
    int FloatingWindow_ReferencePoint;
    QSize FloatingWindow_Size;
    QColor FloatingWindow_BackgroundColor;
    int FloatingWindow_Radius;
    double  FloatingWindow_Opacity;
    bool FloatingWindow_MousePassThrough;
    QString FloatingWindow_MousePassThroughSwitchKey;
    KeyMappingDataTableWidget *KeyMappingDataTable;
    QList<MAP_KEYDATA> *KeyMappingData;
};

struct TabFloatingWindowSettings
{
    QColor backgroundColor = QKeyMapperConstants::FLOATINGWINDOW_BACKGROUND_COLOR_DEFAULT;
    int size = QKeyMapperConstants::FLOATINGWINDOW_SIZE_DEFAULT.width();
    int radius = QKeyMapperConstants::FLOATINGWINDOW_RADIUS_DEFAULT;
    double opacity = QKeyMapperConstants::FLOATINGWINDOW_OPACITY_DEFAULT;
    int referencePoint = QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_DEFAULT;
    int positionX = QKeyMapperConstants::FLOATINGWINDOW_POSITION_DEFAULT.x();
    int positionY = QKeyMapperConstants::FLOATINGWINDOW_POSITION_DEFAULT.y();
    bool mousePassThrough = QKeyMapperConstants::FLOATINGWINDOW_MOUSE_PASSTHROUGH_DEFAULT;
    QString mousePassThroughSwitchKey = QString::fromLatin1(QKeyMapperConstants::FLOATINGWINDOW_MOUSE_PASSTHROUGH_SWITCHKEY_DEFAULT);
};

struct TabCustomImageSettings
{
    QString imagePath;
    int showPosition = QKeyMapperConstants::TAB_CUSTOMIMAGE_POSITION_DEFAULT;
    int padding = QKeyMapperConstants::TAB_CUSTOMIMAGE_PADDING_DEFAULT;
    bool showAsTrayIcon = QKeyMapperConstants::TAB_CUSTOMIMAGE_SHOW_AS_TRAYICON_DEFAULT;
    bool showAsFloatingWindow = QKeyMapperConstants::TAB_CUSTOMIMAGE_SHOW_AS_FLOATINGWINDOW_DEFAULT;
    QSize trayIconPixel;
};

struct MappingCrosshairSettings
{
    QColor centerColor = QKeyMapperConstants::CROSSHAIR_CENTERCOLOR_DEFAULT_QCOLOR;
    int centerSize = QKeyMapperConstants::CROSSHAIR_CENTERSIZE_DEFAULT;
    int centerOpacity = QKeyMapperConstants::CROSSHAIR_CENTEROPACITY_DEFAULT;
    QColor crosshairColor = QKeyMapperConstants::CROSSHAIR_CROSSHAIRCOLOR_DEFAULT_QCOLOR;
    int crosshairWidth = QKeyMapperConstants::CROSSHAIR_CROSSHAIRWIDTH_DEFAULT;
    int crosshairLength = QKeyMapperConstants::CROSSHAIR_CROSSHAIRLENGTH_DEFAULT;
    int crosshairOpacity = QKeyMapperConstants::CROSSHAIR_CROSSHAIROPACITY_DEFAULT;
    bool showCenter = true;
    bool showTop = true;
    bool showBottom = true;
    bool showLeft = true;
    bool showRight = true;
    int xOffset = QKeyMapperConstants::CROSSHAIR_X_OFFSET_DEFAULT;
    int yOffset = QKeyMapperConstants::CROSSHAIR_Y_OFFSET_DEFAULT;
};

struct MappingFloatingButtonSettings
{
    bool enable = QKeyMapperConstants::FLOATINGBUTTON_ENABLE_DEFAULT;
    QString label;
    bool showOnMappingStart = QKeyMapperConstants::FLOATINGBUTTON_SHOWONMAPPINGSTART_DEFAULT;
    bool showToolTip = QKeyMapperConstants::FLOATINGBUTTON_SHOWTOOLTIP_DEFAULT;
    bool syncPressedLockedState = QKeyMapperConstants::FLOATINGBUTTON_SYNCPRESSEDLOCKEDSTATE_DEFAULT;
    bool alwaysOnTop = QKeyMapperConstants::FLOATINGBUTTON_ALWAYSONTOP_DEFAULT;
    bool mousePassThrough = QKeyMapperConstants::FLOATINGBUTTON_MOUSE_PASSTHROUGH_DEFAULT;
    bool dragToMove = QKeyMapperConstants::FLOATINGBUTTON_DRAGTOMOVE_DEFAULT;
    int syncGroupId = QKeyMapperConstants::FLOATINGBUTTON_SYNCGROUPID_DEFAULT;
    QColor buttonColor = QKeyMapperConstants::FLOATINGBUTTON_BUTTON_COLOR_DEFAULT_QCOLOR;
    QColor pressedColor = QKeyMapperConstants::FLOATINGBUTTON_PRESSED_COLOR_DEFAULT_QCOLOR;
    QColor lockedColor = QKeyMapperConstants::FLOATINGBUTTON_LOCKED_COLOR_DEFAULT_QCOLOR;
    QColor textColor = QKeyMapperConstants::FLOATINGBUTTON_TEXT_COLOR_DEFAULT_QCOLOR;
    QColor borderColor = QKeyMapperConstants::FLOATINGBUTTON_BORDER_COLOR_DEFAULT_QCOLOR;
    int borderWidth = QKeyMapperConstants::FLOATINGBUTTON_BORDER_WIDTH_DEFAULT;
    int width = QKeyMapperConstants::FLOATINGBUTTON_WIDTH_DEFAULT;
    int height = QKeyMapperConstants::FLOATINGBUTTON_HEIGHT_DEFAULT;
    int fontSize = QKeyMapperConstants::FLOATINGBUTTON_FONT_SIZE_DEFAULT;
    int fontWeight = QKeyMapperConstants::FLOATINGBUTTON_FONT_WEIGHT_DEFAULT;
    QString fontFamily;
    int radius = QKeyMapperConstants::FLOATINGBUTTON_RADIUS_DEFAULT;
    double normalOpacity = QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT;
    double pressedOpacity = QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT;
    double lockedOpacity = QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT;
    bool enableGradientFill = QKeyMapperConstants::FLOATINGBUTTON_ENABLEGRADIENTFILL_DEFAULT;
    bool enableHoverAnimation = QKeyMapperConstants::FLOATINGBUTTON_ENABLEHOVERANIMATION_DEFAULT;
    int hoverEffectStrength = QKeyMapperConstants::FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_DEFAULT;
    int hoverGlowStrength = QKeyMapperConstants::FLOATINGBUTTON_HOVER_GLOW_STRENGTH_DEFAULT;
    int hoverContrastMode = QKeyMapperConstants::FLOATINGBUTTON_HOVER_CONTRASTMODE_DEFAULT;
    QColor hoverCustomColor = QKeyMapperConstants::FLOATINGBUTTON_HOVER_CUSTOM_COLOR_DEFAULT_QCOLOR;
    int hoverAnimationDuration = QKeyMapperConstants::FLOATINGBUTTON_HOVER_ANIMATION_DURATION_DEFAULT;
    int referencePoint = QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_DEFAULT;
    int xOffset = QKeyMapperConstants::FLOATINGBUTTON_X_OFFSET_DEFAULT;
    int yOffset = QKeyMapperConstants::FLOATINGBUTTON_Y_OFFSET_DEFAULT;
};

struct FloatingButtonSyncGroupOffsetChange
{
    int sourceTabIndex = -1;
    int sourceRow = -1;
    bool isCommon = false;
    QString originalKey;
    int beforeX = 0;
    int beforeY = 0;
    int afterX = 0;
    int afterY = 0;
};

struct GeneralUiPreferencesSettings
{
    int language = QKeyMapperConstants::LANGUAGE_CHINESE;
    int theme = QKeyMapperConstants::UI_PALETTE_SYSTEMDEFAULT;
    int notificationPosition = QKeyMapperConstants::NOTIFICATION_POSITION_DEFAULT;
    bool showProcessList = true;
    int updateSite = QKeyMapperConstants::UPDATE_SITE_GITHUB;
    bool startupMinimized = false;
    QString windowSwitchKey = QString::fromLatin1(QKeyMapperConstants::DISPLAYSWITCH_KEY_DEFAULT);

    bool operator==(const GeneralUiPreferencesSettings &other) const
    {
        return language == other.language
            && theme == other.theme
            && notificationPosition == other.notificationPosition
            && showProcessList == other.showProcessList
            && updateSite == other.updateSite
            && startupMinimized == other.startupMinimized
            && windowSwitchKey == other.windowSwitchKey;
    }

    bool operator!=(const GeneralUiPreferencesSettings &other) const
    {
        return !(*this == other);
    }
};

struct GeneralBehaviorSettings
{
    bool startupAutoMonitoring = false;
    bool closeToSystemTray = false;
    bool closeToSystemTrayDecided = false;
    int mappingStartActionMode = 0;

    bool operator==(const GeneralBehaviorSettings &other) const
    {
        return startupAutoMonitoring == other.startupAutoMonitoring
            && closeToSystemTray == other.closeToSystemTray
            && closeToSystemTrayDecided == other.closeToSystemTrayDecided
            && mappingStartActionMode == other.mappingStartActionMode;
    }

    bool operator!=(const GeneralBehaviorSettings &other) const
    {
        return !(*this == other);
    }
};

struct MappingHotkeysSettings
{
    QString mappingStartKey;
    QString mappingStopKey;

    bool operator==(const MappingHotkeysSettings &other) const
    {
        return mappingStartKey == other.mappingStartKey
            && mappingStopKey == other.mappingStopKey;
    }

    bool operator!=(const MappingHotkeysSettings &other) const
    {
        return !(*this == other);
    }
};

struct Gyro2MouseParamsSettings
{
    double xSpeed = QKeyMapperConstants::GYRO2MOUSE_SPEED_DEFAULT;
    double ySpeed = QKeyMapperConstants::GYRO2MOUSE_SPEED_DEFAULT;
    double minXSensitivity = QKeyMapperConstants::GYRO2MOUSE_MIN_GYRO_SENS_DEFAULT;
    double maxXSensitivity = QKeyMapperConstants::GYRO2MOUSE_MAX_GYRO_SENS_DEFAULT;
    double minYSensitivity = QKeyMapperConstants::GYRO2MOUSE_MIN_GYRO_SENS_DEFAULT;
    double maxYSensitivity = QKeyMapperConstants::GYRO2MOUSE_MAX_GYRO_SENS_DEFAULT;
    double minThreshold = QKeyMapperConstants::GYRO2MOUSE_MIN_GYRO_THRESHOLD_DEFAULT;
    double maxThreshold = QKeyMapperConstants::GYRO2MOUSE_MAX_GYRO_THRESHOLD_DEFAULT;
};

struct VJoyMouseSettings
{
    int xSensitivity = QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_DEFAULT;
    int ySensitivity = QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_DEFAULT;
    bool invertX = false;
    bool invertY = false;
    int recenterTimeoutMs = QKeyMapperConstants::MOUSE2VJOY_RECENTER_TIMEOUT_DEFAULT;
    bool lockCursor = false;
    bool directMode = false;
};

struct ForzaSettings
{
    double brakeThreshold = QKeyMapperConstants::GRIP_THRESHOLD_BRAKE_DEFAULT;
    double accelThreshold = QKeyMapperConstants::GRIP_THRESHOLD_ACCEL_DEFAULT;
    int dataPort = QKeyMapperConstants::DATA_PORT_DEFAULT;
};

struct SystemFilterKeySettings
{
    bool enableSystemFilterKey = QKeyMapperConstants::ENABLE_SYSTEM_FILTERKEY_CHECKED_DEFAULT;
    bool disableClickSoundOnEnable = QKeyMapperConstants::DISABLE_FILTERKEY_CLICKSOUND_ON_ENABLE_DEFAULT;
};

struct ActiveKeyMappingRowSourceInfo
{
    int SourceTabIndex = -1;
    int SourceRow = -1;
};

// Structure to store icon information with quality metrics
struct IconInfo {
    HICON hIcon;
    int size;
    int bitCount; // Color depth (bits per pixel)

    IconInfo(HICON icon, int sz, int bits) : hIcon(icon), size(sz), bitCount(bits) {}
};

// Structure to pass data to the enumeration callback
struct IconEnumData {
    QList<IconInfo> icons;  // icon handle, size, and bit count
    HMODULE hModule;
    bool onlyFirstGroup = false;     // Flag to indicate if we only want the first icon group
    bool firstGroupProcessed = false; // Flag to track if first group has been processed
    LPWSTR firstGroupName = nullptr; // Name of the first icon group
};

// Icon group structure: GRPICONDIR followed by GRPICONDIRENTRY array
// Use proper memory alignment for PE resource structures
#pragma pack(push, 2)
struct GRPICONDIR {
    WORD idReserved;
    WORD idType;
    WORD idCount;
};

struct GRPICONDIRENTRY {
    BYTE bWidth;
    BYTE bHeight;
    BYTE bColorCount;
    BYTE bReserved;
    WORD wPlanes;
    WORD wBitCount;
    DWORD dwBytesInRes;
    WORD nID;  // This is the icon resource ID
};
#pragma pack(pop)

class StyledDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    StyledDelegate(QWidget *parent = Q_NULLPTR) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const;
};

class KeyMappingTableStyleDelegate : public QStyledItemDelegate
{
public:
    explicit KeyMappingTableStyleDelegate(QWidget *parent = Q_NULLPTR) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};

enum KeyListCollectionType {
    KEYLIST_COLLECTION_ORIGINAL = 0,
    KEYLIST_COLLECTION_MAPPING
};

enum KeyListSharedDataType {
    KEYLIST_SHARED_FAVORITES = 0,
    KEYLIST_SHARED_RECENTS
};

class KeyListPopupListWidget : public QListWidget
{
    Q_OBJECT

public:
    explicit KeyListPopupListWidget(QWidget *parent = Q_NULLPTR)
        : QListWidget(parent) {}

signals:
    void leftClickedItem(QListWidgetItem *item);
    void middleClickedItem(QListWidgetItem *item, bool appendWithCtrlModifier);
    void contextMenuRequestedAt(const QPoint &pos);

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool viewportEvent(QEvent *event) override;
};

class KeyListComboBoxPopup;
class SettingSelectComboBoxPopup;

class KeyListPopupContextMenu : public QMenu
{
public:
    enum PendingShortcutAction {
        KEYLIST_MENU_SHORTCUT_NONE = 0,
        KEYLIST_MENU_SHORTCUT_COPY_CURRENT_ITEM,
        KEYLIST_MENU_SHORTCUT_OPEN_FAVORITES,
        KEYLIST_MENU_SHORTCUT_OPEN_RECENTS
    };

    explicit KeyListPopupContextMenu(KeyListComboBoxPopup *popup, QWidget *parent = Q_NULLPTR);

    PendingShortcutAction takePendingShortcutAction(void);
    bool takeTriggeredWithCtrlModifier(void);
    void setCopyShortcutEnabled(bool enabled);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    KeyListComboBoxPopup *m_Popup;
    PendingShortcutAction m_PendingShortcutAction;
    bool m_CopyShortcutEnabled;
    bool m_TriggeredWithCtrlModifier;
};

class SettingSelectComboBox : public QComboBox
{
public:
    explicit SettingSelectComboBox(QWidget *parent = Q_NULLPTR)
        : QComboBox(parent)
        , m_KeyMapper_ptr(parent)
    {}

protected:
    void showPopup(void) override;
    void hidePopup(void) override;

private:
    friend class SettingSelectComboBoxPopup;

    void ensureCustomPopup(void);
    void applyPopupSelection(const QString &groupName);
    QString actualGroupNameForIndex(int index) const;
    int findIndexByActualGroup(const QString &groupName) const;
    bool movePopupSelectionToUserIndex(const QString &groupName, int targetUserIndex);
    bool renamePopupSelection(const QString &groupName, QString *renamedGroupName = Q_NULLPTR);
    bool deletePopupSelection(const QString &groupName);

    QWidget *m_KeyMapper_ptr = Q_NULLPTR;
    SettingSelectComboBoxPopup *m_SettingSelectPopup = Q_NULLPTR;
};

// QLabel subclass that adds horizontal breathing room via sizeHint without
// overwriting QFrame's internal frame-width contentsMargins().
class StatusFrameLabel : public QLabel
{
public:
    explicit StatusFrameLabel(QWidget *parent = Q_NULLPTR, Qt::WindowFlags f = Qt::WindowFlags())
        : QLabel(parent, f)
    {}

    QSize sizeHint() const override
    {
        QSize sz = QLabel::sizeHint();
        sz.rwidth() += scaledHorizontalPadding() * 2;
        return sz;
    }

    QSize minimumSizeHint() const override
    {
        QSize sz = QLabel::minimumSizeHint();
        sz.rwidth() += scaledHorizontalPadding() * 2;
        return sz;
    }

private:
    int scaledHorizontalPadding() const
    {
        const qreal pt = font().pointSizeF();
        const qreal ratio = (pt > 0.0) ? (pt / 9.0) : 1.0;
        return qMax(2, qRound(6.0 * ratio));
    }
};

class SettingSelectComboBoxPopup : public QFrame
{
public:
    explicit SettingSelectComboBoxPopup(SettingSelectComboBox *comboBox);

    void showForComboBox(void);
    void refreshPopupContents(const QString &preferredActualGroup = QString(), bool ensureCurrentItemVisible = true);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void refreshMainList(const QString &preferredActualGroup = QString(), bool ensureCurrentItemVisible = true);
    void refreshMoveButtons(void);
    void updatePopupGeometry(void);
    int calculateListViewportHeight(const QListWidget *listWidget) const;
    QString highlightedActualGroupName(void) const;
    int highlightedUserGroupIndex(void) const;
    bool isMovableActualGroup(const QString &groupName) const;
    bool isDeletableActualGroup(const QString &groupName) const;
    QString preferredActualGroupAfterDelete(const QString &groupName) const;
    void moveHighlightedItemTo(int targetUserIndex);
    void renameHighlightedItem(const QString &groupName = QString());
    void showMainListMenu(const QPoint &pos);
    void onSearchTextChanged(const QString &text);
    void onMainListItemClicked(QListWidgetItem *item);
    void onMoveTopButtonClicked(void);
    void onMoveUpButtonClicked(void);
    void onMoveDownButtonClicked(void);
    void onMoveBottomButtonClicked(void);
    void onReorderButtonClicked(void);

    SettingSelectComboBox *m_ComboBox;
    QLineEdit *m_SearchLineEdit;
    QWidget *m_ButtonRowWidget;
    QToolButton *m_MoveTopToolButton;
    QToolButton *m_MoveUpToolButton;
    QToolButton *m_MoveDownToolButton;
    QToolButton *m_MoveBottomToolButton;
    QToolButton *m_ReorderToolButton;
    KeyListPopupListWidget *m_MainListWidget;
};

class KeyListComboBox : public QComboBox
{
    Q_OBJECT

public:
    explicit KeyListComboBox(QWidget *parent = Q_NULLPTR) : QComboBox(parent)
    {
        if (parent != Q_NULLPTR){
            m_KeyMapper_ptr = parent;
        }
    }

protected:
    void keyPressEvent(QKeyEvent *keyevent) override;
    void mousePressEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void showPopup(void) override;
    void hidePopup(void) override;

private:
    friend class KeyListComboBoxPopup;

    KeyListCollectionType getCollectionType() const;
    void ensureCustomPopup(void);
    void applyPopupSelection(const QString &itemText, bool updateRecentItems = true);
    void copyPopupKeyText(const QString &itemText) const;

    QWidget *m_KeyMapper_ptr;
    KeyListComboBoxPopup *m_KeyListPopup = Q_NULLPTR;
};

class KeyListComboBoxPopup : public QFrame
{
    Q_OBJECT

public:
    explicit KeyListComboBoxPopup(KeyListComboBox *comboBox);

    void showForComboBox(void);
    void refreshPopupContents(void);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    friend class KeyListPopupContextMenu;

    QkmUiScale *editorUiScale() const;
    void refreshToolButtons(void);
    void refreshMainList(void);
    void refreshCollectionList(void);
    bool isCurrentCollectionPage(KeyListSharedDataType dataType) const;
    void openCollectionPage(KeyListSharedDataType dataType);
    void closeCollectionPage(void);
    bool showListContextMenuAtGlobalPos(const QPoint &globalPos);
    void updatePopupGeometry(void);
    int calculateListViewportHeight(const QListWidget *listWidget) const;
    void copyItemTextToClipboard(const QString &itemText) const;
    bool copyCurrentPopupItemText(void) const;
    bool confirmClearCollection(KeyListSharedDataType dataType);
    bool isToolRowVisible(void) const;
    bool isValidActualText(const QString &itemText) const;
    QString currentCollectionTitle(void) const;
    QString currentCollectionEmptyText(void) const;

private slots:
    void onSearchTextChanged(const QString &text);
    void onMainListItemClicked(QListWidgetItem *item);
    void onMainListItemMiddleClicked(QListWidgetItem *item, bool appendWithCtrlModifier);
    void onCollectionListItemClicked(QListWidgetItem *item);
    void onCollectionListItemMiddleClicked(QListWidgetItem *item, bool appendWithCtrlModifier);
    void showFavoritesHeaderMenu(const QPoint &pos);
    void showRecentHeaderMenu(const QPoint &pos);
    void showMainListMenu(const QPoint &pos);
    void showCollectionListMenu(const QPoint &pos);
    void onSharedCollectionsChanged(void);

private:
    KeyListComboBox *m_ComboBox;
    QLineEdit *m_SearchLineEdit;
    QWidget *m_ToolRowWidget;
    QToolButton *m_FavoritesToolButton;
    QToolButton *m_RecentToolButton;
    QStackedWidget *m_ViewStackedWidget;
    KeyListPopupListWidget *m_MainListWidget;
    QWidget *m_CollectionPageWidget;
    QToolButton *m_BackToolButton;
    QLabel *m_CollectionTitleLabel;
    KeyListPopupListWidget *m_CollectionListWidget;
    KeyListSharedDataType m_CurrentCollectionType = KEYLIST_SHARED_FAVORITES;
    QStringList m_CurrentValidItemTexts;
};

class QPopupMessageLabel : public QLabel
{
    Q_OBJECT

public:
    explicit QPopupMessageLabel(QWidget *parent = Q_NULLPTR);

    void setPopupStyle(const QColor &textColor,
                       const QColor &bgColor,
                       const QColor &borderColor,
                       int borderRadius,
                       int hPadding,
                       int vPadding);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor m_textColor = Qt::white;
    QColor m_backgroundColor = QColor(28, 28, 30, 235);
    QColor m_borderColor = QColor(120, 120, 120, 140);
    int m_borderRadius = 4;
};

class QPopupNotification : public QWidget
{
    Q_OBJECT

public:
    explicit QPopupNotification(QWidget *parent = Q_NULLPTR);

public slots:
    void showPopupNotification(const QString &message, const PopupNotificationOptions &options);
    void hideNotification();

private:
    QFrame *m_BackgroundFrame;  // Background frame
    QLabel *m_IconLabel;        // Label for the icon
    QLabel *m_TextLabel;        // Label for the text message
    QHBoxLayout *m_Layout;      // Layout to hold icon and text
    QTimer m_Timer;
    QPropertyAnimation *m_StartAnimation;
    QPropertyAnimation *m_StopAnimation;
    PopupNotificationOptions m_CurrentPopupOptions;
};

class QFloatingIconWindow : public QWidget
{
    Q_OBJECT

public:
    explicit QFloatingIconWindow(QWidget *parent = Q_NULLPTR);
    ~QFloatingIconWindow();

public:
    void showFloatingWindow(const FloatingWindowOptions &options);
    void hideFloatingWindow();
    void updateWindowSettings(const FloatingWindowOptions &options);
    void setMousePassThroughEnabled(bool enabled);

    // Getters for current state
    QPoint getCurrentPosition() const { return m_CurrentOptions.position; }
    QSize getCurrentSize() const { return size(); }
    double getCurrentOpacity() const { return m_CurrentOpacity; }
    FloatingWindowOptions getCurrentOptions() const { return m_CurrentOptions; }

#ifdef DEBUG_LOGOUT_ON
    static QString getReferencePointName(int referencePoint);
#endif

public slots:
    void onWindowPositionChanged(const QPoint &newPosition);
    void onWindowSizeChanged(const QSize &newSize);
    void onWindowOpacityChanged(double newOpacity);
    // void onWindowMousePassThroughChanged(bool enabled);
    void onSwitchFloatingWindowMousePassThrough(void);

signals:
    void windowPositionChanged(const QPoint &newPosition);
    void windowSizeChanged(const QSize &newSize);
    void windowOpacityChanged(double newOpacity);
    // void windowMousePassThroughChanged(bool enabled);
    // void windowSettingsChanged(const FloatingWindowOptions &newOptions);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    void enterEvent(QEnterEvent *event) override;
#else
    void enterEvent(QEvent *event) override;
#endif
    void leaveEvent(QEvent *event) override;

private:
    void updateWindowStyle();
    void loadIconFromPath(const QString &iconPath);
    void updateIconDisplay();
    void updateCursorForPosition(const QPoint &pos);
    QRect getResizeHandleRect() const;
    bool isInResizeHandle(const QPoint &pos) const;
    void enableMousePassThrough(void);
    void disableMousePassThrough(void);

    // Reference point related helper functions
    bool isWindowReferencePoint(int referencePoint) const;
    QPoint calculateAbsolutePosition(const QPoint &relativePosition, int referencePoint) const;
    QPoint calculateRelativePosition(const QPoint &physicalPosition, int referencePoint) const;
    bool getWindowClientRect(HWND hwnd, QRect &clientRect) const;
    QPoint getScreenReferencePoint(int referencePoint) const;
    QPoint getWindowReferencePoint(int referencePoint, const QRect &clientRect) const;

    // Coordinate conversion helper functions
    QPoint qtToPhysicalCoordinates(const QPoint &qtPoint) const;
    QPoint physicalToQtCoordinates(const QPoint &physicalPoint) const;
    QPoint getPhysicalCursorPosition() const;

public:
    // static method
    static bool isValidReferencePoint(int referencePoint);

    // Public method to update floating window position based on current reference point
    void updatePositionForCurrentWindow();

private:
    QLabel *m_IconLabel;                        // Label to display the icon
    QIcon m_LoadedIcon;                         // Cached icon object
    FloatingWindowOptions m_CurrentOptions;     // Current window options
    double m_CurrentOpacity;                    // Current opacity value
    bool m_MousePassThrough;                    // Flag for mouse pass-through mode

    // Mouse interaction state
    bool m_Dragging;                            // Window dragging state
    bool m_Resizing;                            // Window resizing state
    QPoint m_DragStartPosition;                 // Start position for dragging
    QSize m_ResizeStartSize;                    // Start size for resizing
    QPoint m_ResizeStartMousePos;               // Mouse position when resize started

    // Reference point tracking (for window following)
    HWND m_LastMappingHWND;                     // Last window HWND used for positioning
    QRect m_LastWindowClientRect;               // Last window client rect for position tracking

    static constexpr int RESIZE_HANDLE_SIZE = 8;            // Size of resize handle area
    static constexpr double WHEEL_OPACITY_STEP = 0.02;      // Wheel up&down change opacity step
};

class SystrayMenu : public QMenu
{
    Q_OBJECT

public:
    explicit SystrayMenu(QWidget *parent = Q_NULLPTR) : QMenu(parent)
    , m_MenuItem_Pressed(QKeyMapperConstants::SYSTRAY_MENU_ITEM_PRESSED_NONE)
    {}

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int m_MenuItem_Pressed;
};

#ifdef USE_CUSTOMSTYLE
class CustomSpinBoxStyle : public QProxyStyle
{
public:
    using QProxyStyle::QProxyStyle;

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter, const QWidget *widget = nullptr) const override;
};
#endif

class CustomMessageBox : public QDialog {
    Q_OBJECT

public:
    enum IconType {
        Information,
        Warning,
        Critical,
        Question
    };

    CustomMessageBox(QWidget *parent = nullptr, QString message = QString(), QString checkbox_message = QString(), IconType iconType = Warning)
        : QDialog(parent) {
        // Child metrics must be authored before inheriting a scaled owner.
        setFont(QFont(QKeyMapperConstants::FONTNAME_ENGLISH, 9));
        setWindowTitle(QKeyMapperConstants::PROGRAM_NAME);

        QVBoxLayout *mainLayout = new QVBoxLayout(this);

        // Top Section: Icon and Message
        QHBoxLayout *topLayout = new QHBoxLayout();
        QLabel *iconLabel = new QLabel(this);
        QPixmap iconPixmap;
        switch (iconType) {
        case Information:
            iconPixmap = style()->standardPixmap(QStyle::SP_MessageBoxInformation);
            break;
        case Warning:
            iconPixmap = style()->standardPixmap(QStyle::SP_MessageBoxWarning);
            break;
        case Critical:
            iconPixmap = style()->standardPixmap(QStyle::SP_MessageBoxCritical);
            break;
        case Question:
            iconPixmap = style()->standardPixmap(QStyle::SP_MessageBoxQuestion);
            break;
        }
        iconLabel->setPixmap(iconPixmap.scaled(36, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        topLayout->addWidget(iconLabel);

        // Add a vertical layout for messageLabel and bottom elements
        QVBoxLayout *messageAndControlsLayout = new QVBoxLayout();

        QLabel *messageLabel = new QLabel(message, this);
        messageAndControlsLayout->addWidget(messageLabel);

        // Horizontal layout for CheckBox and OK button
        QHBoxLayout *controlsLayout = new QHBoxLayout();
        checkBox = new QCheckBox(checkbox_message, this);
        controlsLayout->addWidget(checkBox);
        controlsLayout->addStretch(); // Spacer between CheckBox and OK button
        QPushButton *okButton = new QPushButton(tr("OK"), this);
        controlsLayout->addWidget(okButton);

        messageAndControlsLayout->addLayout(controlsLayout);

        topLayout->addLayout(messageAndControlsLayout);
        mainLayout->addLayout(topLayout);

        // Connect the button
        connect(okButton, &QPushButton::clicked, this, &QDialog::accept);
    }

    bool isCheckBoxChecked() const {
        return checkBox->isChecked();
    }

private:
    QCheckBox *checkBox;
};

class ActionPopup : public QFrame {
    Q_OBJECT
public:
    // Constructor takes a list of button labels
    explicit ActionPopup(const QStringList &buttonLabels, QWidget *parent = nullptr)
        : QFrame(parent)
    {
        setWindowFlags(Qt::Popup);
        setFrameShape(QFrame::Box);
        setFrameShadow(QFrame::Raised);

        QVBoxLayout *layout = new QVBoxLayout(this);
        layout->setContentsMargins(8, 8, 8, 8);

        // Create buttons dynamically from the provided labels
        for (const QString &label : buttonLabels) {
            QPushButton *btn = new QPushButton(this);
            m_buttons.append(btn);
            layout->addWidget(btn);

            // Optional: connect each button's clicked signal to a common slot
            connect(btn, &QPushButton::clicked, this, [this, label]() {
                emit actionTriggered(label);
            });
        }
    }

    QList<QPushButton*> getButtonsList(void) {
        return m_buttons;
    }

    // Public method to update button text by index
    void setButtonText(int index, const QString &text) {
        if (index >= 0 && index < m_buttons.size()) {
            m_buttons[index]->setText(text);
        }
    }

    // Public method to update all button texts at once
    void setButtonTexts(const QStringList &texts) {
        int count = qMin(texts.size(), m_buttons.size());
        for (int i = 0; i < count; ++i) {
            m_buttons[i]->setText(texts[i]);
        }
    }

signals:
    void actionTriggered(const QString &actionName);

private:
    QList<QPushButton*> m_buttons;
};

class GroupSelectionWidget : public QWidget
{
    Q_OBJECT
public:
    explicit GroupSelectionWidget(QWidget *parent = nullptr);

    // Set the list of available groups
    void setGroups(const QStringList &groups, const QString &configfile = QString());

    // Get the list of currently selected groups
    QStringList selectedGroups() const;

    // Set which groups should be checked (e.g., restoring previous state)
    void setSelectedGroups(const QStringList &groups);

    // Get all groups (excluding the "Select All" pseudo item)
    QStringList allGroups() const;

    // Highlight duplicate group names with given color (e.g., during import)
    void highlightDuplicates(const QSet<QString> &duplicates, const QColor &color);

signals:
    // Emitted when the selection changes
    void selectionChanged(const QStringList &selected);

protected:
    // Handle key press events (Space key for batch checkbox toggle)
    void keyPressEvent(QKeyEvent *event) override;

private:
    friend class SettingTransferDialog;

    QTableWidget *m_listWidget;
    bool m_setupConnectionsDone { false }; // Ensure we only connect signals once
    const int m_authoredItemHeight;
    qreal m_presentationRatio = 1.0;
    quint64 m_presentationSequence = 0;

    void refreshPresentation(qreal ratio, int scrollValue);
    int presentationItemHeight() const;

    // Update "Select All" item state based on child items
    void updateSelectAllState();
};

class SettingTransferDialog : public QDialog {
    Q_OBJECT
public:
    enum Mode { ImportMode, ExportMode };

    explicit SettingTransferDialog(Mode mode, QWidget *parent = nullptr);

    QString selectedFilePath() const { return filePathEdit->text(); }
    QStringList selectedGroups() const { return groupWidget->selectedGroups(); }

    // Helper: read group names from an INI file
    static QStringList readGroupsFromIni(const QString &filePath);

private slots:
    void onBrowseFile();

    void onAccept();

    void onFilePathChanged(const QString &path);

private:
    friend class QKeyMapper;

    Mode m_mode;
    QLineEdit *filePathEdit;
    GroupSelectionWidget *groupWidget;
    QkmUiScale *m_uiScale = nullptr;

    void applyPresentation(qreal ratio);
};

#if 0
class KeySequenceEditOnlyOne : public QKeySequenceEdit
{
    Q_OBJECT

public:
    explicit KeySequenceEditOnlyOne(QWidget *parent = Q_NULLPTR) :
        QKeySequenceEdit(parent),
        m_DefaultKeySequence(),
        m_LastKeySequence()
    {
    }

    void setDefaultKeySequence(const QString &keysequencestr);
    QString defaultKeySequence();
    void setLastKeySequence(const QString &keysequencestr);
    QString lastKeySequence();

signals:
    void keySeqEditChanged_Signal(const QKeySequence &keysequence);

protected:
    virtual void keyPressEvent(QKeyEvent* pEvent);

private:
    QString m_DefaultKeySequence;
    QString m_LastKeySequence;
};
#endif

class QKeyMapper : public QMainWindow
{
    Q_OBJECT
#ifdef QKM_LIFECYCLE_TESTING
    friend class QkmMappingStopTestAccess;
    friend class QkmMappingAdditionTestAccess;
#endif

    friend class KeyListComboBox;
    friend class KeyListComboBoxPopup;
    friend class QkmMessageBox;

public:
    explicit QKeyMapper(QWidget *parent = Q_NULLPTR);
    ~QKeyMapper();
    bool showMcpControlDialog();
    void presentMcpPairingPrompt();
    void clearMcpPairingAlert();
    void recordExternalDiagnosticUnavailable(quint32 error);
    void recordExternalDiagnosticResult(const QkmDiagnostics::Result &result);

    static QKeyMapper *getInstance()
    {
        return m_instance;
    }

    static bool isInitialized()
    {
        return (m_instance != Q_NULLPTR) && (QKEYMAPPER_ATOMIC_LOAD_RELAXED(s_AtomicIsInitialized) != 0) && (!s_isDestructing);
    }

    #define QT_KEY_EXTENDED         (0x01000000U)
    #define QT_KEY_L_SHIFT          (0x00000001U)
    #define QT_KEY_L_CTRL           (0x00000002U)
    #define QT_KEY_L_ALT            (0x00000004U)
    #define QT_KEY_L_WIN            (0x00000008U)
    #define QT_KEY_R_SHIFT          (0x00000010U)
    #define QT_KEY_R_CTRL           (0x00000020U)
    #define QT_KEY_R_ALT            (0x00000040U)
    #define QT_KEY_R_WIN            (0x00000080U)

    // Colors for 50% opacity
    #define MOUSE_L_COLOR           RGB(255, 0, 0)      /* Red */
    #define MOUSE_R_COLOR           RGB(0, 255, 0)      /* Green */
    #define MOUSE_M_COLOR           RGB(255, 255, 0)    /* Yellow */
    #define MOUSE_X1_COLOR          RGB(0, 0, 255)      /* Blue */
    #define MOUSE_X2_COLOR          RGB(255, 0, 255)    /* Purple */
    #define MOUSE_MOVE_COLOR        RGB(0, 210, 211)    /* Jade Dust */
    // #define MOUSE_L_COLOR           RGB(232, 131, 124)
    // #define MOUSE_R_COLOR           RGB(90, 165, 250)
    // #define MOUSE_M_COLOR           RGB(124, 205, 76)
    // #define MOUSE_X1_COLOR          RGB(239, 199, 75)
    // #define MOUSE_X2_COLOR          RGB(153, 138, 249)

    enum KeyMapStatus
    {
        KEYMAP_IDLE = 0U,
        KEYMAP_CHECKING,
        KEYMAP_MAPPING_GLOBAL,
        KEYMAP_MAPPING_MATCHED,
        KEYMAP_STOPPING
    };
    Q_ENUM(KeyMapStatus)

    enum MappingStartMode
    {
        MAPPINGSTART_BUTTONCLICK = 0U,
        MAPPINGSTART_HOTKEY,
        MAPPINGSTART_LOADSETTING
    };
    Q_ENUM(MappingStartMode)

    enum MappingStartActionMode
    {
        MAPPINGSTART_ACTION_ONLY = 0U,
        MAPPINGSTART_ACTION_SAVEANDSTART
    };
    Q_ENUM(MappingStartActionMode)

public slots:
    // void WindowStateChangedProc(void);
    // void cycleCheckProcessProc(void);
    void matchForegroundWindow(void);
    void checkGlobalSettingSwitchTimeout(void);
    void cycleRefreshProcessInfoTableProc(void);
    void updateHWNDListProc(void);

public:
    void changeLanguage(const QString &langCode);
    void setKeyHook(HWND hWnd);
    void setKeyUnHook(void);
    void setKeyMappingRestart(void);
    void startWinEventHook(void);
    void stopWinEventHook(void);

    void setMapProcessInfo(const QString &filename, const QString &windowtitle, const QString &classname, const QString &pid, const QString &filepath, const QIcon &windowicon);

    QPushButton* getOriListSelectKeyboardButton(void) const;
    QPushButton* getOriListSelectMouseButton(void) const;
    QPushButton* getOriListSelectGamepadButton(void) const;
    QPushButton* getOriListSelectFunctionButton(void) const;
    QPushButton* getMapListSelectKeyboardButton(void) const;
    QPushButton* getMapListSelectMouseButton(void) const;
    QPushButton* getMapListSelectGamepadButton(void) const;
    QPushButton* getMapListSelectFunctionButton(void) const;

    int getCurrentUIPalette(void);
#ifdef USE_CUSTOMSTYLE
    CustomSpinBoxStyle* getCustomSpinBoxStyle(void) const;
#endif
#ifdef CLOSE_SETUPDIALOG_ONDATACHANGED
    void closeSetupDialog_OnDataChanged(void);
#endif

    static QString getExeFileDescription(void);
    static QString getExeProductVersion(void);
    static QString getPlatformString(void);
    static bool isWindowsFilterKeysEnabled(void);
    static bool isWindowsDarkMode(void);
    static bool isWindowInIgnoreList(QString &processname, QString &windowtitle, QString &classname);
    static bool isViGEmBusInstalled(void);
    static bool isFakerInputInstalled(void);
    void showIbInputSettings(QWidget *anchor, bool background = false);
    void refreshIbInputUi();
    static bool checkForSysDevice(const wchar_t* searchHardwareId);

    static void setDisplayScaleValue(double scale);
    static void setStartupGlobalScaleFactor(double scaleFactor);
    static double getStartupGlobalScaleFactor(void);
    static void getProcessInfoFromPID(DWORD processID, QString &processPathStr);
    static void getProcessInfoFromHWND(HWND hWnd, QString &processPathStr);
    static QString getProcessPathFromPID(DWORD dwProcessId);
    static HWND getHWND_byPID(DWORD dwProcessID);
    static BOOL CALLBACK enumIconGroupsProc(HMODULE hModule, LPCWSTR lpType, LPWSTR lpName, LONG_PTR lParam);
    static BOOL CALLBACK enumIconsProc(HMODULE hModule, LPCWSTR lpType, LPWSTR lpName, LONG_PTR lParam);
    static QIcon extractIconFromExecutable(const QString &filePath, int targetSize = QKeyMapperConstants::DEFAULT_ICON_WIDTH);
    static QIcon extractBestIconFromExecutable(const QString &filePath, int targetSize = QKeyMapperConstants::BEST_ICON_SIZE, int prefer = QKeyMapperConstants::PREFER_ICON_LARGE);
    // static QIcon extractAllBestIconsFromExecutable(const QString &filePath);
    static BOOL IsAltTabWindow(HWND hWnd);
    static BOOL CALLBACK EnumWindowsProc(HWND hWnd, LPARAM lParam);
    // static BOOL CALLBACK EnumChildWindowsProc(HWND hWnd, LPARAM lParam);
    static BOOL DosPathToNtPath(LPTSTR pszDosPath, LPTSTR pszNtPath);
    static BOOL CALLBACK EnumWindowsBgProc(HWND hWnd, LPARAM lParam);
    static void collectWindowsHWND(HWND hWnd);
    static void CALLBACK WinEventProc(HWINEVENTHOOK hWinEventHook, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime);
    static int findOriKeyInKeyMappingDataList(const QString &keyname, QList<MAP_KEYDATA> *keyMappingDataListToCheck = Q_NULLPTR);
    static int findOriKeyInKeyMappingDataList_RemoveMultiInput(const QString &keyname);
    // static int findOriKeyInCertainKeyMappingDataList(const QString &keyname, QList<MAP_KEYDATA> *keyMappingDataListToCheck);
    static int findOriKeyInKeyMappingDataList(const QString &keyname, bool& removemultiinput);
    static int findOriKeyInKeyMappingDataList_ForAddMappingData(const QString &keyname);
    static int findOriKeyInKeyMappingDataList_ForDoublePress(const QString &keyname);
    // static int findOriKeyInKeyMappingDataListGlobal(const QString &keyname);
    static int findMapKeyInKeyMappingDataList(const QString &keyname);
    static int findMapKeyStringInKeyMappingDataList(const QString &keystring);
    static ValidationResult validateOriginalKeyString(const QString &originalkeystr, int update_rowindex, const QString &mappingkeystr_matched = QString());
    static ValidationResult validateSingleOriginalKey(const QString &orikey, int update_rowindex);
    static ValidationResult validateSingleOriginalKeyWithoutTimeSuffix(const QString &orikey, int update_rowindex);
    static ValidationResult validateMappingKeyString(const QString &mappingkeystr, const QStringList &mappingkeyseqlist, int update_rowindex, const QString &originalkeystr_matched = QString(), int nesting_level = 0);
    static ValidationResult validateSingleMappingKey(const QString &mapkey, int nesting_level = 0);
    static ValidationResult validateUnlockOriginalKeyString(const QString &originalkeystr);
    static ValidationResult validateMappingKeyString(QString &mappingkeystr);
    static ValidationResult validateMacroContentString(QString &macroContent);
    static ValidationResult validateCompleteMappingRowKeys(
        const QString &originalKey,
        const QStringList &mappingKeys,
        const QStringList &mappingKeysKeyUp,
        int update_rowindex = QKeyMapperConstants::INITIAL_ROW_INDEX,
        bool allowEmptyKeyUp = true);

    enum class HiddenKeyUpAutoBackfillPolicy : quint8 {
        None = 0,
        Joy2vJoySameBase,
        Mouse2vJoySameBase,
        ExactPairedSpecialKey
    };
    static bool parseJoy2MouseOriginalKey(const QString &originalKey, QString *outBaseKey = Q_NULLPTR);
    static HiddenKeyUpAutoBackfillPolicy hiddenKeyUpAutoBackfillPolicyForRow(const QString &originalKey, int sendTiming);
    static bool shouldAutoBackfillHiddenKeyUp(
        const QString &originalKey,
        const QStringList &candidateMappingKeys,
        const QStringList &candidateKeyUpKeys,
        int sendTiming);
    static void applyKeyUpBackfillFromPressMapping(MAP_KEYDATA &candidateRow);
    static void syncMappingRowPureKeys(MAP_KEYDATA &row);
    static bool originalKeyTouchesSpecialVJoyChannel(const QString &originalKey);
    static bool mappingKeysTouchSpecialVJoyChannel(const QStringList &mappingKeys, int nesting_level = 0);
    static bool rowTouchesSpecialVJoyChannel(
        const QString &originalKey,
        const QStringList &mappingKeys,
        const QStringList &mappingKeysKeyUp);
    static bool isSpecialVJoyRowActivatable(const MAP_KEYDATA &row);
    static void normalizeSpecialVJoyIneligibleRowAttributes(MAP_KEYDATA &row);

    // Backwards-compatible aliases forwarding to unified 8-channel SpecialVJoy helpers.
    static bool originalKeyTouchesJoy2vJoyChannel(const QString &originalKey) {
        return originalKeyTouchesSpecialVJoyChannel(originalKey);
    }
    static bool mappingKeysTouchJoy2vJoyChannel(const QStringList &mappingKeys, int nesting_level = 0) {
        return mappingKeysTouchSpecialVJoyChannel(mappingKeys, nesting_level);
    }
    static bool rowTouchesJoy2vJoyChannel(
        const QString &originalKey,
        const QStringList &mappingKeys,
        const QStringList &mappingKeysKeyUp) {
        return rowTouchesSpecialVJoyChannel(originalKey, mappingKeys, mappingKeysKeyUp);
    }
    static bool isJoy2vJoyRowActivatable(const MAP_KEYDATA &row) {
        return isSpecialVJoyRowActivatable(row);
    }
    static bool isRowExclusiveGroupEligible(const MAP_KEYDATA &row);
    static void normalizeJoy2vJoyIneligibleRowAttributes(MAP_KEYDATA &row) {
        normalizeSpecialVJoyIneligibleRowAttributes(row);
    }
    static bool shouldRecomputeExclusiveGroupConflict(const MAP_KEYDATA &before, const MAP_KEYDATA &after);
    struct AutomationKeySyntaxAnalysis {
        bool containsDirectRun = false;
        bool containsTransitiveRun = false;
        bool unclassifiable = false;
        bool exceedsExpansionLimit = false;
        bool referencesConfigMacro = false;
        quint64 estimatedExpandedLength = 0;
        QString runReferenceChain;
        QStringList referencedMacros;
        QStringList unresolvedMacros;
        bool blocked() const { return containsDirectRun || containsTransitiveRun || unclassifiable || exceedsExpansionLimit; }
        bool blockedForUniversalScope() const { return blocked() || referencesConfigMacro; }
    };
    static bool isAutomationSendOnOriginalKey(const QString &originalKey);
    static bool isAutomationSendOnStopOriginalKey(const QString &originalKey);
    static AutomationKeySyntaxAnalysis analyzeAutomationMappingSequence(
        const QStringList &segments,
        const OrderedMap<QString, MappingMacroData> &configMacros,
        const OrderedMap<QString, MappingMacroData> &universalMacros);
    static bool isAutomationRowStartSafe(
        const MAP_KEYDATA &row,
        const OrderedMap<QString, MappingMacroData> &configMacros,
        const OrderedMap<QString, MappingMacroData> &universalMacros);
    static void computeBurstAndLockEligibility(const MAP_KEYDATA &keymapdata, bool &burstEnabled, bool &lockEnabled);
    static bool checkOriginalkeyStr(const QString &originalkeystr);
    static bool checkMappingkeyStr(QString &mappingkeystr);
    static void collectMappingTableTabHotkeys(void);
    static QString getOriginalKeyStringWithoutSuffix(const QString &originalkeystr);
    static QString getTrimmedMappingKeyString(const QString &mappingkeystr);
    static QStringList reconcileMappingKeyComments(const QStringList &oldSegs, const QStringList &oldComments, const QStringList &newSegs);
    static QString resolveConfiguredFontFamily(const QString &configuredFamily);
    struct FloatingButtonStyleCodeApplyResult {
        bool success = false;
        bool partial = false;
        int appliedFieldCount = 0;
        QString errorMessage;
        QStringList missingKeys;
        QStringList ignoredKeys;
    };

    struct MappingCodeApplyResult {
        bool success = false;
        bool partial = false;
        int appliedFieldCount = 0;
        bool disabledStatePreserved = true;
        bool rawMappingKeysExplicitlyEmptyOrBlank = false;
        bool rawKeyUpExplicitlyEmptyOrBlank = false;
        QString errorMessage;
        QStringList missingKeys;
        QStringList ignoredKeys;
    };

    static void copyStringToClipboard(const QString &string);
    static bool readClipboardText(QString &clipboardText);
    static bool backupFile(const QString &sourceFile, const QString &backupFile);
    static QString escapeSendTextForSaving(const QString &text);
    static QString unescapeSendTextForLoading(const QString &text);
    static QString encodeKeyMapDataColorToken(const QColor &color, const QColor &defaultColor = QColor());
    static QColor decodeKeyMapDataColorToken(const QString &colorToken, const QColor &defaultColor = QColor());
    static QString generateMappingCode(const MAP_KEYDATA &keymapdata);
    static MappingCodeApplyResult applyMappingCode(const QString &mappingCode, const MAP_KEYDATA &currentData, MAP_KEYDATA &keymapdata);
    static QString mappingCodeApplySuccessMessage(const MappingCodeApplyResult &result);
    MappingCodeApplyResult applyMappingCodeToSourceRow(int sourceTabIndex, int sourceRow, const QString &mappingCode);
    static QString generateFloatingButtonStyleCode(const MAP_KEYDATA &keymapdata);
    static FloatingButtonStyleCodeApplyResult applyFloatingButtonStyleCode(const QString &styleCode, MAP_KEYDATA &keymapdata);
    static QString floatingButtonStyleCodeApplySuccessMessage(const FloatingButtonStyleCodeApplyResult &result);
    static void switchBurstAndLockState(int rowindex,
                                        quint64 sessionEpoch = 0,
                                        QList<MAP_KEYDATA> *mappingDataList = Q_NULLPTR,
                                        const QString &expectedOriginalKey = QString());
    static void buildActiveKeyMappingDataList(void);
    static void restoreKeyMappingDataListPointer(void);

    // unused enum all process function >>>
    // static void EnumProcessFunction(void);
    // unused enum all process function <<<

    static void DrawMousePoints(HWND hwnd, HDC hdc, int showMode);
    static LRESULT CALLBACK MousePointsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void InitializeGDIPlus(void);
    void ShutdownGDIPlus(void);
    void initBlankIconForComboBox(void);
    HWND createTransparentWindow(void);
    void resizeTransparentWindow(HWND hwnd, int x, int y, int width, int height);
    void destroyTransparentWindow(HWND hwnd);
    static void clearTransparentWindow(HWND hwnd, HDC hdc);
    static void DrawCrosshair(HWND hwnd, HDC hdc, int showParam);
    static LRESULT CALLBACK CrosshairWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    HWND createCrosshairWindow(void);
    void resizeCrosshairWindow(HWND hwnd, int x, int y, int width, int height);
    void destroyCrosshairWindow(HWND hwnd);
    static void clearCrosshairWindow(HWND hwnd, HDC hdc);
    static QPoint getMousePointFromLabelString(QString &labelstr);
    QString getPointDisplayLabelText() const;
    void showPointPickerDialog(bool show);
    void ensurePointPickerDialog();

    static bool getStartupMinimizedStatus(void);
    // static bool getDisableWinKeyStatus(void);
    static int getLanguageIndex(void);
    static int getTableEditModeTriggerIndex(void);
    static int getTableInsertModeIndex(void);
    static int getCurrentSettingSelectIndex(void);
    static bool getKeyMappingDataTableItemBurstStatus(int rowindex);
    static bool getKeyMappingDataTableItemLockStatus(int rowindex);
    static QString getCurrentOriKeyText(void);
    static QString getCurrentMapKeyText(void);
    static QString getCurrentOriKeyRecordText(void);
    static int getCurrentOriKeyRecordCursorPosition(void);
    static int getOriginalKeyEditMode(void);
    static QString getSendTextString(void);
    static void setCurrentOriKeyRecordText(const QString &newcombinationkeytext);
    static int getMatchProcessNameIndex(void);
    static int getMatchWindowTitleIndex(void);
    static int getMatchClassNameIndex(void);
    // static int getBurstPressTime(void);
    // static int getBurstReleaseTime(void);
    static int getJoystick2MouseSpeedX(void);
    static int getJoystick2MouseSpeedY(void);
    static int getMouseMovePollingInterval(void);
    static int getGamepadLeftTriggerPressThreshold(void);
    static int getGamepadLeftTriggerLightPressThreshold(void);
    static int getGamepadLeftTriggerReleaseThreshold(void);
    static int getGamepadRightTriggerPressThreshold(void);
    static int getGamepadRightTriggerLightPressThreshold(void);
    static int getGamepadRightTriggerReleaseThreshold(void);
    static int getGamepadLeftStickPushThreshold(void);
    static int getGamepadLeftStickLightPushThreshold(void);
    static int getGamepadLeftStickReleaseThreshold(void);
    static int getGamepadRightStickPushThreshold(void);
    static int getGamepadRightStickLightPushThreshold(void);
    static int getGamepadRightStickReleaseThreshold(void);
    static double getGamepadTouchpadXSpeed(void);
    static double getGamepadTouchpadYSpeed(void);
    static bool getGamepadTouchpadInvertXStatus(void);
    static bool getGamepadTouchpadInvertYStatus(void);
    static double getGyro2MouseXSpeed(void);
    static double getGyro2MouseYSpeed(void);
    static double getGyro2MouseMinThreshold(void);
    static double getGyro2MouseMaxThreshold(void);
    static double getGyro2MouseMinXSensitivity(void);
    static double getGyro2MouseMinYSensitivity(void);
    static double getGyro2MouseMaxXSensitivity(void);
    static double getGyro2MouseMaxYSensitivity(void);
    static int getvJoyXSensitivity(void);
    static int getvJoyYSensitivity(void);
    static bool getvJoyInvertXStatus(void);
    static bool getvJoyInvertYStatus(void);
    static int getvJoyRecenterTimeout(void);
    static QString getVirtualGamepadType(void);
    static bool getvJoyLockCursorStatus(void);
    static bool getvJoyDirectModeStatus(void);
    static int getGlobalSettingAutoStart(void);
    static bool checkGlobalSettingAutoStart(void);
    static int getDataPortNumber(void);
    static double getBrakeThreshold(void);
    static double getAccelThreshold(void);
    struct SameTitleWindowSyncSnapshot
    {
        bool enabled = false;
        QList<HWND> hwndList;
    };
    static bool getSendToSameTitleWindowsStatus(void);
    static SameTitleWindowSyncSnapshot sameTitleWindowSyncSnapshot(void);
    static void setSameTitleWindowSyncSnapshot(bool enabled, const QList<HWND> &hwndList);
    void syncSendToSameTitleWindowsState(void);
    static bool getAcceptVirtualGamepadInputStatus(void);
    void syncGamepadRuntimeConfigToWorker(void);
    static bool getProcessIconAsTrayIconStatus(void);
    static QString getShowWindowPointKey(void);
    static QString getShowScreenPointKey(void);
    static bool getEnableSystemFilterKeyChecked(void);
    static bool getDisableFilterKeyClickSoundOnEnableChecked(void);
    static bool isCommonMappingFeatureEnabled(void);
    static QString getCommonMappingTableInternalName(void);
    static QString getCommonMappingTableDisplayText(void);
    static bool isReservedCommonTabDisplayName(const QString &tabName);
    static bool isCommonMappingTab(const KeyMappingTab_Info &tabInfo);
    static bool isCommonMappingTabIndex(int tabIndex);
    static int findCommonMappingTabIndex(void);
    void detachCommonMappingTab(void);
    void attachCommonMappingTab(void);
    void syncCommonMappingDataForSave(void);
    static int firstNormalMappingTabIndex(void);
    static int countNormalMappingTabs(void);
    enum class TabNameCheck { InvalidTab, Empty, Unchanged, Reserved, Duplicate, Accepted };
    static TabNameCheck checkMappingTabName(int tabIndex, const QString &name);
    static bool isTabTextDuplicate(const QString &tabName);
    static bool isTabTextDuplicateInStringList(const QString &tabName, const QStringList &tabNameList);
    static ValidationResult validateCombinationKey(QString &input);
    static ValidationResult normalizeAndValidateTabHotkey(QString &hotkey);
    static int tabIndexToSwitchByTabHotkey(const QString &hotkey_string, bool *isSame = nullptr);
    static int tabIndexToSwitchByTabName(const QString &tabName);
    static bool exportKeyMappingDataToFile(int tabindex, const QString &filename);
    struct MappingDataInsertSummary;
    static bool importKeyMappingDataFromFile(int tabindex, const QString &filename, MappingDataInsertSummary *insertSummary = Q_NULLPTR);
    static QString buildMappingDataInsertResultMessage(const QString &successMessage, const MappingDataInsertSummary &summary);
    static void updateMappingKeyValues(MAP_KEYDATA &data, const QString &mappingkeystr, bool keyUp);
    static void updateKeyMappingDataListMappingKeys(int rowindex, const QString &mappingkeystr);
    static void updateKeyMappingDataListKeyUpMappingKeys(int rowindex, const QString &mappingkeystr);
    static bool validateSendTimingByKeyMapData(const MAP_KEYDATA &keymapdata);
    static ValidationResult updateWithZipUpdater(const QString &update_filepath);
    static bool isSelectColorDialogVisible(void);
    static bool isWindowFullscreen(HWND hwnd);

    static QString resolveExistingTabCustomImagePath(const QString &storedPath);
    static QIcon loadTabCustomImageForDisplay(
        const QString &storedPath,
        QList<QSize> *availableSizesOut = Q_NULLPTR,
        QString *normalizedPathOut = Q_NULLPTR);
    static QIcon loadTabCustomImage(QString &imagepath, QList<QSize> *availableSizesOut = Q_NULLPTR);
    static QList<QSize> sortedTabCustomImageAvailableSizes(const QString &imagePath);
    static QList<QSize> sortedTabCustomImageAvailableSizesFromIcon(const QIcon &icon);
    static QSize deriveTabCustomImagePixelAfterImageChange(
        const QString &beforePath, const QSize &beforePixel,
        const QString &afterPath, const QList<QSize> &afterSizes);
    static QIcon setTabCustomImage(int tabindex, QString &imagepath);
    static void clearTabCustomImage(int tabindex);
    static QIcon loadSettingCustomIcon(QString &iconpath);

signals:
    void HotKeyDisplaySwitchActivated_Signal(const QString &hotkey_string);
    void mappingCleanupTimedOut_Signal(quint64 operation);
    void mappingCleanupCompleted_Signal(quint64 operation, bool timedOut);
    // void HotKeyMappingSwitchActivated_Signal(const QString &hotkey_string);
    void HotKeyMappingStart_Signal(const QString &hotkey_string);
    void HotKeyMappingStop_Signal(const QString &hotkey_string);
    void HotKeyMappingTableSwitchTab_Signal(const QString &hotkey_string);
    void MappingTableSwitchByTabName_Signal(const QString &tabName, bool remember_tabname = false);
    void checkOSVersionMatched_Signal(void);
#ifndef ENABLE_SYSTEMFILTERKEYS_DEFAULT
    void checkFilterKeysEnabled_Signal(void);
#endif
    void updateLockStatus_Signal(void);
    void updateMousePointLabelDisplay_Signal(const QPoint &point);
    void showMousePoints_Signal(int showpoints_trigger);
    void showCarOrdinal_Signal(qint32 car_ordinal);
    void showCrosshairStart_Signal(int rowindex, const QString &crosshair_keystr);
    void showCrosshairStop_Signal(int rowindex, const QString &crosshair_keystr);
    void showFloatingButtonStart_Signal(int rowindex, const QString &floatingbutton_keystr);
    void showFloatingButtonStop_Signal(int rowindex, const QString &floatingbutton_keystr);
    void switchMousePassThroughUnderCursor_Signal(void);
    void switchFloatingWindowMousePassThrough_Signal(void);
    void updateFakerInputStatus_Signal(void);
#ifdef VIGEM_CLIENT_SUPPORT
    void updateViGEmBusStatus_Signal(void);
    void updateVirtualGamepadListDisplay_Signal(void);
#endif
    void updateMultiInputStatus_Signal(void);
    void updateInputDeviceSelectComboBoxes_Signal(void);
    void updateGamepadSelectComboBox_Signal(quint32 instance_id);
    void showSetVolumeNotification_Signal(float volume, bool muted, int volume_type);
    void showBlockInputDeviceNotification_Signal(int devicetype, bool blocked, int deviceIndex = -1);
    void showGamepadTouchpadNotification_Signal(int playerindex, bool active);
    void showSwitchBurstAndLockNotification_Signal(int rowindex);
    void switchBurstAndLockStateApplied_Signal(int rowindex);
    void keyMappingTableDragDropMove_Signal(int top_row, int bottom_row, int dragged_to);
    void setupDialogClosed_Signal(void);
    void showPopupMessage_Signal(const QString &message, const QString &color, int displayDuration);
    void keyListSharedCollectionsChanged_Signal(void);
    void updateKeyComboBoxWithJoystickKey_Signal(const QString &joystick_keystring);
    void updateKeyLineEditWithRealKeyListChanged_Signal(const QString &keycodeString, int keyupdown);
    void systemThemeChanged_Signal(void);
    void systemFilterKeysSettingChanged_Signal(void);
    void keyMappingTableItemCheckStateChanged_Signal(int row, int col, bool checked);
    void openVButtonPanelSetup_Signal(void);   // Emitted from VButton panel context-menu → open setup dialog

protected:
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#else
    bool nativeEvent(const QByteArray &eventType, void *message, long *result) override;
#endif
    bool event(QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

public slots:
    void on_keymapButton_clicked();

    void MappingSwitch(QKeyMapper::MappingStartMode startmode);

    void checkOSVersionMatched(void);

    void settingBackupActionTriggered(const QString &actionName);

#ifndef ENABLE_SYSTEMFILTERKEYS_DEFAULT
    void checkFilterKeysEnabled(void);
#endif

    void updateLockStatusDisplay(void);

    void updateMousePointLabelDisplay(const QPoint &point);

    void showMousePoints(int showpoints_trigger);

    void showPopupMessage(const QString &message, const QString &color, int displayDuration = QKeyMapperConstants::POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
    void showPopupMessage(const QString &message, const QString &color, int displayDuration, const QRect &targetRect);

    void showCarOrdinal(qint32 car_ordinal);

    void showCrosshairStart(int rowindex, const QString &crosshair_keystr);

    void showCrosshairStop(int rowindex, const QString &crosshair_keystr);

    void showFloatingButtonStart(int rowindex, const QString &floatingbutton_keystr);

    void showFloatingButtonStop(int rowindex, const QString &floatingbutton_keystr);

    void onSwitchMousePassThroughUnderCursor(void);

    void onKeyMappingTabWidgetTabBarDoubleClicked(int index);

    void keyMappingTabWidgetCurrentChanged(int index);

    void onKeyMappingTabWidgetTabOrderChanged(int from, int to);

    void keyMappingTableDragDropMove(int top_row, int bottom_row, int dragged_to);

    void keyMappingTableItemDoubleClicked(QTableWidgetItem *item);

    // void keyMappingTableCellDoubleClicked(int row, int column);

    void setupDialogClosed(void);

    void onUpdateDownloadFinished(const QString &url, const QString &filepath);

#ifdef SINGLE_APPLICATION
    void otherInstancesStarted(void);
#endif

    // void updateShortcutsMap(void);
    // void freeShortcuts(void);
    // void HotKeyForMappingActivated(const QString &keyseqstr, const Qt::KeyboardModifiers &modifiers);
    // void HotKeyForMappingReleased(const QString &keyseqstr, const Qt::KeyboardModifiers &modifiers);

    // void HotKeyActivated(const QString &keyseqstr, const Qt::KeyboardModifiers &modifiers);
    // void HotKeyStartStopActivated(const QString &keyseqstr, const Qt::KeyboardModifiers &modifiers);

    void HotKeyDisplaySwitchActivated(const QString &hotkey_string);
    void HotKeyMappingSwitchActivated(const QString &hotkey_string);
    void HotKeyMappingStart(const QString &hotkey_string);
    void HotKeyMappingStop(const QString &hotkey_string);
    void HotKeyMappingTableSwitchTab(const QString &hotkey_string);
    void MappingTableSwitchByTabName(const QString &tabName, bool remember_tabname = false);
    void switchKeyMappingTabIndex(int index);
public:
    int normalMappingTabInsertIndex(void) const;

public slots:
    void syncTrackedTabIndexesAfterTabStructureChange(QWidget *currentWidget, QWidget *lastWidget);
    bool rebindCurrentKeyMappingTabAfterRecovery(bool refreshCurrentTable = true);
    bool syncKeyMappingTabWidgetPagesFromTabInfoList(QWidget *currentWidget = Q_NULLPTR, QWidget *lastWidget = Q_NULLPTR);
    bool recoverKeyMappingTabWidgetOrderAfterTabMoved(int from, int to);
    void finalizeCommonMappingTabAtIndex(int tabIndex, bool showNameConflictWarning = false);
    QString availableMappingTabName(const QString &requestedName) const;
    static QString availableMappingTabCopyName(const QString &sourceName);
    bool addTabToKeyMappingTabWidget(const QString& customTabName = QString(), bool activateNewTab = false);
    bool addCommonMappingTabToKeyMappingTabWidget(void);
    void ensureCommonMappingTabExists(void);
    void ensureCommonMappingTabIsLast(void);
    void updateCommonMappingTabVisibility(void);
    void refreshTabsForSourceTabChange(int sourceTabIndex, bool structuralReorder = false);
    bool copyCurrentTabToKeyMappingTabWidget(void);
    int removeTabFromKeyMappingTabWidget(int tabindex);
    void moveTabInKeyMappingTabWidget(int from, int to);
    int copySelectedKeyMappingDataToCopiedList(void);
    int insertKeyMappingDataFromCopiedList(int insertMode, QKeyMapper::MappingDataInsertSummary *insertSummary = Q_NULLPTR);
    int insertCopiedKeyMappingDataAtTargetRow(int targetTabIndex, int insertRow, QKeyMapper::MappingDataInsertSummary *insertSummary = Q_NULLPTR);
    int insertCopiedKeyMappingDataAtAbsoluteRow(int insertRow, QKeyMapper::MappingDataInsertSummary *insertSummary = Q_NULLPTR);
    void openCurrentMappingTableSetupDialog(void);
    void openCurrentMappingItemSetupDialog(void);
    void updateKeyComboBoxWithJoystickKey(const QString &joystick_keystring);
    void updateKeyLineEditWithRealKeyListChanged(const QString &keycodeString, int keyupdown);
    void systemThemeChanged(void);
    void systemFilterKeysSettingChanged(void);

private slots:
    void onHotKeyLineEditEditingFinished(void);

    // void onWindowSwitchKeySequenceChanged(const QKeySequence &keysequence);
    // void onWindowSwitchKeySequenceEditingFinished();
    // void onMappingSwitchKeySequenceChanged(const QKeySequence &keysequence);
    // void onMappingSwitchKeySequenceEditingFinished();
    // void onOriginalKeySequenceChanged(const QKeySequence &keysequence);
    // void onOriginalKeySequenceEditingFinished();

    void SystrayIconActivated(QSystemTrayIcon::ActivationReason reason);

    void onTrayIconMenuMappingSwitchAction(void);

    void onTrayIconMenuShowHideAction(void);

    void onTrayIconMenuQuitAction(void);

    void cellChanged_slot(int row, int col);

    void keyMappingTableItemSelectionChanged();

#ifdef DEBUG_LOGOUT_ON
    void currentCellChanged_slot(int currentRow, int currentColumn, int previousRow, int previousColumn);
#endif

    void OrikeyComboBox_currentTextChangedSlot(const QString &text);

    void MapkeyComboBox_currentTextChangedSlot(const QString &text);

    void on_savemaplistButton_clicked();

    void on_processinfoTable_doubleClicked(const QModelIndex &index);

    void on_addmapdataButton_clicked();

    void confirmProcessLineEdit(void);

    void confirmWindowTitleLineEdit(void);

    void confirmClassNameLineEdit(void);

public slots:
    void selectedItemsMoveUp();

    void selectedItemsMoveDown();

    void selectedItemsMoveToTop();

    void selectedItemsMoveToBottom();

    void highlightSelectUp();

    void highlightSelectDown();

    void highlightSelectExtendUp();

    void highlightSelectExtendDown();

    void highlightSelectFirst();

    void highlightSelectLast();

    void clearHighlightSelection();

    void highlightSelectOpenItemSetup();

    // void on_addTabButton_clicked();

    void deleteSelectedMappingData(void);
    // void on_deleteSelectedButton_clicked();

    void clearCurrentMappingTable(void);
    bool clearCurrentMappingTableData();
    // void on_clearallButton_clicked();

    // Button toggle state members (survive button deletion, used by menu actions)
    void setProcessListVisible(bool visible);
    void setHideDisabledRows(bool hide);
    void setShowNotes(bool show);
    void setFloatingColumnVisible(bool visible);
    void setCategoryColumnVisible(bool visible);
    void showCategoryFilterPopup(const QPoint &globalAnchorPos, const QRect &anchorGlobalRect);
    void onCategoryColumnHeaderClicked(int logicalIndex);
    void onCommonMappingSeparatorHeaderClicked(int logicalIndex);

    // Export/Import/Delete tab helpers (shared across dialog buttons, menu bar, context menu)
    void exportMappingTableByTabIndex(int tabIndex);
    void importMappingTableByTabIndex(int tabIndex);
    bool deleteMappingTableByTabIndex(int tabIndex);

public:
    bool isProcessListVisible() const { return m_ProcessListVisible; }
    bool isShowNotesEnabled() const    { return m_ShowNotes; }
    bool isHideDisabledEnabled() const { return m_HideDisabled; }
    bool isShowFloatingEnabled() const { return m_ShowFloating; }
    bool isShowCategoryEnabled() const { return m_ShowCategory; }
    bool isFloatingButtonDragCoordinateEnabled() const { return m_FloatingButton_ShowDragCoordinate; }
public slots:
    void setFloatingButtonDragCoordinateEnabled(bool enabled);

private slots:
    void onScaleComboBoxActivated(int index);
#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
    void on_settingselectComboBox_textActivated(const QString &text);
#else
    void on_settingselectComboBox_currentTextChanged(const QString &text);
#endif

    // void on_removeSettingButton_clicked();

    void on_autoStartupCheckBox_stateChanged(int state);

    void on_languageComboBox_currentIndexChanged(int index);

    void on_enableVirtualJoystickCheckBox_stateChanged(int state);

    void on_installViGEmBusButton_clicked();

    void on_installFakerInputButton_clicked();

    void on_vButtonPanelSetupButton_clicked();
    void onVButtonPanelSettingsAccepted();
    void applyVButtonPanelSettings(const VButtonPanelSettings &settings, bool syncDialog);
    void onShowVButtonPanelRequested(bool visible);
    void onSyncVButtonPanel(bool showPanel);
    void onShowFloatingButtonStartFromCurrentKeyMappingRow(int rowindex, const QString &floatingbutton_keystr);
    void onShowFloatingButtonStopFromCurrentKeyMappingRow(int rowindex, const QString &floatingbutton_keystr);
    void onSyncFloatingButtonsOnMappingStart();
    void onShowFloatingButtonByOriginalKey(const QString &originalKey, bool visible);
    void onShowAllFloatingButtons(bool visible);
    void onAutoHideAllFloatingButtonsOnMappingStop();
    void onSwitchBurstAndLockStateApplied(int rowindex);
    void onUpdateFloatingButtonPressedState(int rowindex, bool pressed);
    void onUpdateFloatingButtonLockState(int rowindex, bool locked);
    void onClearFloatingButtonLockStates();
    void onVButtonPanelSetupDialogClosed();
    void onFloatingButtonSettingsApplied();

    // void on_uninstallViGEmBusButton_clicked();

    void on_installInterceptionButton_clicked();

    void on_multiInputDeviceListButton_clicked();

    void on_multiInputEnableCheckBox_stateChanged(int state);

    void on_virtualGamepadNumberSpinBox_valueChanged(int number);

    void onLastAutoMatchedSettingTimerTimeout();

    void on_filterKeysCheckBox_stateChanged(int state);

    void keyMappingTabl_ItemSelectionChanged();

    // void on_startupMinimizedCheckBox_stateChanged(int state);

    void on_autoStartMappingCheckBox_stateChanged(int state);

    // void on_processListButton_toggled(bool checked);

    // void on_showNotesButton_toggled(bool checked);

    // void on_hideDisabledButton_toggled(bool checked);

    // void on_showFloatingButton_toggled(bool checked);

    void updateCategoryFilterHeaderAppearance(void);

    void on_checkUpdateButton_clicked();

    void on_Gyro2MouseAdvancedSettingButton_clicked();

    void on_selectTrayIconButton_clicked();

    void on_notificationAdvancedSettingButton_clicked();

    void onCustomNotificationSetupRequested();

    void onCustomNotificationEnabledChanged(bool enabled);

    void on_oriList_SelectKeyboardButton_toggled(bool checked);

    void on_oriList_SelectMouseButton_toggled(bool checked);

    void on_oriList_SelectGamepadButton_toggled(bool checked);

    void on_oriList_SelectFunctionButton_toggled(bool checked);

    void on_mapList_SelectKeyboardButton_toggled(bool checked);

    void on_mapList_SelectMouseButton_toggled(bool checked);

    void on_mapList_SelectGamepadButton_toggled(bool checked);

    void on_mapList_SelectFunctionButton_toggled(bool checked);

    void on_restoreProcessPathButton_clicked();

    // void on_processinfoTable_clicked(const QModelIndex &index);

    void on_keyboardSelectComboBox_currentIndexChanged(int index);

    void on_mouseSelectComboBox_currentIndexChanged(int index);

    void on_gamepadSelectComboBox_currentIndexChanged(int index);

    void on_originalKeyEditModeButton_clicked();

    void on_originalKeyRecordCopyButton_clicked();

    void on_originalKeyRecordLineEdit_textChanged(const QString &text);

    void on_themeComboBox_currentIndexChanged(int index);

    void on_sendTextPlainTextEdit_textChanged();

    void on_generalAdvancedButton_clicked();

    void on_mappingAdvancedSettingButton_clicked();

    void on_backupSettingButton_clicked();

    void on_ignoreRulesListButton_clicked();

    void on_selectSettingCustomIconButton_clicked();

    void on_mappingMacroListButton_clicked();

private:
    void restoreDefaultSettingCustomIcon();
    void showSelectSettingCustomIconButtonContextMenu(const QPoint &pos);

    // Helper methods for saving/restoring category filter state
    // Helper methods for last auto matched setting management
    static QString normalizeMappingKeyCopyText(const QString &mappingKeyText);
    void recordLastAutoMatchedSetting(const QString &settingName);
    void startLastAutoMatchedSettingTimer();
    void clearLastAutoMatchedSetting();
    bool switchBackToLastMatchedSetting(const QString &settingToRestore);
    bool removeSettingByIndex(int targetSettingIndex);
    std::optional<QSet<QString>> getCurrentCategoryFilters() const;
    bool isCategoryFilterVisible() const;
    void restoreCategoryFilterState(const std::optional<QSet<QString>> &filters, bool showState);
    QPoint floatingButtonReferenceBasePoint(const MAP_KEYDATA &keymapdata) const;
    int findCurrentTabEnabledRowIndexByOriginalKey(const QString &originalKey) const;
    int findCurrentTabRowIndexFromActiveKeyMappingRow(int rowindex) const;
    int findCurrentDisplayRowFromFloatingButtonSource(const ActiveKeyMappingRowSourceInfo &sourceInfo) const;
    int findFloatingButtonRowIndexByOriginalKey(const QString &originalKey) const;
    int findFloatingButtonRowIndexFromCurrentKeyMappingRow(int rowindex) const;
    int findHoveredFloatingButtonRow(const QPoint &globalPos) const;
    quint64 buildFloatingButtonSourceKey(int tabindex, int rowindex) const;
    quint64 buildFloatingButtonSourceKey(const ActiveKeyMappingRowSourceInfo &sourceInfo) const;
    bool resolveFloatingButtonSourceInfoFromDisplayRow(int rowindex,
                                                      ActiveKeyMappingRowSourceInfo *sourceInfo,
                                                      QList<MAP_KEYDATA> **sourceDataList = Q_NULLPTR) const;
    bool resolveFloatingButtonSourceInfoFromSourceKey(quint64 sourceKey,
                                                     ActiveKeyMappingRowSourceInfo *sourceInfo,
                                                     QList<MAP_KEYDATA> **sourceDataList = Q_NULLPTR) const;
    bool setFloatingButtonVisibility(int rowindex, bool visible);
    bool setFloatingButtonVisibilityForSource(const ActiveKeyMappingRowSourceInfo &sourceInfo,
                                              int displayRowindex,
                                              bool visible);
    bool setFloatingButtonMousePassThrough(int rowindex, bool enabled);
    bool setFloatingButtonMousePassThroughForSource(const ActiveKeyMappingRowSourceInfo &sourceInfo,
                                                    int displayRowindex,
                                                    bool enabled);
    bool isFloatingButtonLocalPressed(quint64 sourceKey) const;
    void setFloatingButtonLocalPressed(quint64 sourceKey, bool pressed);
    void resolveFloatingButtonVisualState(quint64 sourceKey, const MAP_KEYDATA &keymapdata,
                                          bool runtimePressed, bool runtimeLocked,
                                          bool forcePressed,
                                          bool &pressed, bool &locked) const;
    void refreshFloatingButtonWidget(QPushButton *button,
                                     quint64 sourceKey,
                                     int displayRowindex,
                                     const MAP_KEYDATA &keymapdata,
                                     bool pressed,
                                     bool locked);
    void syncFloatingButtonAfterBurstAndLockState(int rowindex);
    void showFloatingButtonStartForSource(const ActiveKeyMappingRowSourceInfo &sourceInfo,
                                          int displayRowindex,
                                          const QString &floatingbutton_keystr);
    void showFloatingButtonStopForSource(const ActiveKeyMappingRowSourceInfo &sourceInfo,
                                         int displayRowindex,
                                         const QString &floatingbutton_keystr);
    void updateFloatingButtonsPositionIfWindowRef();
    void resetFloatingButtonWindowTrackingState();
    void syncRuntimeKeyMappingStateToCurrentTab(int rowindex, const MAP_KEYDATA &runtimeData);
    void syncRuntimeKeyMappingStateFromActiveKeyMappingRow(int rowindex);
    void syncRuntimeKeyMappingStatesToCurrentTab(void);
    void syncFloatingButtonRuntimeDataToCurrentTab(int rowindex, const MAP_KEYDATA &runtimeData);
    void syncFloatingButtonRuntimeDataToSourceRow(const ActiveKeyMappingRowSourceInfo &sourceInfo,
                                                  const MAP_KEYDATA &runtimeData);

    // CategoryFilterStateGuard helper class for RAII-style filter state management
    class CategoryFilterStateGuard {
    public:
        CategoryFilterStateGuard(QKeyMapper* parent);
        ~CategoryFilterStateGuard();
    private:
        QKeyMapper* m_parent;
        std::optional<QSet<QString>> m_savedFilters;
        bool m_savedShowState;
    };

    // void initHotKeySequence(void);
    void initProcessInfoTable(void);
    void initSysTrayIcon(void);
    void initPopupMessage(void);
    void initPushLevelSlider(void);
    void initWindowInfoMatchComboBoxes(void);
    void initSettingBackupActionPopup(void);
    void initSelectSettingCustomIconFileDialog(void);
    void updateSysTrayIconMenuText(void);
    void refreshProcessInfoTable(bool resize = true);
    void resizeProcessInfoTableColumnWidth(void);
    void setProcessInfoTable(QList<MAP_PROCESSINFO> &processinfolist);
    void updateProcessInfoDisplay(void);
    void showQKeyMapperWindowToTop(void);
    void switchShowHide(bool hotkey_switch = false);
    void forceHide(void);
    void hideProcessList(void);
    void showProcessList(void);
    void setKeyMappingTabWidgetWideMode(void);
    void setKeyMappingTabWidgetNarrowMode(void);
    void applyResizeLayout(int dw, int dh);
    QJsonObject collectAutomationMainWindowGeometry(void) const;
    QList<int> defaultMainTableSplitterSizes(void) const;
    void applyMainWindowBaseSize(const QSize &baseSize);
    void resetMainTableSplitterToDefault(void);
    void updateSplitterHandleToolTip(void);
    void updateMinimumWindowSize(void);
    void scaleMainWindowWidgetMetrics(double r);
    bool isCloseToSystemtray();

public:
    void updateSystemTrayDisplay(void);
    void showInformationPopup(const QString &message, const QRect &targetRect = QRect(), int displayDuration = QKeyMapperConstants::POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
    void showWarningPopup(const QString &message, const QRect &targetRect = QRect(), int displayDuration = QKeyMapperConstants::POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
    void showFailurePopup(const QString &message, const QRect &targetRect = QRect(), int displayDuration = QKeyMapperConstants::POPUP_MESSAGE_DISPLAY_TIME_DEFAULT);
    void showNotificationPopup(const QString &message, const PopupNotificationOptions &options);
    void showNotificationPopup(const QString &message);
    void showFloatingIconWindow(const FloatingWindowOptions &options);
    void hideFloatingIconWindow();
    void updateFloatingIconWindow(const FloatingWindowOptions &options);
    FloatingWindowOptions getCurrentFloatingWindowOptions() const;
    void showFloatingIconWindowFromSettings(void);
    void initSelectColorDialog(void);
    void setParentForSelectColorDialog(QWidget *parent);
    bool showMessageBoxWithCheckbox(QWidget *parent, QString message, QString checkbox_message, CustomMessageBox::IconType icontype);
    bool isMappingDataTableFiltered(void);
    void updateCategoryFilterComboBox(void);
    void updateFloatingColumnByShowFloatingState(void);
    void updateCategoryFilterByShowCategoryState(void);
    bool isParamTextPlainTextEditHasFocus(void);
    void appendParamTextPlainTextEditText(const QString &text);
    QString makeMappingKeyToolTip(const MAP_KEYDATA &keymapdata);
    const KeyListComboBox *getOriKeyComboBox() const;
    const KeyListComboBox *getMapKeyComboBox() const;

private:
    void initKeyMappingTabWidget(void);
    void clearKeyMappingTabWidget(void);
    void exitDeleteKeyMappingTabWidget(void);
    void disconnectKeyMappingDataTableConnection(void);
    void updateKeyMappingDataTableConnection(void);
public:
    void resizeKeyMappingDataTableColumnWidth(KeyMappingDataTableWidget *mappingDataTable);
    void resizeAllKeyMappingTabWidgetColumnWidth(void);
private:
    void clearLockStatusDisplay(void);
    void initQSimpleUpdater(void);
    void initKeysCategoryMap(void);
    void initAddKeyComboBoxes(void);
    void initInputDeviceSelectComboBoxes(void);
    void initMappingStartActionMenu(void);
    void initScaleMenu(void);
    void syncScaleMenu(void);
    void initCategoryFilterControls(void);
    void initSystemFilterKeyPopupControls(void);
    void initKeyboardSelectComboBox(void);
    void initMouseSelectComboBox(void);
    void showSystemFilterKeyPopup(void);
    void handleEnableSystemFilterKeyPopupCheckStateChanged(Qt::CheckState state);
    void setEnableSystemFilterKeyCheckedInternal(bool checked);
    void setDisableFilterKeyClickSoundCheckedInternal(bool checked);
    static bool readWindowsFilterKeys(FILTERKEYS &filterKeys);
    static bool filterKeysStateEqual(const FILTERKEYS &left, const FILTERKEYS &right);
    bool setWindowsFilterKeysEnabled(bool enable, bool clickSoundEnabled);
    void beginSystemFilterKeysSession(void);
    void applySystemFilterKeysForCurrentSetting(void);
    void restoreSystemFilterKeysBaseline(void);
    void clearSystemFilterKeysSession(void);

    // Category filter toolbutton (QToolButton + QMenu + QWidgetAction) helpers
    void rebuildCategoryFilterMenuForCurrentTab(void);
    void applyCategoryFilterFromMenuStateForCurrentTab(void);
    void updateCategoryFilterAllCheckStateFromItems(void);
    void initWindowSwitchKeyLineEdit(void);
    void initMappingSwitchKeyLineEdit(void);
    void initGyro2MouseSpinBoxes(void);
    // void updateWindowSwitchKeySeq(const QKeySequence &keysequence);
    // void updateMappingSwitchKeySeq(const QKeySequence &keysequence);
    void updateWindowSwitchKeyString(const QString &keystring);
    void updateMappingStartKeyString(const QString &keystring);
    void updateMappingStopKeyString(const QString &keystring);
    QString getMappingStartSaveText(void) const;
    bool isCtrlKeyPressed(void) const;
    bool isMainWindowCtrlOverrideContextActive(void) const;
    bool isMainWindowCtrlOverrideActive(void) const;
    bool shouldUseAddNewMappingOverride(bool preferPhysicalCtrlState = false) const;
    void updateAddMapDataButtonText(void);
    // void updateAddTabButtonText(void);
    void updateMainWindowCtrlOverrideState(bool ctrlPressed);
    void refreshMainWindowCtrlOverrideState(void);
    void hideMappingStartActionMenuPopup(void);
    bool shouldUseMappingStartSaveAndStartOverride(bool preferPhysicalCtrlState = false) const;
    MappingStartActionMode effectiveMappingStartActionMode(bool preferPhysicalCtrlState = false) const;
    MappingStartActionMode executionMappingStartActionMode(bool preferPhysicalCtrlState) const;
    void updateMappingStartActionTexts(void);
    void updateMappingStartButtonText(void);
    void setMappingStartActionMode(MappingStartActionMode actionMode, bool persist = true);
    bool handleManualMappingSwitchRequest(QKeyMapper::MappingStartMode startmode, bool preferPhysicalCtrlState = false);
    // void initOriginalKeySeqEdit(void);
    void initCombinationKeyLineEdit(void);
    void updateOriginalKeyListComboBox(void);
    void updateMappingKeyListComboBox(void);
    void setKeyMappingTabWidgetCurrentIndex(int index);
    void forceSwitchKeyMappingTabWidgetIndex(int index);
    void applyDisabledStyleToMappingRow(KeyMappingDataTableWidget *mappingDataTable, const QList<MAP_KEYDATA> *mappingDataList, int dataRow, int displayRow = -1);
public:
    void switchToMappingTableTab(int index);
    void refreshKeyMappingDataTableByTabIndex(int tabindex, bool commonReordered = false);
    void refreshKeyMappingDataTable(KeyMappingDataTableWidget *mappingDataTable, QList<MAP_KEYDATA> *mappingDataList, bool commonReordered = false);
    void updateKeyMappingDataTableItem(KeyMappingDataTableWidget *mappingDataTable, QList<MAP_KEYDATA> *mappingDataList, int row, int column);
    void updateKeyMappingTabWidgetTabDisplay(int tabindex, const QIcon *preloadedIcon = Q_NULLPTR);
    void updateTableWidgetItem(int tabindex, int row, int column);
    void updateSaveSettingActionIcon(QAction *action) const;
    void requestSaveSettingDirty(void);
    bool setMappingTabCommonInheritance(int tabIndex, bool includeCommon);
    int applyBatchCategoryChange(KeyMappingDataTableWidget *mappingDataTable, const QList<int> &rows, const QString &category);
    bool setMappingSourceRowMode(QList<MAP_KEYDATA> &rows, int row, int column, bool enabled);
    bool setMappingSourceRowBurstTiming(int row, std::optional<int> pressMs, std::optional<int> releaseMs);
    bool setMappingSourceRowLockOptions(int row, std::optional<bool> mappingKeyUnlock, std::optional<bool> disableOriginalKeyUnlock);
    bool setMappingSourceRowSendTiming(int row, int timing);
    bool setMappingSourceRowSequenceOptions(int row, std::optional<bool> holdDown, std::optional<int> repeatMode,
                                           std::optional<int> repeatTimes);
    bool setMappingSourceRowInputOptions(int tabIndex, int row, std::optional<bool> passThrough,
                                        std::optional<bool> checkComboOrder, std::optional<bool> unbreakable);
    bool setMappingSourceRowAdvancedOptions(int row, std::optional<int> fixedVKeyCode, std::optional<int> pasteTextMode,
                                           std::optional<bool> disableFnKeySwitch,
                                           std::optional<int> key2MouseXSpeed = std::nullopt,
                                           std::optional<int> key2MouseYSpeed = std::nullopt,
                                           std::optional<int> mouse2vJoyXSensitivity = std::nullopt,
                                           std::optional<int> mouse2vJoyYSensitivity = std::nullopt);
    int applyOriginalKeyTriggerChange(KeyMappingDataTableWidget *mappingDataTable, const QList<int> &rows,
                                      OriginalKeyTriggerType triggerType, int pressTime, QString *errorMessage);
    bool setMappingSourceRowNote(int tabIndex, int row, const QString &note);
    bool setMappingTabNotificationMode(int tabIndex, Qt::CheckState mode);
    bool setMappingTabNotificationColors(int tabIndex, const QColor &font, const QColor &background);
    TabFloatingWindowSettings getMappingTabFloatingWindowSettings(int tabIndex) const;
    bool setMappingTabFloatingWindowSettings(int tabIndex, const TabFloatingWindowSettings &settings);
    TabCustomImageSettings getMappingTabCustomImageSettings(int tabIndex) const;
    bool setMappingTabCustomImageSettings(
        int tabIndex,
        const TabCustomImageSettings &settings,
        const QList<QSize> *precomputedAfterSizes = Q_NULLPTR,
        const QIcon *preloadedIcon = Q_NULLPTR,
        bool deferTabDisplayRefresh = false);
    MappingCrosshairSettings getMappingSourceRowCrosshairSettings(int tabIndex, int row) const;
    bool setMappingSourceRowCrosshairSettings(int tabIndex, int row, const MappingCrosshairSettings &settings);
    bool setMappingSourceRowKeyComments(int tabIndex, int row, const std::optional<QStringList> &mappingComments, const std::optional<QStringList> &keyUpComments);
    static MappingFloatingButtonSettings floatingButtonSettingsFromRow(const MAP_KEYDATA &row);
    static void writeFloatingButtonSettingsToRow(MAP_KEYDATA &row, const MappingFloatingButtonSettings &settings);
    static bool isValidFloatingButtonSettings(const MappingFloatingButtonSettings &settings);
    static bool floatingButtonSettingsEqual(const MappingFloatingButtonSettings &a, const MappingFloatingButtonSettings &b);
    bool applyFloatingButtonDragCoordinateSetting(bool enabled);
    bool setFloatingButtonSyncGroupNoteSetting(int groupId, const QString &note);
    QList<FloatingButtonSyncGroupOffsetChange> planFloatingButtonSyncGroupOffsetDelta(
        int sourceTabIndex,
        int groupId,
        int deltaX,
        int deltaY,
        int excludeSourceRow = -1) const;
    int applyFloatingButtonSyncGroupOffsetDelta(
        int sourceTabIndex,
        int groupId,
        int deltaX,
        int deltaY,
        int excludeSourceRow = -1,
        bool notifySourceChange = false);
    MappingFloatingButtonSettings getMappingSourceRowFloatingButtonSettings(int tabIndex, int row) const;
    bool setMappingSourceRowFloatingButtonSettings(int tabIndex, int row, const MappingFloatingButtonSettings &settings);
    GeneralUiPreferencesSettings getGeneralUiPreferencesSettings() const;
    bool applyProcessListVisibleSetting(bool visible);
    bool applyWindowSwitchKeySetting(const QString &canonicalKey);
    bool applyGeneralUiPreferencesSettings(const GeneralUiPreferencesSettings &settings, bool includeWindowSwitchKey = true);
    GeneralBehaviorSettings getGeneralBehaviorSettings() const;
    bool applyGeneralBehaviorSettings(const GeneralBehaviorSettings &settings, bool markCloseToSystemTrayDecided = false);
    MappingHotkeysSettings getMappingHotkeysSettings() const;
    bool applyMappingStartKeySetting(const QString &canonicalKey);
    bool applyMappingStopKeySetting(const QString &canonicalKey);
    bool applyMappingHotkeysSettings(const MappingHotkeysSettings &settings, bool includeStartKey = true, bool includeStopKey = true);
    bool isProfileDescriptionEditable() const;
    QString getProfileDescriptionSetting() const;
    bool applyProfileDescriptionSetting(const QString &description);
    Gyro2MouseParamsSettings getGyro2MouseParamsSettings(void) const;
    bool applyGyro2MouseParamsSettings(const Gyro2MouseParamsSettings &settings);
    void resetGyro2MouseParamsToDefaults(void);
    bool isVJoyMouseSettingsEditable(void) const;
    VJoyMouseSettings getVJoyMouseSettings(void) const;
    bool applyVJoyMouseSettings(const VJoyMouseSettings &settings);
    void resetVJoyMouseSettingsToDefaults(void);
    ForzaSettings getForzaSettings(void) const;
    bool applyForzaSettings(const ForzaSettings &settings);
    void resetForzaSettingsToDefaults(void);
    SystemFilterKeySettings getSystemFilterKeySettings(void) const;
    bool applySystemFilterKeySettings(const SystemFilterKeySettings &settings, bool markDirty = true);
    void resetSystemFilterKeySettingsToDefaults(void);
    bool isMultiInputFilterKeysEditable(void) const;
    bool getMultiInputFilterKeysSetting(void) const;
    bool applyMultiInputFilterKeysSetting(bool enabled, bool markDirty = true);
    void resetMultiInputFilterKeysToDefault(void);
    bool isProfileCustomIconEditable(void) const;
    QString getProfileCustomIconPath(void) const;
    bool applyProfileCustomIconPath(const QString &iconPath, const QIcon *preloadedIcon = Q_NULLPTR);
private:
    void refreshAllKeyMappingTabWidget(void);
    QString automationSourceReadBasis(void) const;
    QJsonObject collectAutomationState(bool includeAssetMetadata = false) const;
    QJsonObject automationMappingDisplay() const;
    QString automationIbInputPreferencesRevision() const;
    QJsonObject collectAutomationCatalog(void) const;
    QJsonObject collectAutomationSourceSnapshot(QString &errorCode) const;
    QJsonObject collectAutomationSourceSnapshotWithAccess(QString &errorCode) const;
    static QJsonObject automationPostChangeSourceBinding(const QJsonObject &snapshot,
        const QkmAutomation::MappingChangeOwner &owner, int sourceTab, int sourceRow);
    void handleAutomationSourceQuery(const QkmAutomation::AutomationRequest &request);
    void handleAutomationDemoContextQuery(const QkmAutomation::AutomationRequest &request);
    int automationMainSettingTabIndex(const QString &tabName) const;
    void restoreAutomationMainSettingTab(quint64 expectedToken = 0);
    void cleanupAutomationSequenceEditPreview(bool closePristinePreview);
    void handleAutomationWindowCapture(const QkmAutomation::AutomationRequest &request);
    QWidget *automationSettingsDialogForRole(const QString &role) const;
    QByteArray automationSettingsFingerprintForRole(const QString &role) const;
    void handleAutomationMappingSettings(const QkmAutomation::AutomationRequest &request, bool closing);
    void handleAutomationMappingEditor(const QkmAutomation::AutomationRequest &request);
    void handleAutomationMappingEditorClose(const QkmAutomation::AutomationRequest &request);
    void handleAutomationMappingChange(const QkmAutomation::AutomationRequest &request);
    void handleAutomationConfigurationImport(const QkmAutomation::AutomationRequest &request,
        const QkmAutomation::MappingChangeRequest &validation, const QkmAutomation::MappingChangeOwner &owner,
        const QkmAutomation::MappingChangePreview *applying);
    void handleAutomationConfigurationList(const QkmAutomation::AutomationRequest &request,
        const QkmAutomation::MappingChangeRequest &validation, const QkmAutomation::MappingChangeOwner &owner,
        const QkmAutomation::MappingChangePreview *applying);
    void handleAutomationRequest(const QkmAutomation::AutomationRequest &request);
    void handleAutomationCatalogQuery(const QkmAutomation::AutomationRequest &request);
    void handleAutomationDiagnosticEventsQuery(const QkmAutomation::AutomationRequest &request);
    void handleAutomationDiagnosticsQuery(const QkmAutomation::AutomationRequest &request);
    void handleAutomationDevicesQuery(const QkmAutomation::AutomationRequest &request);
    void handleAutomationIbInputProbe(const QkmAutomation::AutomationRequest &request);
    void cancelPendingAutomationIbInputProbe();
    QJsonObject collectAutomationCurrentConfigurationSummary() const;
    void handleAutomationShowTargetWindow(const QkmAutomation::AutomationRequest &request);
    void handleAutomationObserveTargetWindow(const QkmAutomation::AutomationRequest &request);
    void handleAutomationClearTargetDisplay(const QkmAutomation::AutomationRequest &request);
    void recordAutomationDiagnosticEvent(const QString &category, const QString &event, const QString &severity,
        const QString &status = QString(), const QString &errorCode = QString(),
        const QJsonObject &details = QJsonObject(), const QString &operationId = QString(),
        const QkmAutomation::DiagnosticEventOwner *owner = nullptr);
    void handleAutomationMacroExport(const QkmAutomation::AutomationRequest &request);
    void handleAutomationMappingTableExport(const QkmAutomation::AutomationRequest &request);
    void handleAutomationConfigurationExport(const QkmAutomation::AutomationRequest &request);
    void updateMousePointsList(void);
    void reloadUILanguage(void);
    void setUILanguage(int languageindex);
    void resetFontSize(double R = -1.0);
    void applyLiveScaleCompensation(double R);
#ifdef DEBUG_LOGOUT_ON
    void logScaleDiagnostics(const char *phase, bool includeTree = false) const;
    void scheduleScaleDiagnostics(const QString &reason, bool includeTree = false);
#endif
    void sessionLockStateChanged(bool locked);
    void setUITheme(int themeindex);
    void connectSettingDirtySignals(void);
    void markSaveSettingDirty(void);
    void clearSaveSettingDirty(void);
    bool hasUnsavedSettingChanges(void) const;
    QIcon saveSettingWarningIcon(void) const;
    void refreshSaveSettingIndicators(void);

#ifdef SETTINGSFILE_CONVERT
    bool checkSettingsFileNeedtoConvert(void);
    void convertSettingsFile(void);
#endif
    // int checkAutoStartSaveSettings(const QString &executablename, const QString &windowtitle);
    QString matchAutoStartSaveSettings(const QString &processpath, const QString &windowtitle, const QString &classname, int displayModeIndex);
    // int checkSaveSettings(const QString &executablename, const QString &windowtitle);
    QString matchSavedSettings(const QString &processpath, const QString &windowtitle, const QString &classname, int displayModeIndex);
    bool readSaveSettingData(const QString &group, const QString &key, QVariant &settingdata);
    void exportSettingToFile(void);
    void importSettingFromFile(void);
    void exportSelectedGroups(const QString &sourceIni, const QString &targetIni, const QStringList &groups);
    void importSelectedGroups(const QString &sourceIni, const QStringList &groups);

public:
    bool saveKeyMapSetting(bool showSuccessPopup = true);
    void saveCurrentSettingLastTabName(const QString &tabName);
    QStringList getKeyListSharedItems(KeyListCollectionType collectionType, KeyListSharedDataType dataType) const;
    bool isKeyListFavoriteItem(KeyListCollectionType collectionType, const QString &itemText) const;
    bool addKeyListFavoriteItem(KeyListCollectionType collectionType, const QString &itemText);
    bool removeKeyListFavoriteItem(KeyListCollectionType collectionType, const QString &itemText);
    bool clearKeyListFavoriteItems(KeyListCollectionType collectionType);
    bool pushKeyListRecentItem(KeyListCollectionType collectionType, const QString &itemText);
    bool clearKeyListRecentItems(KeyListCollectionType collectionType);
    static OrderedMap<QString, IgnoreWindowInfo> buildDefaultIgnoreWindowInfoList(void);
    static bool ignoreWindowInfoMapsEqual(const OrderedMap<QString, IgnoreWindowInfo> &lhs, const OrderedMap<QString, IgnoreWindowInfo> &rhs);
    static void initIgnoreWindowInfoList(void);
    static void updateIgnoreWindowInfoListDescriptionTranslation(void);
    static void saveIgnoreRulesToINI(void);
    static void loadIgnoreRulesFromINI(void);
    struct IgnoreRuleUpsertResult {
        bool valid = false;
        bool existed = false;
        bool changed = false;
        int index = -1;
        QString normalizedName;
    };
    static bool ignoreWindowInfoEquals(const IgnoreWindowInfo &lhs, const IgnoreWindowInfo &rhs);
    static IgnoreRuleUpsertResult upsertIgnoreWindowInfoRule(const IgnoreWindowInfo &rule, QIgnoreWindowInfoListDialog *dialog = nullptr);
    static int removeIgnoreWindowInfoRules(const QStringList &ruleNames, QIgnoreWindowInfoListDialog *dialog = nullptr);
    static bool restoreDefaultIgnoreWindowInfoRules(QIgnoreWindowInfoListDialog *dialog = nullptr);
    bool restoreProcessPathToProcessLineEdit(void);
    bool setDisplayScaleEnum(int scaleEnum);
    static void saveMacroListToINI(const QString &setting_groupname);
    static void loadMacroListFromINI(const QString &setting_groupname);
    static void saveUniversalMacroListToINI(void);
    static void loadUniversalMacroListFromINI(void);
    static QVariantList serializeMappingMacros(const OrderedMap<QString, MappingMacroData> &macros);
    static int deserializeMappingMacros(const QVariantList &macroList,
                                        OrderedMap<QString, MappingMacroData> &macros);
private:
    static QVariantList serializeIgnoreRules(const OrderedMap<QString, IgnoreWindowInfo> &rules);
    static QVariantList serializeSyncGroupNotes(const QHash<int, QString> &notes);
    static QVariantList serializeCommonMappingData(const QList<MAP_KEYDATA> &data);
    QString loadKeyMapSetting(const QString &settingtext, bool load_all = false, bool preserveVButtonPanelVisibility = false, bool loadRootBlankOnly = false);
    QString loadSelectedSettingGroup(const QString &group);
    bool reloadRootBlankSettingGroup(void);
    bool selectEmptySettingGroup(void);
    void loadEmptyMapSetting(void);
    void loadGeneralSetting(void);
    void rebuildSettingSelectComboBox(QSettings &settingFile, QStringList *validGroups = Q_NULLPTR);
    QString currentSettingSelectGroupName(void) const;
    int findSettingSelectIndexByGroupName(const QString &settingName) const;
    QStringList currentSettingSelectUserGroups(void) const;
    void writeSettingSelectOrder(QSettings &settingFile, const QStringList &orderedUserGroups);
    void appendSettingSelectOrderIfMissing(QSettings &settingFile, const QString &settingName);
    void replaceSettingSelectOrderEntry(QSettings &settingFile, const QString &oldName, const QString &newName,
        const QStringList *previousOrder = Q_NULLPTR);
    void removeSettingSelectOrderEntry(QSettings &settingFile, const QString &settingName);
    void setCurrentSettingSelectByGroupName(const QString &settingName);
    void refreshSettingSelectOrder(QSettings &settingFile);
    bool moveSettingSelectOrderEntry(const QString &settingName, int targetUserIndex, bool showWriteFailure = true);
    bool renameSettingByName(const QString &oldSettingName, const QString &newSettingName, bool interactive = true);
    bool renameSettingInteractively(const QString &oldSettingName, QString *renamedSettingNameOut = Q_NULLPTR);
    bool promptRenameSettingName(const QString &oldSettingName, QString &newSettingNameOut);
    bool removeSettingByName(const QString &settingName);
    bool removeSettingByIndex(int targetSettingIndex, bool interactive, bool allowCurrentSelection = false);
    struct SettingSaveResult {
        enum class Failure { None, StateRejected, InvalidTarget, OverwriteCancelled,
            ConfigurationUnavailable, WriteFailed, ReloadFailed, RenameCancelled };
        QString settingName;
        Failure failure = Failure::None;
        bool diskSaved = false;
        bool reloaded = false;
        bool backupAttempted = false;
        bool backupSucceeded = false;
    };
    SettingSaveResult saveKeyMapSettingWithResult(bool showSuccessPopup);
    SettingSaveResult finalizeSettingSave(QSettings &settingFile, const QVariantMap &valuesBeforeSave,
        const QStringList &keysBeforeSave, SettingSaveResult result, int tabIndexBeforeSaveReload, bool showSuccessPopup,
        bool alreadyCommittedOnDisk = false);
    struct SettingSaveTarget {
        enum class Error { None, EmptyName, InvalidCharacters, GlobalSelectionRequired, ReservedName };
        QString settingName;
        QString errorMessage;
        Error error = Error::None;
        bool saveGlobalSetting = false;
        bool createNewSetting = false;
        bool requiresOverwriteConfirmation = false;
        bool ok() const { return error == Error::None; }
    };
    struct SettingSaveValues {
        enum class Error { None, InvalidTarget, HotKeyInputNotSettled, EditorBusy, SourceUnavailable };
        OrderedMap<QString, QVariant> values;
        Error error = Error::None;
        bool appendSettingOrder = false;
    };
    struct SettingSavePreparation {
        enum class Error { None, ReadFailed, FileTooLarge, SnapshotFailed, FormatError, InvalidTarget,
            ValuesUnavailable, DiskChanged, FingerprintUnavailable, InvalidPreparation, CacheContentChanged };
        Error error = Error::ReadFailed;
        QString configurationPath;
        bool configurationExists = false;
        QByteArray configurationData;
        SettingSaveTarget target;
        SettingSaveValues values;
        QString revision;
        bool ok() const { return error == Error::None && !revision.isEmpty(); }
    };
    SettingSavePreparation prepareSettingSave(const QString &requestedName, const QString &currentSelectedSetting,
        bool globalSelected, int languageIndex, const QString &sourceRevision) const;
    static SettingSavePreparation::Error readSettingSaveFile(const QString &path, QByteArray &bytes, bool &exists);
    static SettingSavePreparation::Error compareSettingSaveCache(const QSettings &cache, const SettingSavePreparation &preparation);
    void initializeAutomationSettingsReader();
    struct AutomationSettingSavePreparation {
        SettingSavePreparation save;
        QJsonObject context;
        QJsonObject scope;
        QDeadlineTimer expiresAt;
        QString errorCode;
        bool ok() const { return errorCode.isEmpty() && save.ok(); }
    };
    SettingSaveResult savePreparedSettingWithResult(const SettingSavePreparation &preparation, bool showSuccessPopup,
        const std::function<bool()> &admitCommit = {});
    AutomationSettingSavePreparation prepareAutomationSettingSave(const QkmAutomation::AutomationRequest &request,
        const QString &requestedName) const;
    static QString automationDemoContextFingerprint(const AutomationSettingSavePreparation &candidate);
    AutomationSettingSavePreparation revalidateAutomationSettingSave(const QkmAutomation::AutomationRequest &request,
        const QkmAutomation::ConfigurationSaveBinding &expected, bool confirmScope, bool confirmOverwrite) const;
    SettingSaveResult executeAutomationSettingSave(const QkmAutomation::AutomationRequest &request,
        const QkmAutomation::ConfigurationSaveBinding &expected, bool confirmScope, bool confirmOverwrite, QString &errorCode);
    bool hasOpenMappingEditor(const QWidget *allowedEditor = nullptr) const;
    static QString settingSaveValuesFingerprint(const SettingSaveTarget &target, const SettingSaveValues &values,
        const QString &configurationPath, bool configurationExists, const QByteArray &configurationData, const QString &sourceRevision);
    SettingSaveValues collectSettingSaveValues(const SettingSaveTarget &target, const QSettings &settingFile, int languageIndex) const;
    static QPair<QString, ValidationResult> analyzeHotKeyLineEditText(const QString &text);
    SettingSaveTarget analyzeSettingSaveTarget(const QString &requestedName, const QString &currentSelectedSetting,
        bool globalSelected, const QStringList &groups) const;
    OrderedMap<QString, QVariant> collectGeneralSettingSaveValues(int languageIndex) const;
    QList<MAP_KEYDATA> collectMappingRowsForSave(int tabIndex) const;
    QList<MAP_KEYDATA> collectCommonRowsForSave() const;
    OrderedMap<QString, QVariant> collectMappingTableSaveValues(bool projectRuntimeState = false) const;
    OrderedMap<QString, QVariant> collectProfileParameterSaveValues() const;
    OrderedMap<QString, QVariant> collectWindowMatchSaveValues(const QString &savedFilePathString) const;
    OrderedMap<QString, QVariant> collectProfileMappingOptionSaveValues() const;
    OrderedMap<QString, QVariant> collectProfileInputSaveValues() const;
    OrderedMap<QString, QVariant> collectVButtonPanelSaveValues() const;
    void loadKeyListSharedCollectionsFromINI(QSettings &settingFile);
    QStringList *getKeyListSharedItemsRef(KeyListCollectionType collectionType, KeyListSharedDataType dataType);
    const QStringList *getKeyListSharedItemsRef(KeyListCollectionType collectionType, KeyListSharedDataType dataType) const;

    void loadFontFile(const QString fontfilename, int &returnback_fontid, QString &fontname);
#ifdef USE_SAOFONT
    void setControlCustomFont(const QString &fontname);
#endif
    void setControlFontEnglish(void);
    void setControlFontChinese(void);
    void setControlFontJapanese(void);

    void setKeyPressTypeComboBoxItems(const QString &normalText, const QString &longPressText, const QString &doublePressText);
    void updatePressTimeSpinBoxEnabledState();
    void changeControlEnableStatus(bool status);
    struct MappingAdditionPlan {
        int tabIndex = -1;
        QString tabInternalName;
        QPointer<KeyMappingDataTableWidget> table;
        quint64 sourceEpoch = 0;
        quint64 loadGeneration = 0;
        quint64 runtimeRevision = 0;
        qsizetype sourceSize = 0;
        int insertRow = -1;
        int sendMethod = 0;
        QString originalKey;
        QString mappingKey;
        bool disabled = false;
        QList<QPair<int, int>> disableRows;
        QString confirmationMessage;
        QString warningMessage;
        QString errorCode;
        QString errorMessage;
        bool ok() const { return errorCode.isEmpty() && tabIndex >= 0; }
    };
    bool mappingAdditionAllowed(int tabIndex) const;
    bool windowGeometryAdjustmentAllowed() const;
    void setKeyMapStatus(KeyMapStatus status);
    bool verifyAutomationAfterStop(const QkmAutomation::MappingChangeOwner &owner, const QString &stopOperationId, QString &errorOut);
    QString automationRunGuiState() const;
    QString automationIdleContextBusyMessage(const QString &fallback) const;
    bool removeMappingRows(int sourceTabIndex, QList<int> sourceRows, int topDisplayRow);
    void moveMappingRowsByOne(int topSourceRow, int bottomSourceRow, int topDisplayRow, int bottomDisplayRow, int step);
    void moveMappingRowsToEdge(int firstSourceRow, int lastSourceRow, bool toTop);
    void refreshMovedMappingRows(int firstDisplayRow, int lastDisplayRow, bool anchorAtStart);
    MappingAdditionPlan prepareMappingAddition(int tabIndex, int insertRow,
        const QString &originalKey, const QString &mappingKey, int sendMethod = 0) const;
    ValidationResult commitMappingAddition(const MappingAdditionPlan &plan, bool confirmCommonConflict,
        bool openSetupDialog = false);
    void addMappingFromGui(const QString &originalKey, const QString &mappingKey, bool openSetupDialog = false);
    MAP_KEYDATA createDefaultKeyMappingData(const QString &originalKey, const QString &mappingKey, bool disabled) const;
    void insertNewMappingData(const MAP_KEYDATA &newKeyMappingData, int insertRow, bool openSetupDialog);
public:
    void addFixedDefaultMappingAndOpenSetup(void);
private:
    void extractSoundFiles();
    void playStartSound();
    void playStopSound();
    bool isSoundEffectEnabled(void) const;
    unsigned int getGeneralAdvancedSwitchTimeout(void) const;
    bool isDisableGlobalMappingInFullscreenEnabled(void) const;
    QString getGlobalMappingFullscreenAllowedProcesses(void) const;
    QString getWindowProcessFileName(HWND hwnd) const;
    bool isGlobalMappingFullscreenProcessAllowed(const QString &processName) const;
    bool shouldBlockGlobalMappingForFullscreen(HWND hwnd, const QString &processName = QString()) const;
    bool handleGlobalMappingBlockedByFullscreen(HWND hwnd, const QString &processName);
    void showGlobalMappingBlockedByFullscreenNotification(bool showPopup);
    void resetGlobalMappingBlockedByFullscreenState(void);
    void scheduleGlobalSettingSwitchCheck(void);
    void mappingStartNotification();
    void mappingStopNotification();
    void mappingTabSwitchNotification(bool isSame);
    void switchToWindowInfoTab(void);
    PopupNotificationOptions buildPopupNotificationOptions(const NotificationStyleSettings &settings,
                                                           int position,
                                                           const QColor &fontColorOverride = QColor(),
                                                           const QColor &backgroundColorOverride = QColor()) const;
    NotificationStyleSettings getCurrentMappingNotificationStyleSettings(bool *useCustomNotification = Q_NULLPTR);
    void updateCustomNotificationDialogTitle(void);
    bool hasStoredCustomNotificationStyle(const QSettings &settingFile, const QString &settingSelectStr) const;
    void loadCustomNotificationStyleSettings(const QSettings &settingFile, const QString &settingSelectStr);
    OrderedMap<QString, QVariant> collectCustomNotificationStyleSaveValues(const QSettings &settingFile, const QString &saveSettingSelectStr) const;
    void saveCustomNotificationStyleSettings(QSettings &settingFile, const QString &saveSettingSelectStr);
    void ensureCustomNotificationStyleInitialized(void);

    void closeSelectColorDialog(void);
    void showInputDeviceListWindow(void);
    void closeInputDeviceListWindow(void);
    void showGyro2MouseAdvancedSettingWindow(void);
    void closeGyro2MouseAdvancedSettingDialog(void);
    void showTrayIconSelectDialog(void);
    void closeTrayIconSelectDialog(void);
    void showNotificationSetupDialog(void);
    void closeNotificationSetupDialog(void);
    void showCustomNotificationSetupDialog(void);
    void closeCustomNotificationSetupDialog(void);
    void showGeneralAdvancedDialog(void);
    void closeGeneralAdvancedDialog(void);
    void showIgnoreRulesListDialog(void);
    void closeIgnoreRulesListDialog(void);
    void showMappingAdvancedDialog(void);
    void closeMappingAdvancedDialog(void);
    void showVButtonPanelSetupDialog(void);
    void closeVButtonPanelSetupDialog(void);
public:
    void showFloatingButtonSetupDialog(int row);
    void closeFloatingButtonSetupDialog(void);
    void openVButtonPanelSetupDialogFromPanelContextMenu(void);
    void showMacroListDialog(void);
    void closeMacroListDialog(void);
    void showMappingSequenceEdit(void);
    void closeMappingSequenceEdit(void);
private:
    void showItemSetupDialog(int tabindex, int row);
    void closeItemSetupDialog(void);
    void closeItemSetupDialog(int row);
    void closeCrosshairSetupDialog(void);
    void closeFloatingWindowSetupDialog(void);
    void closeSettingTransferDialog(void);

    void showTableSetupDialog(int tabindex);
    void closeTableSetupDialog(void);
    void bringExternalWindowToTop(HWND hwnd);

    int installInterceptionDriver(void);
    int uninstallInterceptionDriver(void);

    int installFakerInputDriver(void);
    int uninstallFakerInputDriver(void);

#ifdef VIGEM_CLIENT_SUPPORT
    int installViGEmBusDriver(void);
    int uninstallViGEmBusDriver(void);
public slots:
    void updateViGEmBusStatus(void);
    void updateVirtualGamepadListDisplay(void);
    Q_INVOKABLE void reconnectViGEmClient(void);
#endif

public slots:
    void updateFakerInputStatus(void);
    Q_INVOKABLE void reconnectFakerInputClient(void);
    void updateMultiInputStatus(void);
    void updateInputDeviceSelectComboBoxes(void);
    void updateGamepadSelectComboBox(quint32 instance_id);
    void showSetVolumeNotification(float volume, bool muted, int volume_type);
    void showBlockInputDeviceNotification(int devicetype, bool blocked, int deviceIndex = -1);
    void showGamepadTouchpadNotification(int playerindex, bool active);
    void showSwitchBurstAndLockNotification(int rowindex);
    void updateKeyMappingTabWidgetTabName(int tabindex, const QString &tabname);
    void updateKeyMappingTabInfoHotkey(int tabindex, const QString &tabhotkey);

public:
    static bool s_isDestructing;
    static QAtomicInt s_AtomicIsInitialized;
    static HWINEVENTHOOK s_WinEventHook;
    static int s_GlobalSettingAutoStart;
    static HWND s_CurrentMappingHWND;
    static QList<MAP_PROCESSINFO> static_ProcessInfoList;
    static QList<HWND> s_hWndList;
    static QList<HWND> s_last_HWNDList;
    static double s_DisplayScale;
    static double s_StartupGlobalScaleFactor;
    static QList<KeyMappingTab_Info> s_KeyMappingTabInfoList;
    static OrderedMap<QString, IgnoreWindowInfo> s_IgnoreWindowInfoMap;
    static OrderedMap<QString, MappingMacroData> s_MappingMacroList;
    static OrderedMap<QString, MappingMacroData> s_UniversalMappingMacroList;
    static int s_KeyMappingTabWidgetCurrentIndex;
    static int s_KeyMappingTabWidgetLastIndex;
    // static QList<MAP_KEYDATA> KeyMappingDataList;
    static QList<MAP_KEYDATA> *KeyMappingDataList;
    static QList<MAP_KEYDATA> *lastKeyMappingDataList;
    static QList<MAP_KEYDATA> s_ActiveKeyMappingDataList;      // Active mapping list (Disabled items filtered out)
    static QList<MAP_KEYDATA> s_LastActiveKeyMappingDataList;  // Previous active mapping list for tab switch
    static QList<ActiveKeyMappingRowSourceInfo> s_ActiveKeyMappingRowSourceInfoList;
    static QList<ActiveKeyMappingRowSourceInfo> s_LastActiveKeyMappingRowSourceInfoList;
    // static QList<MAP_KEYDATA> KeyMappingDataListGlobal;
    static QList<MousePoint_Info> ScreenMousePointsList;
    static QList<MousePoint_Info> WindowMousePointsList;
    // static QHash<QString, QHotkey*> ShortcutsMap;
    static QString s_WindowSwitchKeyString;
    static QString s_MappingStartKeyString;
    static QString s_MappingStopKeyString;
    static QHash<QString, QList<int>> s_MappingTableTabHotkeyMap;
    static qreal s_UI_scale_value;
    static QList<MAP_KEYDATA> s_CopiedMappingData;
    static QHash<int, QStringList> s_OriginalKeysCategoryMap;
    static QHash<int, QStringList> s_MappingKeysCategoryMap;
    static QStringList s_SpecialMappingKeyPrePostFixList;
    static QIcon s_Icon_Blank;
    static int m_UI_Scale;
    static int s_TransParentWindowInitialX;
    static int s_TransParentWindowInitialY;
    static int s_TransParentWindowInitialWidth;
    static int s_TransParentWindowInitialHeight;
    QAtomicInt m_KeyMapStatus;

private:
    QMenu *m_MappingStartActionMenu = Q_NULLPTR;
    QActionGroup *m_MappingStartActionGroup = Q_NULLPTR;
    QAction *m_MappingStartOnlyAction = Q_NULLPTR;
    QAction *m_MappingStartSaveAction = Q_NULLPTR;
    MappingStartActionMode m_MappingStartActionMode = MAPPINGSTART_ACTION_ONLY;
    bool m_CloseToSystemTrayDecided = false;
    bool m_PendingCloseToSystemTrayDecided = false;
    bool m_MainWindowCtrlPressed = false;
    bool m_MainWindowCtrlOverrideActive = false;
    bool m_SaveSettingDirty = false;
    double m_targetScaleFactor = 1.0;
    double m_runtimeScaleCompensation = 1.0;
    QSize m_normalWindowBaseSize = QSize(QKeyMapperConstants::WINDOW_BASE_WIDTH, QKeyMapperConstants::WINDOW_BASE_HEIGHT);
    bool m_isApplyingLiveScale = false;
    bool m_userWindowResizeActive = false;
    bool m_liveScaleBaselinesReady = false;
    bool m_scaledWidgetMetricsActive = false;
    QkmUiScale *m_uiScale = nullptr;
    QList<QPointer<QkmUiScale>> m_editorUiScales;
    void registerEditorUiScale(QWidget *root);
    QTimer m_liveScaleSettleTimer;
#ifdef DEBUG_LOGOUT_ON
    quint64 m_uiScaleDiagnosticSequence = 0;
    QTimer m_uiScaleDiagnosticTimer;
    QString m_uiScaleDiagnosticReason;
    bool m_uiScaleDiagnosticIncludeTree = false;
#endif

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
    int m_CategoryFilterMenuTabIndex = -1;

    QFrame *m_SystemFilterKeyPopupFrame = Q_NULLPTR;
    QCheckBox *m_EnableSystemFilterKeyPopupCheckBox = Q_NULLPTR;
    QCheckBox *m_DisableFilterKeyClickSoundPopupCheckBox = Q_NULLPTR;
    bool m_SystemFilterKeysBaselineEnabled = false;
    bool m_SystemFilterKeysBaselineClickSoundEnabled = false;
    bool m_SystemFilterKeysBaselineValid = false;
    bool m_SystemFilterKeysManualOverride = false;
    bool m_SystemFilterKeysWriteInProgress = false;
    QString m_SystemFilterKeysManualOverrideSettingName;
    FILTERKEYS m_LastWrittenSystemFilterKeys = { sizeof(FILTERKEYS) };
    bool m_LastWrittenSystemFilterKeysValid = false;

public:
    enum class ExclusiveGroupConflictResolutionResult {
        NoConflict = 0,
        CurrentRowDisabled,
        OtherRowsDisabled,
        CurrentRowDisabledAndOtherRowsDisabled,
        ChangeCancelled
    };

    struct CommonPriorityRepairSummary {
        int DisabledRowCount = 0;
        QSet<int> AffectedTabIndexes;

        bool hasChanges(void) const
        {
            return DisabledRowCount > 0;
        }

        int affectedTabCount(void) const
        {
            return AffectedTabIndexes.size();
        }

        void merge(const CommonPriorityRepairSummary &other)
        {
            DisabledRowCount += other.DisabledRowCount;
            AffectedTabIndexes.unite(other.AffectedTabIndexes);
        }

        void clear(void)
        {
            DisabledRowCount = 0;
            AffectedTabIndexes.clear();
        }
    };

    struct MappingDataInsertSummary {
        int InsertedRowCount = 0;
        int ExclusiveConflictDisabledNewRowCount = 0;
        int CommonConflictDisabledNewRowCount = 0;
        bool Cancelled = false;
        bool ValidationRejected = false;
        QList<int> RejectedRowIndexes;
        QString RejectedErrorMessage;
        CommonPriorityRepairSummary CommonPriorityRepair;

        bool hasInsertedRows(void) const
        {
            return InsertedRowCount > 0;
        }

        int totalDisabledNewRowCount(void) const
        {
            return ExclusiveConflictDisabledNewRowCount + CommonConflictDisabledNewRowCount;
        }

        bool hasWarning(void) const
        {
            return totalDisabledNewRowCount() > 0 || CommonPriorityRepair.hasChanges();
        }

        void clear(void)
        {
            InsertedRowCount = 0;
            ExclusiveConflictDisabledNewRowCount = 0;
            CommonConflictDisabledNewRowCount = 0;
            Cancelled = false;
            ValidationRejected = false;
            RejectedRowIndexes.clear();
            RejectedErrorMessage.clear();
            CommonPriorityRepair.clear();
        }
    };

    int applyExclusiveEnableMutualExclusion(int tabindex, int enabledRow, bool showPopup = true);
    ExclusiveGroupConflictResolutionResult autoDisableRowIfExclusiveGroupConflict(int tabindex, int row, bool showPopup = true, bool updateTableWidget = true);
    ExclusiveGroupConflictResolutionResult commitCandidateRowWithConflictResolution(int tabindex, int row, MAP_KEYDATA &candidateRow, bool showPopup = true, bool updateTableWidget = true);

private:
    static ValidationResult validateMappingKeyStringImpl(const QString &mappingkeystr, const QStringList &mappingkeyseqlist, int update_rowindex, const QString &originalkeystr_matched, int nesting_level, bool allowSpecialVJoyRouting);
    static ValidationResult validateSingleMappingKeyImpl(const QString &mapkey, int nesting_level, bool allowSpecialVJoyRouting);

    struct OriginalKeyConflictAnalysis {
        bool sourceAvailable = false;
        bool disableCurrentRow = false;
        QList<QPair<int, int>> disableOtherRows;
        QString confirmationMessage;
    };
    OriginalKeyConflictAnalysis analyzeOriginalKeyConflict(int tabindex, int row, const QString &originalKey, bool disabled,
                                                          const QList<MAP_KEYDATA> *candidateRows = nullptr) const;
    OriginalKeyConflictAnalysis analyzeExclusiveEnableConflict(int tabindex, int row) const;

    int insertPreparedKeyMappingDataAtTargetRow(int targetTabIndex, int insertRow, QList<MAP_KEYDATA> &targetRows,
                                                const QList<MAP_KEYDATA> &rowsToInsert);
    MappingDataInsertSummary prepareMappingDataForInsertion(int targetTabIndex,
                                                            const QList<MAP_KEYDATA> &sourceMappingData,
                                                            QList<MAP_KEYDATA> *insertMappingDataList,
                                                            QList<QPair<int, int>> *pendingCommonConflicts = nullptr);
    QList<QPair<int, int>> collectCommonPriorityConflicts(const QList<MAP_KEYDATA> &commonRows) const;
    CommonPriorityRepairSummary reconcileCommonPriorityConflicts(bool includeDetached = false);
    void queuePendingCommonPriorityRepairSummary(const CommonPriorityRepairSummary &summary);
    void flushPendingCommonPriorityRepairAfterLoad(void);

    static QKeyMapper *m_instance;
    static QString DEFAULT_TITLE;
    Ui::QKeyMapper *ui;
    QPointer<QSplitterHandle> m_mainTableSplitterHandle = Q_NULLPTR;
    // QPoint m_LastWindowPosition;
#ifdef CYCLECHECKTIMER_ENABLED
    QTimer m_CycleCheckTimer;
#endif
    QTimer m_CheckGlobalSettingSwitchTimer;
    QTimer m_ProcessInfoTableRefreshTimer;
public:
    MAP_PROCESSINFO m_MapProcessInfo;
    QSystemTrayIcon *m_SysTrayIcon;
    SystrayMenu *m_SysTrayIconMenu;
    QAction *m_TrayIconMenu_MappingSwitchAction;
    QAction *m_TrayIconMenu_ShowHideAction;
    QAction *m_TrayIconMenu_QuitAction;
    QAction *m_TrayIconMenu_McpAction = Q_NULLPTR;
private:
    enum DisplaySwitchMode {
        DISPLAYSWITCHMODE_TRAY = 0U,
        DISPLAYSWITCHMODE_TASKBAR
    };
    DisplaySwitchMode m_DisplaySwitchMode;
    bool m_MainWindowBackgroundFillActive = false;
    bool m_KeyMappingDataTableColumnResizePending = false;
    QPopupMessageLabel* m_PopupMessageLabel;
    QPropertyAnimation* m_PopupMessageAnimation;
#ifdef USE_SAOFONT
    int m_SAO_FontFamilyID;
    QString m_SAO_FontName;
#endif
    KeyMappingDataTableWidget *m_KeyMappingDataTable;
    StyledDelegate *m_ProcessInfoTableDelegate;
    // StyledDelegate *m_KeyMappingDataTableDelegate;
public:
    QColorDialog *m_SelectColorDialog;
    QMap<int, Gamepad_Info> m_GamepadInfoMap;
    QStringList m_SettingSelectListWithoutDescription;
    QString m_LastAutoMatchedSetting;
    QTimer m_LastAutoMatchedSettingTimer;
    bool loadSetting_flag;
private:
    CommonPriorityRepairSummary m_PendingCommonPriorityRepairSummary;
    friend class SettingSelectComboBox;
    friend class SettingSelectComboBoxPopup;
    // KeySequenceEditOnlyOne *m_windowswitchKeySeqEdit;
    // KeySequenceEditOnlyOne *m_mappingswitchKeySeqEdit;
    // KeySequenceEditOnlyOne *m_originalKeySeqEdit;
    // QHotkey *m_HotKey_ShowHide;
    // QHotkey *m_HotKey_StartStop;
    QTranslator *m_qt_Translator;
#ifdef USE_QTRANSLATOR
    QTranslator *m_custom_Translator;
#endif
    HWND m_TransParentHandle;
    HWND m_CrosshairHandle;
    int m_CrosshairWindowInitialX;
    int m_CrosshairWindowInitialY;
    int m_CrosshairWindowInitialWidth;
    int m_CrosshairWindowInitialHeight;
    ULONG_PTR m_GdiplusToken;
    bool m_TrayMenuQuit = false;
    int m_OriginalKeyEditMode = QKeyMapperConstants::KEYRECORD_EDITMODE_CAPTURE;
    bool m_isOriginalKeyLineEdit_CapturingKey = false;
    bool m_isWindowsDarkMode = false;
    // Button toggle states (replaces ui->xxxButton->isChecked() — survives button deletion)
    bool m_ProcessListVisible = true;   // processListButton default checked
    bool m_ShowNotes = false;
    bool m_HideDisabled = false;
    bool m_ShowFloating = false;
    bool m_ShowCategory = false;
    bool m_FloatingButton_ShowDragCoordinate = QKeyMapperConstants::FLOATINGBUTTON_SHOW_DRAG_COORDINATE_DEFAULT;
    // MenuBar actions and menus
    QMenu *m_MenuMappingTableOp = Q_NULLPTR;
    QMenu *m_MenuView = Q_NULLPTR;
    QMenu *m_MenuMappingTableView = Q_NULLPTR;
    QMenu *m_MenuScale = Q_NULLPTR;
    QAction *m_ActionAddBlankTab = Q_NULLPTR;
    QAction *m_ActionCopyCurrentTab = Q_NULLPTR;
    QAction *m_ActionDeleteCurrentTab = Q_NULLPTR;
    QAction *m_ActionClearCurrentMappingTable = Q_NULLPTR;
    QAction *m_ActionExportMappingTable = Q_NULLPTR;
    QAction *m_ActionImportMappingTable = Q_NULLPTR;
    QAction *m_ActionShowProcessList = Q_NULLPTR;
    QAction *m_ActionShowPointPicker = Q_NULLPTR;
    QAction *m_ActionShowNotes = Q_NULLPTR;
    QAction *m_ActionShowFloating = Q_NULLPTR;
    QAction *m_ActionHideDisabled = Q_NULLPTR;
    QAction *m_ActionShowCategory = Q_NULLPTR;
    int m_Current_UIPalette = QKeyMapperConstants::UI_PALETTE_INITIAL;
    QkmIbInputPopup *m_IbInputPopup = Q_NULLPTR;
    bool m_IbInputStopPending = false;
    bool m_IbInputMatchDeferred = false;
    bool m_IbInputProbePending = false;
    bool m_IbInputProbeTimedOut = false;
    std::shared_ptr<std::atomic<int>> m_IbInputProbeGate;
    QTimer *m_IbInputProbeTimer = Q_NULLPTR;
    ActionPopup *m_SettingBackupActionPopup = Q_NULLPTR;
    QFileDialog *m_SelectSettingCustomIconFileDialog = Q_NULLPTR;
    QStringList m_FavoriteOriginalKeys;
    QStringList m_RecentOriginalKeys;
    QStringList m_FavoriteMappingKeys;
    QStringList m_RecentMappingKeys;
    QInputDeviceListWindow *m_deviceListWindow;
    QGyro2MouseOptionDialog *m_Gyro2MouseOptionDialog;
    QTrayIconSelectDialog *m_TrayIconSelectDialog;
    QNotificationSetupDialog *m_NotificationSetupDialog = Q_NULLPTR;
    QNotificationSetupDialog *m_CustomNotificationSetupDialog = Q_NULLPTR;
    bool m_CustomNotificationStyleInitialized = false;
    QGeneralAdvancedDialog *m_GeneralAdvancedDialog = Q_NULLPTR;
    QkmAutomation::ControlDialog *m_McpControlDialog = Q_NULLPTR;
    QString m_McpTrayPairingRequestId;
    bool m_McpPairingAlertActive = false;
    QkmAutomation::WindowAccess *m_AutomationWindows = Q_NULLPTR;
    QkmAutomation::MainSettingTabCaptureGuard m_AutomationMainSettingTabGuard;
    QMappingSequenceEdit::AutomationPreviewSnapshot m_AutomationSavedSequenceEditState;
    std::unique_ptr<QkmAutomation::MappingChangeStore> m_AutomationMappingChanges;
    std::unique_ptr<QkmAutomation::DiagnosticEventLog> m_AutomationDiagnosticEvents;
    std::unique_ptr<QkmAutomation::TargetDisplayController> m_AutomationTargetDisplay;
    std::unique_ptr<const QSettings> m_AutomationSettingsReader;
    quint64 m_MappingLoadGeneration = 0;
    quint64 m_AutomationSourceEpoch = 0;
    quint64 m_AutomationRunLoadGeneration = 0;
    quint64 m_AutomationRunSourceEpoch = 0;
    quint64 m_AutomationSourceCleanupRevision = 0;
    quint64 m_AutomationSourceCleanupGeneration = 0;
    quint64 m_AutomationRunStateEpoch = 0;
    QString m_LoadedMappingSettingGroup;
    bool m_MappingSourceLoading = false;
    bool m_MappingSourceLoadAccepted = false;
    enum class MappingStopPhase { None, BeforeWorker, AfterWorker, Sends, FinalOwners, GuiTail };
    void beginMappingStop();
    void requestMappingStopFence(MappingStopPhase phase);
    void onMappingStopOwnersReached(quint64 generation);
    void onMappingStopSendDrain(quint64 generation, const QString &outcome);
    void finishMappingStop(quint64 operation, quint64 generation);
    void noteMappingStopTimeout();
    void updateMappingStopButtonTooltip();
    InputOwnerFence *m_mappingStopFence = nullptr;
    QTimer *m_mappingStopDeadline = nullptr;
    MappingStopPhase m_mappingStopPhase = MappingStopPhase::None;
    quint64 m_mappingStopOperation = 0;
    quint64 m_mappingStopFenceGeneration = 0;
    bool m_mappingStopTimedOut = false;
    bool m_mappingStopButtonWasEnabled = true;
    QString m_mappingStopButtonTooltip;
    QString m_mappingStopRestoreSetting;
    QIgnoreWindowInfoListDialog *m_IgnoreRulesListDialog = Q_NULLPTR;
    QMappingAdvancedDialog *m_MappingAdvancedDialog = Q_NULLPTR;
    QList<MAP_KEYDATA> m_CommonMappingData;  // dedicated common mapping data (survives detach)
    QMacroListDialog *m_MacroListDialog = Q_NULLPTR;
    QPointPickerDialog *m_PointPickerDialog = Q_NULLPTR;
    QVButtonPanel *m_VButtonPanel = Q_NULLPTR;
    QVButtonPanelSetupDialog *m_VButtonPanelSetupDialog = Q_NULLPTR;
    VButtonPanelSettings m_VButtonPanelSettings;
    bool m_restoreMappedWindowOnVButtonSetupClose = false;
    HWND m_pendingRestoreMappedWindowHwnd = NULL;
    HWND m_GlobalMappingBlockedFullscreenHwnd = NULL;
public:
    QMappingSequenceEdit *m_MappingSequenceEdit = Q_NULLPTR;
private:
    int currentFloatingButtonManualHiddenSettingIndex() const;
    quint64 buildFloatingButtonManualHiddenKey(int tabindex, int rowindex) const;
    bool isFloatingButtonManualHidden(quint64 sourceKey) const;
    void setFloatingButtonManualHidden(quint64 sourceKey, bool hidden);
    void clearFloatingButtonManualHiddenForAllSettings(void);
    bool isFloatingButtonMoveArmed(quint64 sourceKey) const;
    bool consumeFloatingButtonMoveArmedState(quint64 sourceKey);
    void armFloatingButtonMoveState(quint64 sourceKey);
    void clearFloatingButtonMoveState(quint64 sourceKey = static_cast<quint64>(-1));
    // Sync group move armed state (parallel to single-button move armed state)
    bool isFloatingButtonSyncGroupMoveArmed(quint64 sourceKey) const;
    bool consumeFloatingButtonSyncGroupMoveArmedState(quint64 sourceKey);
    void armFloatingButtonSyncGroupMoveState(quint64 sourceKey);
    void clearFloatingButtonSyncGroupMoveState();
    void snapshotSyncGroupMembers(const ActiveKeyMappingRowSourceInfo &sourceInfo,
                                  QList<MAP_KEYDATA> *sourceDataList,
                                  int groupId, quint64 excludeKey);
    // Sync group notes serialization (follows saveMacroListToINI pattern)
    void saveSyncGroupNotesToINI(const QString &setting_groupname);
    void loadSyncGroupNotesFromINI(const QString &setting_groupname);

public:
    // Sync group note accessors (used by QFloatingButtonSetupDialog)
    QString getSyncGroupNote(int groupId) const
    {
        return m_FloatingButtonSyncGroupNotes.value(groupId);
    }
    void setSyncGroupNote(int groupId, const QString &note)
    {
        if (note.isEmpty()) {
            m_FloatingButtonSyncGroupNotes.remove(groupId);
        } else {
            m_FloatingButtonSyncGroupNotes[groupId] = note;
        }
    }
    void refreshFloatingButtonPositionForSource(const ActiveKeyMappingRowSourceInfo &sourceInfo);
    void notifySetupDialogOffsetChanged(const ActiveKeyMappingRowSourceInfo &sourceInfo, int xOffset, int yOffset);
    // Drag coordinate label
    void ensureDragCoordinateLabel();
    QPoint calculateDragCoordinateLabelPos(const QPushButton *button) const;
    void updateDragCoordinateLabel(const QPushButton *button, const MAP_KEYDATA &keymapdata);

private:
    QItemSetupDialog *m_ItemSetupDialog;
    QTableSetupDialog *m_TableSetupDialog;
    SettingTransferDialog *m_SettingTransferDialog = Q_NULLPTR;
    QPopupNotification *m_PopupNotification;
    QFloatingIconWindow *m_FloatingIconWindow;
    QHash<quint64, QPushButton*> m_FloatingButtonMap;
    QSet<quint64> m_FloatingButtonLocalPressedRows;
    QHash<int, QSet<quint64>> m_FloatingButtonManualHiddenMap;
    quint64 m_FloatingButtonMoveArmedKey = static_cast<quint64>(-1);
    bool m_FloatingButtonDragging = false;
    quint64 m_FloatingButtonDraggingKey = static_cast<quint64>(-1);
    QPoint m_FloatingButtonDragStartGlobalPos;
    QPoint m_FloatingButtonDragStartWidgetPos;
    // Sync group drag state (parallel to existing single-button drag)
    quint64 m_FloatingButtonSyncGroupMoveArmedKey = static_cast<quint64>(-1);
    QHash<quint64, QPoint> m_FloatingButtonGroupDragStartOffsets;   // sourceKey -> start offset for ALL group members
    QHash<quint64, QPoint> m_FloatingButtonGroupDragStartPositions; // sourceKey -> start widget pos for visible group members
    // Sync group notes: GroupId -> Note text (serialized per-setting via QVariantList)
    QHash<int, QString> m_FloatingButtonSyncGroupNotes;
    QLabel *m_FloatingButtonDragCoordinateLabel = Q_NULLPTR;
    HWND m_FloatingButtonLastTrackHWND = NULL;
    RECT m_FloatingButtonLastTrackClientRect = {};
    mutable QkmAutomation::SafeTabImageSizeCache m_TabImageSizeCache;
#ifdef USE_CUSTOMSTYLE
    CustomSpinBoxStyle *m_CustomSpinBoxStyle = Q_NULLPTR;
#endif
};

class ScopedTrayUpdater {
private:
    QKeyMapper* mapper;
public:
    explicit ScopedTrayUpdater(QKeyMapper* m) : mapper(m) {}
    ~ScopedTrayUpdater() {
        if (mapper) {
            mapper->updateSystemTrayDisplay();
        }
    }
};

#endif // QKEYMAPPER_H
