#ifndef QKM_GAMEPAD_MANAGER_H
#define QKM_GAMEPAD_MANAGER_H

#include "qkm_gamepad_types.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>

#include <functional>
#include <vector>

class QTimer;
struct SDL_Gamepad;
struct SDL_Joystick;
union SDL_Event;

class QkmGamepadManager : public QObject
{
    Q_OBJECT

public:
    using VirtualGamepadDetector = std::function<bool(quint16 vendorId, quint16 productId, const QString &serial)>;

    struct MappingLoadStats
    {
        bool fileFound = false;
        int addedCount = 0;
        int updatedCount = 0;
        int skippedExistingCount = 0;
        int skippedOtherPlatformCount = 0;
        int skippedInvalidCount = 0;
    };

    // Per-device GYRO/ACCEL same-sensor_timestamp pairer (handles SDL3 HIDAPI GYRO-before-ACCEL
    // delivery while providing bounded fallback when ACCEL is absent or delayed).
    struct SensorFramePairer
    {
        bool hasPendingGyro = false;
        float pendingGyro[3] = {0.0f, 0.0f, 0.0f};
        quint64 pendingGyroTimestampNs = 0;
        int pendingGyroPollAge = 0;

        bool hasLastAccel = false;
        float lastAccel[3] = {0.0f, 0.0f, 0.0f};
        quint64 lastAccelTimestampNs = 0;

        quint64 lastEmittedTimestampNs = 0;

        void reset();
        int feedAccel(float ax, float ay, float az, quint64 timestampNs,
                      QkmGamepadSensorEvent &outFrame);
        int feedGyro(float gx, float gy, float gz, quint64 timestampNs,
                     bool deviceHasAccel, const float fallbackAccel[3], bool hasFallbackAccel,
                     QkmGamepadSensorEvent outFrames[2]);
        bool flushIfAged(int maxPollAge, const float fallbackAccel[3], bool hasFallbackAccel,
                         QkmGamepadSensorEvent &outFrame);
    };

    explicit QkmGamepadManager(QObject *parent = Q_NULLPTR);
    ~QkmGamepadManager() override;

    // Main-thread SDL3 lifecycle. Never call in configurationOnlyDemo() mode.
    static bool initializeSdlOnMainThread();
    static void shutdownSdlOnMainThread();
    static bool isSdlInitialized();

    // Gamepad mapping database paths & loader helpers (main-thread / SDL-initialized).
    static QString bundledCommunityDatabaseResourcePath();
    static QString externalUserDatabaseFilePath();
    static MappingLoadStats loadGamepadMappingsFromPath(const QString &path, bool supplementOnly);
    static MappingLoadStats lastBundledDatabaseStats();
    static MappingLoadStats lastExternalDatabaseStats();

    // Thread-safe read-only device snapshot for GUI and MCP observation.
    // Never lazy-initializes SDL or touches worker-owned handles.
    static QList<QkmGamepadDevice> deviceSnapshots();

    // Pure helper functions exposed for deterministic unit verification.
    static int mapSdlGamepadButton(int sdlGamepadButton);
    static int mapSdlGamepadAxis(int sdlGamepadAxis);
    static int mapSdlJoystickHatAngle(quint8 sdlHatValue);
    static QkmGamepadPowerLevel mapPowerLevel(int connectionState, int powerState, int percent);
    static quint64 nanosecondsToMilliseconds(quint64 timestampNs);
    static int computePollIntervalMs(bool hasEffectiveDevice, bool mappingActive);

    // Worker-thread configuration and control methods.
    void setVirtualGamepadDetector(VirtualGamepadDetector detector);
    void setAcceptVirtualGamepadInput(bool accept);
    void setMappingActive(bool active);
    void setSensorsEnabled(bool enabled);
    bool toggleDeviceSensorDisabled(quint32 instanceId);

    void startPolling();
    void stopPolling();
    void stopAndCloseAll();
    void pollNow();
    void reconcileDevicesNow();

    int currentPollIntervalMs() const { return m_currentPollIntervalMs; }
    bool isPolling() const { return m_pollingActive; }

#ifdef DEBUG_LOGOUT_ON
    QkmGamepadDiagnosticsStats diagnosticsStats() const;
    void logDiagnosticsSummary(const char *reason);
#endif

signals:
    void deviceAdded(const QkmGamepadDevice &device);
    void deviceRemoved(const QkmGamepadDevice &device);
    void deviceUpdated(const QkmGamepadDevice &device);
    void deviceRemapped(const QkmGamepadDevice &device);
    void povEvent(const QkmGamepadPOVEvent &event);
    void axisEvent(const QkmGamepadAxisEvent &event);
    void buttonEvent(const QkmGamepadButtonEvent &event);
    void sensorEvent(const QkmGamepadSensorEvent &event);
    void touchpadEvent(const QkmGamepadTouchpadEvent &event);
    void batteryEvent(const QkmGamepadBatteryEvent &event);

private slots:
    void onPollTimeout();
    void drainBacklog();

private:
    struct RawTriggerAxisCalibration
    {
        bool probedInitial = false;
        bool confirmedNegOne = false; // Observed <= -0.85 before zero-rest confirmation -> confirmed legacy -1..+1
        bool confirmedZero = false;   // Settled stably near 0.0 -> confirmed zero-centered (tolerates negative travel)
        bool restNearZero = false;
        qreal zeroSettleAnchor = 0.0;
        int zeroSettlePolls = 0;

        void reset();
        bool observeInitial(qreal initVal);
        bool observeSample(qreal val);
        bool observePollTick(qreal currentVal);
    };

    struct InternalDevice
    {
        SDL_Gamepad *gamepad = Q_NULLPTR;       // Owned when non-null
        SDL_Joystick *rawJoystick = Q_NULLPTR;  // Owned ONLY when gamepad == nullptr
        QkmGamepadDevice info;
        SensorFramePairer sensorPairer;
        bool sensorsActive = false;
        RawTriggerAxisCalibration rawLtCal;
        RawTriggerAxisCalibration rawRtCal;
    };

    static SDL_Joystick *activeJoystickHandle(const InternalDevice &dev);
    static void publishSnapshots(const QHash<quint32, InternalDevice> &devices);
    static bool queryFallbackAccel(const InternalDevice &dev, float outAccel[3]);
    static bool probeRawTriggerRestState(InternalDevice &dev);
    void updateRawTriggerRestCalibration();
    void emitPairedSensorFrame(const InternalDevice &dev, QkmGamepadSensorEvent &frame);
    void flushAgedPendingSensors();

    void pollInternal(bool callUpdateJoysticks);
    bool handleSdlEvent(const SDL_Event &event, bool &reconcileNeeded);
    bool openDevice(quint32 instanceId, bool emitBaseline);
    void closeDevice(quint32 instanceId, bool emitRemoved);
    void handleGamepadAddedEvent(quint32 instanceId);
    void handleGamepadRemovedEvent(quint32 instanceId);
    void handleGamepadRemappedEvent(quint32 instanceId);
    void populateDeviceMetadata(InternalDevice &dev, quint32 instanceId);
    void applySensorState(InternalDevice &dev);
    void emitInitialBaseline(const InternalDevice &dev);
    void refreshAdaptivePollInterval();
    bool hasEffectiveDevice() const;

    QTimer *m_pollTimer = Q_NULLPTR;
    QElapsedTimer m_reconcileTimer;
    QElapsedTimer m_wallJumpTimer;
    QHash<quint32, InternalDevice> m_devices;
    VirtualGamepadDetector m_virtualGamepadDetector;
    bool m_acceptVirtualGamepadInput = false;
    bool m_mappingActive = false;
    bool m_sensorsRequested = false;
    bool m_pollingActive = false;
    bool m_backlogScheduled = false;
    bool m_reconcilePending = false;
    int m_consecutiveBacklogPolls = 0;
    int m_currentPollIntervalMs = 50;

#ifdef DEBUG_LOGOUT_ON
    void recordPollIntervalUs(quint64 intervalUs);
    QElapsedTimer m_lastPollTimer;
    QElapsedTimer m_diagSummaryTimer;
    bool m_hasLastPollTime = false;
    QkmGamepadDiagnosticsStats m_diagStats;
    std::vector<quint64> m_pollIntervalSamplesUs;
    size_t m_pollIntervalWriteIndex = 0;
#endif
};

#endif // QKM_GAMEPAD_MANAGER_H
