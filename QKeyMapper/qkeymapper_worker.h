#ifndef QKEYMAPPER_WORKER_H
#define QKEYMAPPER_WORKER_H

#include <windows.h>
#include <QObject>
#include <QThread>
#include <QHash>
#include <QStringView>
#include <QColor>
#include <QPoint>
#include <QSize>
// #include <QHotkey>
#include <QThreadPool>
#include <QSharedPointer>
#include <QWaitCondition>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QUdpSocket>
#include <QNetworkDatagram>
#ifdef VIGEM_CLIENT_SUPPORT
#include <QTimer>
#endif
#include <QMutex>
#include <QSet>
#include <memory>
#include <unordered_map>
#include "gamepad/qkm_gamepad_manager.h"
#include <orderedmap.h>
#include <GamepadMotion.hpp>
#ifdef VIGEM_CLIENT_SUPPORT
#include <ViGEm/Client.h>
#include <ViGEm/Util.h>
#endif
#ifdef DINPUT_TEST
#include <dinput.h>
#endif
#ifdef FAKERINPUT_SUPPORT
#include <fakerinputclient.h>
#include <QQueue>
#endif

#include <QAtomicInteger>
using QAtomicBool = QAtomicInteger<bool>;

#include "volumecontroller.h"
#include "qkeymapper_constants.h"
#include "qkm_mapping_source_access.h"
#include "qkm_send_input_work.h"

#ifdef FAKERINPUT_SUPPORT
#ifdef FAKERINPUT_EXTRAINFO
// FakerInput ExtraInfo tracking structure for keyboard events
// Used to track extraInfo values for FakerInput-sent keyboard events
// so hook functions can properly identify and handle these events
typedef struct FakerInputKeyboardExtraInfo
{
    quint8 vkeycode;        // Virtual key code
    int keyupdown;          // KEY_DOWN or KEY_UP
    ULONG_PTR extraInfo;    // The extraInfo value to apply
    qint64 timestamp;       // Timestamp when enqueued (ms since epoch)

    FakerInputKeyboardExtraInfo()
        : vkeycode(0)
        , keyupdown(0)
        , extraInfo(0)
        , timestamp(0)
    {}

    FakerInputKeyboardExtraInfo(quint8 vk, int updown, ULONG_PTR info, qint64 ts)
        : vkeycode(vk)
        , keyupdown(updown)
        , extraInfo(info)
        , timestamp(ts)
    {}
} FakerInputKeyboardExtraInfo;

// FakerInput ExtraInfo tracking structure for mouse button events
typedef struct FakerInputMouseButtonExtraInfo
{
    WPARAM wParam;          // Mouse message type (WM_LBUTTONDOWN, etc.)
    WORD xbutton;           // XBUTTON1/XBUTTON2 for X button events, 0 otherwise
    ULONG_PTR extraInfo;    // The extraInfo value to apply
    qint64 timestamp;       // Timestamp when enqueued (ms since epoch)

    FakerInputMouseButtonExtraInfo()
        : wParam(0)
        , xbutton(0)
        , extraInfo(0)
        , timestamp(0)
    {}

    FakerInputMouseButtonExtraInfo(WPARAM wp, WORD xb, ULONG_PTR info, qint64 ts)
        : wParam(wp)
        , xbutton(xb)
        , extraInfo(info)
        , timestamp(ts)
    {}
} FakerInputMouseButtonExtraInfo;

// FakerInput ExtraInfo tracking structure for mouse wheel events
typedef struct FakerInputMouseWheelExtraInfo
{
    WPARAM wParam;          // Mouse message type (WM_MOUSEWHEEL or WM_MOUSEHWHEEL)
    short wheelDelta;       // Wheel delta (positive for up/right, negative for down/left)
    ULONG_PTR extraInfo;    // The extraInfo value to apply
    qint64 timestamp;       // Timestamp when enqueued (ms since epoch)

    FakerInputMouseWheelExtraInfo()
        : wParam(0)
        , wheelDelta(0)
        , extraInfo(0)
        , timestamp(0)
    {}

    FakerInputMouseWheelExtraInfo(WPARAM wp, short delta, ULONG_PTR info, qint64 ts)
        : wParam(wp)
        , wheelDelta(delta)
        , extraInfo(info)
        , timestamp(ts)
    {}
} FakerInputMouseWheelExtraInfo;
#endif // FAKERINPUT_EXTRAINFO
#endif // FAKERINPUT_SUPPORT

bool isKeySequence(const QStringList &mappingkeyslist);
QStringList splitMappingKeyString(const QString &mappingkeystr, int split_type, bool pure_keys = false);
QStringList splitOriginalKeyString(const QString &originalkeystr, bool pure_keys = false);
QString getRealOriginalKey(const QString &original_key);
QStringList expandRepeatKeys(const QStringList &inputKeys, int nesting_level = 0, bool skipOnlyOnce = false, bool collectOnly = false);
QStringList expandMacroKeys(const QStringList &inputKeys, int nesting_level = 0, QSet<QString> *expandingMacros = nullptr, bool skipOnlyOnce = false, bool collectOnly = false);

#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
typedef char16_t* Utf16Pointer;
#else
typedef ushort* Utf16Pointer;
#endif

typedef struct MAP_KEYDATA
{
    double FloatingButton_NormalOpacity;
    double FloatingButton_PressedOpacity;
    double FloatingButton_LockedOpacity;
    double FloatingButton_Opacity;
    QString Original_Key;
    QStringList Mapping_Keys;
    QStringList Pure_MappingKeys;
    QStringList Pure_OriginalKeys;
    QStringList MappingKeys_KeyUp;
    QStringList Pure_MappingKeys_KeyUp;
    QStringList MappingKeys_Comments;      // Per-segment comments, index-aligned with Mapping_Keys
    QStringList MappingKeys_KeyUp_Comments; // Per-segment comments, index-aligned with MappingKeys_KeyUp
    QString Note;
    QString Category;
    QString FloatingButton_Label;
    QString FloatingButton_FontFamily;
    int BurstPressTime;
    int BurstReleaseTime;
    int SendMappingKeyMethod;
    int FixedVKeyCode;
    int Key2Mouse_XSpeed;
    int Key2Mouse_YSpeed;
    int Mouse2vJoy_XSensitivity;
    int Mouse2vJoy_YSensitivity;
    uint LockState;
    int SendTiming;
    int PasteTextMode;
    int RepeatMode;
    int RepeatTimes;
    int Crosshair_CenterSize;
    int Crosshair_CenterOpacity;
    int Crosshair_CrosshairWidth;
    int Crosshair_CrosshairLength;
    int Crosshair_CrosshairOpacity;
    int Crosshair_X_Offset;
    int Crosshair_Y_Offset;
    int FloatingButton_BorderWidth;
    int FloatingButton_HoverEffectStrength;
    int FloatingButton_HoverGlowStrength;
    int FloatingButton_HoverContrastMode;
    int FloatingButton_HoverAnimationDuration;
    int FloatingButton_Width;
    int FloatingButton_Height;
    int FloatingButton_FontSize;
    int FloatingButton_FontWeight;
    int FloatingButton_Radius;
    int FloatingButton_ReferencePoint;
    int FloatingButton_X_Offset;
    int FloatingButton_Y_Offset;
    int FloatingButton_SyncGroupId;  // 0 = no group, 1-999 = sync group ID
    QColor Crosshair_CenterColor;
    QColor Crosshair_CrosshairColor;
    QColor FloatingButton_ButtonColor;
    QColor FloatingButton_PressedColor;
    QColor FloatingButton_LockedColor;
    QColor FloatingButton_TextColor;
    QColor FloatingButton_BorderColor;
    QColor FloatingButton_HoverCustomColor;
    bool Disabled;
    bool Burst;
    bool Lock;
    bool MappingKeyUnlock;
    bool DisableOriginalKeyUnlock;
    bool DisableFnKeySwitch;
    bool CheckCombKeyOrder;
    bool Unbreakable;
    bool PassThrough;
    bool KeySeqHoldDown;
    bool Crosshair_ShowCenter;
    bool Crosshair_ShowTop;
    bool Crosshair_ShowBottom;
    bool Crosshair_ShowLeft;
    bool Crosshair_ShowRight;
    bool FloatingButton_Enable;
    bool FloatingButton_EnableGradientFill;
    bool FloatingButton_EnableHoverAnimation;
    bool FloatingButton_ShowOnMappingStart;
    bool FloatingButton_ShowToolTip;
    bool FloatingButton_SyncPressedLockedState;
    bool FloatingButton_AlwaysOnTop;
    bool FloatingButton_MousePassThrough;
    bool FloatingButton_DragToMove;

    MAP_KEYDATA() :
      FloatingButton_NormalOpacity(QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT)
    , FloatingButton_PressedOpacity(QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT)
    , FloatingButton_LockedOpacity(QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT)
    , FloatingButton_Opacity(QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT)
    , Original_Key()
    , Mapping_Keys()
    , Pure_MappingKeys()
    , Pure_OriginalKeys()
    , MappingKeys_KeyUp()
    , Pure_MappingKeys_KeyUp()
    , Note()
    , Category()
    , FloatingButton_Label()
    , FloatingButton_FontFamily()
    , BurstPressTime(QKeyMapperConstants::BURST_PRESS_TIME_DEFAULT)
    , BurstReleaseTime(QKeyMapperConstants::BURST_RELEASE_TIME_DEFAULT)
    , SendMappingKeyMethod(QKeyMapperConstants::SENDMAPPINGKEY_METHOD_SENDINPUT)
    , FixedVKeyCode(QKeyMapperConstants::FIXED_VIRTUAL_KEY_CODE_NONE)
    , Key2Mouse_XSpeed(QKeyMapperConstants::MOUSE_SPEED_INHERIT)
    , Key2Mouse_YSpeed(QKeyMapperConstants::MOUSE_SPEED_INHERIT)
    , Mouse2vJoy_XSensitivity(QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT)
    , Mouse2vJoy_YSensitivity(QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT)
    , LockState(QKeyMapperConstants::LOCK_STATE_LOCKOFF)
    , SendTiming(QKeyMapperConstants::SENDTIMING_NORMAL)
    , PasteTextMode(QKeyMapperConstants::PASTETEXT_MODE_SHIFTINSERT)
    , RepeatMode(QKeyMapperConstants::REPEAT_MODE_NONE)
    , RepeatTimes(QKeyMapperConstants::REPEAT_TIMES_DEFAULT)
    , Crosshair_CenterSize(QKeyMapperConstants::CROSSHAIR_CENTERSIZE_DEFAULT)
    , Crosshair_CenterOpacity(QKeyMapperConstants::CROSSHAIR_CENTEROPACITY_DEFAULT)
    , Crosshair_CrosshairWidth(QKeyMapperConstants::CROSSHAIR_CROSSHAIRWIDTH_DEFAULT)
    , Crosshair_CrosshairLength(QKeyMapperConstants::CROSSHAIR_CROSSHAIRLENGTH_DEFAULT)
    , Crosshair_CrosshairOpacity(QKeyMapperConstants::CROSSHAIR_CROSSHAIROPACITY_DEFAULT)
    , Crosshair_X_Offset(QKeyMapperConstants::CROSSHAIR_X_OFFSET_DEFAULT)
    , Crosshair_Y_Offset(QKeyMapperConstants::CROSSHAIR_Y_OFFSET_DEFAULT)
    , FloatingButton_BorderWidth(QKeyMapperConstants::FLOATINGBUTTON_BORDER_WIDTH_DEFAULT)
    , FloatingButton_HoverEffectStrength(QKeyMapperConstants::FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_DEFAULT)
    , FloatingButton_HoverGlowStrength(QKeyMapperConstants::FLOATINGBUTTON_HOVER_GLOW_STRENGTH_DEFAULT)
    , FloatingButton_HoverContrastMode(QKeyMapperConstants::FLOATINGBUTTON_HOVER_CONTRASTMODE_DEFAULT)
    , FloatingButton_HoverAnimationDuration(QKeyMapperConstants::FLOATINGBUTTON_HOVER_ANIMATION_DURATION_DEFAULT)
    , FloatingButton_Width(QKeyMapperConstants::FLOATINGBUTTON_WIDTH_DEFAULT)
    , FloatingButton_Height(QKeyMapperConstants::FLOATINGBUTTON_HEIGHT_DEFAULT)
    , FloatingButton_FontSize(QKeyMapperConstants::FLOATINGBUTTON_FONT_SIZE_DEFAULT)
    , FloatingButton_FontWeight(QKeyMapperConstants::FLOATINGBUTTON_FONT_WEIGHT_DEFAULT)
    , FloatingButton_Radius(QKeyMapperConstants::FLOATINGBUTTON_RADIUS_DEFAULT)
    , FloatingButton_ReferencePoint(QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_DEFAULT)
    , FloatingButton_X_Offset(QKeyMapperConstants::FLOATINGBUTTON_X_OFFSET_DEFAULT)
    , FloatingButton_Y_Offset(QKeyMapperConstants::FLOATINGBUTTON_Y_OFFSET_DEFAULT)
    , FloatingButton_SyncGroupId(QKeyMapperConstants::FLOATINGBUTTON_SYNCGROUPID_DEFAULT)
    , Crosshair_CenterColor(QKeyMapperConstants::CROSSHAIR_CENTERCOLOR_DEFAULT)
    , Crosshair_CrosshairColor(QKeyMapperConstants::CROSSHAIR_CROSSHAIRCOLOR_DEFAULT)
    , FloatingButton_ButtonColor(QKeyMapperConstants::FLOATINGBUTTON_BUTTON_COLOR_DEFAULT_QCOLOR)
    , FloatingButton_PressedColor(QKeyMapperConstants::FLOATINGBUTTON_PRESSED_COLOR_DEFAULT_QCOLOR)
    , FloatingButton_LockedColor(QKeyMapperConstants::FLOATINGBUTTON_LOCKED_COLOR_DEFAULT_QCOLOR)
    , FloatingButton_TextColor(QKeyMapperConstants::FLOATINGBUTTON_TEXT_COLOR_DEFAULT_QCOLOR)
    , FloatingButton_BorderColor(QKeyMapperConstants::FLOATINGBUTTON_BORDER_COLOR_DEFAULT_QCOLOR)
    , FloatingButton_HoverCustomColor(QKeyMapperConstants::FLOATINGBUTTON_HOVER_CUSTOM_COLOR_DEFAULT_QCOLOR)
    , Disabled(false)
    , Burst(false)
    , Lock(false)
    , MappingKeyUnlock(false)
    , DisableOriginalKeyUnlock(false)
    , DisableFnKeySwitch(false)
    , CheckCombKeyOrder(true)
    , Unbreakable(false)
    , PassThrough(false)
    , KeySeqHoldDown(false)
    , Crosshair_ShowCenter(true)
    , Crosshair_ShowTop(true)
    , Crosshair_ShowBottom(true)
    , Crosshair_ShowLeft(true)
    , Crosshair_ShowRight(true)
    , FloatingButton_Enable(QKeyMapperConstants::FLOATINGBUTTON_ENABLE_DEFAULT)
    , FloatingButton_EnableGradientFill(QKeyMapperConstants::FLOATINGBUTTON_ENABLEGRADIENTFILL_DEFAULT)
    , FloatingButton_EnableHoverAnimation(QKeyMapperConstants::FLOATINGBUTTON_ENABLEHOVERANIMATION_DEFAULT)
    , FloatingButton_ShowOnMappingStart(QKeyMapperConstants::FLOATINGBUTTON_SHOWONMAPPINGSTART_DEFAULT)
    , FloatingButton_ShowToolTip(QKeyMapperConstants::FLOATINGBUTTON_SHOWTOOLTIP_DEFAULT)
    , FloatingButton_SyncPressedLockedState(QKeyMapperConstants::FLOATINGBUTTON_SYNCPRESSEDLOCKEDSTATE_DEFAULT)
    , FloatingButton_AlwaysOnTop(QKeyMapperConstants::FLOATINGBUTTON_ALWAYSONTOP_DEFAULT)
    , FloatingButton_MousePassThrough(QKeyMapperConstants::FLOATINGBUTTON_MOUSE_PASSTHROUGH_DEFAULT)
    , FloatingButton_DragToMove(QKeyMapperConstants::FLOATINGBUTTON_DRAGTOMOVE_DEFAULT)
    {}

    MAP_KEYDATA(QString originalkey, QString mappingkeys, QString mappingkeys_keyup, QString note, QString category,
                bool disabled,
                bool burst, int burstpresstime, int burstreleasetime,
                bool lock, bool mappingkeys_unlock, bool disable_originalkeyunlock, bool disable_fnkeyswitch,
                int sendmappingkeymethod, int fixedvkeycode,
                bool checkcombkeyorder, bool unbreakable, bool passthrough,
                int sendtiming, int pastetextmode, bool keyseqholddown,
                int repeat_mode, int repeat_times,
                QColor crosshair_centercolor, int crosshair_centersize, int crosshair_centeropacity,
                QColor crosshair_crosshaircolor, int crosshair_crosshairwidth, int crosshair_crosshairlength, int crosshair_crosshairopacity,
                int crosshair_showcenter, int crosshair_showtop, int crosshair_showbottom, int crosshair_showleft, int crosshair_showright,
                int crosshair_x_offset, int crosshair_y_offset)
    {
        Original_Key = originalkey;
        Mapping_Keys = splitMappingKeyString(mappingkeys, QKeyMapperConstants::SPLIT_WITH_NEXT);
        Pure_MappingKeys = splitMappingKeyString(mappingkeys, QKeyMapperConstants::SPLIT_WITH_PLUSANDNEXT, true);
        Pure_MappingKeys.removeDuplicates();
        Pure_OriginalKeys = splitOriginalKeyString(originalkey, true);
        Pure_OriginalKeys.removeDuplicates();
        if (mappingkeys_keyup.isEmpty()) {
            MappingKeys_KeyUp = Mapping_Keys;
            Pure_MappingKeys_KeyUp = Pure_MappingKeys;
        }
        else {
            MappingKeys_KeyUp = splitMappingKeyString(mappingkeys_keyup, QKeyMapperConstants::SPLIT_WITH_NEXT);
            Pure_MappingKeys_KeyUp = splitMappingKeyString(mappingkeys_keyup, QKeyMapperConstants::SPLIT_WITH_PLUSANDNEXT, true);
            Pure_MappingKeys_KeyUp.removeDuplicates();
        }
        Note = note;
        Category = category;
        Disabled = disabled;
        Burst = burst;
        BurstPressTime = burstpresstime;
        BurstReleaseTime = burstreleasetime;
        Lock = lock;
        MappingKeyUnlock = mappingkeys_unlock;
        DisableOriginalKeyUnlock = disable_originalkeyunlock;
        DisableFnKeySwitch = disable_fnkeyswitch;
        SendMappingKeyMethod = sendmappingkeymethod;
        FixedVKeyCode = fixedvkeycode;
        Key2Mouse_XSpeed = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
        Key2Mouse_YSpeed = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
        Mouse2vJoy_XSensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
        Mouse2vJoy_YSensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
        LockState = QKeyMapperConstants::LOCK_STATE_LOCKOFF;
        CheckCombKeyOrder = checkcombkeyorder;
        Unbreakable = unbreakable;
        PassThrough = passthrough;
        SendTiming = sendtiming;
        PasteTextMode = pastetextmode;
        KeySeqHoldDown = keyseqholddown;
        RepeatMode = repeat_mode;
        RepeatTimes = repeat_times;
        Crosshair_CenterColor = crosshair_centercolor;
        Crosshair_CenterSize = crosshair_centersize;
        Crosshair_CenterOpacity = crosshair_centeropacity;
        Crosshair_CrosshairColor = crosshair_crosshaircolor;
        Crosshair_CrosshairWidth = crosshair_crosshairwidth;
        Crosshair_CrosshairLength = crosshair_crosshairlength;
        Crosshair_CrosshairOpacity = crosshair_crosshairopacity;
        Crosshair_ShowCenter = crosshair_showcenter;
        Crosshair_ShowTop = crosshair_showtop;
        Crosshair_ShowBottom = crosshair_showbottom;
        Crosshair_ShowLeft = crosshair_showleft;
        Crosshair_ShowRight = crosshair_showright;
        Crosshair_X_Offset = crosshair_x_offset;
        Crosshair_Y_Offset = crosshair_y_offset;
        FloatingButton_Enable = QKeyMapperConstants::FLOATINGBUTTON_ENABLE_DEFAULT;
        FloatingButton_Label.clear();
        FloatingButton_ButtonColor = QKeyMapperConstants::FLOATINGBUTTON_BUTTON_COLOR_DEFAULT_QCOLOR;
        FloatingButton_PressedColor = QKeyMapperConstants::FLOATINGBUTTON_PRESSED_COLOR_DEFAULT_QCOLOR;
        FloatingButton_LockedColor = QKeyMapperConstants::FLOATINGBUTTON_LOCKED_COLOR_DEFAULT_QCOLOR;
        FloatingButton_TextColor = QKeyMapperConstants::FLOATINGBUTTON_TEXT_COLOR_DEFAULT_QCOLOR;
        FloatingButton_BorderColor = QKeyMapperConstants::FLOATINGBUTTON_BORDER_COLOR_DEFAULT_QCOLOR;
        FloatingButton_BorderWidth = QKeyMapperConstants::FLOATINGBUTTON_BORDER_WIDTH_DEFAULT;
        FloatingButton_EnableGradientFill = QKeyMapperConstants::FLOATINGBUTTON_ENABLEGRADIENTFILL_DEFAULT;
        FloatingButton_EnableHoverAnimation = QKeyMapperConstants::FLOATINGBUTTON_ENABLEHOVERANIMATION_DEFAULT;
        FloatingButton_HoverEffectStrength = QKeyMapperConstants::FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_DEFAULT;
        FloatingButton_HoverGlowStrength = QKeyMapperConstants::FLOATINGBUTTON_HOVER_GLOW_STRENGTH_DEFAULT;
        FloatingButton_HoverContrastMode = QKeyMapperConstants::FLOATINGBUTTON_HOVER_CONTRASTMODE_DEFAULT;
        FloatingButton_HoverCustomColor = QKeyMapperConstants::FLOATINGBUTTON_HOVER_CUSTOM_COLOR_DEFAULT_QCOLOR;
        FloatingButton_HoverAnimationDuration = QKeyMapperConstants::FLOATINGBUTTON_HOVER_ANIMATION_DURATION_DEFAULT;
        FloatingButton_Width = QKeyMapperConstants::FLOATINGBUTTON_WIDTH_DEFAULT;
        FloatingButton_Height = QKeyMapperConstants::FLOATINGBUTTON_HEIGHT_DEFAULT;
        FloatingButton_FontSize = QKeyMapperConstants::FLOATINGBUTTON_FONT_SIZE_DEFAULT;
        FloatingButton_FontWeight = QKeyMapperConstants::FLOATINGBUTTON_FONT_WEIGHT_DEFAULT;
        FloatingButton_FontFamily.clear();
        FloatingButton_Radius = QKeyMapperConstants::FLOATINGBUTTON_RADIUS_DEFAULT;
        FloatingButton_NormalOpacity = QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT;
        FloatingButton_PressedOpacity = QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT;
        FloatingButton_LockedOpacity = QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT;
        FloatingButton_Opacity = QKeyMapperConstants::FLOATINGBUTTON_OPACITY_DEFAULT;
        FloatingButton_ShowOnMappingStart = QKeyMapperConstants::FLOATINGBUTTON_SHOWONMAPPINGSTART_DEFAULT;
        FloatingButton_ShowToolTip = QKeyMapperConstants::FLOATINGBUTTON_SHOWTOOLTIP_DEFAULT;
        FloatingButton_SyncPressedLockedState = QKeyMapperConstants::FLOATINGBUTTON_SYNCPRESSEDLOCKEDSTATE_DEFAULT;
        FloatingButton_AlwaysOnTop = QKeyMapperConstants::FLOATINGBUTTON_ALWAYSONTOP_DEFAULT;
        FloatingButton_MousePassThrough = QKeyMapperConstants::FLOATINGBUTTON_MOUSE_PASSTHROUGH_DEFAULT;
        FloatingButton_ReferencePoint = QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_DEFAULT;
        FloatingButton_X_Offset = QKeyMapperConstants::FLOATINGBUTTON_X_OFFSET_DEFAULT;
        FloatingButton_Y_Offset = QKeyMapperConstants::FLOATINGBUTTON_Y_OFFSET_DEFAULT;
        FloatingButton_DragToMove = QKeyMapperConstants::FLOATINGBUTTON_DRAGTOMOVE_DEFAULT;
        FloatingButton_SyncGroupId = QKeyMapperConstants::FLOATINGBUTTON_SYNCGROUPID_DEFAULT;
        MappingKeys_Comments.clear();
        MappingKeys_KeyUp_Comments.clear();
    }

    bool operator==(const MAP_KEYDATA& other) const
    {
        return ((Original_Key == other.Original_Key)
                && (Mapping_Keys == other.Mapping_Keys)
                && (MappingKeys_KeyUp == other.MappingKeys_KeyUp)
                && (MappingKeys_Comments == other.MappingKeys_Comments)
                && (MappingKeys_KeyUp_Comments == other.MappingKeys_KeyUp_Comments)
                && (Note == other.Note)
                && (Category == other.Category) // Compare new category field
                && (Disabled == other.Disabled)
                && (Burst == other.Burst)
                && (BurstPressTime == other.BurstPressTime)
                && (BurstReleaseTime == other.BurstReleaseTime)
                && (Lock == other.Lock)
                && (MappingKeyUnlock == other.MappingKeyUnlock)
                && (DisableOriginalKeyUnlock == other.DisableOriginalKeyUnlock)
                && (DisableFnKeySwitch == other.DisableFnKeySwitch)
                && (SendMappingKeyMethod == other.SendMappingKeyMethod)
                && (FixedVKeyCode == other.FixedVKeyCode)
                && (Key2Mouse_XSpeed == other.Key2Mouse_XSpeed)
                && (Key2Mouse_YSpeed == other.Key2Mouse_YSpeed)
                && (Mouse2vJoy_XSensitivity == other.Mouse2vJoy_XSensitivity)
                && (Mouse2vJoy_YSensitivity == other.Mouse2vJoy_YSensitivity)
                && (CheckCombKeyOrder == other.CheckCombKeyOrder)
                && (Unbreakable == other.Unbreakable)
                && (PassThrough == other.PassThrough)
                && (SendTiming == other.SendTiming)
                && (PasteTextMode == other.PasteTextMode)
                && (KeySeqHoldDown == other.KeySeqHoldDown)
                && (RepeatMode == other.RepeatMode)
                && (RepeatTimes == other.RepeatTimes)
                && (Crosshair_CenterColor == other.Crosshair_CenterColor)
                && (Crosshair_CenterSize == other.Crosshair_CenterSize)
                && (Crosshair_CenterOpacity == other.Crosshair_CenterOpacity)
                && (Crosshair_CrosshairColor == other.Crosshair_CrosshairColor)
                && (Crosshair_CrosshairWidth == other.Crosshair_CrosshairWidth)
                && (Crosshair_CrosshairLength == other.Crosshair_CrosshairLength)
                && (Crosshair_CrosshairOpacity == other.Crosshair_CrosshairOpacity)
                && (Crosshair_ShowCenter == other.Crosshair_ShowCenter)
                && (Crosshair_ShowTop == other.Crosshair_ShowTop)
                && (Crosshair_ShowBottom == other.Crosshair_ShowBottom)
                && (Crosshair_ShowLeft == other.Crosshair_ShowLeft)
                && (Crosshair_ShowRight == other.Crosshair_ShowRight)
                && (Crosshair_X_Offset == other.Crosshair_X_Offset)
                && (Crosshair_Y_Offset == other.Crosshair_Y_Offset)
                && (FloatingButton_Enable == other.FloatingButton_Enable)
                && (FloatingButton_Label == other.FloatingButton_Label)
                && (FloatingButton_ButtonColor == other.FloatingButton_ButtonColor)
                && (FloatingButton_PressedColor == other.FloatingButton_PressedColor)
                && (FloatingButton_LockedColor == other.FloatingButton_LockedColor)
                && (FloatingButton_TextColor == other.FloatingButton_TextColor)
                && (FloatingButton_BorderColor == other.FloatingButton_BorderColor)
                && (FloatingButton_BorderWidth == other.FloatingButton_BorderWidth)
                && (FloatingButton_EnableGradientFill == other.FloatingButton_EnableGradientFill)
                && (FloatingButton_EnableHoverAnimation == other.FloatingButton_EnableHoverAnimation)
                && (FloatingButton_HoverEffectStrength == other.FloatingButton_HoverEffectStrength)
                && (FloatingButton_HoverGlowStrength == other.FloatingButton_HoverGlowStrength)
                && (FloatingButton_HoverContrastMode == other.FloatingButton_HoverContrastMode)
                && (FloatingButton_HoverCustomColor == other.FloatingButton_HoverCustomColor)
                && (FloatingButton_HoverAnimationDuration == other.FloatingButton_HoverAnimationDuration)
                && (FloatingButton_Width == other.FloatingButton_Width)
                && (FloatingButton_Height == other.FloatingButton_Height)
                && (FloatingButton_FontSize == other.FloatingButton_FontSize)
                && (FloatingButton_FontWeight == other.FloatingButton_FontWeight)
                && (FloatingButton_FontFamily == other.FloatingButton_FontFamily)
                && (FloatingButton_Radius == other.FloatingButton_Radius)
                && (FloatingButton_NormalOpacity == other.FloatingButton_NormalOpacity)
                && (FloatingButton_PressedOpacity == other.FloatingButton_PressedOpacity)
                && (FloatingButton_LockedOpacity == other.FloatingButton_LockedOpacity)
                && (FloatingButton_Opacity == other.FloatingButton_Opacity)
                && (FloatingButton_ShowOnMappingStart == other.FloatingButton_ShowOnMappingStart)
                && (FloatingButton_ShowToolTip == other.FloatingButton_ShowToolTip)
                && (FloatingButton_SyncPressedLockedState == other.FloatingButton_SyncPressedLockedState)
                && (FloatingButton_SyncGroupId == other.FloatingButton_SyncGroupId)
                && (FloatingButton_AlwaysOnTop == other.FloatingButton_AlwaysOnTop)
                && (FloatingButton_MousePassThrough == other.FloatingButton_MousePassThrough)
                && (FloatingButton_ReferencePoint == other.FloatingButton_ReferencePoint)
                && (FloatingButton_X_Offset == other.FloatingButton_X_Offset)
                && (FloatingButton_Y_Offset == other.FloatingButton_Y_Offset)
                && (FloatingButton_DragToMove == other.FloatingButton_DragToMove));
    }

#ifdef DEBUG_LOGOUT_ON
    friend QDebug operator<<(QDebug debug, const MAP_KEYDATA& data)
    {
        QDebugStateSaver saver(debug);
        QString fixedvkeycodeStr = QString("0x%1").arg(QString::number(data.FixedVKeyCode, 16).toUpper(), 2, '0');
        debug.nospace() << "\nMAP_KEYDATA["
                        << "Original_Key:" << data.Original_Key
                        << ", Mapping_Keys:" << data.Mapping_Keys
                        << ", MappingKeys_KeyUp:" << data.MappingKeys_KeyUp
                        << ", MappingKeys_Comments:" << data.MappingKeys_Comments
                        << ", MappingKeys_KeyUp_Comments:" << data.MappingKeys_KeyUp_Comments
                        << ", Note:" << data.Note
                        << ", Category:" << data.Category
                        << ", Disabled:" << data.Disabled
                        << ", Burst:" << data.Burst
                        << ", BurstPressTime:" << data.BurstPressTime
                        << ", BurstReleaseTime:" << data.BurstReleaseTime
                        << ", Lock:" << data.Lock
                        << ", MappingKeyUnlock:" << data.MappingKeyUnlock
                        << ", DisableOriginalKeyUnlock:" << data.DisableOriginalKeyUnlock
                        << ", DisableFnKeySwitch:" << data.DisableFnKeySwitch
                        << ", SendMappingKeyMethod:" << data.SendMappingKeyMethod
                        << ", FixedVKeyCode:" << fixedvkeycodeStr
                        << ", Key2Mouse_XSpeed:" << data.Key2Mouse_XSpeed
                        << ", Key2Mouse_YSpeed:" << data.Key2Mouse_YSpeed
                        << ", LockState:" << data.LockState
                        << ", CheckCombKeyOrder:" << data.CheckCombKeyOrder
                        << ", Unbreakable:" << data.Unbreakable
                        << ", PassThrough:" << data.PassThrough
                        << ", SendTiming:" << data.SendTiming
                        << ", PasteTextMode:" << data.PasteTextMode
                        << ", KeySeqHoldDown:" << data.KeySeqHoldDown
                        << ", RepeatMode:" << data.RepeatMode
                        << ", RepeatTimes:" << data.RepeatTimes
                        << ", Crosshair_CenterColor:" << data.Crosshair_CenterColor
                        << ", Crosshair_CenterSize:" << data.Crosshair_CenterSize
                        << ", Crosshair_CenterOpacity:" << data.Crosshair_CenterOpacity
                        << ", Crosshair_CrosshairColor:" << data.Crosshair_CrosshairColor
                        << ", Crosshair_CrosshairWidth:" << data.Crosshair_CrosshairWidth
                        << ", Crosshair_CrosshairLength:" << data.Crosshair_CrosshairLength
                        << ", Crosshair_CrosshairOpacity:" << data.Crosshair_CrosshairOpacity
                        << ", Crosshair_ShowCenter:" << data.Crosshair_ShowCenter
                        << ", Crosshair_ShowTop:" << data.Crosshair_ShowTop
                        << ", Crosshair_ShowBottom:" << data.Crosshair_ShowBottom
                        << ", Crosshair_ShowLeft:" << data.Crosshair_ShowLeft
                        << ", Crosshair_ShowRight:" << data.Crosshair_ShowRight
                        << ", Crosshair_X_Offset:" << data.Crosshair_X_Offset
                        << ", Crosshair_Y_Offset:" << data.Crosshair_Y_Offset
                        << ", FloatingButton_Enable:" << data.FloatingButton_Enable
                        << ", FloatingButton_Label:" << data.FloatingButton_Label
                        << ", FloatingButton_ButtonColor:" << data.FloatingButton_ButtonColor
                        << ", FloatingButton_PressedColor:" << data.FloatingButton_PressedColor
                        << ", FloatingButton_LockedColor:" << data.FloatingButton_LockedColor
                        << ", FloatingButton_TextColor:" << data.FloatingButton_TextColor
                        << ", FloatingButton_BorderColor:" << data.FloatingButton_BorderColor
                        << ", FloatingButton_BorderWidth:" << data.FloatingButton_BorderWidth
                        << ", FloatingButton_EnableGradientFill:" << data.FloatingButton_EnableGradientFill
                        << ", FloatingButton_EnableHoverAnimation:" << data.FloatingButton_EnableHoverAnimation
                        << ", FloatingButton_HoverEffectStrength:" << data.FloatingButton_HoverEffectStrength
                        << ", FloatingButton_HoverGlowStrength:" << data.FloatingButton_HoverGlowStrength
                        << ", FloatingButton_HoverContrastMode:" << data.FloatingButton_HoverContrastMode
                        << ", FloatingButton_HoverCustomColor:" << data.FloatingButton_HoverCustomColor
                        << ", FloatingButton_HoverAnimationDuration:" << data.FloatingButton_HoverAnimationDuration
                        << ", FloatingButton_Width:" << data.FloatingButton_Width
                        << ", FloatingButton_Height:" << data.FloatingButton_Height
                        << ", FloatingButton_FontSize:" << data.FloatingButton_FontSize
                        << ", FloatingButton_FontWeight:" << data.FloatingButton_FontWeight
                        << ", FloatingButton_FontFamily:" << data.FloatingButton_FontFamily
                        << ", FloatingButton_Radius:" << data.FloatingButton_Radius
                        << ", FloatingButton_NormalOpacity:" << data.FloatingButton_NormalOpacity
                        << ", FloatingButton_PressedOpacity:" << data.FloatingButton_PressedOpacity
                        << ", FloatingButton_LockedOpacity:" << data.FloatingButton_LockedOpacity
                        << ", FloatingButton_Opacity:" << data.FloatingButton_Opacity
                        << ", FloatingButton_ShowOnMappingStart:" << data.FloatingButton_ShowOnMappingStart
                        << ", FloatingButton_ShowToolTip:" << data.FloatingButton_ShowToolTip
                        << ", FloatingButton_SyncPressedLockedState:" << data.FloatingButton_SyncPressedLockedState
                        << ", FloatingButton_AlwaysOnTop:" << data.FloatingButton_AlwaysOnTop
                        << ", FloatingButton_MousePassThrough:" << data.FloatingButton_MousePassThrough
                        << ", FloatingButton_ReferencePoint:" << data.FloatingButton_ReferencePoint
                        << ", FloatingButton_X_Offset:" << data.FloatingButton_X_Offset
                        << ", FloatingButton_Y_Offset:" << data.FloatingButton_Y_Offset
                        << ", FloatingButton_DragToMove:" << data.FloatingButton_DragToMove
                        << "]";
        return debug;
    }
#endif
}MAP_KEYDATA_st;

struct MappingMacroData
{
    QString MappingMacro;
    QString Category;
    QString Note;
    QStringList MacroComments;  // Per-segment comments, index-aligned with MappingMacro segments
};

typedef struct V_KEYCODE
{
    quint8 KeyCode;
    bool ExtenedFlag;

    V_KEYCODE() : KeyCode(0x00), ExtenedFlag(false) {}

    V_KEYCODE(quint8 keycode, bool extenedflag)
    {
        KeyCode = keycode;
        ExtenedFlag = extenedflag;
    }

    bool operator==(const V_KEYCODE& other) const
    {
        return ((KeyCode == other.KeyCode)
                && (ExtenedFlag == other.ExtenedFlag));
    }
}V_KEYCODE_st;

typedef struct V_MOUSECODE
{
    DWORD MouseDownCode;
    DWORD MouseUpCode;
    DWORD MouseXButton;

    V_MOUSECODE() : MouseDownCode(0x0000), MouseUpCode(0x0000), MouseXButton(0x0000) {}

    V_MOUSECODE(DWORD mousedowncode, DWORD mouseupcode, DWORD mousexbutton)
    {
        MouseDownCode = mousedowncode;
        MouseUpCode = mouseupcode;
        MouseXButton = mousexbutton;
    }

    bool operator==(const V_MOUSECODE& other) const
    {
        return ((MouseDownCode == other.MouseDownCode)
                && (MouseUpCode == other.MouseUpCode)
                && (MouseXButton == other.MouseXButton));
    }
}V_MOUSECODE_st;

struct Joystick_AxisState {
    qreal left_x;
    qreal left_y;
    qreal right_x;
    qreal right_y;
    qreal left_trigger;
    qreal right_trigger;
    bool isvirtual;
};

struct RecordKeyData {
    QString keystring;
    int input_type;
    qint64 elapsed_time;

    RecordKeyData() : keystring(), input_type(QKeyMapperConstants::INPUT_INIT), elapsed_time(0) {}

#ifdef DEBUG_LOGOUT_ON
    friend QDebug operator<<(QDebug debug, const RecordKeyData& data)
    {
        QDebugStateSaver saver(debug);
        QString input_type_str;
        if (QKeyMapperConstants::INPUT_INIT == data.input_type) {
			input_type_str = "INPUT_INIT";
		}
		else if (QKeyMapperConstants::INPUT_KEY_UP == data.input_type) {
			input_type_str = "INPUT_KEY_UP";
		}
		else if (QKeyMapperConstants::INPUT_KEY_DOWN == data.input_type) {
			input_type_str = "INPUT_KEY_DOWN";
		}
		else if (QKeyMapperConstants::INPUT_MOUSE_WHEEL == data.input_type) {
			input_type_str = "INPUT_MOUSE_WHEEL";
		}
		else {
			input_type_str = "UNKNOWN_INPUT_TYPE";
		}

        debug.nospace() << "\nRecordKeyData["
                        << "KeyString: " << data.keystring
                        << ", InputType: " << input_type_str
                        << ", ElapsedTime: " << data.elapsed_time << "]";
        return debug;
    }
#endif
};

struct GameControllerSensorData
{
    float gyroX;
    float gyroY;
    float gyroZ;
    float accelX;
    float accelY;
    float accelZ;
    uint64_t timestamp;
};

struct GameControllerTouchpadState
{
    int touchpad;
    int finger;
    bool tracking;
    qreal lastX;
    qreal lastY;
    qreal remainderX;
    qreal remainderY;

    GameControllerTouchpadState()
        : touchpad(-1)
        , finger(-1)
        , tracking(false)
        , lastX(0.0)
        , lastY(0.0)
        , remainderX(0.0)
        , remainderY(0.0)
    {}
};

struct GameControllerTouchpadGestureState
{
    int touchpad;
    int primaryFinger;
    int secondaryFinger;
    bool primaryDown;
    bool secondaryDown;
    bool tapEligible;
    bool twoFingerEligible;
    bool twoFingerTriggered;
    quint64 primaryDownTimestamp;
    quint64 secondFingerDownTimestamp;
    qreal primaryStartX;
    qreal primaryStartY;
    qreal primaryLastX;
    qreal primaryLastY;
    qreal secondaryLastX;
    qreal secondaryLastY;
    qreal tapPathLength;
    qreal twoFingerBaseCenterX;
    qreal twoFingerBaseCenterY;
    qreal twoFingerBaseSpan;

    GameControllerTouchpadGestureState()
        : touchpad(-1)
        , primaryFinger(-1)
        , secondaryFinger(-1)
        , primaryDown(false)
        , secondaryDown(false)
        , tapEligible(false)
        , twoFingerEligible(false)
        , twoFingerTriggered(false)
        , primaryDownTimestamp(0)
        , secondFingerDownTimestamp(0)
        , primaryStartX(0.0)
        , primaryStartY(0.0)
        , primaryLastX(0.0)
        , primaryLastY(0.0)
        , secondaryLastX(0.0)
        , secondaryLastY(0.0)
        , tapPathLength(0.0)
        , twoFingerBaseCenterX(0.0)
        , twoFingerBaseCenterY(0.0)
        , twoFingerBaseSpan(0.0)
    {}
};

struct GameControllerTouchpadTapHistory
{
    int touchpad;
    int finger;
    bool valid;
    quint64 timestamp;
    qreal x;
    qreal y;

    GameControllerTouchpadTapHistory()
        : touchpad(-1)
        , finger(-1)
        , valid(false)
        , timestamp(0)
        , x(0.0)
        , y(0.0)
    {}
};

struct ViGEm_ReportData
{
    XUSB_REPORT xusb_report;
    QAtomicInteger<uint> custom_radius_ls;
    QAtomicInteger<uint> custom_radius_rs;
    QAtomicInteger<uint> custom_radius_ls_up;
    QAtomicInteger<uint> custom_radius_ls_down;
    QAtomicInteger<uint> custom_radius_ls_left;
    QAtomicInteger<uint> custom_radius_ls_right;
    QAtomicInteger<uint> custom_radius_rs_up;
    QAtomicInteger<uint> custom_radius_rs_down;
    QAtomicInteger<uint> custom_radius_rs_left;
    QAtomicInteger<uint> custom_radius_rs_right;
    QAtomicInteger<uint> custom_trigger_lt_max;
    QAtomicInteger<uint> custom_trigger_rt_max;
    QAtomicInteger<int> ls_input_source;
    QAtomicInteger<int> rs_input_source;

    ViGEm_ReportData()
        : xusb_report()
        , custom_radius_ls(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_rs(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_ls_up(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_ls_down(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_ls_left(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_ls_right(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_rs_up(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_rs_down(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_rs_left(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_radius_rs_right(QKeyMapperConstants::VJOY_STICK_RADIUS_MAX)
        , custom_trigger_lt_max(QKeyMapperConstants::VJOY_PUSHLEVEL_MAX)
        , custom_trigger_rt_max(QKeyMapperConstants::VJOY_PUSHLEVEL_MAX)
        , ls_input_source(static_cast<int>(QKeyMapperConstants::VJOY_STICK_INPUT_SOURCE_DEFAULT))
        , rs_input_source(static_cast<int>(QKeyMapperConstants::VJOY_STICK_INPUT_SOURCE_DEFAULT))
    {}
};

struct KeySequenceContext {
    QAtomicInt cancelled{0};
    QStringList heldKeys; // Accessed only by this original key's serial send pool.
    int row = QKeyMapperConstants::INITIAL_ROW_INDEX;
    QList<MAP_KEYDATA> *source = nullptr;
    QSharedPointer<QList<MAP_KEYDATA>> snapshot;
    quint64 ibGeneration = 0;
    quint64 key2MouseSessionEpoch = 0;
};

struct SendInputTaskController {
    QSharedPointer<KeySequenceContext> sequence;
    QSharedPointer<KeySequenceContext> activeSequence;
    QThreadPool *task_threadpool;
    QAtomicInt *task_stop_flag; // NOLINT(clang-analyzer-webkit.NoUncountedMemberChecker)
    QAtomicInt *task_pause_state; // NOLINT(clang-analyzer-webkit.NoUncountedMemberChecker)
    QAtomicInt task_stopping{0};
    QMutex *task_stop_mutex;
    QWaitCondition *task_stop_condition;
    int sendvirtualkey_state;
    int task_rowindex;
    bool task_keyup_sent;
};

struct ParsedRunCommand {
    QString cmdLine;
    bool runWait = false;
    QString workDir;
    QString systemVerb;
    int showCmd = SW_SHOWNORMAL;
};

#ifdef DINPUT_TEST
typedef HRESULT(WINAPI* GetDeviceStateT)(IDirectInputDevice8* pThis, DWORD cbData, LPVOID lpvData);
typedef HRESULT(WINAPI* GetDeviceDataT)(IDirectInputDevice8*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);
#endif

// https://stackoverflow.com/a/4609795
template <typename T>
int sign(T val) {
    return (T(0) < val) - (val < T(0));
}
quint64 qkmCurrentIbInputGeneration();

class SendInputTask : public QRunnable
{
private:
    SendInputWorkItem m_work;

public:
    SendInputTask(int rowindex, const QStringList& inputKeys, int keyupdown, const QString& original_key, int sendmode, int sendvirtualkey_state, QList<MAP_KEYDATA> *keyMappingDataList = Q_NULLPTR, quint64 ibInputGeneration = qkmCurrentIbInputGeneration(), const QSharedPointer<KeySequenceContext> &sequence = {}, quint64 key2MouseSessionEpoch = 0);

    void run() override;

public:
    static void initSendInputTaskControllerMap(void);
    static void clearSendInputTaskControllerMap(void);
    static void clearSendInputTaskControllerThreadPool(void);
    static bool poolsFinished();

public:
    static QMutex s_SendInputTaskControllerMapMutex;
    static QHash<QString, SendInputTaskController> s_SendInputTaskControllerMap;
    static SendInputTaskController s_GlobalSendInputTaskController;

public:
    int m_rowindex;
    QStringList m_inputKeys;
    int m_keyupdown;
    QString m_original_key;
    QString m_real_originalkey;
    int m_sendmode;
    int m_sendvirtualkey_state;

    // Save mapping table pointer to avoid array bounds issues during tab switching
    QList<MAP_KEYDATA> *m_keyMappingDataList = Q_NULLPTR;
    quint64 m_ibInputGeneration = 0;
    quint64 m_key2MouseSessionEpoch = 0;
    QSharedPointer<QList<MAP_KEYDATA>> m_ibInputSnapshot;
    QSharedPointer<KeySequenceContext> m_sequence;
};

struct MouseMoveSpeedOverride
{
    int xSpeed = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
    int ySpeed = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
};

struct Key2MouseActiveEntry
{
    quint64 epoch = 0;
    int rowIndex = QKeyMapperConstants::INITIAL_ROW_INDEX;
    int overrideX = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
    int overrideY = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
};

struct Key2MouseSpeedSpec
{
    int xSpeed = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
    int ySpeed = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
    QString canonicalKey;
};

struct Key2MouseSpeedOverrideEntry
{
    quint64 epoch = 0;
    int rowIndex = QKeyMapperConstants::INITIAL_ROW_INDEX;
    QString canonicalKey;
    int overrideX = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
    int overrideY = QKeyMapperConstants::MOUSE_SPEED_INHERIT;
    bool persistentHold = false;
};

struct Joy2MousePlayerSpeedConfig
{
    MouseMoveSpeedOverride leftOverride;
    MouseMoveSpeedOverride rightOverride;
};

struct Mouse2vJoySensitivityOverride
{
    int xSensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
    int ySensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
};

struct Mouse2vJoySpeedSpec
{
    int xSensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
    int ySensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
    QString canonicalKey;
};

struct Mouse2vJoySpeedOverrideEntry
{
    quint64 epoch = 0;
    int rowIndex = QKeyMapperConstants::INITIAL_ROW_INDEX;
    QString canonicalKey;
    int overrideX = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
    int overrideY = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
    bool persistentHold = false;
};

struct Mouse2vJoyMoveConfigSnapshot
{
    int profileXSensitivity = QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_DEFAULT;
    int profileYSensitivity = QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_DEFAULT;
    bool invertX = false;
    bool invertY = false;
    bool directMode = false;
    int recenterTimeoutMs = QKeyMapperConstants::MOUSE2VJOY_RECENTER_TIMEOUT_DEFAULT;
};

struct Mouse2vJoyDynamicAxisSnapshot
{
    int xSensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
    int ySensitivity = QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT;
};

class QKeyMapper_Worker : public QObject
{
    Q_OBJECT
public:
    explicit QKeyMapper_Worker(QObject *parent = Q_NULLPTR);
    ~QKeyMapper_Worker();

    static QKeyMapper_Worker *getInstance()
    {
        static QKeyMapper_Worker m_instance;
        return &m_instance;
    }

    enum VirtualKeyCode
    {
        VK_0     = 0x30,
        VK_1,   // 0x31
        VK_2,   // 0x32
        VK_3,   // 0x33
        VK_4,   // 0x34
        VK_5,   // 0x35
        VK_6,   // 0x36
        VK_7,   // 0x37
        VK_8,   // 0x38
        VK_9,   // 0x39

        VK_A     = 0x41,
        VK_B,   // 0x42
        VK_C,   // 0x43
        VK_D,   // 0x44
        VK_E,   // 0x45
        VK_F,   // 0x46
        VK_G,   // 0x47
        VK_H,   // 0x48
        VK_I,   // 0x49
        VK_J,   // 0x4A
        VK_K,   // 0x4B
        VK_L,   // 0x4C
        VK_M,   // 0x4D
        VK_N,   // 0x4E
        VK_O,   // 0x4F
        VK_P,   // 0x50
        VK_Q,   // 0x51
        VK_R,   // 0x52
        VK_S,   // 0x53
        VK_T,   // 0x54
        VK_U,   // 0x55
        VK_V,   // 0x56
        VK_W,   // 0x57
        VK_X,   // 0x58
        VK_Y,   // 0x59
        VK_Z    // 0x5A
    };
    Q_ENUM(VirtualKeyCode)

    enum MouseEvent
    {
        EVENT_NONE = 0,
        EVENT_MOUSEMOVE,
        EVENT_LBUTTONDOWN,
        EVENT_LBUTTONUP,
        EVENT_RBUTTONDOWN,
        EVENT_RBUTTONUP,
        EVENT_MBUTTONDOWN,
        EVENT_MBUTTONUP,
        EVENT_X1BUTTONDOWN,
        EVENT_X1BUTTONUP,
        EVENT_X2BUTTONDOWN,
        EVENT_X2BUTTONUP,
        EVENT_MOUSEWHEEL,
        EVENT_MOUSEHWHEEL
    };
    Q_ENUM(MouseEvent)

    enum JoystickButtonCode
    {
        JOYSTICK_BUTTON_0 = 0,
        JOYSTICK_BUTTON_1,
        JOYSTICK_BUTTON_2,
        JOYSTICK_BUTTON_3,
        JOYSTICK_BUTTON_4,
        JOYSTICK_BUTTON_5,
        JOYSTICK_BUTTON_6,
        JOYSTICK_BUTTON_7,
        JOYSTICK_BUTTON_8,
        JOYSTICK_BUTTON_9,
        JOYSTICK_BUTTON_10,
        JOYSTICK_BUTTON_11,
        JOYSTICK_BUTTON_12,
        JOYSTICK_BUTTON_13,
        JOYSTICK_BUTTON_14,
        JOYSTICK_BUTTON_15,
        JOYSTICK_BUTTON_16,
        JOYSTICK_BUTTON_17,
        JOYSTICK_BUTTON_18,
        JOYSTICK_BUTTON_19,
        JOYSTICK_BUTTON_20,
        JOYSTICK_BUTTON_21,
        JOYSTICK_BUTTON_22,
        JOYSTICK_BUTTON_23,
        JOYSTICK_BUTTON_24,
        JOYSTICK_BUTTON_25,
        JOYSTICK_BUTTON_26,
        JOYSTICK_BUTTON_27
    };
    Q_ENUM(JoystickButtonCode)

    enum GameControllerButtonCode
    {
        CONTROLLER_BUTTON_INVALID = -1,
        CONTROLLER_BUTTON_A,
        CONTROLLER_BUTTON_B,
        CONTROLLER_BUTTON_X,
        CONTROLLER_BUTTON_Y,
        CONTROLLER_BUTTON_BACK,
        CONTROLLER_BUTTON_GUIDE,
        CONTROLLER_BUTTON_START,
        CONTROLLER_BUTTON_LEFTSTICK,
        CONTROLLER_BUTTON_RIGHTSTICK,
        CONTROLLER_BUTTON_LEFTSHOULDER,
        CONTROLLER_BUTTON_RIGHTSHOULDER,
        CONTROLLER_BUTTON_DPAD_UP,
        CONTROLLER_BUTTON_DPAD_DOWN,
        CONTROLLER_BUTTON_DPAD_LEFT,
        CONTROLLER_BUTTON_DPAD_RIGHT,
        CONTROLLER_BUTTON_MISC1,    /* Xbox Series X share button, PS5 microphone button, Nintendo Switch Pro capture button, Amazon Luna microphone button */
        CONTROLLER_BUTTON_PADDLE1,  /* Xbox Elite paddle P1 (upper left, facing the back) */
        CONTROLLER_BUTTON_PADDLE2,  /* Xbox Elite paddle P3 (upper right, facing the back) */
        CONTROLLER_BUTTON_PADDLE3,  /* Xbox Elite paddle P2 (lower left, facing the back) */
        CONTROLLER_BUTTON_PADDLE4,  /* Xbox Elite paddle P4 (lower right, facing the back) */
        CONTROLLER_BUTTON_TOUCHPAD, /* PS4/PS5 touchpad button */
        CONTROLLER_BUTTON_MAX
    };
    Q_ENUM(GameControllerButtonCode)

    enum JoystickDPadCode
    {
        JOYSTICK_DPAD_RELEASE = 0,
        JOYSTICK_DPAD_UP,
        JOYSTICK_DPAD_DOWN,
        JOYSTICK_DPAD_LEFT,
        JOYSTICK_DPAD_RIGHT,
        JOYSTICK_DPAD_L_UP,
        JOYSTICK_DPAD_L_DOWN,
        JOYSTICK_DPAD_R_UP,
        JOYSTICK_DPAD_R_DOWN
    };
    Q_ENUM(JoystickDPadCode)

    // enum JoystickTrigger
    // {
    //     JOYSTICK_LEFT_TRIGGER = 0,
    //     JOYSTICK_RIGHT_TRIGGER,
    //     JOYSTICK_LEFT_TRIGGER_LIGHT,
    //     JOYSTICK_RIGHT_TRIGGER_LIGHT
    // };
    // Q_ENUM(JoystickTrigger)

    enum JoystickLStickCode
    {
        JOYSTICK_LS_RELEASE = 0,
        JOYSTICK_LS_UP,
        JOYSTICK_LS_DOWN,
        JOYSTICK_LS_LEFT,
        JOYSTICK_LS_RIGHT,
        JOYSTICK_LS_UP_LIGHT,
        JOYSTICK_LS_DOWN_LIGHT,
        JOYSTICK_LS_LEFT_LIGHT,
        JOYSTICK_LS_RIGHT_LIGHT,
        JOYSTICK_LS_MOUSE,
        JOYSTICK_LS_2VJOY
    };
    Q_ENUM(JoystickLStickCode)

    enum JoystickRStickCode
    {
        JOYSTICK_RS_RELEASE = 0,
        JOYSTICK_RS_UP,
        JOYSTICK_RS_DOWN,
        JOYSTICK_RS_LEFT,
        JOYSTICK_RS_RIGHT,
        JOYSTICK_RS_UP_LIGHT,
        JOYSTICK_RS_DOWN_LIGHT,
        JOYSTICK_RS_LEFT_LIGHT,
        JOYSTICK_RS_RIGHT_LIGHT,
        JOYSTICK_RS_MOUSE,
        JOYSTICK_RS_2VJOY
    };
    Q_ENUM(JoystickRStickCode)

#ifdef FAKERINPUT_SUPPORT
    enum FakerInputClient_ConnectState
    {
        FAKERINPUT_DISCONNECTED = 0,
        FAKERINPUT_CONNECT_FAILED,
        FAKERINPUT_CONNECTING,
        FAKERINPUT_CONNECT_SUCCESS,
    };
    Q_ENUM(FakerInputClient_ConnectState)
#endif

#ifdef VIGEM_CLIENT_SUPPORT
    enum ViGEmClient_ConnectState
    {
        VIGEMCLIENT_DISCONNECTED = 0,
        VIGEMCLIENT_CONNECT_FAILED,
        VIGEMCLIENT_CONNECTING,
        VIGEMCLIENT_CONNECT_SUCCESS,
    };
    Q_ENUM(ViGEmClient_ConnectState)

    enum Mouse2vJoyState
    {
        MOUSE2VJOY_NONE     = 0x00,
        MOUSE2VJOY_LEFT     = 0x01,
        MOUSE2VJOY_RIGHT    = 0x02,
        MOUSE2VJOY_BOTH     = MOUSE2VJOY_LEFT | MOUSE2VJOY_RIGHT,
    };
    Q_ENUM(Mouse2vJoyState)
    Q_DECLARE_FLAGS(Mouse2vJoyStates, Mouse2vJoyState)

    struct Mouse2vJoyData {
        Mouse2vJoyStates states = MOUSE2VJOY_NONE;
        int gamepad_index = 0;
        quint8 left_target_mask = 0;
        quint8 right_target_mask = 0;
        bool hasLeftSensitivity = false;
        bool hasRightSensitivity = false;
        Mouse2vJoySensitivityOverride leftSensitivity;
        Mouse2vJoySensitivityOverride rightSensitivity;

        quint8 effectiveLeftTargetMask() const {
            if (left_target_mask != 0) {
                return left_target_mask;
            }
            if ((states & MOUSE2VJOY_LEFT) != 0
                && gamepad_index >= 0
                && gamepad_index < QKeyMapperConstants::VIRTUAL_GAMEPAD_NUMBER_MAX) {
                return static_cast<quint8>(1u << gamepad_index);
            }
            return 0;
        }

        quint8 effectiveRightTargetMask() const {
            if (right_target_mask != 0) {
                return right_target_mask;
            }
            if ((states & MOUSE2VJOY_RIGHT) != 0
                && gamepad_index >= 0
                && gamepad_index < QKeyMapperConstants::VIRTUAL_GAMEPAD_NUMBER_MAX) {
                return static_cast<quint8>(1u << gamepad_index);
            }
            return 0;
        }

        quint8 allTargetMask() const {
            return static_cast<quint8>(effectiveLeftTargetMask() | effectiveRightTargetMask());
        }

        Mouse2vJoyStates statesForTarget(int targetIndex) const {
            if (targetIndex < 0 || targetIndex >= QKeyMapperConstants::VIRTUAL_GAMEPAD_NUMBER_MAX) {
                return MOUSE2VJOY_NONE;
            }
            const quint8 bit = static_cast<quint8>(1u << targetIndex);
            Mouse2vJoyStates targetStates = MOUSE2VJOY_NONE;
            if ((effectiveLeftTargetMask() & bit) != 0) {
                targetStates |= MOUSE2VJOY_LEFT;
            }
            if ((effectiveRightTargetMask() & bit) != 0) {
                targetStates |= MOUSE2VJOY_RIGHT;
            }
            return targetStates;
        }

#ifdef DEBUG_LOGOUT_ON
        friend QDebug operator<<(QDebug debug, const Mouse2vJoyData& data) {
            QDebugStateSaver saver(debug);
            debug.nospace() << "Mouse2vJoyData("
                            << "gamepad_index:" << data.gamepad_index
                            << ", states:" << data.states
                            << ", leftMask:0x" << Qt::hex << data.effectiveLeftTargetMask()
                            << ", rightMask:0x" << data.effectiveRightTargetMask() << Qt::dec
                            << ", leftSens:(" << data.leftSensitivity.xSensitivity << "," << data.leftSensitivity.ySensitivity << ")"
                            << ", rightSens:(" << data.rightSensitivity.xSensitivity << "," << data.rightSensitivity.ySensitivity << ")"
                            << ")";
            return debug;
        }
#endif
    };

    enum Joy2vJoyTriggerState
    {
        JOY2VJOY_TRIGGER_NONE   = 0,
        JOY2VJOY_TRIGGER_LT     = 1,
        JOY2VJOY_TRIGGER_RT     = 2,
        JOY2VJOY_TRIGGER_LTRT_BOTH = JOY2VJOY_TRIGGER_LT | JOY2VJOY_TRIGGER_RT
    };
    Q_ENUM(Joy2vJoyTriggerState)
    Q_DECLARE_FLAGS(Joy2vJoyTriggerStates, Joy2vJoyTriggerState)

    enum Joy2vJoyLeftStickState
    {
        JOY2VJOY_LS_NONE    = 0,
        JOY2VJOY_LS_2LS     = 1,
        JOY2VJOY_LS_2RS     = 2,
        JOY2VJOY_LS_2LSRS_BOTH = JOY2VJOY_LS_2LS | JOY2VJOY_LS_2RS
    };
    Q_ENUM(Joy2vJoyLeftStickState)
    Q_DECLARE_FLAGS(Joy2vJoyLeftStickStates, Joy2vJoyLeftStickState)

    enum Joy2vJoyRightStickState
    {
        JOY2VJOY_RS_NONE    = 0,
        JOY2VJOY_RS_2LS     = 1,
        JOY2VJOY_RS_2RS     = 2,
        JOY2VJOY_RS_2LSRS_BOTH = JOY2VJOY_RS_2LS | JOY2VJOY_RS_2RS
    };
    Q_ENUM(Joy2vJoyRightStickState)
    Q_DECLARE_FLAGS(Joy2vJoyRightStickStates, Joy2vJoyRightStickState)

    struct Joy2vJoyState {
        quint8 lt_target_mask = 0;
        quint8 rt_target_mask = 0;
        quint8 ls2ls_target_mask = 0;
        quint8 ls2rs_target_mask = 0;
        quint8 rs2ls_target_mask = 0;
        quint8 rs2rs_target_mask = 0;

        bool hasAnyTarget(void) const {
            return (lt_target_mask | rt_target_mask
                    | ls2ls_target_mask | ls2rs_target_mask
                    | rs2ls_target_mask | rs2rs_target_mask) != 0;
        }

        quint8 lsTargetMask(void) const {
            return static_cast<quint8>(ls2ls_target_mask | ls2rs_target_mask);
        }

        quint8 rsTargetMask(void) const {
            return static_cast<quint8>(rs2ls_target_mask | rs2rs_target_mask);
        }

        bool operator==(const Joy2vJoyState &other) const {
            return lt_target_mask == other.lt_target_mask
                && rt_target_mask == other.rt_target_mask
                && ls2ls_target_mask == other.ls2ls_target_mask
                && ls2rs_target_mask == other.ls2rs_target_mask
                && rs2ls_target_mask == other.rs2ls_target_mask
                && rs2rs_target_mask == other.rs2rs_target_mask;
        }

        bool operator!=(const Joy2vJoyState &other) const {
            return !(*this == other);
        }

#ifdef DEBUG_LOGOUT_ON
        friend QDebug operator<<(QDebug debug, const Joy2vJoyState& state) {
            QDebugStateSaver saver(debug);
            debug.nospace() << "Joy2vJoyState("
                            << "lt:" << Qt::hex << Qt::showbase << state.lt_target_mask
                            << ", rt:" << state.rt_target_mask
                            << ", ls2ls:" << state.ls2ls_target_mask
                            << ", ls2rs:" << state.ls2rs_target_mask
                            << ", rs2ls:" << state.rs2ls_target_mask
                            << ", rs2rs:" << state.rs2rs_target_mask
                            << ")";
            return debug;
        }
#endif
    };

    enum GripDetectState
    {
        GRIPDETECT_NONE     = 0,
        GRIPDETECT_BRAKE    = 1,
        GRIPDETECT_ACCEL    = 2,
        GRIPDETECT_BOTH     = GRIPDETECT_BRAKE | GRIPDETECT_ACCEL
    };
    Q_ENUM(GripDetectState)
    Q_DECLARE_FLAGS(GripDetectStates, GripDetectState)
#endif

    enum Joy2MouseState
    {
        JOY2MOUSE_NONE      = 0,
        JOY2MOUSE_LEFT      = 1,
        JOY2MOUSE_RIGHT     = 2,
        JOY2MOUSE_BOTH      = JOY2MOUSE_LEFT | JOY2MOUSE_RIGHT
    };
    Q_ENUM(Joy2MouseState)
    Q_DECLARE_FLAGS(Joy2MouseStates, Joy2MouseState)

    enum Key2MouseDirection
    {
        KEY2MOUSE_DIR_UP    = 0,
        KEY2MOUSE_DIR_DOWN  = 1,
        KEY2MOUSE_DIR_LEFT  = 2,
        KEY2MOUSE_DIR_RIGHT = 3,
        KEY2MOUSE_DIR_COUNT = 4
    };

    using MouseMoveSpeedOverride = ::MouseMoveSpeedOverride;
    using Key2MouseActiveEntry = ::Key2MouseActiveEntry;
    using Key2MouseSpeedSpec = ::Key2MouseSpeedSpec;
    using Key2MouseSpeedOverrideEntry = ::Key2MouseSpeedOverrideEntry;
    using Joy2MousePlayerSpeedConfig = ::Joy2MousePlayerSpeedConfig;
    using Mouse2vJoySensitivityOverride = ::Mouse2vJoySensitivityOverride;
    using Mouse2vJoySpeedSpec = ::Mouse2vJoySpeedSpec;
    using Mouse2vJoySpeedOverrideEntry = ::Mouse2vJoySpeedOverrideEntry;
    using Mouse2vJoyMoveConfigSnapshot = ::Mouse2vJoyMoveConfigSnapshot;
    using Mouse2vJoyDynamicAxisSnapshot = ::Mouse2vJoyDynamicAxisSnapshot;

public slots:
    void sendKeyboardInput(V_KEYCODE vkeycode, int keyupdown);
    void sendMouseClick(V_MOUSECODE vmousecode, int keyupdown);
private:
    HWND findFocusedEditControl(HWND window_hwnd);
    bool verifyClipboardContent(const QString& expectedText, bool fullCompare = false);
    bool setClipboardTextWithVerification(const QString& text, int maxRetries = 3);
    bool restoreClipboardWithVerification(HGLOBAL hOriginalDataCopy, int maxRetries = 3);
    void pasteWithShiftIns(void);
    void pasteWithCtrlV(void);
public:
    void postVirtualKeyCode(HWND hwnd, uint keycode, int keyupdown);
    void sendUnicodeChar(wchar_t aChar);
    void sendText(HWND window_hwnd, const QString& text);
    void pasteText(HWND window_hwnd, const QString& text, int mode = QKeyMapperConstants::PASTETEXT_MODE_SHIFTINSERT);
    void sendWindowMousePointClick(HWND hwnd, const QString &mousebutton, int keyupdown, const QPoint &mousepoint = QPoint(-1, -1));
    void sendWindowMouseMoveToPoint(HWND hwnd, const QPoint &mousepoint = QPoint(-1, -1));
    void postMouseButton(HWND hwnd, const QString &mousebutton, int keyupdown, const QPoint &mousepoint = QPoint(-1, -1));

    // Volume control functions
    void processSetVolumeMapping(const QString& volumeCommand);
    void postMouseWheel(HWND hwnd, const QString &mousewheel);
    void postMouseMove(HWND hwnd, int delta_x, int delta_y);
    void postMouseMoveToPoint(HWND hwnd, const QPoint &mousepoint = QPoint(-1, -1));
    bool sendMouseMove(int delta_x, int delta_y);
    void sendMouseWheel(int wheel_updown);
    void setMouseToScreenCenter(void);
    void setMouseToPoint(POINT point);
    void setMouseToScreenBottomRight(void);
    POINT mousePositionAfterSetMouseToScreenBottomRight(void);
public slots:
    void onMouseMove(int delta_x, int delta_y, int mouse_index, quint64 sessionEpoch = 0);
    // void onMouse2vJoyResetTimeout(void);
public:
    void initMouse2vJoyResetTimerMap(void);
    void stopMouse2vJoyResetTimerMap(void);
    void onMouse2vJoyResetTimeoutForMap(int mouse_index);
#ifdef VIGEM_CLIENT_SUPPORT
    bool isMouse2vJoyResetTimerActive(int mouse_index) const;
#endif
public slots:
    void onKey2MouseCycleTimeout(void);
    void onMouseWheel(int wheel_updown);
    void onSendInputKeys(int rowindex, QStringList inputKeys, int keyupdown, QString original_key, int sendmode, int sendvirtualkey_state, QList<MAP_KEYDATA> *keyMappingDataList, quint64 ibInputGeneration, QSharedPointer<SendInputWorkItem> work = {});
public:
    void sendInputKeys(int rowindex, QStringList inputKeys, int keyupdown, QString original_key, int sendmode, SendInputTaskController controller, QList<MAP_KEYDATA> *keyMappingDataList = Q_NULLPTR, quint64 ibInputGeneration = qkmCurrentIbInputGeneration(), quint64 key2MouseSessionEpoch = 0);
    void cleanupInterruptedKeySequenceState(const QString &normalizedOriginalKey, int rowindex = QKeyMapperConstants::INITIAL_ROW_INDEX, QList<MAP_KEYDATA> *keyMappingDataList = Q_NULLPTR, quint64 ibInputGeneration = 0, const QSharedPointer<KeySequenceContext> &sequence = {});
    // void send_WINplusD(void);
    void sendMousePointClick(QString &mousepoint_str, int keyupdown, int sendmappingkeymethod = QKeyMapperConstants::SENDMAPPINGKEY_METHOD_SENDINPUT, bool ibStopAction=false, quint64 ibInputGeneration=qkmCurrentIbInputGeneration());
    void sendMouseMoveToPoint(QString &mousepoint_str, int sendmappingkeymethod = QKeyMapperConstants::SENDMAPPINGKEY_METHOD_SENDINPUT, bool ibStopAction=false, quint64 ibInputGeneration=qkmCurrentIbInputGeneration());
    void saveMousePosition(void);
    void restoreMousePosition(int sendmappingkeymethod = QKeyMapperConstants::SENDMAPPINGKEY_METHOD_SENDINPUT, bool ibStopAction=false, quint64 ibInputGeneration=qkmCurrentIbInputGeneration());
    // Track pending UI input before the Worker can inspect its source.
    bool queueVButtonKey(const QString &keyName, bool isKeyDown);
    static bool mappingInputEnabled()
    {
        return !s_MappingInputClosed.loadAcquire()
            && s_AtomicHookProcState.loadAcquire() == QKeyMapperConstants::HOOKPROC_STATE_STARTED;
    }

    void emit_sendInputKeysSignal_Wrapper(int rowindex, QStringList &inputKeys, int keyupdown, QString &original_key_unchanged, int sendmode, int sendvirtualkey_state = QKeyMapperConstants::SENDVIRTUALKEY_STATE_NORMAL, QList<MAP_KEYDATA> *keyMappingDataList = Q_NULLPTR, const QSharedPointer<KeySequenceContext> &sequence = {}, quint64 key2MouseSessionEpoch = 0);

    static quint64 currentKey2MouseSessionEpoch(void)
    {
        return s_Key2MouseSessionEpoch.loadAcquire();
    }
    static quint64 advanceKey2MouseSessionEpoch(bool clearSnapshots = false);
    static void clearKey2MouseActiveState(void);
    static int key2MouseDirectionFromKey(const QString &key);
    static bool isKey2MouseDirectionKey(const QString &key);
    static bool parseKey2MouseSpeedParams(const QString &rawParams, Key2MouseSpeedSpec *outSpec = Q_NULLPTR);
    static bool parseKey2MouseSpeedSpec(const QString &key, Key2MouseSpeedSpec *outSpec = Q_NULLPTR);
    static bool isKey2MouseSpeedKey(const QString &key);
    static bool isJoy2MouseOriginalKey(const QString &originalKey);
    static bool rowContainsKey2MouseDirection(const MAP_KEYDATA &row);
    static bool rowSupportsMouseMoveSpeedOverride(const MAP_KEYDATA &row);
    enum class SpecialVJoyParseStatus : quint8 {
        NotSpecial = 0,
        Valid,
        EmptyToken,
        DuplicateTarget,
        MixedTokens,
        InvalidToken
    };

    struct SpecialVJoyMultiTargetParseResult {
        SpecialVJoyParseStatus status = SpecialVJoyParseStatus::NotSpecial;
        QString baseKey;
        QString invalidToken;
        int duplicateIndex = -1;
        quint8 targetMask = 0;
    };

    using Joy2vJoyMappingParseResult = SpecialVJoyMultiTargetParseResult;
    using Mouse2vJoyMappingParseResult = SpecialVJoyMultiTargetParseResult;

    static const QStringList &joy2vJoyBaseKeys(void);
    static bool isJoy2vJoyBaseKey(const QString &key);
    static const QStringList &mouse2vJoyBaseKeys(void);
    static bool isMouse2vJoyBaseKey(const QString &key);
    static const QStringList &specialVJoyBaseKeys(void);
    static bool isSpecialVJoyBaseKey(const QString &key);
    static bool parseJoy2vJoyOriginalKey(const QString &originalKey, QString *outBaseKey = Q_NULLPTR, int *outPlayerIndex = Q_NULLPTR);
    static bool parseSpecialVJoyOriginalKey(const QString &originalKey, QString *outBaseKey = Q_NULLPTR);
    static SpecialVJoyMultiTargetParseResult parseSpecialVJoyMultiTargetSegment(const QString &mappingSegment, const QStringList &allowedBaseKeys);
    static Joy2vJoyMappingParseResult parseJoy2vJoyMappingSegment(const QString &mappingSegment);
    static Mouse2vJoyMappingParseResult parseMouse2vJoyMappingSegment(const QString &mappingSegment);
    static SpecialVJoyMultiTargetParseResult parseSpecialVJoyMappingSegment(const QString &mappingSegment);

    static bool parseMouse2vJoyOriginalKey(const QString &originalKey, bool *isLeft = Q_NULLPTR, int *mouseIndex = Q_NULLPTR, QString *outBaseKey = Q_NULLPTR);
    static bool isMouse2vJoyOriginalKey(const QString &originalKey);
    static bool rowSupportsMouse2vJoySensitivityOverride(const MAP_KEYDATA &row);
    static bool parseMouse2vJoySpeedParams(const QString &rawParams, Mouse2vJoySpeedSpec *outSpec = Q_NULLPTR);
    static bool parseMouse2vJoySpeedSpec(const QString &key, Mouse2vJoySpeedSpec *outSpec = Q_NULLPTR);
    static bool isMouse2vJoySpeedKey(const QString &key);
    static Mouse2vJoyDynamicAxisSnapshot snapshotMouse2vJoyDynamicAxisOverride(void);
    static void clearMouse2vJoyActiveState(void);
    static bool mouse2vJoyLockCursorEnabled(void);
    static void publishMouse2vJoySessionState(bool enabled, bool hasInitialBaseline = false, const QPoint &initialBaseline = QPoint());
    static bool processLowLevelMouseMoveForMouse2vJoy(const QPoint &pt, int mouseIndex, bool blockMouse, quint64 capturedEpoch, bool &outSwallow, bool &outShouldEmit, QPoint &outDelta, quint64 &outEmitEpoch);
    static bool processInterceptionMouseMoveForMouse2vJoy(int mouseIndex, bool blockMouse, quint64 capturedEpoch, bool &outSwallow, bool &outShouldEmit, quint64 &outEmitEpoch);
    static bool handleMouse2vJoyHoldKeyHookEvent(int keyupdown, quint64 capturedEpoch, bool isCustomKeyEvent, bool &outShouldEmitTimerSignal, bool &outStartTimer, quint64 &outEmitEpoch);

public:
    static void sendBurstKeyDown(const QString &burstKey, bool start);
    static void sendBurstKeyUp(const QString &burstKey, bool stop);
    static void sendBurstKeyDown(int findindex, bool start, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
    static void sendBurstKeyUp(int findindex, bool stop, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
    void sendBurstKeyUpForce(int findindex);
    void sendSpecialVirtualKey(const QString &keycodeString, int keyupdown);
    void sendSpecialVirtualKeyDown(const QString &virtualKey);
    void sendSpecialVirtualKeyUp(const QString &virtualKey);

    void startDataPortListener(void);
    void stopDataPortListener(void);

    void initGamepadMotion(void);
    void setGamepadMotionAutoCalibration(bool enabled, float gyroThreshold, float accelThreshold);
    void buildVButtonOriginalKeysList(const QList<MAP_KEYDATA> &dataList);

#ifdef FAKERINPUT_SUPPORT
public:
    static int FakerInputClient_Alloc(void);
    static int FakerInputClient_Connect(void);
    static void FakerInputClient_Disconnect(void);
    static void FakerInputClient_Free(void);
    static void FakerInputClient_ReleaseAll(void);
    static FakerInputClient_ConnectState FakerInputClient_getConnectState(void);
    static void FakerInputClient_setConnectState(FakerInputClient_ConnectState connectstate);
    static bool FakerInputClient_sendKeyboardInput(quint8 vkeycode, bool extendedFlag, int keyupdown, ULONG_PTR extraInfo = 0);
    static BYTE VirtualKeyCodeToHIDUsageCode(quint8 vkeycode);
    static BYTE VirtualKeyCodeToHIDModifierFlag(quint8 vkeycode);
    static void updateFakerInputStatus(void);

    // FakerInput mouse functions
    static bool FakerInputClient_sendMouseButton(const QString &mouseButton, int keyupdown, ULONG_PTR extraInfo = 0);
    static bool FakerInputClient_sendMouseWheel(const QString &wheelDirection, ULONG_PTR extraInfo = 0);
    static bool FakerInputClient_sendMouseMove(int delta_x, int delta_y, ULONG_PTR extraInfo = 0);
    static bool FakerInputClient_sendAbsoluteMouseButton(const QString &mouseButton, int x, int y, int keyupdown, ULONG_PTR extraInfo = 0);
    static bool FakerInputClient_sendAbsoluteMouseMove(int x, int y, ULONG_PTR extraInfo = 0);
    static BYTE MouseButtonStringToHIDButton(const QString &mouseButton, int keyupdown);
    static bool isFakerInputVirtualKeyInReport(const QString &key);

#ifdef FAKERINPUT_EXTRAINFO
    // FakerInput ExtraInfo queue management functions
    static void clearFakerInputExtraInfoQueues(void);
    static bool matchFakerInputKeyboardExtraInfo(quint8 vkeycode, int keyupdown, ULONG_PTR &outExtraInfo);
    static bool matchFakerInputMouseButtonExtraInfo(WPARAM wParam, WORD xbutton, ULONG_PTR &outExtraInfo);
    static bool matchFakerInputMouseWheelExtraInfo(WPARAM wParam, short wheelDelta, ULONG_PTR &outExtraInfo);
#endif // FAKERINPUT_EXTRAINFO
private:
    static void initVK2HIDCodeMap(void);
    static void resetFakerInputMouseReport(void);
#endif

#ifdef VIGEM_CLIENT_SUPPORT
public:
    static int ViGEmClient_Alloc(void);
    static int ViGEmClient_Connect(void);
    // static int ViGEmClient_Add(void);
    static PVIGEM_TARGET ViGEmClient_AddTarget_byType(const QString &gamepadtype);
    // static void ViGEmClient_Remove(void);
    static void ViGEmClient_RemoveTarget(PVIGEM_TARGET target);
    static void ViGEmClient_RemoveAllTargets(void);
    static void ViGEmClient_Disconnect(void);
    static void ViGEmClient_Free(void);

    static void saveVirtualGamepadList(void);
    static void loadVirtualGamepadList(const QStringList& gamepadlist);

    static void updateViGEmBusStatus(void);
    static void updateLockStatus(void);

    static ViGEmClient_ConnectState ViGEmClient_getConnectState(void);
    static void ViGEmClient_readObservationSnapshot(ViGEmClient_ConnectState &connectStateOut, QList<bool> &targetAttachedOut);
    static void ViGEmClient_setConnectState(ViGEmClient_ConnectState connectstate);

    static void ViGEmClient_PressButton(const QString &joystickButton, int autoAdjust, int gamepad_index, int player_index, QkmGamepadEventType event_type = GameControllerEvent);
    static void ViGEmClient_PressButton(const QString &joystickButton, int autoAdjust, int gamepad_index, int player_index, const QString &runtimeToken, QkmGamepadEventType event_type = GameControllerEvent);
    static void ViGEmClient_ReleaseButton(const QString &joystickButton, int gamepad_index);
    static void ViGEmClient_ReleaseButton(const QString &joystickButton, int gamepad_index, const QString &runtimeToken);
    static void ViGEmClient_MoveStick(const QString &moveKey, int gamepad_index);
    static void ViGEmClient_CheckJoysticksReportData(int gamepad_index, Mouse2vJoyStates stickFilter = MOUSE2VJOY_BOTH);
    static void ViGEmClient_RefreshMaskedState(int gamepad_index);
    static bool isVJoyExclusionKeySupported(const QString &joystickButton, QString *outStickDirection = Q_NULLPTR);
    static bool isVJoyButtonExcluded(int gamepad_index, const QString &joystickButton);
    static bool isVJoyStickDirectionExcluded(int gamepad_index, const QString &stickDirection);
    static void setVJoyExclusionMaskState(int gamepad_index, const QString &joystickButton, bool excluded);
    static void restoreVJoyExcludedKeyOnKeyUp(int gamepad_index, const QString &exclusionKey, QList<MAP_KEYDATA> *keyMappingDataList = Q_NULLPTR);
    static void ViGEmClient_CalculateThumbValue(SHORT* ori_ThumbX, SHORT* ori_ThumbY,
                                               uint radius_up = QKeyMapperConstants::VJOY_STICK_RADIUS_MAX,
                                               uint radius_down = QKeyMapperConstants::VJOY_STICK_RADIUS_MAX,
                                               uint radius_left = QKeyMapperConstants::VJOY_STICK_RADIUS_MAX,
                                               uint radius_right = QKeyMapperConstants::VJOY_STICK_RADIUS_MAX);

    // static Mouse2vJoyStates ViGEmClient_checkMouse2JoystickEnableState(void);
    static QHash<int, Mouse2vJoyData> buildMouse2vJoyEnableStateMapFromList(const QList<MAP_KEYDATA> &mappingList);
    static bool resolveMouse2vJoyTargetForMove(const QHash<int, Mouse2vJoyData> &stateMap, int inputMouseIndex, int &resolvedMouseIndex, Mouse2vJoyData &outEntry);
    static bool computeMouse2vJoyReportUpdate(int delta_x, int delta_y, const Mouse2vJoyData &entry, const Mouse2vJoyMoveConfigSnapshot &config, const Mouse2vJoyDynamicAxisSnapshot &dynamicSnap, ViGEm_ReportData &reportData, Mouse2vJoyStates stickFilter = MOUSE2VJOY_BOTH);
    static void setMouse2vJoyOfflineTestReports(QList<ViGEm_ReportData> *reports);
    static void setViGEmOfflineTestReports(QList<ViGEm_ReportData> *reports,
                                           QList<int> *submitCounts = Q_NULLPTR,
                                           const QList<bool> *targetAvailable = Q_NULLPTR);
    static QHash<int, Joy2vJoyState> buildJoy2vJoyEnableStateMapFromList(const QList<MAP_KEYDATA> &mappingList);
    static bool resolveJoy2vJoyTargetForPlayer(const QHash<int, Joy2vJoyState> &stateMap, int inputPlayerIndex, int &resolvedPlayerIndex, Joy2vJoyState &outState);
    static bool applyJoy2vJoyStickAxisToReport(const Joy2vJoyState &joy2vjoystate, int sticktype, int gamepad_index, const Joystick_AxisState &axisState, ViGEm_ReportData &reportData);
    static bool applyJoy2vJoyTriggerAxisToReport(int autoAdjust, const Joystick_AxisState &axisState, QkmGamepadEventType event_type, ViGEm_ReportData &reportData);
    static void ViGEmClient_UpdateJoy2vJoyTrigger(int autoAdjust, int gamepad_index, const Joystick_AxisState &axisState, QkmGamepadEventType event_type = GameControllerEvent);
    static QHash<int, Mouse2vJoyData> ViGEmClient_checkMouse2JoystickEnableStateMap(void);
    void ViGEmClient_Mouse2JoystickUpdate(int delta_x, int delta_y, int mouse_index, int gamepad_index);
    void ViGEmClient_Mouse2JoystickUpdateForEntry(int delta_x, int delta_y, int mouse_index, const Mouse2vJoyData &entry);
    void ViGEmClient_Joy2vJoystickUpdate(const Joy2vJoyState &joy2vjoystate, int sticktype, int gamepad_index, int player_index);
    void ViGEmClient_Joy2vJoystickUpdate(const Joy2vJoyState &joy2vjoystate, int sticktype, int gamepad_index, const Joystick_AxisState &axisState, int player_index);
    // void ViGEmClient_GamepadReset(void);
    void ViGEmClient_AllGamepadReset(void);
    static void ViGEmClient_GamepadReset_byIndex(int gamepad_index);
    void ViGEmClient_JoysticksReset(int mouse_index, int gamepad_index);
    void ViGEmClient_JoysticksResetForTarget(int gamepad_index, Mouse2vJoyStates resetStates);

private:
    static void updateJoy2vJoyTriggerLocked(int autoAdjust, int gamepad_index, const Joystick_AxisState &axisState, QkmGamepadEventType event_type);
#endif

signals:
    void setKeyHook_Signal(quint64 generation, QSharedPointer<SendInputWorkItem> work);
    void setKeyUnHook_Signal(quint64 generation, QSharedPointer<SendInputWorkItem> work);
    void setKeyMappingRestart_Signal(quint64 generation, QSharedPointer<SendInputWorkItem> work);
    void allMappingKeysReleased_Signal(void);
    void sessionLockStateChanged_Signal(bool locked, QSharedPointer<SendInputWorkItem> work);
    void inputFenceReached_Signal(quint64 generation);
    void sendInputDrainObserved_Signal(quint64 generation, const QString &outcome);
    void ibInputFault_Signal(const QString &detail,quint64 generation=0);
    void ibInputClosed_Signal(bool released, const QString &detail, quint64 generation);
    void ibInputRestarted_Signal(quint64 generation);
    void ibInputStatusChanged_Signal();
    // void startBurstTimer_Signal(const QString &burstKey, int mappingIndex);
    // void stopBurstTimer_Signal(const QString &burstKey, int mappingIndex);
    void startBurstKeyTimer_Signal(const QString &burstKey, int mappingIndex, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
    void stopBurstKeyTimer_Signal(const QString &burstKey, int mappingIndex, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
#if 0
    void sendKeyboardInput_Signal(V_KEYCODE vkeycode, int keyupdown);
    void sendMouseClick_Signal(V_MOUSECODE vmousecode, int keyupdown);
#endif
    void sendInputKeys_Signal(int rowindex, QStringList inputKeys, int keyupdown, QString original_key, int sendmode, int sendvirtualkey_state, QList<MAP_KEYDATA> *keyMappingDataList, quint64 ibInputGeneration, QSharedPointer<SendInputWorkItem> work);
#ifdef VIGEM_CLIENT_SUPPORT
    void onMouseMove_Signal(int delta_x, int delta_y, int mouse_index, quint64 sessionEpoch = 0);
#endif
#if 0
    void onMouseWheel_Signal(int wheel_updown);
#endif
    // void send_WINplusD_Signal(void);
    // void HotKeyTrigger_Signal(const QString &keycodeString, int keyupdown);
#if 0
    void sendSpecialVirtualKey_Signal(const QString &keycodeString, int keyupdown);
#endif
    void startMouse2vJoyResetTimer_Signal(const QString &mouse2joy_keystr, int mouse_index, quint64 sessionEpoch = 0);
    void stopMouse2vJoyResetTimer_Signal(const QString &mouse2joy_keystr, int mouse_index, quint64 sessionEpoch = 0);
    void doFunctionMappingProc_Signal(const QString &func_keystring);
    void mappingKeyRecordStarted_Signal(void);
    void mappingKeyRecordFinished_Signal(const QString &recordText);

    void gameControllerGyroEnabledSwitch_Signal(quint32 instance_id);

    // Signal emitted to show or hide the VButton panel on the main thread (Qt::QueuedConnection)
    void showVButtonPanel_Signal(bool visible);

    // Signal emitted to show or hide all floating buttons on the main thread
    void showAllFloatingButtons_Signal(bool visible);

    // Signal emitted to show or hide a specific floating button resolved by OriginalKey on the main thread
    void showFloatingButtonByOriginalKey_Signal(const QString &originalKey, bool visible);

    // Signal emitted to force-hide all floating buttons when mapping leaves working states
    void autoHideAllFloatingButtonsOnMappingStop_Signal();

    // Signal emitted to update pressed visual state of an existing visible floating button
    void updateFloatingButtonPressedState_Signal(int rowindex, bool pressed);

    // Signal emitted to update lock visual state of an existing floating button
    void updateFloatingButtonLockState_Signal(int rowindex, bool locked);

    // Signal emitted to fully synchronize the VButton panel layout and visibility on the main thread
    void syncVButtonPanel_Signal(bool showPanel);

    // Signal emitted after worker hook/restart is ready, used to apply FloatingButton ShowOnMappingStart in UI thread
    void syncFloatingButtonsOnMappingStart_Signal();

    // Signal emitted when a VButton key's lock state changes (worker -> panel visual sync)
    void vbuttonLockStateChanged_Signal(const QString &keyName, bool isLocked);

    // Signal emitted when all lock states are cleared (mapping restart / hook removed)
    void vbuttonClearAllLockStates_Signal();

    // Signal emitted to suppress a single LButton Down+Up from triggering its mapping
#ifdef VBUTTON_PANEL_DEFENSE
    void suppressLButtonOnce_Signal();
#endif

// protected:
//     void timerEvent(QTimerEvent *event) override;

public:
    struct GamepadRuntimeConfig {
        bool acceptVirtualGamepadInput = false;
        int mouseXSpeed = QKeyMapperConstants::MOUSE_SPEED_DEFAULT;
        int mouseYSpeed = QKeyMapperConstants::MOUSE_SPEED_DEFAULT;
        int mousePollingInterval = QKeyMapperConstants::MOUSE_POLLING_INTERNAL_DEFAULT;
        int gyro2MouseXSource = QKeyMapperConstants::GYRO2MOUSE_MOUSE_X_INPUT_SOURCE_DEFAULT;
        int gyro2MouseYSource = QKeyMapperConstants::GYRO2MOUSE_MOUSE_Y_INPUT_SOURCE_DEFAULT;
        bool gyro2MouseXRevert = false;
        bool gyro2MouseYRevert = false;
        double gyro2MouseXSpeed = QKeyMapperConstants::GYRO2MOUSE_SPEED_DEFAULT;
        double gyro2MouseYSpeed = QKeyMapperConstants::GYRO2MOUSE_SPEED_DEFAULT;
        double gyro2MouseMinThreshold = QKeyMapperConstants::GYRO2MOUSE_MIN_GYRO_THRESHOLD_DEFAULT;
        double gyro2MouseMaxThreshold = QKeyMapperConstants::GYRO2MOUSE_MAX_GYRO_THRESHOLD_DEFAULT;
        double gyro2MouseMinXSensitivity = QKeyMapperConstants::GYRO2MOUSE_MIN_GYRO_SENS_DEFAULT;
        double gyro2MouseMinYSensitivity = QKeyMapperConstants::GYRO2MOUSE_MIN_GYRO_SENS_DEFAULT;
        double gyro2MouseMaxXSensitivity = QKeyMapperConstants::GYRO2MOUSE_MAX_GYRO_SENS_DEFAULT;
        double gyro2MouseMaxYSensitivity = QKeyMapperConstants::GYRO2MOUSE_MAX_GYRO_SENS_DEFAULT;
        double touchpadXSpeed = QKeyMapperConstants::GAMEPAD_TOUCHPAD_SPEED_DEFAULT;
        double touchpadYSpeed = QKeyMapperConstants::GAMEPAD_TOUCHPAD_SPEED_DEFAULT;
        bool touchpadInvertX = false;
        bool touchpadInvertY = false;
        int ltPressThreshold = QKeyMapperConstants::GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT;
        int ltLightPressThreshold = QKeyMapperConstants::GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT;
        int ltReleaseThreshold = QKeyMapperConstants::GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT;
        int rtPressThreshold = QKeyMapperConstants::GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT;
        int rtLightPressThreshold = QKeyMapperConstants::GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT;
        int rtReleaseThreshold = QKeyMapperConstants::GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT;
        int lsPushThreshold = QKeyMapperConstants::GAMEPAD_STICK_PUSH_THRESHOLD_PERCENT_DEFAULT;
        int lsLightPushThreshold = QKeyMapperConstants::GAMEPAD_STICK_LIGHTPUSH_THRESHOLD_PERCENT_DEFAULT;
        int lsReleaseThreshold = QKeyMapperConstants::GAMEPAD_STICK_RELEASE_THRESHOLD_PERCENT_DEFAULT;
        int rsPushThreshold = QKeyMapperConstants::GAMEPAD_STICK_PUSH_THRESHOLD_PERCENT_DEFAULT;
        int rsLightPushThreshold = QKeyMapperConstants::GAMEPAD_STICK_LIGHTPUSH_THRESHOLD_PERCENT_DEFAULT;
        int rsReleaseThreshold = QKeyMapperConstants::GAMEPAD_STICK_RELEASE_THRESHOLD_PERCENT_DEFAULT;
        int mouse2vJoyXSensitivity = QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_DEFAULT;
        int mouse2vJoyYSensitivity = QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_DEFAULT;
        bool mouse2vJoyInvertX = false;
        bool mouse2vJoyInvertY = false;
        int mouse2vJoyRecenterTimeoutMs = QKeyMapperConstants::MOUSE2VJOY_RECENTER_TIMEOUT_DEFAULT;
        bool mouse2vJoyLockCursor = false;
        bool mouse2vJoyDirectMode = false;
    };

    void updateGamepadRuntimeConfig(const GamepadRuntimeConfig &config);
    GamepadRuntimeConfig gamepadRuntimeConfigSnapshot() const;
    size_t gamepadMotionStateBucketCount() const { return m_gamepadMotionStateMap.bucket_count(); }
    static bool computeSafeSensorDeltaSeconds(quint64 currentTimestampNs, quint64 &lastTimestampNsInOut, float &deltaSecondsOut);
    static void accumulateSubpixelDelta(float moveX, float moveY, float &remX, float &remY, int &deltaX, int &deltaY);

public slots:
    void threadStarted(void);
    void threadFinished(void);
    void onGuiFrontendReady(void);
    void stopGamepadInputForShutdown(void);
    void shutdownGamepadManager(void);
    void setWorkerKeyHook(quint64 generation = 0);
    void setWorkerKeyUnHook(quint64 generation = 0);
    void setKeyMappingRestart(quint64 generation);
    void allMappingKeysReleased(void);
    void sessionLockStateChanged(bool locked);
    void reachInputFence(quint64 generation);
    void observeSendInputDrain(quint64 generation, int timeoutMs);
    void setWorkerJoystickCaptureStart(void);
    void setWorkerJoystickCaptureStop(void);
    // void HotKeyHookProc(const QString &keycodeString, int keyupdown);
    QKeyMapper_Worker::GripDetectStates checkGripDetectEnableState(void);
    // Joy2vJoyState checkJoy2vJoyState(void);
    QHash<int, QKeyMapper_Worker::Joy2vJoyState> checkJoy2vJoyEnableStateMap(void);
    void processUdpPendingDatagrams(void);
    void processForzaFormatData(const QByteArray &forzadata);

#ifdef DINPUT_TEST
    void setWorkerDInputKeyHook(HWND hWnd);
    void setWorkerDInputKeyUnHook(void);
#endif
    // void startBurstTimer(const QString &burstKey, int mappingIndex);
    // void stopBurstTimer(const QString &burstKey, int mappingIndex);
    // void onJoystickcountChanged(void);
    void onJoystickAdded(const QkmGamepadDevice &joystick_added);
    void onJoystickRemoved(const QkmGamepadDevice &joystick_removed);
    void onJoystickUpdated(const QkmGamepadDevice &joystick_updated);
    void onJoystickRemapped(const QkmGamepadDevice &joystick_remapped);
    void onJoystickPOVEvent(const QkmGamepadPOVEvent &e);
    void onJoystickAxisEvent(const QkmGamepadAxisEvent &e);
    void onJoystickButtonEvent(const QkmGamepadButtonEvent &e);
    void onJoystickSensorEvent(const QkmGamepadSensorEvent &e);
    void onJoystickTouchpadEvent(const QkmGamepadTouchpadEvent &e);
    void onJoystickBatteryEvent(const QkmGamepadBatteryEvent &e);

    void onGameControllerGyroEnabledSwitch(quint32 instance_id);

    void checkJoystickButtons(const QkmGamepadButtonEvent &e);
    void checkJoystickPOV(const QkmGamepadPOVEvent &e);
    void checkJoystickAxis(const QkmGamepadAxisEvent &e);
    void checkJoystickSensor(const QkmGamepadSensorEvent &e);
    void checkJoystickTouchpad(const QkmGamepadTouchpadEvent &e);

    void startMouse2vJoyResetTimer(const QString &mouse2joy_keystr, int mouse_index_param, quint64 sessionEpoch = 0);
    void stopMouse2vJoyResetTimer(const QString &mouse2joy_keystr, int mouse_index_param, quint64 sessionEpoch = 0);
    // Joy2MouseStates checkJoystick2MouseEnableState(void);
    QHash<int, QKeyMapper_Worker::Joy2MouseStates> checkJoy2MouseEnableStateMap(int &sendMappingKeyMethod);
    bool checkKey2MouseEnableState(int &sendMappingKeyMethod);
    bool checkGyro2MouseEnableState(int &sendMappingKeyMethod);
    bool checkGamepadTouchpadEnableState(void);
    bool checkGamepadTouchpadTapEnableState(void);
    bool checkGamepadTouchpad2FEnableState(void);
    QHash<int, bool> checkGamepadTouchpad2MouseEnableStateMap(int &sendMappingKeyMethod);
    bool checkGyro2MouseMoveActiveState(void);
    void doFunctionMappingProc(const QString &func_keystring);

private:
    void joystickLTRTButtonProc(const QkmGamepadAxisEvent &e);
    void joystickLSHorizontalProc(const QkmGamepadAxisEvent &e);
    void joystickLSVerticalProc(const QkmGamepadAxisEvent &e);
    void joystickRSHorizontalProc(const QkmGamepadAxisEvent &e);
    void joystickRSVerticalProc(const QkmGamepadAxisEvent &e);
    static bool isJoystick2MouseAxisActive(qreal axis_value);
    int  joystickCalculateDelta(qreal axis_value, int Speed_Factor, bool checkJoystick);
    QPoint calculateJoystick2MouseDelta(const Joystick_AxisState &axis_state, bool checkLeftJoystick, bool checkRightJoystick, const GamepadRuntimeConfig &runtimeConfig, const MouseMoveSpeedOverride &leftOverride = {}, const MouseMoveSpeedOverride &rightOverride = {});
    bool sendRelativeMouseMoveByMethod(int delta_x, int delta_y, int sendmappingkeymethod);
    void syncSameTitleWindowsMouseMove(int delta_x, int delta_y, const char *logTag);
    void gyro2MouseMoveProc(quint32 instanceId, const GameControllerSensorData &sensor_data, int sendmappingkeymethod);
    void gamepadTouchpad2MouseMoveProc(const QkmGamepadTouchpadEvent &e, int sendmappingkeymethod, bool suppressMouseMove = false);
    bool handleGamepadTouchpadGesture(const QkmGamepadTouchpadEvent &e);
    bool dispatchTouchpadDerivedKey(const QString &keycodeString, int keyupdown, const QkmGamepadDevice &joystick);
    void clearGamepadTouchpadRuntimeState(void);
    void applyAcceptVirtualGamepadInputTransition(bool acceptVirtual);
    bool isSourceHoldingLogicalKey(quint64 sourceKey, const QString &logicalKey) const;
    void trackAndDispatchSourceKey(const QkmGamepadDevice &device, quint64 sourceKey, const QString &baseKey, int keyupdown);
    void releaseTrackedGamepadInputsForDevice(const QkmGamepadDevice &device, bool removeActiveDevice = true);
    void releaseAllTrackedGamepadInputs(void);
    void clearAllTrackedGamepadInputBookkeeping(void);
    void resetGamepadMotionState(quint32 instanceId);
    void resetAllGamepadMotionStates(void);

public:
    static ULONG_PTR generateUniqueRandomValue(QSet<ULONG_PTR>& existingValues);
    static void generateVirtualInputRandomValues(void);

    static int InterceptionKeyboardHookProc(UINT scan_code, int keyupdown, ULONG_PTR extra_info, bool ExtenedFlag_e0, bool ExtenedFlag_e1, int keyboard_index);
    static int InterceptionMouseHookProc(MouseEvent mouse_event, int delta_x, int delta_y, short delta_wheel, unsigned short flags, ULONG_PTR extra_info, int mouse_index);
    static LRESULT CALLBACK LowLevelKeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK LowLevelMouseHookProc(int nCode, WPARAM wParam, LPARAM lParam);

    static int hookBurstAndLockProc(const QString &keycodeString, int keyupdown);
    static int updatePressedRealKeysList(const QString &keycodeString, int keyupdown);
    static bool isPressedRealKeysContains(const QString &keycodeString);
    static bool isPressedRealKeysRemoveMultiInputContains(const QString &keycodeString);
    static bool isPressedTimedKeysContains(const QString &keycodeString);
    static QStringList getPressedRealKeysListSnapshot(void);
    static QStringList getPressedRealKeysListRemoveMultiInputSnapshot(void);
    static void getPressedRealKeysSnapshots(QStringList &pressedRealKeys, QStringList &pressedRealKeysRemoveMultiInput);
    static bool isPressedLongPressKeysContains(const QString &keycodeString);
    static bool isPressedDoublePressKeysContains(const QString &keycodeString);
    static QStringList getPressedLongPressKeysListSnapshot(void);
    static QStringList getPressedDoublePressKeysListSnapshot(void);
    static bool isPressedVirtualKeysContains(const QString &keycodeString);
    static QStringList getPressedVirtualKeysListSnapshot(void);
    static bool appendPressedVirtualKeyIfAbsent(const QString &keycodeString);
    static void removePressedVirtualKey(const QString &keycodeString);
    static void clearPressedVirtualKeysList(void);
    static void keyRecordStart(void);
    static void keyRecordStart(const QStringList &startKeyUpSkipKeys, const QStringList &stopKeySkipKeys);
    static void keyRecordStop(void);
    static void collectRecordKeysList(bool clicked);
    static void collectRecordKeysList(bool clicked, const QStringList &tailControlKeys);
    static bool updateRecordKeyList(const QString &keycodeString, int input_type);
    static bool matchesBaseOriginalKey(QStringView baseKey,
                                       QStringView keycodeString,
                                       QStringView keycodeStringRemoveMultiInput);
    static bool matchesLongPressOriginalKey(const QString &longPressEntry,
                                            const QString &keycodeString,
                                            const QString &keycodeStringRemoveMultiInput);
    static bool matchesDoublePressOriginalKey(const QString &doublePressEntry,
                                              const QString &keycodeString,
                                              const QString &keycodeStringRemoveMultiInput);
    static bool matchesCombinationKeyToken(const QStringList &combinationKeys,
                                           const QString &keycodeString,
                                           const QString &keycodeStringRemoveMultiInput);
    static bool matchesHotkeyTrigger(const QString &hotkeyString,
                                     const QStringList &pressedRealKeysRemoveMultiInputSnapshot,
                                     const QString &keycodeString,
                                     int keyupdown);
    static bool handleTimedInterceptBeforeCombination(const QString &keycodeString,
                                                      int keyupdown,
                                                      int intercept,
                                                      bool &shouldBlock);
    static bool detectDisplaySwitchKey(const QString &keycodeString, int keyupdown);
    static bool detectMappingSwitchKey(const QString &keycodeString, int keyupdown);
    static bool detectMappingStartKey(const QString &keycodeString, int keyupdown);
    static bool detectMappingStopKey(const QString &keycodeString, int keyupdown);
    static bool detectMappingTableTabHotkeys(const QString &keycodeString, int keyupdown);
    static int detectCombinationKeys(const QString &keycodeString, int keyupdown);
    static bool isKeyOrderIncreasing(const QList<int>& keyorder);
    static void CombinationKeyProc(int rowindex, const QString &keycodeString, int keyupdown, quint64 key2MouseSessionEpoch = 0);
    static bool releaseKeyboardModifiers(const Qt::KeyboardModifiers modifiers, const QString &original_key = QKeyMapperConstants::KEYBOARD_MODIFIERS,const QStringList &mappingkeyslist = QStringList());
    static bool releaseKeyboardModifiersDirect(const Qt::KeyboardModifiers modifiers);
    static void startBurstKeyTimer(const QString &burstKey, int mappingIndex, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
    static void stopBurstKeyTimer(const QString &burstKey, int mappingIndex, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
    void stopBurstKeyTimerForce(const QString &burstKey, int mappingIndex);
    static void resendRealKeyCodeOnStop(int rowindex, bool restart = false, QList<MAP_KEYDATA> *keyMappingDataListForRow = Q_NULLPTR, QList<MAP_KEYDATA> *keyMappingDataListToCheck = Q_NULLPTR);

    static void collectBlockedKeysList(void);
    static QStringList collectCertainMappingDataListBlockedKeysList(QList<MAP_KEYDATA> *keyMappingDataListToCheck);
    static void collectCombinationOriginalKeysList(void);
    static void collectLongPressOriginalKeysMap(void);
    static QHash<QString, int> currentLongPressOriginalKeysMap(void);
    static void sendLongPressTimers(const QString &keycodeString);
    static void clearLongPressTimer(const QString &keycodeString);
    static void removeLongPressTimerOnTimeout(const QString &keycodeStringWithPressTime);
    static void clearAllLongPressTimers(void);
    static int longPressKeyProc(const QString &keycodeString, int keyupdown);
    static void collectDoublePressOriginalKeysMap(void);
    static QHash<QString, int> currentDoublePressOriginalKeysMap(void);
    static int sendDoublePressTimers(const QString &keycodeString);
    static void clearDoublePressTimer(const QString &keycodeString);
    static void removeDoublePressTimerOnTimeout(const QString &keycodeString);
    static void clearAllDoublePressTimers(void);
    static int doublePressKeyProc(const QString &keycodeString, int keyupdown);
    static QString getWindowsKeyName(uint virtualKeyCode);
    static QString getKeycodeStringRemoveMultiInput(const QString &keycodeString);
    static void breakAllRunningKeySequence(void);
    static void breakRunningKeySequence(const QString &originalKey);
    static void pauseRunningKeySequence(const QString &originalKey = QString());
    static void continueRunningKeySequence(const QString &originalKey = QString());
    static void toggleRunningKeySequence(const QString &originalKey = QString());

    static ParsedRunCommand parseRunCommandUserInput(const QString &input);
    // Run an external command with optional wait, working directory, window show mode, and verb.
    // Parameters:
    //   cmdLine  - Command line string (program + arguments, URL, CLSID, etc.)
    //   runWait  - If true, wait until the process finishes
    //   workDir  - Working directory (empty string = current directory)
    //   showCmd  - Window show mode (SW_SHOWNORMAL, SW_SHOWMAXIMIZED, SW_SHOWMINIMIZED, SW_HIDE)
    //   verb     - Shell verb (e.g., "open", "edit", "print"), empty = default verb
    static bool runCommand(const QString &cmdLine,
                           bool runWait = false,
                           const QString &workDir = QString(),
                           int showCmd = SW_SHOWNORMAL,
                           const QString &verb = QString());

public slots:
    static void onLongPressTimeOut(const QString keycodeStringWithPressTime);
    static void onDoublePressTimeOut(const QString keycodeString);
    static void onBurstKeyPressTimeOut(const QString burstKey, int mappingIndex, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
    static void onBurstKeyTimeOut(const QString burstKey, int mappingIndex, QList<MAP_KEYDATA> *keyMappingDataList, quint64 key2MouseSessionEpoch = 0);
    // Trigger a VButton mapping entry by key name (called from the VButton panel via QueuedConnection)
    // isKeyDown=true -> send KEY_DOWN only; isKeyDown=false -> send KEY_UP only
    void triggerVButtonKey(const QString &keyName, bool isKeyDown);

private slots:
    void shutdownSendInputTasks();

private:
    bool JoyStickKeysProc(QString keycodeString, int keyupdown, const QkmGamepadDevice &joystick);
    void pollSendInputDrain();
    void finishSendInputDrain(const QString &outcome);
#ifdef DINPUT_TEST
    static void* HookVTableFunction(void* pVTable, void* fnHookFunc, int nOffset);
    static HRESULT WINAPI hookGetDeviceState(IDirectInputDevice8* pThis, DWORD cbData, LPVOID lpvData);
    static HRESULT WINAPI hookGetDeviceData(IDirectInputDevice8* pThis, DWORD cbObjectData, LPDIDEVICEOBJECTDATA rgdod, LPDWORD pdwInOut, DWORD dwFlags);
#endif

    void initVirtualKeyCodeMap(void);
    void initVirtualMouseButtonMap(void);
    void initMultiKeyboardInputList(void);
    void initMultiMouseInputList(void);
    void initMultiVirtualGamepadInputList(void);
    void initCombinationKeysList(void);
    void initJoystickKeyMap(void);
    void initSpecialOriginalKeysList(void);
    void initSpecialMappingKeysList(void);
    void initSpecialVirtualKeyCodeList(void);
    // void initSkipReleaseModifiersKeysList(void);
#ifdef VIGEM_CLIENT_SUPPORT
    void initViGEmKeyMap(void);
    bool isCursorAtBottomRight(void);
#endif
    void clearAllBurstKeyTimersAndLockKeys(QList<MAP_KEYDATA> *keyMappingDataListToClear = Q_NULLPTR,
                                           QList<MAP_KEYDATA> *keyMappingDataListToCheck = Q_NULLPTR,
                                           QList<int> *restartPressPhaseBurstRows = Q_NULLPTR);
    void clearAllPressedVirtualKeys(void);
    void clearPressedVirtualKeysOfMappingKeys(const QString &mappingkeys, int rowindex,
        SendInputTaskController rowController, QList<MAP_KEYDATA> *keyMappingDataList, quint64 ibInputGeneration);
    void clearPressedVirtualKeysOfMappingKeysWithPendingKeys(const QString &mappingkeys, const QStringList &pendingPressedKeys, int rowindex,
        SendInputTaskController rowController, QList<MAP_KEYDATA> *keyMappingDataList, quint64 ibInputGeneration);
    void clearPressedVirtualKeysOfMappingKeysImpl(const QString &mappingkeys, const QStringList &pendingPressedKeys, bool limitToPendingKeys, int rowindex,
        SendInputTaskController rowController, QList<MAP_KEYDATA> *keyMappingDataList, quint64 ibInputGeneration);
    void clearAllNormalPressedMappingKeys(bool restart = false, QList<MAP_KEYDATA> *keyMappingDataListToCheck = Q_NULLPTR, QList<MAP_KEYDATA> *keyMappingDataListToClear = Q_NULLPTR);
    void clearCustomKeyFlags(bool restart = false);
    void clearAllPressedRealCombinationKeys(void);
    void collectExchangeKeysList(void);
    bool isPressedMappingKeysContains(const QString &key);
    void initGlobalSendInputTaskController(void);
    void resetGlobalSendInputTaskController(void);
    void clearGlobalSendInputTaskController(void);
    void clearGlobalSendInputTaskControllerThreadPool(void);
    void releasePressedRealKeysOfOriginalKeys(void);
    void emitSendOnMappingStartKeys(void);
    void emitSendOnMappingStopKeys(void);
    void emitSendOnSwitchTabKeys(void);

public:
#if 0
    int makeKeySequenceInputarray(QStringList &keyseq_list, INPUT *input_array);
#endif
    void sendKeySequenceList(QStringList &keyseq_list, QString &original_key, int sendmode, int sendvirtualkey_state, QList<MAP_KEYDATA> *keyMappingDataList, const QSharedPointer<KeySequenceContext> &sequence, quint64 key2MouseSessionEpoch = 0);

public:
    static ULONG_PTR VIRTUAL_KEY_SEND;
    static ULONG_PTR VIRTUAL_KEY_SEND_NORMAL;
    static ULONG_PTR VIRTUAL_KEY_SEND_FORCE;
    static ULONG_PTR VIRTUAL_KEY_SEND_MODIFIERS;
    static ULONG_PTR VIRTUAL_KEY_SEND_BURST_TIMEOUT;
    static ULONG_PTR VIRTUAL_KEY_SEND_BURST_STOP;
    static ULONG_PTR VIRTUAL_KEY_SEND_KEYSEQ_NORMAL;
    static ULONG_PTR VIRTUAL_KEY_SEND_KEYSEQ_HOLDDOWN;
    static ULONG_PTR VIRTUAL_KEY_SEND_KEYSEQ_REPEAT;
    static ULONG_PTR VIRTUAL_MOUSE_POINTCLICK;
    static ULONG_PTR VIRTUAL_MOUSE_WHEEL;
    static ULONG_PTR VIRTUAL_KEY_OVERLAY;
    static ULONG_PTR VIRTUAL_RESEND_REALKEY;
    static bool s_isWorkerDestructing;
    static QAtomicInt s_AtomicHookProcState;
    static MappingSourceAccess s_SourceReadAccess;
    static QAtomicBool s_MappingInputClosed;
    static QAtomicBool s_BlockKeyboard;
    static QAtomicBool s_BlockMouse;
    static QAtomicInt s_BlockKeyboardMask;  // bit 0~9 → keyboard device 0~9
    static QAtomicInt s_BlockMouseMask;     // bit 0~9 → mouse device 0~9
    static QAtomicBool s_Mouse2vJoy_Hold;
    static QAtomicBool s_Gyro2Mouse_MoveActive;
    static QAtomicBool s_GamepadTouchpad_Active;
    static QAtomicInt s_GamepadTouchpad_PlayerMask;
    static QAtomicBool s_Crosshair_Normal;
    static QAtomicBool s_Crosshair_TypeA;
    static QAtomicBool s_Key2Mouse_Up;
    static QAtomicBool s_Key2Mouse_Down;
    static QAtomicBool s_Key2Mouse_Left;
    static QAtomicBool s_Key2Mouse_Right;
    static QAtomicInteger<quint64> s_Key2MouseSessionEpoch;
    static QMutex s_Key2MouseStateMutex;
    static QMutex s_Mouse2vJoyStateMutex;
    static QAtomicBool s_Mouse2vJoyHookEnabled;
    static QAtomicBool s_Mouse2vJoySpeedOverrideActive;
    static QAtomicBool s_Mouse2vJoyLockCursor;
#if defined(QKM_LIFECYCLE_TESTING) || defined(QKM_IBINPUT_OUTPUT_PROBE)
    using Mouse2vJoyEntryBarrierHook = void (*)(int stage);
    static std::atomic<Mouse2vJoyEntryBarrierHook> s_Mouse2vJoyEntryBarrierHook;
#endif
    static QAtomicBool s_KeyRecording;
    static qint32 s_LastCarOrdinal;
    static QHash<QString, V_KEYCODE> VirtualKeyCodeMap;
    static QHash<QString, V_MOUSECODE> VirtualMouseButtonMap;
    static QHash<WPARAM, QString> MouseButtonNameMap;
#ifdef MOUSEBUTTON_CONVERT
    static QHash<QString, QString> MouseButtonNameConvertMap;
#endif
    static QStringList MultiKeyboardInputList;
    static QStringList MultiMouseInputList;
    static QStringList MultiVirtualGamepadInputList;
    static QStringList CombinationKeysList;
    static QStringList SpecialOriginalKeysList;
    static QStringList SendOnOriginalKeysList;
    static QStringList SpecialMappingKeysList;
    static QStringList VButtonOriginalKeysList;  // Populated from the active mapping table
    static bool s_vbutton_panel_defaultshow;       // Whether to auto-show VButton panel when mapping starts
#ifdef VBUTTON_PANEL_DEFENSE
    static QAtomicBool s_vbutton_click_suppress;    // Suppress one LButton Down+Up cycle after VButton click
    static HWND s_vbutton_panel_hwnd;               // HWND of the VButton panel for Hook-side bypass
#endif
    static HWND s_point_picker_hwnd;
    static QAtomicInt s_PickPointDragActive;
    static QList<quint8> SpecialVirtualKeyCodeList;
    // static QStringList skipReleaseModifiersKeysList;
    // static QHash<QString, int> JoyStickKeyMap;
    // static QHash<QString, QHotkey*> ShortcutsMap;
#ifdef VIGEM_CLIENT_SUPPORT
    static QHash<QString, XUSB_BUTTON> ViGEmButtonMap;
#endif
    static QStringList pressedRealKeysList;
    static QStringList pressedRealKeysListRemoveMultiInput;
    static QStringList pressedVButtonKeysList;
    static QList<RecordKeyData> recordKeyList;
    static QStringList recordMappingKeysList;
    static QStringList s_KeyRecordPendingStartKeyUpSkipKeys;
    static QStringList s_KeyRecordImmediateStopSkipKeys;
    static QElapsedTimer recordElapsedTimer;
    // static QStringList pressedCombinationRealKeysList;
    static QStringList pressedVirtualKeysList;
    static QStringList pressedLongPressKeysList;
    static QStringList pressedDoublePressKeysList;
    static QList<QList<quint8>> pressedMultiKeyboardVKeyCodeList;
    static QStringList s_runningKeySequenceOrikeyList;
    // static QStringList pressedShortcutKeysList;
    static QStringList combinationOriginalKeysList;
    static QStringList blockedKeysList;
    static QHash<QString, QList<int>> longPressOriginalKeysMap;
    // LongPress/DoublePress timers are managed via token-based state (no QTimer* stored)
    static QHash<QString, int> doublePressOriginalKeysMap;
    static QHash<QString, QTimer*> s_BurstKeyTimerMap;
    static QHash<QString, QTimer*> s_BurstKeyPressTimerMap;
    static QHash<QString, int> s_KeySequenceRepeatCount;
    static QHash<QString, QStringList> s_OnlyOnceFilteredCache;
#ifdef VIGEM_CLIENT_SUPPORT
    static QList<OrderedMap<QString, BYTE>> pressedvJoyLStickKeysList;
    static QList<OrderedMap<QString, BYTE>> pressedvJoyRStickKeysList;
    static QList<QStringList> pressedvJoyButtonsList;
    static QList<QStringList> s_vJoyExcludedButtonsList;
    static QList<QStringList> s_vJoyExcludedLStickDirectionsList;
    static QList<QStringList> s_vJoyExcludedRStickDirectionsList;
#endif
    static QHash<QString, QStringList> pressedMappingKeysMap;
    static QMutex s_PressedMappingKeysMapMutex;
    static QMutex s_PressedVButtonKeysListMutex;
    static QHash<QString, int> pressedLockKeysMap;
    static QStringList exchangeKeysList;
    static QMutex s_BurstKeyTimerMutex;
#ifdef DINPUT_TEST
    static GetDeviceStateT FuncPtrGetDeviceState;
    static GetDeviceDataT FuncPtrGetDeviceData;
    static int dinput_timerid;
#endif
#ifdef FAKERINPUT_SUPPORT
    static pfakerinput_client s_FakerInputClient;
    static FakerInputClient_ConnectState s_FakerInputClient_ConnectState;
    static QMutex s_FakerInputClient_Mutex;
    static BYTE s_FakerInputKeyboardReport_ShiftFlags;
    static BYTE s_FakerInputKeyboardReport_KeyCodes[KBD_KEY_CODES];
    static QHash<quint8, BYTE> s_VK2HIDCodeMap;
    static QHash<quint8, BYTE> s_VK2HIDModifierMap;
    // FakerInput mouse report state
    static BYTE s_FakerInputMouseReport_Buttons;
#ifdef FAKERINPUT_EXTRAINFO
    // FakerInput ExtraInfo tracking FIFO queues for cross-thread communication
    // These queues track sent keys so hook functions can match and apply correct extraInfo
    static QQueue<FakerInputKeyboardExtraInfo> s_FakerInputKeyboardExtraInfoQueue;
    static QMutex s_FakerInputKeyboardExtraInfoQueue_Mutex;
    static QQueue<FakerInputMouseButtonExtraInfo> s_FakerInputMouseButtonExtraInfoQueue;
    static QMutex s_FakerInputMouseButtonExtraInfoQueue_Mutex;
    static QQueue<FakerInputMouseWheelExtraInfo> s_FakerInputMouseWheelExtraInfoQueue;
    static QMutex s_FakerInputMouseWheelExtraInfoQueue_Mutex;
#endif // FAKERINPUT_EXTRAINFO
#endif // FAKERINPUT_SUPPORT
#ifdef VIGEM_CLIENT_SUPPORT
    static PVIGEM_CLIENT s_ViGEmClient;
    // static PVIGEM_TARGET s_ViGEmTarget;
    static QList<PVIGEM_TARGET> s_ViGEmTargetList;
    static ViGEmClient_ConnectState s_ViGEmClient_ConnectState;
    // static XUSB_REPORT s_ViGEmTarget_Report;
    static QList<ViGEm_ReportData> s_ViGEmTarget_ReportList;
    static QStringList s_VirtualGamepadList;
    static BYTE s_Auto_Brake;
    static BYTE s_Auto_Accel;
    static double s_Auto_Brake_Level;
    static double s_Auto_Accel_Level;
    static BYTE s_last_Auto_Brake;
    static BYTE s_last_Auto_Accel;
    static quint8 s_BrakeSlipOverThresholdFrames;
    static quint8 s_BrakeSlipUnderThresholdFrames;
    static bool s_BrakeSlipConfirmed;
    static quint32 s_LastForzaTimestampMs;
    static bool s_HasLastForzaTimestamp;
    static GripDetectStates s_GripDetect_EnableState;
    // static Joy2vJoyState s_Joy2vJoyState;
    static QHash<int, Joy2vJoyState> s_Joy2vJoy_EnableStateMap;
    static QMutex s_ViGEmClient_Mutex;
    // static QList<QPoint> s_Mouse2vJoy_delta_List;
    // static QPoint s_Mouse2vJoy_delta_interception;
    // static Mouse2vJoyStates s_Mouse2vJoy_EnableState;
    static QHash<int, Mouse2vJoyData> s_Mouse2vJoy_EnableStateMap;
    // static QMutex s_MouseMove_delta_List_Mutex;
#endif

    static bool s_Key2Mouse_EnableState;
    static bool s_GameControllerSensor_EnableState;
    static bool s_GamepadTouchpad_EnableState;
    static bool s_GamepadTouchpadTap_EnableState;
    static bool s_GamepadTouchpad2F_EnableState;
    static bool s_GamepadTouchpad2Mouse_EnableState;
    static QHash<int, bool> s_GamepadTouchpad2Mouse_EnableStateMap;
    // static Joy2MouseStates s_Joy2Mouse_EnableState;
    static QHash<int, Joy2MouseStates> s_Joy2Mouse_EnableStateMap;
    static int s_Key2Mouse_SendMethod;
    static int s_Joy2Mouse_SendMethod;
    static int s_Gyro2Mouse_SendMethod;
    static int s_GamepadTouchpad2Mouse_SendMethod;
    // static Joystick_AxisState s_JoyAxisState;
    static QHash<int, Joystick_AxisState> s_JoyAxisStateMap;
    static int s_LastJoyAxisPlayerIndex;
    static QPoint s_SavedMousePosition;

private:
    HHOOK m_KeyHook;
    HHOOK m_MouseHook;
#ifdef VIGEM_CLIENT_SUPPORT
    POINT m_LastMouseCursorPoint;
#endif
    bool m_JoystickCapture;
#ifdef DINPUT_TEST
    IDirectInput8* m_DirectInput;
#endif
#ifdef VIGEM_CLIENT_SUPPORT
    QHash<int, QTimer*> m_Mouse2vJoyResetTimerMap;
#endif
    QTimer m_Key2MouseCycleTimer;
    QUdpSocket *m_UdpSocket;
//     QHash<QString, int> m_BurstTimerMap;
//     QHash<QString, int> m_BurstKeyUpTimerMap;
// #if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
//     QRecursiveMutex m_BurstTimerMutex;
// #else
//     QMutex m_BurstTimerMutex;
// #endif
    QHash<JoystickButtonCode, QString> m_JoystickButtonMap;
    QHash<GameControllerButtonCode, QString> m_ControllerButtonMap;
    QHash<JoystickDPadCode, QString> m_JoystickDPadMap;
    QHash<JoystickLStickCode, QString> m_JoystickLStickMap;
    QHash<JoystickRStickCode, QString> m_JoystickRStickMap;
    QHash<int, JoystickDPadCode> m_JoystickPOVMap;
    // GamepadMotion stores internal raw pointers (&GyroCalibration, &Settings) set in its constructor,
    // so each instance must be heap-allocated and non-copyable/non-movable to keep those pointers valid.
    struct GamepadMotionRuntimeState {
        GamepadMotion motion;
        quint64 lastTimestampNs = 0;
        float remX = 0.0f;
        float remY = 0.0f;
        bool initialized = false;

        GamepadMotionRuntimeState() = default;
        GamepadMotionRuntimeState(const GamepadMotionRuntimeState &) = delete;
        GamepadMotionRuntimeState &operator=(const GamepadMotionRuntimeState &) = delete;
        GamepadMotionRuntimeState(GamepadMotionRuntimeState &&) = delete;
        GamepadMotionRuntimeState &operator=(GamepadMotionRuntimeState &&) = delete;
    };

    QkmGamepadManager *m_gamepadManager = Q_NULLPTR;
    bool m_guiFrontendReady = false;
    bool m_workerAcceptVirtualGamepadInput = false;
    mutable QMutex m_gamepadConfigMutex;
    GamepadRuntimeConfig m_gamepadRuntimeConfig;
    QHash<quint32, QkmGamepadDevice> m_activeGamepadDevices;
    QHash<quint64, QStringList> m_devicePovPressedDirections;
    QHash<quint64, QHash<QString, QString>> m_sourceHeldLogicalKeys;
    QHash<QString, QSet<quint64>> m_logicalKeyHolders;
    QHash<quint32, QSet<int>> m_deviceNonNeutralAxes;
    QHash<quint32, Joystick_AxisState> m_deviceAxisStateMap;
    std::unordered_map<quint32, std::unique_ptr<GamepadMotionRuntimeState>> m_gamepadMotionStateMap;
    bool m_gamepadMotionAutoCalibrationEnabled = true;
    float m_gamepadMotionGyroThreshold = 0.36f;
    float m_gamepadMotionAccelThreshold = 0.015f;
    QHash<quint32, GameControllerTouchpadState> m_GamepadTouchpadStateMap;
    QHash<quint32, GameControllerTouchpadGestureState> m_GamepadTouchpadGestureStateMap;
    QHash<quint32, GameControllerTouchpadTapHistory> m_GamepadTouchpadTapHistoryMap;
    bool m_ComInitialized = false;
    bool m_sendInputTasksStopping = false;
    QTimer *m_sendInputDrainTimer = nullptr;
    QElapsedTimer m_sendInputDrainElapsed;
    quint64 m_sendInputDrainGeneration = 0;
    quint64 m_lastSendInputDrainGeneration = 0;
    int m_sendInputDrainTimeoutMs = 0;
    bool m_ibInputCloseQueued = false;
    quint64 m_ibInputCloseAckGeneration = 0;
    bool prepareIbInputRun(quint64 generation);
    bool finishIbInputRun(bool notify=true);
    void tryFinishIbInputRun();

    // Volume control instance
    VolumeController m_volumeController;
};

class QKeyMapper_Hook_Proc : public QObject
{
    Q_OBJECT
public:
    explicit QKeyMapper_Hook_Proc(QObject *parent = Q_NULLPTR);
    ~QKeyMapper_Hook_Proc();

    static QKeyMapper_Hook_Proc *getInstance()
    {
        static QKeyMapper_Hook_Proc m_instance;
        return &m_instance;
    }

signals:
    void setKeyHook_Signal(QSharedPointer<SendInputWorkItem> work);
    void setKeyUnHook_Signal(QSharedPointer<SendInputWorkItem> work);
    void setKeyMappingRestart_Signal(QSharedPointer<SendInputWorkItem> work);
    void inputFenceReached_Signal(quint64 generation);

public slots:
    void HookProcThreadStarted(void);
    void HookProcThreadFinished(void);
    void onSetHookProcKeyHook();
    void onSetHookProcKeyUnHook(void);
    void onSetHookProcKeyMappingRestart(void);
    void reachInputFence(quint64 generation);

#ifdef JOYSTICK_EVENTS_TO_HOOKPROC
    void onJoystickPOVEvent(const QkmGamepadPOVEvent &e);
    void onJoystickAxisEvent(const QkmGamepadAxisEvent &e);
    void onJoystickButtonEvent(const QkmGamepadButtonEvent &e);
    void onJoystickSensorEvent(const QkmGamepadSensorEvent &e);
    void onJoystickTouchpadEvent(const QkmGamepadTouchpadEvent &e);
    void onJoystickBatteryEvent(const QkmGamepadBatteryEvent &e);
#endif

public:
    static bool s_LowLevelKeyboardHook_Enable;
    static bool s_LowLevelMouseHook_Enable;

    static HHOOK s_KeyHook;
    static HHOOK s_MouseHook;
};

bool EnablePrivilege(LPCWSTR privilege);
bool DisablePrivilege(LPCWSTR privilege);

#endif // QKEYMAPPER_WORKER_H
