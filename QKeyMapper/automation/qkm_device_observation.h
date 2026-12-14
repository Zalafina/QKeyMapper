#ifndef QKM_DEVICE_OBSERVATION_H
#define QKM_DEVICE_OBSERVATION_H

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <functional>
#include <optional>

namespace QkmAutomation {

inline constexpr int MaxDevicesSnapshotBytes = 12 * 1024;
inline constexpr int MaxObservedGamepads = 16;
inline constexpr int MaxDeviceTextCodeUnits = 128;

struct GamepadDeviceSnapshot {
    int index = -1;
    quint32 instanceId = 0;
    int playerIndex = -1;
    // Raw SDL device name is never emitted; only its presence is reported as has_name.
    QString rawName;
    bool hasName = false;
    quint16 vendorId = 0;
    quint16 productId = 0;
    // Static catalog labels looked up strictly by 16-bit VID/PID from bundled usb.ids.
    QString catalogVendorName;
    QString catalogProductName;
    bool hasSerial = false;
    int axesCount = 0;
    int buttonsCount = 0;
    int povsCount = 0;
    QString powerLevel = QStringLiteral("unknown");
    bool hasGyro = false;
    bool hasAccel = false;
    bool sensorDisabled = false;
    bool isVirtualBlacklisted = false;
};

struct GamepadsSnapshot {
    bool sdlInitialized = false;
    QList<GamepadDeviceSnapshot> items;
};

struct VirtualGamepadSlotSnapshot {
    int index = 0;
    QString type;
    bool attached = false;
};

struct ViGEmSnapshot {
    bool compiledSupport = false;
    std::optional<bool> driverInstalled;
    QString connectState = QStringLiteral("disconnected");
    bool available = false;
    bool virtualGamepadEnabled = false;
    bool enableControlAvailable = false;
    bool acceptVirtualGamepadInput = false;
    int maxSlots = 4;
    QList<VirtualGamepadSlotSnapshot> configuredSlots;
};

struct FakerInputSnapshot {
    bool compiledSupport = false;
    std::optional<bool> driverInstalled;
    QString connectState = QStringLiteral("disconnected");
    bool available = false;
};

struct IbInputSummarySnapshot {
    bool compiledSupport = false;
    QString preferredBackend = QStringLiteral("auto");
    QString unavailablePolicy = QStringLiteral("fallback");
    bool connected = false;
    QString actualBackend;
    bool releaseIncomplete = false;
    bool probeActive = false;
};

struct InterceptionDeviceSnapshot {
    int slotIndex = 0;
    int interceptionDeviceId = 0;
    bool populated = false;
    QString rawHardwareId;
    // Untrusted OS/USB descriptors are never emitted; kept only so tests can verify full-payload redaction.
    QString rawDescription;
    QString rawManufacturer;
    QString rawProductName;
    quint16 vendorId = 0;
    quint16 productId = 0;
    // Static catalog labels looked up strictly by 16-bit VID/PID from bundled usb.ids.
    QString catalogVendorName;
    QString catalogProductName;
    bool disabled = false;
};

struct InterceptionSnapshot {
    std::optional<bool> driverFilePresent;
    bool contextLoaded = false;
    bool rebootRequiredFlag = false;
    bool interceptActive = false;
    bool multiInputEnabled = false;
    bool filterKeysEnabled = false;
    bool libusbAvailable = false;
    int keyboardSlotCapacity = 10;
    int mouseSlotCapacity = 10;
    int disabledKeyboardConfigCount = 0;
    int disabledMouseConfigCount = 0;
    std::optional<int> selectedKeyboardIndex;
    std::optional<int> selectedMouseIndex;
    std::optional<int> lastOperatedKeyboardDevice;
    std::optional<int> lastOperatedMouseDevice;
    QList<InterceptionDeviceSnapshot> keyboards;
    QList<InterceptionDeviceSnapshot> mice;
};

struct DeviceObservationInput {
    bool demoMode = false;
    QString guiState = QStringLiteral("idle");
    GamepadsSnapshot gamepads;
    ViGEmSnapshot vigem;
    FakerInputSnapshot fakerInput;
    IbInputSummarySnapshot ibInput;
    InterceptionSnapshot interception;
};

struct DeviceObservationCollectors {
    std::function<void(DeviceObservationInput &)> collectGamepads;
    std::function<void(DeviceObservationInput &)> collectVirtualBackends;
    std::function<void(DeviceObservationInput &)> collectInterception;
};

struct DeviceObservationResult {
    QJsonObject payload;
    QString errorCode;
    QString message;
    bool ok() const { return errorCode.isEmpty(); }
};

QJsonObject devicesSnapshotCapability();
bool validateDevicesQueryArguments(const QJsonObject &arguments, QString &errorCodeOut, QString &messageOut);
QString sanitizeDeviceText(const QString &value, int maxCodeUnits = MaxDeviceTextCodeUnits);
QString extractSafeHardwareModelId(const QString &rawHardwareId);
DeviceObservationInput collectDeviceObservationInput(
    bool demoMode,
    const QString &guiState,
    const DeviceObservationInput &memoryConfigBase,
    const DeviceObservationCollectors &collectors);
DeviceObservationResult buildDevicesSnapshot(
    const DeviceObservationInput &input,
    const QString &sampledAtUtc = {});

} // namespace QkmAutomation

#endif
