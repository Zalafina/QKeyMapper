#ifndef QKM_GAMEPAD_TYPES_H
#define QKM_GAMEPAD_TYPES_H

#include <QList>
#include <QMetaType>
#include <QString>
#include <QtGlobal>

#include <cstdint>

enum class QkmGamepadPowerLevel : int
{
    Unknown = 0,
    Empty,
    Low,
    Medium,
    Full,
    Wired
};

inline QString qkmGamepadPowerLevelKey(QkmGamepadPowerLevel level)
{
    switch (level) {
    case QkmGamepadPowerLevel::Wired:
        return QStringLiteral("wired");
    case QkmGamepadPowerLevel::Full:
        return QStringLiteral("full");
    case QkmGamepadPowerLevel::Medium:
        return QStringLiteral("medium");
    case QkmGamepadPowerLevel::Low:
        return QStringLiteral("low");
    case QkmGamepadPowerLevel::Empty:
        return QStringLiteral("empty");
    case QkmGamepadPowerLevel::Unknown:
    default:
        return QStringLiteral("unknown");
    }
}

enum QkmGamepadEventType : int
{
    JoystickEvent       = 0,    // Raw SDL_Joystick event
    GameControllerEvent = 1     // Mapped SDL_Gamepad event
};

enum QkmGamepadTouchpadEventType : int
{
    TouchpadEventDown = 0,
    TouchpadEventMotion,
    TouchpadEventUp,
    TouchpadEventUnknown
};

enum class QkmGamepadSensorType : int
{
    Unknown = 0,
    Accel = 1,
    Gyro = 2
};

struct QkmGamepadDevice
{
    quint32 instanceId = 0;         // SDL_JoystickID (0 = invalid)
    int playerIndex = -1;           // 0..9 or -1 (unassigned/invalid)
    bool isGamepad = false;         // true when opened via SDL_Gamepad; false for raw SDL_Joystick
    QString name;
    QString serial;
    quint16 vendorId = 0;
    quint16 productId = 0;
    int numAxes = 0;
    int numButtons = 0;
    int numPovs = 0;
    QkmGamepadPowerLevel powerLevel = QkmGamepadPowerLevel::Unknown;
    int powerPercent = -1;          // 0..100 or -1 if unavailable
    bool hasGyro = false;
    bool hasAccel = false;
    bool sensorDisabled = false;    // Per-device user toggle (F2)
    bool blacklisted = false;       // Known ViGEm virtual gamepad blacklist match
    bool rawLtRestNearZero = false; // Raw SDL_Joystick axis 4 rests near 0.0 (not -1.0)
    bool rawRtRestNearZero = false; // Raw SDL_Joystick axis 5 rests near 0.0 (not -1.0)
};

struct QkmGamepadPOVEvent
{
    int pov = 0;
    int angle = -1;                 // -1 release, or 0/45/90/135/180/225/270/315
    QkmGamepadDevice device;
};

struct QkmGamepadAxisEvent
{
    int axis = 0;
    qreal value = 0.0;
    QkmGamepadEventType eventType = JoystickEvent;
    QkmGamepadDevice device;
};

struct QkmGamepadButtonEvent
{
    int button = -1;
    bool pressed = false;
    QkmGamepadEventType eventType = JoystickEvent;
    QkmGamepadDevice device;
};

struct QkmGamepadSensorEvent
{
    float gyroX = 0.0f;             // deg/s
    float gyroY = 0.0f;             // deg/s
    float gyroZ = 0.0f;             // deg/s
    float accelX = 0.0f;            // g
    float accelY = 0.0f;            // g
    float accelZ = 0.0f;            // g
    quint64 timestampNs = 0;        // SDL3 hardware sensor_timestamp in nanoseconds
    QkmGamepadSensorType sensorType = QkmGamepadSensorType::Unknown;
    QkmGamepadDevice device;
};

struct QkmGamepadTouchpadEvent
{
    int touchpad = 0;
    int finger = 0;
    qreal x = 0.0;
    qreal y = 0.0;
    qreal pressure = 0.0;
    quint64 timestampMs = 0;        // Milliseconds (converted from SDL3 nanoseconds)
    QkmGamepadTouchpadEventType eventType = TouchpadEventUnknown;
    QkmGamepadDevice device;
};

struct QkmGamepadBatteryEvent
{
    QkmGamepadPowerLevel powerLevel = QkmGamepadPowerLevel::Unknown;
    int powerPercent = -1;
    QkmGamepadDevice device;
};

#ifdef DEBUG_LOGOUT_ON
struct QkmGamepadDiagnosticsStats
{
    quint64 pollCount = 0;
    quint64 updateTotalUs = 0;
    quint64 updateMaxUs = 0;
    quint64 processTotalUs = 0;
    quint64 processMaxUs = 0;
    quint64 totalEventsProcessed = 0;
    quint64 maxBatchEvents = 0;
    quint64 backlogHitCount = 0;
    quint64 peepErrorCount = 0;
    quint64 deviceOpenCount = 0;
    quint64 deviceOpenMaxUs = 0;
    quint64 deviceCloseCount = 0;
    quint64 deviceCloseMaxUs = 0;
    quint64 buttonEdgeCount = 0;
    quint64 sensorSampleCount = 0;
    quint64 reconcileCount = 0;
    quint64 reconcileFailureCount = 0;
    quint64 pollIntervalP50Us = 0;
    quint64 pollIntervalP95Us = 0;
    quint64 pollIntervalP99Us = 0;
    quint64 pollIntervalMaxUs = 0;
};
#endif

Q_DECLARE_METATYPE(QkmGamepadPowerLevel)
Q_DECLARE_METATYPE(QkmGamepadEventType)
Q_DECLARE_METATYPE(QkmGamepadTouchpadEventType)
Q_DECLARE_METATYPE(QkmGamepadSensorType)
Q_DECLARE_METATYPE(QkmGamepadDevice)
Q_DECLARE_METATYPE(QkmGamepadPOVEvent)
Q_DECLARE_METATYPE(QkmGamepadAxisEvent)
Q_DECLARE_METATYPE(QkmGamepadButtonEvent)
Q_DECLARE_METATYPE(QkmGamepadSensorEvent)
Q_DECLARE_METATYPE(QkmGamepadTouchpadEvent)
Q_DECLARE_METATYPE(QkmGamepadBatteryEvent)

#endif // QKM_GAMEPAD_TYPES_H
