#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QProcess>
#include <QScopeGuard>
#include <QSemaphore>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QWidget>

#include <SDL3/SDL.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>

#include "gamepad/qkm_gamepad_manager.h"
#include "qitemsetupdialog.h"
#include "qkeymapper.h"
#include "qkeymapper_constants.h"
#include "qkeymapper_worker.h"
#include "qkm_ibinput_client.h"
#include "qkm_ibinput_validation.h"
#include "tests/ibinput/native_output_probe.h"

using namespace QKeyMapperConstants;

namespace {

int g_failures = 0;

void checkImpl(bool condition, const char *expr, const char *file, int line)
{
    if (!condition) {
        std::fprintf(stderr, "[FAIL] %s:%d: %s\n", file, line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) checkImpl(static_cast<bool>(expr), #expr, __FILE__, __LINE__)

void testPureMappingsAndHelpers()
{
    // U1 = B: unified SDL3 physical face buttons and full 0..20 range.
    CHECK(QkmGamepadManager::mapSdlGamepadButton(SDL_GAMEPAD_BUTTON_SOUTH) == 0);
    CHECK(QkmGamepadManager::mapSdlGamepadButton(SDL_GAMEPAD_BUTTON_EAST) == 1);
    CHECK(QkmGamepadManager::mapSdlGamepadButton(SDL_GAMEPAD_BUTTON_WEST) == 2);
    CHECK(QkmGamepadManager::mapSdlGamepadButton(SDL_GAMEPAD_BUTTON_NORTH) == 3);
    CHECK(QkmGamepadManager::mapSdlGamepadButton(SDL_GAMEPAD_BUTTON_TOUCHPAD) == 20);
    CHECK(QkmGamepadManager::mapSdlGamepadButton(SDL_GAMEPAD_BUTTON_MISC2) == -1);
    CHECK(QkmGamepadManager::mapSdlGamepadButton(SDL_GAMEPAD_BUTTON_INVALID) == -1);

    // Axes 0..5.
    CHECK(QkmGamepadManager::mapSdlGamepadAxis(SDL_GAMEPAD_AXIS_LEFTX) == JOYSTICK_AXIS_LS_HORIZONTAL);
    CHECK(QkmGamepadManager::mapSdlGamepadAxis(SDL_GAMEPAD_AXIS_LEFTY) == JOYSTICK_AXIS_LS_VERTICAL);
    CHECK(QkmGamepadManager::mapSdlGamepadAxis(SDL_GAMEPAD_AXIS_RIGHTX) == JOYSTICK_AXIS_RS_HORIZONTAL);
    CHECK(QkmGamepadManager::mapSdlGamepadAxis(SDL_GAMEPAD_AXIS_RIGHTY) == JOYSTICK_AXIS_RS_VERTICAL);
    CHECK(QkmGamepadManager::mapSdlGamepadAxis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) == JOYSTICK_AXIS_LT_BUTTON);
    CHECK(QkmGamepadManager::mapSdlGamepadAxis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) == JOYSTICK_AXIS_RT_BUTTON);
    CHECK(QkmGamepadManager::mapSdlGamepadAxis(SDL_GAMEPAD_AXIS_INVALID) == -1);

    // Hat bitmask -> angle conversion.
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_CENTERED) == JOYSTICK_POV_ANGLE_RELEASE);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_UP) == JOYSTICK_POV_ANGLE_UP);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_RIGHTUP) == JOYSTICK_POV_ANGLE_R_UP);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_RIGHT) == JOYSTICK_POV_ANGLE_RIGHT);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_RIGHTDOWN) == JOYSTICK_POV_ANGLE_R_DOWN);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_DOWN) == JOYSTICK_POV_ANGLE_DOWN);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_LEFTDOWN) == JOYSTICK_POV_ANGLE_L_DOWN);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_LEFT) == JOYSTICK_POV_ANGLE_LEFT);
    CHECK(QkmGamepadManager::mapSdlJoystickHatAngle(SDL_HAT_LEFTUP) == JOYSTICK_POV_ANGLE_L_UP);

    // SDL3 XInput/RAWINPUT 10/40/70/100% battery thresholds + wired/charged/unknown.
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRED, SDL_POWERSTATE_UNKNOWN, -1) == QkmGamepadPowerLevel::Wired);
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRELESS, SDL_POWERSTATE_NO_BATTERY, -1) == QkmGamepadPowerLevel::Wired);
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRELESS, SDL_POWERSTATE_CHARGED, -1) == QkmGamepadPowerLevel::Full);
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRELESS, SDL_POWERSTATE_ON_BATTERY, 10) == QkmGamepadPowerLevel::Empty);
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRELESS, SDL_POWERSTATE_ON_BATTERY, 40) == QkmGamepadPowerLevel::Low);
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRELESS, SDL_POWERSTATE_ON_BATTERY, 70) == QkmGamepadPowerLevel::Medium);
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRELESS, SDL_POWERSTATE_ON_BATTERY, 100) == QkmGamepadPowerLevel::Full);
    CHECK(QkmGamepadManager::mapPowerLevel(SDL_JOYSTICK_CONNECTION_WIRELESS, SDL_POWERSTATE_UNKNOWN, -1) == QkmGamepadPowerLevel::Unknown);

    // Touchpad ns -> ms conversion.
    CHECK(QkmGamepadManager::nanosecondsToMilliseconds(0ULL) == 0ULL);
    CHECK(QkmGamepadManager::nanosecondsToMilliseconds(150999999ULL) == 150ULL);
    CHECK(QkmGamepadManager::nanosecondsToMilliseconds(5000000000ULL) == 5000ULL);

    // Adaptive polling schedule (50ms / 10ms / 2ms).
    CHECK(QkmGamepadManager::computePollIntervalMs(false, false) == 50);
    CHECK(QkmGamepadManager::computePollIntervalMs(false, true) == 50);
    CHECK(QkmGamepadManager::computePollIntervalMs(true, false) == 10);
    CHECK(QkmGamepadManager::computePollIntervalMs(true, true) == 2);
}

void testSensorTimestampSafetyAndIsolation()
{
    // Stage A P1 #2: nanosecond delta conversion & anomaly guards.
    quint64 lastNs = 0;
    float dt = -1.0f;
    CHECK(!QKeyMapper_Worker::computeSafeSensorDeltaSeconds(0ULL, lastNs, dt));
    CHECK(lastNs == 0ULL);

    // First valid sample establishes baseline with delta=0.
    CHECK(QKeyMapper_Worker::computeSafeSensorDeltaSeconds(1000000000ULL, lastNs, dt));
    CHECK(lastNs == 1000000000ULL);
    CHECK(std::fabs(dt) < 1e-6f);

    // Normal 4ms sample (4,000,000 ns -> 0.004s, NOT 4.0s).
    CHECK(QKeyMapper_Worker::computeSafeSensorDeltaSeconds(1004000000ULL, lastNs, dt));
    CHECK(lastNs == 1004000000ULL);
    CHECK(std::fabs(dt - 0.004f) < 1e-5f);

    // Duplicate timestamp rejected without mutating baseline.
    CHECK(!QKeyMapper_Worker::computeSafeSensorDeltaSeconds(1004000000ULL, lastNs, dt));
    CHECK(lastNs == 1004000000ULL);

    // Backwards timestamp rejected without unsigned underflow.
    CHECK(!QKeyMapper_Worker::computeSafeSensorDeltaSeconds(900000000ULL, lastNs, dt));
    CHECK(lastNs == 1004000000ULL);

    // Huge gap (> 0.5s) resets baseline safely to delta=0.
    CHECK(QKeyMapper_Worker::computeSafeSensorDeltaSeconds(3004000000ULL, lastNs, dt));
    CHECK(lastNs == 3004000000ULL);
    CHECK(std::fabs(dt) < 1e-6f);

    // Next normal 2ms sample after gap works accurately.
    CHECK(QKeyMapper_Worker::computeSafeSensorDeltaSeconds(3006000000ULL, lastNs, dt));
    CHECK(std::fabs(dt - 0.002f) < 1e-5f);

    // Multi-device alternating sensor clocks on real worker do not interfere.
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    worker->initGamepadMotion();
    QKeyMapper_Worker::s_Gyro2Mouse_MoveActive = false; // Avoid sending OS mouse input during unit test

    QkmGamepadDevice devA;
    devA.instanceId = 101U;
    devA.playerIndex = 0;
    devA.isGamepad = true;
    devA.hasGyro = true;
    devA.hasAccel = true;

    QkmGamepadDevice devB = devA;
    devB.instanceId = 202U;
    devB.playerIndex = 2;

    worker->onJoystickAdded(devA);
    worker->onJoystickAdded(devB);

    // Prime devA and devB first so they occupy initial buckets, then insert simultaneously live
    // extra devices until bucket_count() strictly increases (proving real unordered_map rehash),
    // and continue driving >2.5s of stillness calibration on devA/devB AFTER rehash under ASan.
    for (int i = 0; i < 4; ++i) {
        QkmGamepadSensorEvent evA{};
        evA.device = devA;
        evA.sensorType = QkmGamepadSensorType::Gyro;
        evA.gyroY = 0.05f;
        evA.accelZ = 1.0f;
        evA.timestampNs = 1000000000ULL + static_cast<quint64>(i) * 4000000ULL;
        worker->onJoystickSensorEvent(evA);

        QkmGamepadSensorEvent evB{};
        evB.device = devB;
        evB.sensorType = QkmGamepadSensorType::Gyro;
        evB.gyroY = -0.05f;
        evB.accelZ = 1.0f;
        evB.timestampNs = 50000000000ULL + static_cast<quint64>(i) * 4000000ULL;
        worker->onJoystickSensorEvent(evB);
    }

    const size_t bucketsBefore = worker->gamepadMotionStateBucketCount();
    QList<QkmGamepadDevice> extraLiveDevices;
    for (quint32 extraId = 300U; extraId < 364U; ++extraId) {
        QkmGamepadDevice extra = devA;
        extra.instanceId = extraId;
        extraLiveDevices.append(extra);
        QkmGamepadSensorEvent evExtra{};
        evExtra.device = extra;
        evExtra.sensorType = QkmGamepadSensorType::Gyro;
        evExtra.gyroX = 0.01f;
        evExtra.accelZ = 1.0f;
        evExtra.timestampNs = 2000000000ULL;
        worker->onJoystickSensorEvent(evExtra);
        evExtra.timestampNs = 2004000000ULL;
        worker->onJoystickSensorEvent(evExtra);
    }
    const size_t bucketsAfter = worker->gamepadMotionStateBucketCount();
    std::printf("[SensorRehash] m_gamepadMotionStateMap buckets: %zu -> %zu (live extra=%lld)\n",
                bucketsBefore, bucketsAfter, static_cast<long long>(extraLiveDevices.size()));
    CHECK(bucketsAfter > bucketsBefore);

    // Continue driving devA & devB for >2.5s AFTER rehash to prove internal GamepadMotion pointers survive rehash.
    for (int i = 4; i < 654; ++i) {
        QkmGamepadSensorEvent evA{};
        evA.device = devA;
        evA.sensorType = QkmGamepadSensorType::Gyro;
        evA.gyroY = 0.05f;
        evA.accelZ = 1.0f;
        evA.timestampNs = 1000000000ULL + static_cast<quint64>(i) * 4000000ULL;
        worker->onJoystickSensorEvent(evA);

        QkmGamepadSensorEvent evB{};
        evB.device = devB;
        evB.sensorType = QkmGamepadSensorType::Gyro;
        evB.gyroY = -0.05f;
        evB.accelZ = 1.0f;
        evB.timestampNs = 50000000000ULL + static_cast<quint64>(i) * 4000000ULL;
        worker->onJoystickSensorEvent(evB);
    }

    for (const QkmGamepadDevice &extra : std::as_const(extraLiveDevices)) {
        worker->onJoystickRemoved(extra);
    }
    worker->onJoystickRemoved(devA);
    worker->onJoystickRemoved(devB);
}

void testRawJoystickPovAntiStuckAndMultiDevice()
{
    // Stage A P1 #1: playerIndex == -1 POV anti-stuck-key + shared logical key holders + non-contiguous P0/P2.
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    worker->sessionLockStateChanged(true); // Start with clean pressedRealKeysList & bookkeeping

    QkmGamepadDevice rawA;
    rawA.instanceId = 501U;
    rawA.playerIndex = -1;
    rawA.isGamepad = false;
    rawA.name = QStringLiteral("RawJoystickA");

    QkmGamepadDevice rawB;
    rawB.instanceId = 502U;
    rawB.playerIndex = -1;
    rawB.isGamepad = false;
    rawB.name = QStringLiteral("RawJoystickB");

    worker->onJoystickAdded(rawA);
    worker->onJoystickAdded(rawB);

    // Case 1: playerIndex == -1 press and return to center.
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_UP, rawA});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_RELEASE, rawA});
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));

    // Case 2: diagonal (Up+Right) -> cardinal (Up) -> center.
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_R_UP, rawA});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Right")));
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_UP, rawA});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Right")));
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_RELEASE, rawA});
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));

    // Case 3: unplug while holding diagonal POV releases all directions.
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_L_UP, rawA});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Left")));
    worker->onJoystickRemoved(rawA);
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Left")));

    // Case 4: two playerIndex == -1 raw devices holding the same direction simultaneously.
    worker->onJoystickAdded(rawA);
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_DOWN, rawA});
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_DOWN, rawB});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Down")));
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_RELEASE, rawA});
    // rawB still holds Down -> must NOT prematurely release!
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Down")));
    // Unplug rawB while holding Down -> now released cleanly!
    worker->onJoystickRemoved(rawB);
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Down")));
    worker->onJoystickRemoved(rawA);

    // Case 5: non-contiguous player indices P0 and P2 + unplug while holding button & stick axis,
    // verifying BOTH suffixed pressedRealKeysList AND stripped pressedRealKeysListRemoveMultiInput (A2-2).
    QkmGamepadDevice pad0;
    pad0.instanceId = 601U;
    pad0.playerIndex = 0;
    pad0.isGamepad = true;
    pad0.name = QStringLiteral("GamepadP0");

    QkmGamepadDevice pad2;
    pad2.instanceId = 602U;
    pad2.playerIndex = 2;
    pad2.isGamepad = true;
    pad2.name = QStringLiteral("GamepadP2");

    worker->onJoystickAdded(pad0);
    worker->onJoystickAdded(pad2);
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{0, true, GameControllerEvent, pad0});
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{0, true, GameControllerEvent, pad2});
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -1.0, GameControllerEvent, pad2});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@0")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@2")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListRemoveMultiInputSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left@2")));

    // Unplug P2 -> P2 button & stick key release, P0 suffixed AND stripped aggregate view remain held!
    worker->onJoystickRemoved(pad2);
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@2")));
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left@2")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@0")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListRemoveMultiInputSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)")));

    worker->onJoystickRemoved(pad0);
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@0")));
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListRemoveMultiInputSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)")));

    // Case 6 (A2-1): Same raw device holding hat 0 Up AND hat 1 Up simultaneously; releasing hat 0 keeps Up held.
    worker->onJoystickAdded(rawA);
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_UP, rawA});
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{1, JOYSTICK_POV_ANGLE_UP, rawA});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{0, JOYSTICK_POV_ANGLE_RELEASE, rawA});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    worker->onJoystickPOVEvent(QkmGamepadPOVEvent{1, JOYSTICK_POV_ANGLE_RELEASE, rawA});
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-DPad-Up")));
    // Unmatched button Up for an unheld button must remain a safe no-op.
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{3, false, JoystickEvent, rawA});
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key4(Y/\u25B3)")));
    worker->onJoystickRemoved(rawA);

    // Case 7 (A2-3): Two playerIndex == -1 raw devices holding Left Stick Left and LT trigger simultaneously.
    worker->onJoystickAdded(rawA);
    worker->onJoystickAdded(rawB);
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -1.0, JoystickEvent, rawA});
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -1.0, JoystickEvent, rawB});
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, 1.0, JoystickEvent, rawA});
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, 1.0, JoystickEvent, rawB});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));

    // Recenter rawA -> rawB still holds LS-Left and LT!
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, 0.0, JoystickEvent, rawA});
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, -1.0, JoystickEvent, rawA});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));

    // Re-push rawA and unplug rawA while holding -> rawB STILL holds LS-Left and LT!
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -1.0, JoystickEvent, rawA});
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, 1.0, JoystickEvent, rawA});
    worker->onJoystickRemoved(rawA);
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));

    // Transition rawB LT Heavy -> Light -> Released, and unplug rawB while holding LS-Left.
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, -0.2, JoystickEvent, rawB});
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, -1.0, JoystickEvent, rawB});
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
    worker->onJoystickRemoved(rawB);
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left")));

    // Case 8 (A1 + A5): Disabling acceptVirtualGamepadInput releases blacklisted device held states without
    // harming other devices, next press after re-enable is visible, and Joy2Mouse config fields sync cleanly.
    QKeyMapper_Worker::GamepadRuntimeConfig cfg;
    cfg.acceptVirtualGamepadInput = true;
    cfg.mouseXSpeed = 12;
    cfg.mouseYSpeed = 18;
    cfg.mousePollingInterval = 5;
    worker->updateGamepadRuntimeConfig(cfg);
    {
        const QKeyMapper_Worker::GamepadRuntimeConfig snap = worker->gamepadRuntimeConfigSnapshot();
        CHECK(snap.acceptVirtualGamepadInput);
        CHECK(snap.mouseXSpeed == 12);
        CHECK(snap.mouseYSpeed == 18);
        CHECK(snap.mousePollingInterval == 5);
    }

    QkmGamepadDevice virtDs4;
    virtDs4.instanceId = 701U;
    virtDs4.playerIndex = -1;
    virtDs4.isGamepad = true;
    virtDs4.blacklisted = true;
    virtDs4.name = QStringLiteral("VirtualDS4");

    QkmGamepadDevice physPad;
    physPad.instanceId = 702U;
    physPad.playerIndex = -1;
    physPad.isGamepad = true;
    physPad.blacklisted = false;
    physPad.name = QStringLiteral("PhysicalPad");

    worker->onJoystickAdded(virtDs4);
    worker->onJoystickAdded(physPad);
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{0, true, GameControllerEvent, virtDs4});
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{1, true, GameControllerEvent, virtDs4});
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{1, true, GameControllerEvent, physPad});
    worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -1.0, GameControllerEvent, virtDs4});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key2(B/\u25CB)")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left")));

    // Disable virtual gamepad acceptance while buttons & stick are held.
    cfg.acceptVirtualGamepadInput = false;
    worker->updateGamepadRuntimeConfig(cfg);
    // virtDs4 exclusive keys & stick must be released immediately; shared key B held by physPad stays held!
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)")));
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Left")));
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key2(B/\u25CB)")));

    // Release on virtDs4 while muted (ignored), then re-enable and press A again -> MUST be visible!
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{0, false, GameControllerEvent, virtDs4});
    cfg.acceptVirtualGamepadInput = true;
    worker->updateGamepadRuntimeConfig(cfg);
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{0, true, GameControllerEvent, virtDs4});
    CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)")));
    worker->onJoystickButtonEvent(QkmGamepadButtonEvent{0, false, GameControllerEvent, virtDs4});
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)")));

    // Clean up both devices and restore default acceptVirtualGamepadInput = false.
    worker->onJoystickRemoved(physPad);
    CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key2(B/\u25CB)")));
    worker->onJoystickRemoved(virtDs4);
    cfg.acceptVirtualGamepadInput = false;
    worker->updateGamepadRuntimeConfig(cfg);
}

void testSdl3VirtualGamepadAndBacklogAndAsan()
{
    CHECK(!QkmGamepadManager::isSdlInitialized());
    CHECK(QkmGamepadManager::initializeSdlOnMainThread());
    CHECK(QkmGamepadManager::isSdlInitialized());

    {
        QkmGamepadManager manager;
        QList<QkmGamepadDevice> addedDevices;
        QList<QkmGamepadDevice> removedDevices;
        QList<QkmGamepadButtonEvent> buttonEvents;
        QList<QkmGamepadAxisEvent> axisEvents;
        QList<QkmGamepadTouchpadEvent> touchpadEvents;

        QObject::connect(&manager, &QkmGamepadManager::deviceAdded, &manager,
                         [&](const QkmGamepadDevice &d) { addedDevices.append(d); }, Qt::DirectConnection);
        QObject::connect(&manager, &QkmGamepadManager::deviceRemoved, &manager,
                         [&](const QkmGamepadDevice &d) { removedDevices.append(d); }, Qt::DirectConnection);
        QObject::connect(&manager, &QkmGamepadManager::buttonEvent, &manager,
                         [&](const QkmGamepadButtonEvent &e) { buttonEvents.append(e); }, Qt::DirectConnection);
        QObject::connect(&manager, &QkmGamepadManager::axisEvent, &manager,
                         [&](const QkmGamepadAxisEvent &e) { axisEvents.append(e); }, Qt::DirectConnection);
        QObject::connect(&manager, &QkmGamepadManager::touchpadEvent, &manager,
                         [&](const QkmGamepadTouchpadEvent &e) { touchpadEvents.append(e); }, Qt::DirectConnection);

        auto findDeviceById = [](const QList<QkmGamepadDevice> &list, quint32 id, QkmGamepadDevice &out) -> bool {
            for (const QkmGamepadDevice &d : list) {
                if (d.instanceId == id) {
                    out = d;
                    return true;
                }
            }
            return false;
        };

        // Snapshot any pre-existing physical/virtual controllers on the host machine first.
        manager.pollNow();
        const QList<QkmGamepadDevice> hostSnapshotsBefore = QkmGamepadManager::deviceSnapshots();
        const bool hadHostDevices = !hostSnapshotsBefore.isEmpty();
        CHECK(manager.currentPollIntervalMs() == (hadHostDevices ? 10 : 50));

        addedDevices.clear();
        removedDevices.clear();

        SDL_VirtualJoystickTouchpadDesc tpDesc{};
        tpDesc.nfingers = 2;
        SDL_VirtualJoystickSensorDesc sensorDescs[2]{};
        sensorDescs[0].type = SDL_SENSOR_GYRO;
        sensorDescs[0].rate = 250.0f;
        sensorDescs[1].type = SDL_SENSOR_ACCEL;
        sensorDescs[1].rate = 250.0f;

        SDL_VirtualJoystickDesc desc{};
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.vendor_id = 0x1234;
        desc.product_id = 0x5678;
        desc.naxes = 6;
        desc.nbuttons = 21;
        desc.nhats = 1;
        desc.ntouchpads = 1;
        desc.touchpads = &tpDesc;
        desc.nsensors = 2;
        desc.sensors = sensorDescs;
        desc.name = "QkmTestVirtualGamepad";

        const SDL_JoystickID vid = SDL_AttachVirtualJoystick(&desc);
        const quint32 vidU32 = static_cast<quint32>(vid);
        CHECK(vid != 0);
        manager.pollNow();

        QkmGamepadDevice addedDev;
        CHECK(findDeviceById(addedDevices, vidU32, addedDev));
        CHECK(addedDev.instanceId == vidU32);
        CHECK(addedDev.isGamepad);
        CHECK(addedDev.hasGyro);
        CHECK(addedDev.hasAccel);
        {
            const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
            QkmGamepadDevice snapDev;
            CHECK(findDeviceById(snapshots, vidU32, snapDev));
            CHECK(snapshots.size() == hostSnapshotsBefore.size() + 1);
        }
        CHECK(manager.currentPollIntervalMs() == 10);

        manager.setMappingActive(true);
        CHECK(manager.currentPollIntervalMs() == 2);

        // Same-tick Button Down -> Up preserved in exact order.
        buttonEvents.clear();
        SDL_Event downEv{};
        downEv.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        downEv.gbutton.which = vid;
        downEv.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
        downEv.gbutton.down = true;
        SDL_Event upEv = downEv;
        upEv.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
        upEv.gbutton.down = false;
        CHECK(SDL_PushEvent(&downEv));
        CHECK(SDL_PushEvent(&upEv));
        manager.pollNow();
        CHECK(buttonEvents.size() == 2);
        CHECK(buttonEvents.at(0).button == 0 && buttonEvents.at(0).pressed);
        CHECK(buttonEvents.at(1).button == 0 && !buttonEvents.at(1).pressed);

        // Same-tick Axis 0 -> Max -> 0 and Trigger 0 -> Max -> 0 preserved.
        axisEvents.clear();
        auto pushAxis = [&](SDL_GamepadAxis axis, Sint16 val) {
            SDL_Event ev{};
            ev.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
            ev.gaxis.which = vid;
            ev.gaxis.axis = static_cast<Uint8>(axis);
            ev.gaxis.value = val;
            CHECK(SDL_PushEvent(&ev));
        };
        pushAxis(SDL_GAMEPAD_AXIS_LEFTX, 0);
        pushAxis(SDL_GAMEPAD_AXIS_LEFTX, 32767);
        pushAxis(SDL_GAMEPAD_AXIS_LEFTX, 0);
        pushAxis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0);
        pushAxis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
        pushAxis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0);
        manager.pollNow();
        CHECK(axisEvents.size() == 6);
        CHECK(axisEvents.at(1).axis == JOYSTICK_AXIS_LS_HORIZONTAL && axisEvents.at(1).value > 0.99);
        CHECK(axisEvents.at(2).axis == JOYSTICK_AXIS_LS_HORIZONTAL && std::fabs(axisEvents.at(2).value) < 1e-4);
        CHECK(axisEvents.at(4).axis == JOYSTICK_AXIS_RT_BUTTON && axisEvents.at(4).value > 0.99);
        CHECK(axisEvents.at(5).axis == JOYSTICK_AXIS_RT_BUTTON && std::fabs(axisEvents.at(5).value) < 1e-4);

        // Touchpad ns -> ms timestamp conversion verified through SDL_EVENT_GAMEPAD_TOUCHPAD_*.
        touchpadEvents.clear();
        auto pushTp = [&](SDL_EventType type, Uint64 ns, float x) {
            SDL_Event ev{};
            ev.type = type;
            ev.gtouchpad.which = vid;
            ev.gtouchpad.timestamp = ns;
            ev.gtouchpad.touchpad = 0;
            ev.gtouchpad.finger = 0;
            ev.gtouchpad.x = x;
            ev.gtouchpad.y = 0.5f;
            ev.gtouchpad.pressure = 1.0f;
            CHECK(SDL_PushEvent(&ev));
        };
        pushTp(SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN, 100000000ULL, 0.50f);
        pushTp(SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION, 120000000ULL, 0.52f);
        pushTp(SDL_EVENT_GAMEPAD_TOUCHPAD_UP, 140000000ULL, 0.52f);
        manager.pollNow();
        CHECK(touchpadEvents.size() == 3);
        CHECK(touchpadEvents.at(0).timestampMs == 100ULL && touchpadEvents.at(0).eventType == TouchpadEventDown);
        CHECK(touchpadEvents.at(1).timestampMs == 120ULL && touchpadEvents.at(1).eventType == TouchpadEventMotion);
        CHECK(touchpadEvents.at(2).timestampMs == 140ULL && touchpadEvents.at(2).eventType == TouchpadEventUp);

        // Event backlog > 64 and > 512 (600 events): bounded per poll, fully drained across polls.
        buttonEvents.clear();
        for (int i = 0; i < 600; ++i) {
            SDL_Event ev = (i % 2 == 0) ? downEv : upEv;
            CHECK(SDL_PushEvent(&ev));
        }
        manager.pollNow();
        CHECK(buttonEvents.size() > 64 && buttonEvents.size() <= 512);
        manager.pollNow();
        CHECK(buttonEvents.size() == 600);

        // Per-device F2 sensor toggle.
        CHECK(manager.toggleDeviceSensorDisabled(vidU32));
        {
            const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
            QkmGamepadDevice toggled;
            CHECK(findDeviceById(snapshots, vidU32, toggled) && toggled.sensorDisabled);
        }
        CHECK(manager.toggleDeviceSensorDisabled(vidU32));
        {
            const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
            QkmGamepadDevice toggled;
            CHECK(findDeviceById(snapshots, vidU32, toggled) && !toggled.sensorDisabled);
        }

        manager.setMappingActive(false);
        CHECK(manager.currentPollIntervalMs() == 10);

        CHECK(SDL_DetachVirtualJoystick(vid));
        manager.pollNow();
        {
            QkmGamepadDevice removedDev;
            CHECK(findDeviceById(removedDevices, vidU32, removedDev));
            const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
            QkmGamepadDevice shouldNotExist;
            CHECK(!findDeviceById(snapshots, vidU32, shouldNotExist));
            CHECK(snapshots.size() == hostSnapshotsBefore.size());
        }
        CHECK(manager.currentPollIntervalMs() == (hadHostDevices ? 10 : 50));

        // A3 regression: backlog + expired 500ms reconcile deadline + tail Down/Up/Removed.
        // Reconcile MUST defer while backlog remains so tail Down, Up, Removed arrive in exact order once each.
        {
            const SDL_JoystickID bid = SDL_AttachVirtualJoystick(&desc);
            const quint32 bidU32 = static_cast<quint32>(bid);
            CHECK(bid != 0);
            manager.pollNow();

            // Wait past the 500ms reconcile interval so the next poll marks reconcile pending.
            QThread::msleep(520);

            QStringList orderedEvents;
            const QMetaObject::Connection cBtn = QObject::connect(
                &manager, &QkmGamepadManager::buttonEvent, &manager,
                [&orderedEvents, bidU32](const QkmGamepadButtonEvent &e) {
                    if (e.device.instanceId == bidU32 && e.button == 0) {
                        orderedEvents.append(e.pressed ? QStringLiteral("DOWN") : QStringLiteral("UP"));
                    }
                },
                Qt::DirectConnection);
            const QMetaObject::Connection cRem = QObject::connect(
                &manager, &QkmGamepadManager::deviceRemoved, &manager,
                [&orderedEvents, bidU32](const QkmGamepadDevice &d) {
                    if (d.instanceId == bidU32) {
                        orderedEvents.append(QStringLiteral("REMOVED"));
                    }
                },
                Qt::DirectConnection);

            // Queue 520 filler axis events (> kMaxEventsPerPoll=512), then tail Down -> Up -> Detach.
            for (int i = 0; i < 520; ++i) {
                SDL_Event filler{};
                filler.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
                filler.gaxis.which = bid;
                filler.gaxis.axis = static_cast<Uint8>(SDL_GAMEPAD_AXIS_LEFTX);
                filler.gaxis.value = static_cast<Sint16>((i % 2 == 0) ? 1000 : 2000);
                CHECK(SDL_PushEvent(&filler));
            }
            SDL_Event tailDown{};
            tailDown.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            tailDown.gbutton.which = bid;
            tailDown.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
            tailDown.gbutton.down = true;
            SDL_Event tailUp = tailDown;
            tailUp.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
            tailUp.gbutton.down = false;
            CHECK(SDL_PushEvent(&tailDown));
            CHECK(SDL_PushEvent(&tailUp));
            CHECK(SDL_DetachVirtualJoystick(bid));

            // Poll 1: hits 512 budget; reconcile must be deferred so bid stays open and orderedEvents is still empty.
            manager.pollNow();
            CHECK(orderedEvents.isEmpty());

            // Poll 2: drains tail Down, Up, Removed in exact order, then executes deferred reconcile (no duplicate Removed).
            manager.pollNow();
            CHECK(orderedEvents.size() == 3);
            if (orderedEvents.size() == 3) {
                CHECK(orderedEvents.at(0) == QStringLiteral("DOWN"));
                CHECK(orderedEvents.at(1) == QStringLiteral("UP"));
                CHECK(orderedEvents.at(2) == QStringLiteral("REMOVED"));
            }

            QObject::disconnect(cBtn);
            QObject::disconnect(cRem);
        }

        // Rapid attach/detach stress loop (ASan lifetime & leak coverage).
        for (int cycle = 0; cycle < 30; ++cycle) {
            const SDL_JoystickID cid = SDL_AttachVirtualJoystick(&desc);
            CHECK(cid != 0);
            manager.pollNow();
            CHECK(SDL_DetachVirtualJoystick(cid));
            manager.pollNow();
        }
        {
            const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
            CHECK(snapshots.size() == hostSnapshotsBefore.size());
        }

        manager.stopAndCloseAll();
    }

    QkmGamepadManager::shutdownSdlOnMainThread();
    CHECK(!QkmGamepadManager::isSdlInitialized());
    CHECK(SDL_WasInit(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD) == 0);
}

QString querySdlMappingForGuidString(const char *guidHex)
{
    const SDL_GUID guid = SDL_StringToGUID(guidHex);
    char *raw = SDL_GetGamepadMappingForGUID(guid);
    if (raw == nullptr) {
        return QString();
    }
    const QString result = QString::fromUtf8(raw);
    SDL_free(raw);
    return result;
}

void testGamepadMappingDatabases()
{
    CHECK(!QkmGamepadManager::isSdlInitialized());
    CHECK(QkmGamepadManager::bundledCommunityDatabaseResourcePath()
          == QStringLiteral(":/gamepad/gamecontrollerdb_windows.txt"));

    const QString expectedExternalPath = QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("gamepad/gamecontrollerdb.txt"));
    CHECK(QkmGamepadManager::externalUserDatabaseFilePath() == expectedExternalPath);

    CHECK(QkmGamepadManager::initializeSdlOnMainThread());

    // 1. Verify bundled mdqinc/SDL_GameControllerDB Windows supplemental DB loaded cleanly
    //    without overwriting any SDL3 built-in GUID.
    const QkmGamepadManager::MappingLoadStats bundled = QkmGamepadManager::lastBundledDatabaseStats();
    std::printf("[GamepadDB] Bundled: found=%d added=%d updated=%d skippedExisting=%d skippedOtherPlat=%d skippedInvalid=%d\n",
                bundled.fileFound ? 1 : 0, bundled.addedCount, bundled.updatedCount,
                bundled.skippedExistingCount, bundled.skippedOtherPlatformCount, bundled.skippedInvalidCount);
    CHECK(bundled.fileFound);
    CHECK(bundled.addedCount >= 500);
    CHECK(bundled.updatedCount == 0);
    CHECK(bundled.skippedExistingCount == 0);
    CHECK(bundled.skippedOtherPlatformCount == 0);
    CHECK(bundled.skippedInvalidCount == 0);

    // Known community-only Windows GUID (Flydigi Apex, not in SDL 3.4.22 built-in DB).
    const QString apexMapping = querySdlMappingForGuidString("03000000b40400001024000000000000");
    CHECK(apexMapping.contains(QStringLiteral("Flydigi Apex")));
    CHECK(apexMapping.contains(QStringLiteral("a:b0")));

    // Known SDL 3.4.22 built-in Windows GUID (Flydigi Vader 5S Pro).
    const QString vader5sBefore = querySdlMappingForGuidString("03000000d73700001628000000000000");
    CHECK(!vader5sBefore.isEmpty());
    CHECK(!vader5sBefore.contains(QStringLiteral("a:b99")));

    QTemporaryDir tempDir;
    CHECK(tempDir.isValid());

    // 2. Verify supplementOnly=true refuses built-in override, generic xinput, and non-Windows entries.
    {
        const QString suppPath = tempDir.filePath(QStringLiteral("supplement_guard.txt"));
        QFile f(suppPath);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray payload =
            "# comment\n"
            "03000000d73700001628000000000000,Poison Builtin,a:b99,b:b98,platform:Windows,\n"
            "xinput,Poison XInput,a:b99,platform:Windows,\n"
            "03000000f1f20000a1a3000000000000,Linux Only Pad,a:b0,platform:Linux,\n"
            "03000000f1f20000a1a2000000000000,Synthetic Supplemental Pad,a:b0,b:b1,platform:Windows,\n";
        CHECK(f.write(payload) == payload.size());
        f.close();

        const QkmGamepadManager::MappingLoadStats stats =
            QkmGamepadManager::loadGamepadMappingsFromPath(suppPath, /*supplementOnly=*/true);
        CHECK(stats.fileFound);
        CHECK(stats.addedCount == 1);
        CHECK(stats.updatedCount == 0);
        CHECK(stats.skippedExistingCount == 1);
        CHECK(stats.skippedOtherPlatformCount == 1);
        CHECK(stats.skippedInvalidCount == 1);

        CHECK(querySdlMappingForGuidString("03000000d73700001628000000000000") == vader5sBefore);
        CHECK(querySdlMappingForGuidString("03000000f1f20000a1a3000000000000").isEmpty());
        CHECK(querySdlMappingForGuidString("03000000f1f20000a1a2000000000000")
                  .contains(QStringLiteral("Synthetic Supplemental Pad")));
    }

    // 3. Verify external user DB (supplementOnly=false): UTF-8 BOM + CRLF + comments +
    //    Linux skip + invalid line skip + Direwolf 2 D-Input GUIDs added + existing GUID override.
    {
        const QString extPath = tempDir.filePath(QStringLiteral("user_gamecontrollerdb.txt"));
        QFile f(extPath);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QByteArray payload;
        payload.append("\xEF\xBB\xBF", 3); // Windows Notepad UTF-8 BOM
        payload.append("# Comment-only header line\r\n");
        payload.append("\r\n");
        payload.append("malformed_line_without_commas\r\n");
        payload.append("03000000e1e20000b1b2000000000000,Mac Only Pad,a:b0,platform:Mac OS X,\r\n");
        payload.append("0300fcb0b50400001324000000000000,Flydigi Direwolf2 (Wired D-Input Test),a:b0,b:b1,x:b3,y:b4,dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,platform:Windows,\r\n");
        payload.append("03008dbdb50400001324000000000000,Flydigi Direwolf (2.4G D-Input Test),a:b0,b:b1,x:b3,y:b4,platform:Windows,\r\n");
        // Highest-precedence override of the bundled Flydigi Apex mapping (swap a/b).
        payload.append("03000000b40400001024000000000000,Flydigi Apex Override,a:b1,b:b0,platform:Windows,\r\n");
        CHECK(f.write(payload) == payload.size());
        f.close();

        const QkmGamepadManager::MappingLoadStats stats =
            QkmGamepadManager::loadGamepadMappingsFromPath(extPath, /*supplementOnly=*/false);
        std::printf("[GamepadDB] External custom: found=%d added=%d updated=%d skippedOtherPlat=%d skippedInvalid=%d\n",
                    stats.fileFound ? 1 : 0, stats.addedCount, stats.updatedCount,
                    stats.skippedOtherPlatformCount, stats.skippedInvalidCount);
        CHECK(stats.fileFound);
        CHECK(stats.addedCount == 2);
        CHECK(stats.updatedCount == 1);
        CHECK(stats.skippedOtherPlatformCount == 1);
        CHECK(stats.skippedInvalidCount == 1);

        CHECK(querySdlMappingForGuidString("03000000e1e20000b1b2000000000000").isEmpty());
        CHECK(querySdlMappingForGuidString("0300fcb0b50400001324000000000000")
                  .contains(QStringLiteral("Flydigi Direwolf2 (Wired D-Input Test)")));
        CHECK(querySdlMappingForGuidString("03008dbdb50400001324000000000000")
                  .contains(QStringLiteral("Flydigi Direwolf (2.4G D-Input Test)")));
        const QString overriddenApex = querySdlMappingForGuidString("03000000b40400001024000000000000");
        CHECK(overriddenApex.contains(QStringLiteral("Flydigi Apex Override")));
        CHECK(overriddenApex.contains(QStringLiteral("a:b1")));
        CHECK(overriddenApex.contains(QStringLiteral("b:b0")));
    }

    // 4. Verify pure-commented template, non-existent file, and directory paths are handled safely.
    {
        const QString commentOnlyPath = tempDir.filePath(QStringLiteral("comment_template.txt"));
        QFile f(commentOnlyPath);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        const QByteArray payload =
            "# Header comment\r\n"
            "# 0300fcb0b50400001324000000000000,Flydigi Direwolf2,a:b0,platform:Windows,\r\n";
        CHECK(f.write(payload) == payload.size());
        f.close();

        const QkmGamepadManager::MappingLoadStats tmplStats =
            QkmGamepadManager::loadGamepadMappingsFromPath(commentOnlyPath, /*supplementOnly=*/false);
        CHECK(tmplStats.fileFound);
        CHECK(tmplStats.addedCount == 0);
        CHECK(tmplStats.updatedCount == 0);
        CHECK(tmplStats.skippedInvalidCount == 0);

        const QkmGamepadManager::MappingLoadStats missingStats =
            QkmGamepadManager::loadGamepadMappingsFromPath(
                tempDir.filePath(QStringLiteral("does_not_exist.txt")), /*supplementOnly=*/false);
        CHECK(!missingStats.fileFound);

        const QkmGamepadManager::MappingLoadStats dirStats =
            QkmGamepadManager::loadGamepadMappingsFromPath(tempDir.path(), /*supplementOnly=*/false);
        CHECK(!dirStats.fileFound);
    }

    // 5. Verify startup auto-loading of <AppDir>/gamepad/gamecontrollerdb.txt end-to-end.
    {
        const QFileInfo extInfo(expectedExternalPath);
        const bool existedBefore = extInfo.exists();
        const bool dirExistedBefore = extInfo.dir().exists();
        if (!existedBefore) {
            CHECK(extInfo.dir().mkpath(QStringLiteral(".")));
            QFile f(expectedExternalPath);
            CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            const QByteArray payload =
                "# Auto-load test\r\n"
                "0300fcb0b50400001324000000000000,Direwolf2 Startup AutoLoad,a:b0,b:b1,platform:Windows,\r\n";
            CHECK(f.write(payload) == payload.size());
            f.close();

            QkmGamepadManager::shutdownSdlOnMainThread();
            CHECK(QkmGamepadManager::initializeSdlOnMainThread());

            const QkmGamepadManager::MappingLoadStats extAuto = QkmGamepadManager::lastExternalDatabaseStats();
            CHECK(extAuto.fileFound);
            CHECK(extAuto.addedCount == 1);
            CHECK(extAuto.skippedInvalidCount == 0);
            CHECK(querySdlMappingForGuidString("0300fcb0b50400001324000000000000")
                      .contains(QStringLiteral("Direwolf2 Startup AutoLoad")));

            QFile::remove(expectedExternalPath);
            if (!dirExistedBefore) {
                extInfo.dir().rmdir(QStringLiteral("."));
            }
        }
    }

    QkmGamepadManager::shutdownSdlOnMainThread();
    CHECK(!QkmGamepadManager::isSdlInitialized());
    CHECK(!QkmGamepadManager::lastBundledDatabaseStats().fileFound);
    CHECK(!QkmGamepadManager::lastExternalDatabaseStats().fileFound);
    CHECK(SDL_WasInit(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD) == 0);
}

void testStageBSensorPairingAndSubpixel()
{
    // 1. Pure SensorFramePairer state machine checks.
    {
        QkmGamepadManager::SensorFramePairer pairer;
        QkmGamepadSensorEvent out[2];
        QkmGamepadSensorEvent single;
        const float zeroFallback[3] = {0.0f, 0.0f, 0.0f};
        const float customFallback[3] = {0.1f, -0.98f, 0.2f};

        // 1a. SDL3 HIDAPI default order: GYRO arrives before ACCEL with identical sensor_timestamp.
        CHECK(pairer.feedGyro(10.0f, -20.0f, 30.0f, 1000000ULL, true, zeroFallback, false, out) == 0);
        CHECK(pairer.hasPendingGyro);
        CHECK(pairer.feedAccel(0.0f, -1.0f, 0.05f, 1000000ULL, single) == 1);
        CHECK(!pairer.hasPendingGyro);
        CHECK(single.timestampNs == 1000000ULL);
        CHECK(std::fabs(single.gyroX - 10.0f) < 1e-5f);
        CHECK(std::fabs(single.gyroY - (-20.0f)) < 1e-5f);
        CHECK(std::fabs(single.gyroZ - 30.0f) < 1e-5f);
        CHECK(std::fabs(single.accelX - 0.0f) < 1e-5f);
        CHECK(std::fabs(single.accelY - (-1.0f)) < 1e-5f);
        CHECK(std::fabs(single.accelZ - 0.05f) < 1e-5f);

        // 1b. Reverse order: ACCEL arrives before GYRO with identical sensor_timestamp.
        CHECK(pairer.feedAccel(0.25f, -0.95f, 0.1f, 2000000ULL, single) == 0);
        CHECK(pairer.feedGyro(15.0f, 5.0f, -8.0f, 2000000ULL, true, zeroFallback, false, out) == 1);
        CHECK(!pairer.hasPendingGyro);
        CHECK(out[0].timestampNs == 2000000ULL);
        CHECK(std::fabs(out[0].gyroX - 15.0f) < 1e-5f);
        CHECK(std::fabs(out[0].accelX - 0.25f) < 1e-5f);
        CHECK(std::fabs(out[0].accelY - (-0.95f)) < 1e-5f);

        // 1c. ACCEL already ahead of GYRO timestamp: emit immediately without stalling.
        CHECK(pairer.feedAccel(0.3f, -0.9f, 0.0f, 3005000ULL, single) == 0);
        CHECK(pairer.feedGyro(1.0f, 2.0f, 3.0f, 3000000ULL, true, zeroFallback, false, out) == 1);
        CHECK(!pairer.hasPendingGyro);
        CHECK(out[0].timestampNs == 3000000ULL);
        CHECK(std::fabs(out[0].accelX - 0.3f) < 1e-5f);

        // 1d. Missing ACCEL bounded fallback: newer GYRO flushes older pending GYRO,
        //     and flushIfAged(1) holds across 1 poll boundary then flushes on poll 2.
        CHECK(pairer.feedGyro(4.0f, 5.0f, 6.0f, 4000000ULL, true, zeroFallback, false, out) == 0);
        CHECK(pairer.hasPendingGyro);
        CHECK(pairer.feedGyro(7.0f, 8.0f, 9.0f, 4004000ULL, true, zeroFallback, false, out) == 1);
        CHECK(out[0].timestampNs == 4000000ULL);
        CHECK(std::fabs(out[0].gyroX - 4.0f) < 1e-5f);
        CHECK(std::fabs(out[0].accelX - 0.3f) < 1e-5f); // Last known ACCEL
        CHECK(pairer.hasPendingGyro);
        CHECK(pairer.pendingGyroTimestampNs == 4004000ULL);

        CHECK(!pairer.flushIfAged(1, zeroFallback, false, single)); // Age 0 -> 1 (survives batch split)
        CHECK(pairer.hasPendingGyro);
        CHECK(pairer.flushIfAged(1, zeroFallback, false, single));  // Age 1 >= 1 -> flushed
        CHECK(!pairer.hasPendingGyro);
        CHECK(single.timestampNs == 4004000ULL);
        CHECK(std::fabs(single.gyroX - 7.0f) < 1e-5f);
        CHECK(std::fabs(single.accelX - 0.3f) < 1e-5f);

        // 1e. ACCEL skipping timestamp: flushes older pending GYRO with PREVIOUS ACCEL before updating lastAccel.
        CHECK(pairer.feedGyro(11.0f, 12.0f, 13.0f, 5000000ULL, true, zeroFallback, false, out) == 0);
        CHECK(pairer.feedAccel(-0.4f, -0.8f, 0.2f, 5004000ULL, single) == 1);
        CHECK(single.timestampNs == 5000000ULL);
        CHECK(std::fabs(single.accelX - 0.3f) < 1e-5f); // Old accel, not future -0.4
        CHECK(pairer.feedGyro(14.0f, 15.0f, 16.0f, 5004000ULL, true, zeroFallback, false, out) == 1);
        CHECK(out[0].timestampNs == 5004000ULL);
        CHECK(std::fabs(out[0].accelX - (-0.4f)) < 1e-5f);

        // 1f. Zero, duplicate, and backward timestamps ignored safely (including N1 equal-timestamp ACCEL).
        CHECK(pairer.feedGyro(1.0f, 1.0f, 1.0f, 0ULL, true, zeroFallback, false, out) == 0);
        CHECK(pairer.feedGyro(1.0f, 1.0f, 1.0f, 5004000ULL, true, zeroFallback, false, out) == 0);
        CHECK(pairer.feedGyro(1.0f, 1.0f, 1.0f, 5003000ULL, true, zeroFallback, false, out) == 0);
        CHECK(pairer.feedAccel(9.0f, 9.0f, 9.0f, 0ULL, single) == 0);
        CHECK(pairer.feedAccel(9.0f, 9.0f, 9.0f, 5004000ULL, single) == 0);
        CHECK(pairer.feedAccel(9.0f, 9.0f, 9.0f, 4000000ULL, single) == 0);
        CHECK(std::fabs(pairer.lastAccel[0] - (-0.4f)) < 1e-5f);
        // N1 explicit ordering: ACCEL(t, A) -> ACCEL(t, B) -> GYRO(t) preserves first-seen A.
        CHECK(pairer.feedAccel(0.11f, -0.92f, 0.33f, 7000000ULL, single) == 0);
        CHECK(pairer.feedAccel(0.88f, 0.77f, 0.66f, 7000000ULL, single) == 0);
        CHECK(pairer.feedGyro(5.0f, 6.0f, 7.0f, 7000000ULL, true, zeroFallback, false, out) == 1);
        CHECK(out[0].timestampNs == 7000000ULL);
        CHECK(std::fabs(out[0].accelX - 0.11f) < 1e-5f);
        CHECK(std::fabs(out[0].accelY - (-0.92f)) < 1e-5f);

        // 1g. Reset clears state; fallback accel is used when no ACCEL event has arrived yet.
        pairer.reset();
        CHECK(!pairer.hasPendingGyro && !pairer.hasLastAccel && pairer.lastEmittedTimestampNs == 0);
        CHECK(pairer.feedGyro(2.0f, 3.0f, 4.0f, 100000ULL, true, customFallback, true, out) == 0);
        CHECK(!pairer.flushIfAged(1, customFallback, true, single));
        CHECK(pairer.flushIfAged(1, customFallback, true, single));
        CHECK(single.timestampNs == 100000ULL);
        CHECK(std::fabs(single.accelX - 0.1f) < 1e-5f);
        CHECK(std::fabs(single.accelY - (-0.98f)) < 1e-5f);

        // 1h. Gyro-only device (deviceHasAccel == false) emits immediately with zero accel.
        pairer.reset();
        CHECK(pairer.feedGyro(20.0f, -10.0f, 5.0f, 200000ULL, false, customFallback, true, out) == 1);
        CHECK(!pairer.hasPendingGyro);
        CHECK(out[0].timestampNs == 200000ULL);
        CHECK(std::fabs(out[0].accelX) < 1e-6f && std::fabs(out[0].accelY) < 1e-6f && std::fabs(out[0].accelZ) < 1e-6f);
    }

    // 2. Live QkmGamepadManager sensor pairing via SDL3 virtual gamepad with GYRO + ACCEL.
    {
        CHECK(QkmGamepadManager::initializeSdlOnMainThread());
        {
            QkmGamepadManager manager;
            QList<QkmGamepadSensorEvent> sensorEvents;
            QObject::connect(&manager, &QkmGamepadManager::sensorEvent, &manager,
                             [&](const QkmGamepadSensorEvent &e) { sensorEvents.append(e); },
                             Qt::DirectConnection);

            SDL_VirtualJoystickSensorDesc sensorDescs[2]{};
            sensorDescs[0].type = SDL_SENSOR_GYRO;
            sensorDescs[0].rate = 250.0f;
            sensorDescs[1].type = SDL_SENSOR_ACCEL;
            sensorDescs[1].rate = 250.0f;

            SDL_VirtualJoystickDesc desc{};
            SDL_INIT_INTERFACE(&desc);
            desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
            desc.vendor_id = 0x1234;
            desc.product_id = 0x5679;
            desc.naxes = 6;
            desc.nbuttons = 11;
            desc.nsensors = 2;
            desc.sensors = sensorDescs;
            desc.name = "QkmTestStageBSensorGamepad";

            const SDL_JoystickID vid = SDL_AttachVirtualJoystick(&desc);
            CHECK(vid != 0);
            manager.pollNow();
            manager.setSensorsEnabled(true);
            sensorEvents.clear();

            auto pushSensor = [&](SDL_SensorType type, Uint64 tsNs, float x, float y, float z) {
                SDL_Event ev{};
                ev.type = SDL_EVENT_GAMEPAD_SENSOR_UPDATE;
                ev.gsensor.which = vid;
                ev.gsensor.sensor = type;
                ev.gsensor.sensor_timestamp = tsNs;
                ev.gsensor.data[0] = x;
                ev.gsensor.data[1] = y;
                ev.gsensor.data[2] = z;
                CHECK(SDL_PushEvent(&ev));
            };

            // Same-timestamp GYRO first then ACCEL -> single paired frame in the same poll.
            pushSensor(SDL_SENSOR_GYRO, 100000000ULL, 1.0f, -0.5f, 0.25f);
            pushSensor(SDL_SENSOR_ACCEL, 100000000ULL, 0.0f, -SDL_STANDARD_GRAVITY, 0.0f);
            manager.pollNow();
            CHECK(sensorEvents.size() == 1);
            if (sensorEvents.size() == 1) {
                CHECK(sensorEvents.at(0).timestampNs == 100000000ULL);
                CHECK(std::fabs(sensorEvents.at(0).gyroX - 57.29578f) < 0.01f);
                CHECK(std::fabs(sensorEvents.at(0).accelY - (-1.0f)) < 0.001f);
            }

            // Missing ACCEL -> held on poll 1, flushed with previous ACCEL on poll 2.
            sensorEvents.clear();
            pushSensor(SDL_SENSOR_GYRO, 104000000ULL, 0.5f, 0.0f, 0.0f);
            manager.pollNow();
            CHECK(sensorEvents.isEmpty());
            manager.pollNow();
            CHECK(sensorEvents.size() == 1);
            if (sensorEvents.size() == 1) {
                CHECK(sensorEvents.at(0).timestampNs == 104000000ULL);
                CHECK(std::fabs(sensorEvents.at(0).accelY - (-1.0f)) < 0.001f);
            }

            CHECK(SDL_DetachVirtualJoystick(vid));
            manager.pollNow();
            manager.stopAndCloseAll();
        }
        QkmGamepadManager::shutdownSdlOnMainThread();
        CHECK(!QkmGamepadManager::isSdlInitialized());
    }

    // 3. Subpixel remainder accumulator (slow micro-aiming & reversal & NaN/Inf safety).
    {
        float remX = 0.0f;
        float remY = 0.0f;
        int sumX = 0;
        int sumY = 0;
        int maxStepX = 0;
        int maxStepY = 0;
        for (int i = 0; i < 100; ++i) {
            int dx = 0;
            int dy = 0;
            QKeyMapper_Worker::accumulateSubpixelDelta(0.25f, -0.30f, remX, remY, dx, dy);
            sumX += dx;
            sumY += dy;
            maxStepX = qMax(maxStepX, std::abs(dx));
            maxStepY = qMax(maxStepY, std::abs(dy));
        }
        CHECK(sumX == 25);
        CHECK(sumY == -30);
        CHECK(maxStepX == 1);
        CHECK(maxStepY == 1);
        CHECK(std::fabs(remX) < 1e-4f);
        CHECK(std::fabs(remY) < 1e-4f);

        // Direction reversal conserves fractional movement without overshooting.
        remX = 0.0f;
        remY = 0.0f;
        int dx = 0;
        int dy = 0;
        QKeyMapper_Worker::accumulateSubpixelDelta(0.4f, 0.0f, remX, remY, dx, dy);
        CHECK(dx == 0 && std::fabs(remX - 0.4f) < 1e-5f);
        QKeyMapper_Worker::accumulateSubpixelDelta(0.4f, 0.0f, remX, remY, dx, dy);
        CHECK(dx == 0 && std::fabs(remX - 0.8f) < 1e-5f);
        QKeyMapper_Worker::accumulateSubpixelDelta(-0.5f, 0.0f, remX, remY, dx, dy);
        CHECK(dx == 0 && std::fabs(remX - 0.3f) < 1e-5f);
        QKeyMapper_Worker::accumulateSubpixelDelta(-0.5f, 0.0f, remX, remY, dx, dy);
        CHECK(dx == 0 && std::fabs(remX - (-0.2f)) < 1e-5f);
        QKeyMapper_Worker::accumulateSubpixelDelta(-0.9f, 0.0f, remX, remY, dx, dy);
        CHECK(dx == -1 && std::fabs(remX - (-0.1f)) < 1e-5f);

        // NaN / Inf inputs must safely zero delta & remainder without poisoning future calls.
        const float nanVal = std::numeric_limits<float>::quiet_NaN();
        const float infVal = std::numeric_limits<float>::infinity();
        remX = 0.6f;
        remY = -0.6f;
        QKeyMapper_Worker::accumulateSubpixelDelta(nanVal, infVal, remX, remY, dx, dy);
        CHECK(dx == 0 && dy == 0 && remX == 0.0f && remY == 0.0f);
        QKeyMapper_Worker::accumulateSubpixelDelta(1.25f, -1.75f, remX, remY, dx, dy);
        CHECK(dx == 1 && dy == -1 && std::fabs(remX - 0.25f) < 1e-5f && std::fabs(remY - (-0.75f)) < 1e-5f);
    }
}

void testA8ReconcileSnapshotAndRemapAndRawTriggerBF2()
{
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    QKeyMapper_Worker::GamepadRuntimeConfig cfg;
    cfg.ltReleaseThreshold = 20;
    cfg.ltLightPressThreshold = 30;
    cfg.ltPressThreshold = 80;
    cfg.rtReleaseThreshold = 20;
    cfg.rtLightPressThreshold = 30;
    cfg.rtPressThreshold = 80;
    worker->updateGamepadRuntimeConfig(cfg);

    // 1. A8 worker checks: onJoystickRemapped & onJoystickUpdated(playerIndex change) settle held keys cleanly.
    {
        QkmGamepadDevice devP0;
        devP0.instanceId = 4101;
        devP0.playerIndex = 0;
        devP0.name = QStringLiteral("A8 Test Controller");
        devP0.isGamepad = true;
        devP0.numAxes = 6;
        devP0.numButtons = 11;
        worker->onJoystickAdded(devP0);

        QkmGamepadButtonEvent downA;
        downA.device = devP0;
        downA.eventType = GameControllerEvent;
        downA.button = 0;
        downA.pressed = true;
        worker->onJoystickButtonEvent(downA);
        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@0")));

        // Remap settles held button before adopting the updated metadata.
        worker->onJoystickRemapped(devP0);
        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@0")));

        // Press again under P0, then switch playerIndex 0 -> 1 via onJoystickUpdated:
        // old P0 key must release cleanly without dangling-reference UB.
        worker->onJoystickButtonEvent(downA);
        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@0")));

        QkmGamepadDevice devP1 = devP0;
        devP1.playerIndex = 1;
        worker->onJoystickUpdated(devP1);
        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@0")));

        downA.device = devP1;
        worker->onJoystickButtonEvent(downA);
        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@1")));

        worker->onJoystickRemoved(devP1);
        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key1(A/\u00D7)@1")));
    }

    // 2. A8 manager check: reconcileDevicesNow publishes updated snapshot BEFORE emitting deviceUpdated().
    {
        CHECK(QkmGamepadManager::initializeSdlOnMainThread());
        {
            QkmGamepadManager manager;
            SDL_VirtualJoystickDesc desc{};
            SDL_INIT_INTERFACE(&desc);
            desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
            desc.vendor_id = 0x1234;
            desc.product_id = 0x567A;
            desc.naxes = 6;
            desc.nbuttons = 11;
            desc.name = "QkmTestA8ReconcileGamepad";

            const SDL_JoystickID vid = SDL_AttachVirtualJoystick(&desc);
            const quint32 vidU32 = static_cast<quint32>(vid);
            CHECK(vid != 0);
            manager.pollNow();

            int observedUpdates = 0;
            int snapshotPlayerInSlot = -999;
            const QMetaObject::Connection cUpd = QObject::connect(
                &manager, &QkmGamepadManager::deviceUpdated, &manager,
                [&](const QkmGamepadDevice &updated) {
                    if (updated.instanceId == vidU32) {
                        ++observedUpdates;
                        const QList<QkmGamepadDevice> snaps = QkmGamepadManager::deviceSnapshots();
                        for (const QkmGamepadDevice &s : snaps) {
                            if (s.instanceId == vidU32) {
                                snapshotPlayerInSlot = s.playerIndex;
                                break;
                            }
                        }
                    }
                },
                Qt::DirectConnection);

            SDL_Gamepad *gp = SDL_GetGamepadFromID(vid);
            CHECK(gp != nullptr);
            if (gp != nullptr) {
                const int origPlayer = SDL_GetGamepadPlayerIndex(gp);
                const int newPlayer = (origPlayer == 3) ? 4 : 3;
                CHECK(SDL_SetGamepadPlayerIndex(gp, newPlayer));
                manager.reconcileDevicesNow();
                CHECK(observedUpdates == 1);
                CHECK(snapshotPlayerInSlot == newPlayer);
            }

            // Also verify SDL_EVENT_GAMEPAD_REMAPPED emits deviceRemapped after publishing snapshot.
            int observedRemaps = 0;
            const QMetaObject::Connection cRemap = QObject::connect(
                &manager, &QkmGamepadManager::deviceRemapped, &manager,
                [&](const QkmGamepadDevice &remapped) {
                    if (remapped.instanceId == vidU32) {
                        ++observedRemaps;
                    }
                },
                Qt::DirectConnection);
            SDL_Event remapEv{};
            remapEv.type = SDL_EVENT_GAMEPAD_REMAPPED;
            remapEv.gdevice.which = vid;
            CHECK(SDL_PushEvent(&remapEv));
            manager.pollNow();
            CHECK(observedRemaps == 1);

            QObject::disconnect(cRemap);
            QObject::disconnect(cUpd);
            CHECK(SDL_DetachVirtualJoystick(vid));
            manager.pollNow();
            manager.stopAndCloseAll();
        }
        QkmGamepadManager::shutdownSdlOnMainThread();
        CHECK(!QkmGamepadManager::isSdlInitialized());
    }

    // 3. B-F2 worker checks: raw SDL_Joystick centered axes 4/5 do NOT stick LT_Light/RT_Light at rest,
    //    while traditional -1..+1 raw triggers keep legacy behavior.
    {
        QkmGamepadDevice centeredRaw;
        centeredRaw.instanceId = 4201;
        centeredRaw.playerIndex = -1;
        centeredRaw.name = QStringLiteral("Flydigi Direwolf2 RawSim");
        centeredRaw.isGamepad = false;
        centeredRaw.numAxes = 6;
        centeredRaw.numButtons = 20;
        centeredRaw.rawLtRestNearZero = true;
        centeredRaw.rawRtRestNearZero = true;
        worker->onJoystickAdded(centeredRaw);

        auto sendRawAxis = [&](const QkmGamepadDevice &dev, int axis, qreal value) {
            QkmGamepadAxisEvent ev;
            ev.device = dev;
            ev.eventType = JoystickEvent;
            ev.axis = axis;
            ev.value = value;
            worker->onJoystickAxisEvent(ev);
        };

        // Resting near 0.0 (-512 / 32768 = -0.015625) must NOT press LT_Light or RT_Light.
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, -0.015625);
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_RT_BUTTON, -0.015625);
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.0);
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_RT_BUTTON, 0.0);
        {
            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)")));
            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)_Light")));
            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)")));
        }

        // Pulling toward +1.0 triggers Light then Heavy, then returning to 0.0 releases cleanly.
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.45);
        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.90);
        {
            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
            CHECK(keys.contains(QStringLiteral("Joy-Key11(LT)")));
        }
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.0);
        {
            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)")));
        }

        // Unplug while holding centered raw RT heavy releases cleanly via 0.0 neutralization.
        sendRawAxis(centeredRaw, JOYSTICK_AXIS_RT_BUTTON, 0.90);
        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key12(RT)")));
        worker->onJoystickRemoved(centeredRaw);
        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key12(RT)")));
        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key12(RT)_Light")));

        // B2 regression: legal 0% release threshold (0% / 30% / 50%) must release LT and RT cleanly
        // from both Light and Heavy back to exact 0.0 BEFORE unplug, while preserving multi-source holders.
        {
            QKeyMapper_Worker::GamepadRuntimeConfig zeroRelCfg = cfg;
            zeroRelCfg.ltReleaseThreshold = 0;
            zeroRelCfg.ltLightPressThreshold = 30;
            zeroRelCfg.ltPressThreshold = 50;
            zeroRelCfg.rtReleaseThreshold = 0;
            zeroRelCfg.rtLightPressThreshold = 30;
            zeroRelCfg.rtPressThreshold = 50;
            worker->updateGamepadRuntimeConfig(zeroRelCfg);

            QkmGamepadDevice centeredOther = centeredRaw;
            centeredOther.instanceId = 4203;
            worker->onJoystickAdded(centeredRaw);
            worker->onJoystickAdded(centeredOther);

            // LT: Heavy (0.90) -> exact 0.0 must leave neither Heavy nor Light held.
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.90);
            CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.0);
            {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)")));
                CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
            }
            // LT: Light (0.35) -> exact 0.0 must release Light immediately.
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.35);
            CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.0);
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));

            // RT: Heavy (0.90) -> exact 0.0 and Light (0.35) -> exact 0.0 must release cleanly.
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_RT_BUTTON, 0.90);
            CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key12(RT)")));
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_RT_BUTTON, 0.0);
            {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)")));
                CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)_Light")));
            }
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_RT_BUTTON, 0.35);
            CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key12(RT)_Light")));
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_RT_BUTTON, 0.0);
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key12(RT)_Light")));

            // Multi-source holder protection under 0% release: other device still holds LT_Light.
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.35);
            sendRawAxis(centeredOther, JOYSTICK_AXIS_LT_BUTTON, 0.35);
            sendRawAxis(centeredRaw, JOYSTICK_AXIS_LT_BUTTON, 0.0);
            CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
            sendRawAxis(centeredOther, JOYSTICK_AXIS_LT_BUTTON, 0.0);
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));

            worker->onJoystickRemoved(centeredRaw);
            worker->onJoystickRemoved(centeredOther);
            worker->updateGamepadRuntimeConfig(cfg);
        }

        // Counter-example: traditional -1.0-resting raw joystick keeps -1..+1 range.
        QkmGamepadDevice legacyRaw;
        legacyRaw.instanceId = 4202;
        legacyRaw.playerIndex = -1;
        legacyRaw.name = QStringLiteral("Legacy Raw Trigger Sim");
        legacyRaw.isGamepad = false;
        legacyRaw.numAxes = 6;
        legacyRaw.numButtons = 12;
        legacyRaw.rawLtRestNearZero = false;
        legacyRaw.rawRtRestNearZero = false;
        worker->onJoystickAdded(legacyRaw);

        sendRawAxis(legacyRaw, JOYSTICK_AXIS_LT_BUTTON, -1.0);
        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
        sendRawAxis(legacyRaw, JOYSTICK_AXIS_LT_BUTTON, 0.0); // 50% of [-1, +1] -> Light
        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
        worker->onJoystickRemoved(legacyRaw);
        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
    }

    // 4. B-F2 SDL3 manager-level lazy initial-state probe on raw SDL_Joystick (DirectInput timing).
    {
        CHECK(QkmGamepadManager::initializeSdlOnMainThread());
        {
            QkmGamepadManager manager;
            QList<QkmGamepadAxisEvent> axisEvents;
            QObject::connect(&manager, &QkmGamepadManager::axisEvent, &manager,
                             [&](const QkmGamepadAxisEvent &e) { axisEvents.append(e); },
                             Qt::DirectConnection);

            SDL_VirtualJoystickDesc rawCenteredDesc{};
            SDL_INIT_INTERFACE(&rawCenteredDesc);
            rawCenteredDesc.type = SDL_JOYSTICK_TYPE_FLIGHT_STICK;
            rawCenteredDesc.vendor_id = 0x1234;
            rawCenteredDesc.product_id = 0x567B;
            rawCenteredDesc.naxes = 6;
            rawCenteredDesc.nbuttons = 10;
            rawCenteredDesc.name = "QkmTestRawCenteredAxis";

            const SDL_JoystickID rawId = SDL_AttachVirtualJoystick(&rawCenteredDesc);
            CHECK(rawId != 0);
            manager.pollNow();

            SDL_Joystick *rawJs = SDL_GetJoystickFromID(rawId);
            CHECK(rawJs != nullptr);
            CHECK(!SDL_IsGamepad(rawId));
            if (rawJs != nullptr) {
                // First update establishes SDL3 initial axis state = -512 (~ -0.0156), matching Direwolf 2 D-Input.
                CHECK(SDL_SetJoystickVirtualAxis(rawJs, JOYSTICK_AXIS_LT_BUTTON, -512));
                CHECK(SDL_SetJoystickVirtualAxis(rawJs, JOYSTICK_AXIS_RT_BUTTON, -32768));
                manager.pollNow();

                // Second update jitters axis 4 and axis 5 slightly -> lazy probe must mark LT centered, RT legacy.
                axisEvents.clear();
                CHECK(SDL_SetJoystickVirtualAxis(rawJs, JOYSTICK_AXIS_LT_BUTTON, -256));
                CHECK(SDL_SetJoystickVirtualAxis(rawJs, JOYSTICK_AXIS_RT_BUTTON, -32000));
                manager.pollNow();

                bool sawLt = false;
                bool sawRt = false;
                for (const QkmGamepadAxisEvent &ev : std::as_const(axisEvents)) {
                    if (ev.device.instanceId == static_cast<quint32>(rawId)) {
                        if (ev.axis == JOYSTICK_AXIS_LT_BUTTON) {
                            sawLt = true;
                            CHECK(ev.device.rawLtRestNearZero);
                            CHECK(!ev.device.rawRtRestNearZero);
                        } else if (ev.axis == JOYSTICK_AXIS_RT_BUTTON) {
                            sawRt = true;
                            CHECK(!ev.device.rawRtRestNearZero);
                        }
                    }
                }
                CHECK(sawLt);
                CHECK(sawRt);
            }

            CHECK(SDL_DetachVirtualJoystick(rawId));
            manager.pollNow();

            // 5. B1 regression (Manager -> Worker pipeline): mid-travel plug-in recovery & midpoint stability.
            {
                QKeyMapper_Worker::GamepadRuntimeConfig defaultTriggerCfg = cfg;
                defaultTriggerCfg.ltReleaseThreshold = GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT;         // 15%
                defaultTriggerCfg.ltLightPressThreshold = GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT;   // 30%
                defaultTriggerCfg.ltPressThreshold = GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT;             // 50%
                defaultTriggerCfg.rtReleaseThreshold = GAMEPAD_TRIGGER_RELEASE_THRESHOLD_PERCENT_DEFAULT;
                defaultTriggerCfg.rtLightPressThreshold = GAMEPAD_TRIGGER_LIGHTPRESS_THRESHOLD_PERCENT_DEFAULT;
                defaultTriggerCfg.rtPressThreshold = GAMEPAD_TRIGGER_PRESS_THRESHOLD_PERCENT_DEFAULT;
                worker->updateGamepadRuntimeConfig(defaultTriggerCfg);

                const QMetaObject::Connection cAdd = QObject::connect(
                    &manager, &QkmGamepadManager::deviceAdded, worker, &QKeyMapper_Worker::onJoystickAdded, Qt::DirectConnection);
                const QMetaObject::Connection cRem = QObject::connect(
                    &manager, &QkmGamepadManager::deviceRemoved, worker, &QKeyMapper_Worker::onJoystickRemoved, Qt::DirectConnection);
                const QMetaObject::Connection cUpd = QObject::connect(
                    &manager, &QkmGamepadManager::deviceUpdated, worker, &QKeyMapper_Worker::onJoystickUpdated, Qt::DirectConnection);
                const QMetaObject::Connection cAxis = QObject::connect(
                    &manager, &QkmGamepadManager::axisEvent, worker, &QKeyMapper_Worker::onJoystickAxisEvent, Qt::DirectConnection);

                auto findSnapshot = [](quint32 id, QkmGamepadDevice &out) -> bool {
                    const QList<QkmGamepadDevice> snaps = QkmGamepadManager::deviceSnapshots();
                    for (const QkmGamepadDevice &s : snaps) {
                        if (s.instanceId == id) {
                            out = s;
                            return true;
                        }
                    }
                    return false;
                };

                // B1-a: Legacy -1..+1 trigger plugged in half-pressed at +0.10 -> released to -1.0 ->
                //       pressed again to +0.10 (55% >= 50% Heavy) -> held at 0.0 -> released to -1.0.
                {
                    SDL_VirtualJoystickDesc legacyHalfDesc = rawCenteredDesc;
                    legacyHalfDesc.product_id = 0x567C;
                    legacyHalfDesc.name = "QkmTestB1LegacyHalfPlug";
                    const SDL_JoystickID lid = SDL_AttachVirtualJoystick(&legacyHalfDesc);
                    CHECK(lid != 0);
                    manager.pollNow();
                    SDL_Joystick *ljs = SDL_GetJoystickFromID(lid);
                    CHECK(ljs != nullptr);
                    if (ljs != nullptr) {
                        CHECK(SDL_SetJoystickVirtualAxis(ljs, JOYSTICK_AXIS_LT_BUTTON, 3277)); // ~ +0.10
                        manager.pollNow();
                        QkmGamepadDevice snap;
                        CHECK(findSnapshot(static_cast<quint32>(lid), snap) && snap.rawLtRestNearZero);

                        // Release to -1.0 -> must recover to legacy -1..+1 range.
                        CHECK(SDL_SetJoystickVirtualAxis(ljs, JOYSTICK_AXIS_LT_BUTTON, -32768));
                        manager.pollNow();
                        CHECK(findSnapshot(static_cast<quint32>(lid), snap) && !snap.rawLtRestNearZero);
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));

                        // Press again to +0.10 -> 55% of [-1, +1] -> must trigger Heavy Joy-Key11(LT).
                        CHECK(SDL_SetJoystickVirtualAxis(ljs, JOYSTICK_AXIS_LT_BUTTON, 3277));
                        manager.pollNow();
                        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));

                        // Crossing/holding at 0.0 across multiple polls must NEVER flip back to zero-centered.
                        CHECK(SDL_SetJoystickVirtualAxis(ljs, JOYSTICK_AXIS_LT_BUTTON, 0));
                        for (int p = 0; p < 5; ++p) {
                            manager.pollNow();
                        }
                        CHECK(findSnapshot(static_cast<quint32>(lid), snap) && !snap.rawLtRestNearZero);
                        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));

                        // Release to -1.0 -> cleanly releases Heavy.
                        CHECK(SDL_SetJoystickVirtualAxis(ljs, JOYSTICK_AXIS_LT_BUTTON, -32768));
                        manager.pollNow();
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
                    }
                    CHECK(SDL_DetachVirtualJoystick(lid));
                    manager.pollNow();
                }

                // B1-b: Zero-centered raw axis plugged in deflected at +0.75 -> returned to -512 (~ -0.0156)
                //       and settles -> must recover to zero-centered and release any Light key;
                //       subsequent press to +0.90 and return to 0.0 works cleanly.
                {
                    SDL_VirtualJoystickDesc centeredDeflDesc = rawCenteredDesc;
                    centeredDeflDesc.product_id = 0x567D;
                    centeredDeflDesc.name = "QkmTestB1CenteredDeflectedPlug";
                    const SDL_JoystickID cid = SDL_AttachVirtualJoystick(&centeredDeflDesc);
                    CHECK(cid != 0);
                    manager.pollNow();
                    SDL_Joystick *cjs = SDL_GetJoystickFromID(cid);
                    CHECK(cjs != nullptr);
                    if (cjs != nullptr) {
                        CHECK(SDL_SetJoystickVirtualAxis(cjs, JOYSTICK_AXIS_LT_BUTTON, 24576)); // +0.75
                        manager.pollNow();
                        QkmGamepadDevice snap;
                        CHECK(findSnapshot(static_cast<quint32>(cid), snap) && !snap.rawLtRestNearZero);

                        // Return to resting -512 (-0.0156) and settle over 3 polls.
                        CHECK(SDL_SetJoystickVirtualAxis(cjs, JOYSTICK_AXIS_LT_BUTTON, -512));
                        for (int p = 0; p < 3; ++p) {
                            manager.pollNow();
                        }
                        CHECK(findSnapshot(static_cast<quint32>(cid), snap) && snap.rawLtRestNearZero);
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));

                        // Subsequent press to +0.90 -> Heavy, then back to 0.0 -> immediate clean release.
                        CHECK(SDL_SetJoystickVirtualAxis(cjs, JOYSTICK_AXIS_LT_BUTTON, 29490)); // ~ +0.90
                        manager.pollNow();
                        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
                        CHECK(SDL_SetJoystickVirtualAxis(cjs, JOYSTICK_AXIS_LT_BUTTON, 0));
                        manager.pollNow();
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)_Light")));
                    }
                    CHECK(SDL_DetachVirtualJoystick(cid));
                    manager.pollNow();
                }

                // B1-c: Confirmed legacy trigger plugged in at -1.0 crossing/holding 0.0 must stay legacy.
                {
                    SDL_VirtualJoystickDesc legacyNormDesc = rawCenteredDesc;
                    legacyNormDesc.product_id = 0x567E;
                    legacyNormDesc.name = "QkmTestB1LegacyNormalMidpoint";
                    const SDL_JoystickID nid = SDL_AttachVirtualJoystick(&legacyNormDesc);
                    CHECK(nid != 0);
                    manager.pollNow();
                    SDL_Joystick *njs = SDL_GetJoystickFromID(nid);
                    CHECK(njs != nullptr);
                    if (njs != nullptr) {
                        CHECK(SDL_SetJoystickVirtualAxis(njs, JOYSTICK_AXIS_LT_BUTTON, -32768));
                        manager.pollNow();
                        QkmGamepadDevice snap;
                        CHECK(findSnapshot(static_cast<quint32>(nid), snap) && !snap.rawLtRestNearZero);

                        // Move to 0.0 (50% Heavy) and hold for 5 polls -> must NEVER reclassify as zero-centered.
                        CHECK(SDL_SetJoystickVirtualAxis(njs, JOYSTICK_AXIS_LT_BUTTON, 0));
                        for (int p = 0; p < 5; ++p) {
                            manager.pollNow();
                        }
                        CHECK(findSnapshot(static_cast<quint32>(nid), snap) && !snap.rawLtRestNearZero);
                        CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));

                        CHECK(SDL_SetJoystickVirtualAxis(njs, JOYSTICK_AXIS_LT_BUTTON, -32768));
                        manager.pollNow();
                        CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-Key11(LT)")));
                    }
                    CHECK(SDL_DetachVirtualJoystick(nid));
                    manager.pollNow();
                }

                // B1-R: Confirmed zero-centered bi-directional raw axis (e.g. Direwolf 2 D-Input a4/a5 resting at -512)
                //       deflected strongly negative (-30000) and returned to -512 or exact 0 must stay zero-centered
                //       and never emit/stick Joy-Key11(LT) / Joy-Key12(RT) Light or Heavy before detach.
                {
                    SDL_VirtualJoystickDesc biDirDesc = rawCenteredDesc;
                    biDirDesc.product_id = 0x567F;
                    biDirDesc.name = "QkmTestB1RZeroCenteredNegTravel";
                    const SDL_JoystickID bid = SDL_AttachVirtualJoystick(&biDirDesc);
                    CHECK(bid != 0);
                    manager.pollNow();
                    SDL_Joystick *bjs = SDL_GetJoystickFromID(bid);
                    CHECK(bjs != nullptr);
                    if (bjs != nullptr) {
                        // Establish stable resting state at -512 (~ -0.01563) on both axis 4 (LT) and axis 5 (RT).
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_LT_BUTTON, -512));
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_RT_BUTTON, -512));
                        for (int p = 0; p < 4; ++p) {
                            manager.pollNow();
                        }
                        QkmGamepadDevice snap;
                        CHECK(findSnapshot(static_cast<quint32>(bid), snap)
                              && snap.rawLtRestNearZero && snap.rawRtRestNearZero);

                        // Deflect strongly negative (-30000 ~ -0.91556) across multiple polls (event + main poll),
                        // then release back to -512 and poll 5 times.
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_LT_BUTTON, -30000));
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_RT_BUTTON, -30000));
                        for (int p = 0; p < 3; ++p) {
                            manager.pollNow();
                        }
                        CHECK(findSnapshot(static_cast<quint32>(bid), snap)
                              && snap.rawLtRestNearZero && snap.rawRtRestNearZero);
                        {
                            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)_Light")));
                        }

                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_LT_BUTTON, -512));
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_RT_BUTTON, -512));
                        for (int p = 0; p < 5; ++p) {
                            manager.pollNow();
                        }
                        CHECK(findSnapshot(static_cast<quint32>(bid), snap)
                              && snap.rawLtRestNearZero && snap.rawRtRestNearZero);
                        {
                            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)_Light")));
                        }

                        // Return to exact 0 must also emit neither Light nor Heavy.
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_LT_BUTTON, 0));
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_RT_BUTTON, 0));
                        manager.pollNow();
                        {
                            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)_Light")));
                        }

                        // Positive press (+0.90) on LT & RT -> Heavy and return to -512 -> clean release before detach.
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_LT_BUTTON, 29490));
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_RT_BUTTON, 29490));
                        manager.pollNow();
                        {
                            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                            CHECK(keys.contains(QStringLiteral("Joy-Key11(LT)")));
                            CHECK(keys.contains(QStringLiteral("Joy-Key12(RT)")));
                        }
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_LT_BUTTON, -512));
                        CHECK(SDL_SetJoystickVirtualAxis(bjs, JOYSTICK_AXIS_RT_BUTTON, -512));
                        manager.pollNow();
                        {
                            const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key11(LT)_Light")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)")));
                            CHECK(!keys.contains(QStringLiteral("Joy-Key12(RT)_Light")));
                        }
                    }
                    CHECK(SDL_DetachVirtualJoystick(bid));
                    manager.pollNow();
                }

                QObject::disconnect(cAdd);
                QObject::disconnect(cRem);
                QObject::disconnect(cUpd);
                QObject::disconnect(cAxis);
                worker->updateGamepadRuntimeConfig(cfg);
            }

            manager.stopAndCloseAll();
        }
        QkmGamepadManager::shutdownSdlOnMainThread();
        CHECK(!QkmGamepadManager::isSdlInitialized());
    }
}

bool waitForCondition(const std::function<bool()> &predicate, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        if (predicate()) {
            return true;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(5);
    }
    return predicate();
}

QString formatLogicalGamepadKey(const QString &baseKey, int playerIndex)
{
    if (playerIndex >= JOYSTICK_PLAYER_INDEX_MIN && playerIndex <= JOYSTICK_PLAYER_INDEX_MAX) {
        return QStringLiteral("%1@%2").arg(baseKey, QString::number(playerIndex));
    }
    return baseKey;
}

class ViGEmFeederClient
{
public:
    bool start(const QString &feederExePath)
    {
        m_proc.setProcessChannelMode(QProcess::SeparateChannels);
        m_proc.start(feederExePath, QStringList{});
        if (!m_proc.waitForStarted(5000)) {
            std::fprintf(stderr, "[ViGEmE2E] Failed to start feeder: %s\n", qPrintable(feederExePath));
            return false;
        }
        const QString readyLine = readLine(5000);
        if (readyLine != QStringLiteral("READY VIGEM")) {
            std::fprintf(stderr, "[ViGEmE2E] Feeder did not report READY VIGEM (got: '%s')\n",
                         qPrintable(readyLine));
            return false;
        }
        return true;
    }

    QString sendCommand(const QString &command, int timeoutMs = 5000)
    {
        const QByteArray payload = (command + QLatin1Char('\n')).toUtf8();
        if (m_proc.write(payload) != payload.size() || !m_proc.waitForBytesWritten(timeoutMs)) {
            return QStringLiteral("ERR write_failed");
        }
        return readLine(timeoutMs);
    }

    bool stop()
    {
        if (m_proc.state() == QProcess::NotRunning) {
            return true;
        }
        const QString reply = sendCommand(QStringLiteral("QUIT"), 5000);
        if (!m_proc.waitForFinished(5000)) {
            m_proc.kill();
            m_proc.waitForFinished(2000);
            return false;
        }
        return reply == QStringLiteral("OK BYE") && m_proc.exitCode() == 0;
    }

    ~ViGEmFeederClient()
    {
        stop();
    }

private:
    QString readLine(int timeoutMs)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            const int nl = m_buffer.indexOf('\n');
            if (nl >= 0) {
                QByteArray raw = m_buffer.left(nl);
                m_buffer.remove(0, nl + 1);
                if (!raw.isEmpty() && raw.endsWith('\r')) {
                    raw.chop(1);
                }
                return QString::fromUtf8(raw);
            }
            if (!m_proc.waitForReadyRead(50)) {
                if (m_proc.state() == QProcess::NotRunning) {
                    m_buffer.append(m_proc.readAllStandardOutput());
                    break;
                }
            }
            else {
                m_buffer.append(m_proc.readAllStandardOutput());
            }
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        }
        const int nl = m_buffer.indexOf('\n');
        if (nl >= 0) {
            QByteArray raw = m_buffer.left(nl);
            m_buffer.remove(0, nl + 1);
            if (!raw.isEmpty() && raw.endsWith('\r')) {
                raw.chop(1);
            }
            return QString::fromUtf8(raw);
        }
        return QString();
    }

    QProcess m_proc;
    QByteArray m_buffer;
};

void testViGEmRealDriverE2E(const QString &feederExePath, const QString &rawInputSetting)
{
    std::printf("[ViGEmE2E] Starting real ViGEmBus -> SDL3 -> QkmGamepadManager -> QKeyMapper_Worker E2E (RAWINPUT=%s)\n",
                rawInputSetting.isEmpty() ? "default(0)" : qPrintable(rawInputSetting));
    std::fflush(stdout);

    if (!rawInputSetting.isEmpty()) {
        SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, rawInputSetting.toLatin1().constData());
    }

    CHECK(!QkmGamepadManager::isSdlInitialized());
    CHECK(QkmGamepadManager::initializeSdlOnMainThread());
    CHECK(QkmGamepadManager::isSdlInitialized());

    QThread workerThread;
    workerThread.setObjectName(QStringLiteral("QkmViGEmE2EWorkerThread"));
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    worker->moveToThread(&workerThread);

    QObject::connect(&workerThread, &QThread::started, worker, &QKeyMapper_Worker::threadStarted);
    QObject::connect(&workerThread, &QThread::finished, worker, &QKeyMapper_Worker::threadFinished);
    workerThread.start();

    QKeyMapper_Worker::GamepadRuntimeConfig runtimeCfg;
    runtimeCfg.acceptVirtualGamepadInput = false;
    worker->updateGamepadRuntimeConfig(runtimeCfg);
    QMetaObject::invokeMethod(worker, "onGuiFrontendReady", Qt::BlockingQueuedConnection);

    // Attach lightweight thread-safe counters onto worker's QkmGamepadManager without modifying product code.
    auto sensorCount = std::make_shared<std::atomic<int>>(0);
    auto touchpadCount = std::make_shared<std::atomic<int>>(0);
    QkmGamepadManager *managerPtr = nullptr;
    QMetaObject::invokeMethod(worker, [&managerPtr, worker, sensorCount, touchpadCount]() {
        managerPtr = worker->findChild<QkmGamepadManager *>();
        if (managerPtr != nullptr) {
            managerPtr->setMappingActive(true); // Exercise live 2ms PreciseTimer polling
            QObject::connect(managerPtr, &QkmGamepadManager::sensorEvent, managerPtr,
                             [sensorCount](const QkmGamepadSensorEvent &) { sensorCount->fetch_add(1); },
                             Qt::DirectConnection);
            QObject::connect(managerPtr, &QkmGamepadManager::touchpadEvent, managerPtr,
                             [touchpadCount](const QkmGamepadTouchpadEvent &) { touchpadCount->fetch_add(1); },
                             Qt::DirectConnection);
        }
    }, Qt::BlockingQueuedConnection);
    CHECK(managerPtr != nullptr);

    auto syncAcceptVirtualGamepadInput = [worker, &runtimeCfg](bool acceptVirtual) {
        runtimeCfg.acceptVirtualGamepadInput = acceptVirtual;
        worker->updateGamepadRuntimeConfig(runtimeCfg);
        // Barrier ensures the queued worker-thread transition has run before submitting the next ViGEm report.
        QMetaObject::invokeMethod(worker, []() {}, Qt::BlockingQueuedConnection);
    };

    // Record any pre-existing host controller instance IDs before attaching ViGEm devices.
    QSet<quint32> baselineIds;
    {
        const QList<QkmGamepadDevice> initialSnapshots = QkmGamepadManager::deviceSnapshots();
        for (const QkmGamepadDevice &dev : initialSnapshots) {
            baselineIds.insert(dev.instanceId);
        }
    }

    auto findAnyNewDevice = [&baselineIds](QkmGamepadDevice &out,
                                           const QSet<quint32> &excludeIds = {}) -> bool {
        const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
        for (const QkmGamepadDevice &dev : snapshots) {
            if (baselineIds.contains(dev.instanceId) || excludeIds.contains(dev.instanceId)) {
                continue;
            }
            out = dev;
            return true;
        }
        return false;
    };

    auto findNewDeviceByVidPid = [&baselineIds](quint16 vid, quint16 pid, QkmGamepadDevice &out,
                                                const QSet<quint32> &excludeIds = {}) -> bool {
        const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
        for (const QkmGamepadDevice &dev : snapshots) {
            if (baselineIds.contains(dev.instanceId) || excludeIds.contains(dev.instanceId)) {
                continue;
            }
            if (dev.vendorId == vid && dev.productId == pid) {
                out = dev;
                return true;
            }
        }
        return false;
    };

    auto hasDeviceId = [](quint32 instanceId) -> bool {
        const QList<QkmGamepadDevice> snapshots = QkmGamepadManager::deviceSnapshots();
        for (const QkmGamepadDevice &dev : snapshots) {
            if (dev.instanceId == instanceId) {
                return true;
            }
        }
        return false;
    };

    ViGEmFeederClient feeder;
    CHECK(feeder.start(feederExePath));

    // Scenario 1: QKeyMapper-signature ViGEm X360 (0x045E / 0xABCD) anti-feedback & VID/PID propagation check.
    {
        syncAcceptVirtualGamepadInput(false);

        const QString attachReply = feeder.sendCommand(QStringLiteral("ATTACH_X360 x_qkm 0x045E 0xABCD"));
        std::printf("[ViGEmE2E] X360(QKM-PID) attach: %s\n", qPrintable(attachReply));
        CHECK(attachReply.startsWith(QStringLiteral("OK ATTACHED x_qkm x360 0x045E 0xABCD")));

        QkmGamepadDevice qkmX360;
        const bool found = waitForCondition([&]() { return findAnyNewDevice(qkmX360); }, 6000);
        CHECK(found);
        if (found) {
            std::printf("[ViGEmE2E] Observed X360(QKM-PID): id=%u player=%d name='%s' vid=0x%04X pid=0x%04X serial='%s' isGamepad=%d blacklisted=%d\n",
                        qkmX360.instanceId, qkmX360.playerIndex, qPrintable(qkmX360.name),
                        qkmX360.vendorId, qkmX360.productId, qPrintable(qkmX360.serial),
                        qkmX360.isGamepad ? 1 : 0, qkmX360.blacklisted ? 1 : 0);
            CHECK(qkmX360.isGamepad);
            // A7: Both Win11 and Win10 verified SDL3 propagates ViGEm X360 QKM-PID (0x045E/0xABCD)
            // under both RAWINPUT=0 and RAWINPUT=1, so blacklist recognition is mandatory.
            CHECK(qkmX360.blacklisted);
            if (qkmX360.blacklisted) {
                const QString keyA = formatLogicalGamepadKey(QStringLiteral("Joy-Key1(A/\u00D7)"), qkmX360.playerIndex);
                CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT x_qkm 0x1000 0 0 0 0 0 0")) == QStringLiteral("OK"));
                waitForCondition([&]() { return false; }, 120);
                CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(keyA));
                CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT x_qkm 0x0000 0 0 0 0 0 0")) == QStringLiteral("OK"));
            }
            CHECK(feeder.sendCommand(QStringLiteral("DETACH x_qkm")) == QStringLiteral("OK DETACHED x_qkm"));
            CHECK(waitForCondition([&]() { return !hasDeviceId(qkmX360.instanceId); }, 6000));
        }
        else {
            feeder.sendCommand(QStringLiteral("DETACH x_qkm"));
        }
    }

    // Scenario 2: Standard Xbox 360 (0x045E / 0x028E, non-blacklisted) full buttons, D-Pad, stick, triggers & hold-unplug.
    {
        syncAcceptVirtualGamepadInput(false);

        const QString attachReply = feeder.sendCommand(QStringLiteral("ATTACH_X360 x1"));
        std::printf("[ViGEmE2E] X360(std) attach: %s\n", qPrintable(attachReply));
        CHECK(attachReply.startsWith(QStringLiteral("OK ATTACHED x1 x360 0x045E 0x028E")));

        QkmGamepadDevice x360Dev;
        const bool found = waitForCondition([&]() {
            return findNewDeviceByVidPid(0x045Eu, 0x028Eu, x360Dev);
        }, 6000);
        CHECK(found);
        if (found) {
            std::printf("[ViGEmE2E] Observed X360(std): id=%u player=%d name='%s' vid=0x%04X pid=0x%04X isGamepad=%d blacklisted=%d\n",
                        x360Dev.instanceId, x360Dev.playerIndex, qPrintable(x360Dev.name),
                        x360Dev.vendorId, x360Dev.productId,
                        x360Dev.isGamepad ? 1 : 0, x360Dev.blacklisted ? 1 : 0);
            CHECK(x360Dev.isGamepad);
            CHECK(!x360Dev.blacklisted);

            const QString keyA = formatLogicalGamepadKey(QStringLiteral("Joy-Key1(A/\u00D7)"), x360Dev.playerIndex);
            const QString keyB = formatLogicalGamepadKey(QStringLiteral("Joy-Key2(B/\u25CB)"), x360Dev.playerIndex);
            const QString keyX = formatLogicalGamepadKey(QStringLiteral("Joy-Key3(X/\u25A1)"), x360Dev.playerIndex);
            const QString keyY = formatLogicalGamepadKey(QStringLiteral("Joy-Key4(Y/\u25B3)"), x360Dev.playerIndex);
            const QString keyLB = formatLogicalGamepadKey(QStringLiteral("Joy-Key5(LB)"), x360Dev.playerIndex);
            const QString keyRB = formatLogicalGamepadKey(QStringLiteral("Joy-Key6(RB)"), x360Dev.playerIndex);
            const QString keyUp = formatLogicalGamepadKey(QStringLiteral("Joy-DPad-Up"), x360Dev.playerIndex);
            const QString keyRight = formatLogicalGamepadKey(QStringLiteral("Joy-DPad-Right"), x360Dev.playerIndex);
            const QString keyLeft = formatLogicalGamepadKey(QStringLiteral("Joy-DPad-Left"), x360Dev.playerIndex);
            const QString keyLsLeft = formatLogicalGamepadKey(QStringLiteral("Joy-LS-Left"), x360Dev.playerIndex);
            const QString keyLT = formatLogicalGamepadKey(QStringLiteral("Joy-Key11(LT)"), x360Dev.playerIndex);
            const QString keyRT = formatLogicalGamepadKey(QStringLiteral("Joy-Key12(RT)"), x360Dev.playerIndex);

            // Face buttons (A/B/X/Y) + shoulders (LB/RB)
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT x1 0xF300 0 0 0 0 0 0")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return keys.contains(keyA) && keys.contains(keyB) && keys.contains(keyX)
                    && keys.contains(keyY) && keys.contains(keyLB) && keys.contains(keyRB);
            }, 2000));

            // Release face/shoulders, press D-Pad diagonal (Up+Right) + LT + RT + LS Left
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT x1 0x0009 255 255 -32767 0 0 0")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return !keys.contains(keyA) && keys.contains(keyUp) && keys.contains(keyRight)
                    && keys.contains(keyLT) && keys.contains(keyRT) && keys.contains(keyLsLeft);
            }, 2000));

            // Diagonal -> cardinal (Up only) and release triggers/stick
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT x1 0x0001 0 0 0 0 0 0")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return keys.contains(keyUp) && !keys.contains(keyRight)
                    && !keys.contains(keyLT) && !keys.contains(keyRT) && !keys.contains(keyLsLeft);
            }, 2000));

            // Hold A + DPad-Left + LS-Left and unplug WITHOUT sending release!
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT x1 0x1004 0 0 -32767 0 0 0")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return keys.contains(keyA) && keys.contains(keyLeft) && keys.contains(keyLsLeft);
            }, 2000));

            CHECK(feeder.sendCommand(QStringLiteral("DETACH x1")) == QStringLiteral("OK DETACHED x1"));
            CHECK(waitForCondition([&]() { return !hasDeviceId(x360Dev.instanceId); }, 6000));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return !keys.contains(keyA) && !keys.contains(keyLeft) && !keys.contains(keyLsLeft);
            }, 2000));
        }
        else {
            feeder.sendCommand(QStringLiteral("DETACH x1"));
        }
    }

    // Scenario 3: Default ViGEm DS4 (0x054C / 0x05C4) anti-feedback blacklist + runtime-disable release + hold-unplug.
    {
        syncAcceptVirtualGamepadInput(false);

        const QString attachReply = feeder.sendCommand(QStringLiteral("ATTACH_DS4 d1"));
        std::printf("[ViGEmE2E] DS4(v1) attach: %s\n", qPrintable(attachReply));
        CHECK(attachReply.startsWith(QStringLiteral("OK ATTACHED d1 ds4")));

        QkmGamepadDevice ds4Dev;
        const bool found = waitForCondition([&]() {
            return findNewDeviceByVidPid(VIRTUALGAMPAD_VENDORID_DS4, VIRTUALGAMPAD_PRODUCTID_DS4, ds4Dev);
        }, 6000);
        CHECK(found);
        if (found) {
            std::printf("[ViGEmE2E] Observed DS4(v1): id=%u player=%d name='%s' vid=0x%04X pid=0x%04X serial='%s' isGamepad=%d hasGyro=%d hasAccel=%d blacklisted=%d\n",
                        ds4Dev.instanceId, ds4Dev.playerIndex, qPrintable(ds4Dev.name),
                        ds4Dev.vendorId, ds4Dev.productId, qPrintable(ds4Dev.serial),
                        ds4Dev.isGamepad ? 1 : 0, ds4Dev.hasGyro ? 1 : 0,
                        ds4Dev.hasAccel ? 1 : 0, ds4Dev.blacklisted ? 1 : 0);
            CHECK(ds4Dev.isGamepad);
            CHECK(ds4Dev.blacklisted);

            const QString keyCross = formatLogicalGamepadKey(QStringLiteral("Joy-Key1(A/\u00D7)"), ds4Dev.playerIndex);
            const QString keyCircle = formatLogicalGamepadKey(QStringLiteral("Joy-Key2(B/\u25CB)"), ds4Dev.playerIndex);
            const QString keySquare = formatLogicalGamepadKey(QStringLiteral("Joy-Key3(X/\u25A1)"), ds4Dev.playerIndex);
            const QString keyTriangle = formatLogicalGamepadKey(QStringLiteral("Joy-Key4(Y/\u25B3)"), ds4Dev.playerIndex);
            const QString keyDown = formatLogicalGamepadKey(QStringLiteral("Joy-DPad-Down"), ds4Dev.playerIndex);
            const QString keyLsRight = formatLogicalGamepadKey(QStringLiteral("Joy-LS-Right"), ds4Dev.playerIndex);
            const QString keyRT = formatLogicalGamepadKey(QStringLiteral("Joy-Key12(RT)"), ds4Dev.playerIndex);

            // Verify anti-feedback block when blacklisted & acceptVirtualGamepadInput=false
            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d1 0x0020 0 8 0 0 128 128 128 128")) == QStringLiteral("OK"));
            waitForCondition([&]() { return false; }, 120);
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(keyCross));
            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d1 0x0000 0 8 0 0 128 128 128 128")) == QStringLiteral("OK"));
            waitForCondition([&]() { return false; }, 60);

            syncAcceptVirtualGamepadInput(true);

            // DS4 Cross/Circle/Square/Triangle (0x00F0) + DPad South (4) + RT=255 + LX=255
            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d1 0x00F0 0 4 0 255 255 128 128 128")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return keys.contains(keyCross) && keys.contains(keyCircle)
                    && keys.contains(keySquare) && keys.contains(keyTriangle)
                    && keys.contains(keyDown) && keys.contains(keyLsRight) && keys.contains(keyRT);
            }, 2000));

            // A1 live E2E: disabling acceptVirtualGamepadInput while blacklisted DS4 holds keys/axes releases all immediately.
            syncAcceptVirtualGamepadInput(false);
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return !keys.contains(keyCross) && !keys.contains(keyCircle)
                    && !keys.contains(keySquare) && !keys.contains(keyTriangle)
                    && !keys.contains(keyDown) && !keys.contains(keyLsRight) && !keys.contains(keyRT);
            }, 2000));

            // Return DS4 to neutral while muted, re-enable, then hold Cross + DPad-Down and unplug without releasing.
            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d1 0x0000 0 8 0 0 128 128 128 128")) == QStringLiteral("OK"));
            waitForCondition([&]() { return false; }, 120);
            syncAcceptVirtualGamepadInput(true);

            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d1 0x0020 0 4 0 0 128 128 128 128")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return keys.contains(keyCross) && keys.contains(keyDown);
            }, 2000));
            CHECK(feeder.sendCommand(QStringLiteral("DETACH d1")) == QStringLiteral("OK DETACHED d1"));
            CHECK(waitForCondition([&]() { return !hasDeviceId(ds4Dev.instanceId); }, 6000));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return !keys.contains(keyCross) && !keys.contains(keyDown);
            }, 2000));
        }
        else {
            feeder.sendCommand(QStringLiteral("DETACH d1"));
        }
    }

    // Scenario 4: Non-blacklisted DS4 v2 PID (0x054C / 0x09CC) real HIDAPI Gyro/Accel + Touchpad probe.
    {
        syncAcceptVirtualGamepadInput(false);

        const QString attachReply = feeder.sendCommand(QStringLiteral("ATTACH_DS4 d2 0x054C 0x09CC"));
        std::printf("[ViGEmE2E] DS4(v2) attach: %s\n", qPrintable(attachReply));
        CHECK(attachReply.startsWith(QStringLiteral("OK ATTACHED d2 ds4 0x054C 0x09CC")));

        QkmGamepadDevice ds4v2;
        const bool found = waitForCondition([&]() {
            return findNewDeviceByVidPid(0x054Cu, 0x09CCu, ds4v2);
        }, 6000);
        CHECK(found);
        if (found) {
            std::printf("[ViGEmE2E] Observed DS4(v2): id=%u player=%d name='%s' vid=0x%04X pid=0x%04X serial='%s' isGamepad=%d hasGyro=%d hasAccel=%d blacklisted=%d\n",
                        ds4v2.instanceId, ds4v2.playerIndex, qPrintable(ds4v2.name),
                        ds4v2.vendorId, ds4v2.productId, qPrintable(ds4v2.serial),
                        ds4v2.isGamepad ? 1 : 0, ds4v2.hasGyro ? 1 : 0,
                        ds4v2.hasAccel ? 1 : 0, ds4v2.blacklisted ? 1 : 0);
            CHECK(ds4v2.isGamepad);
            CHECK(!ds4v2.blacklisted);
            CHECK(ds4v2.hasGyro);
            CHECK(ds4v2.hasAccel);

            sensorCount->store(0);
            touchpadCount->store(0);
            QKeyMapper_Worker::s_Gyro2Mouse_MoveActive = false;
            QMetaObject::invokeMethod(managerPtr, [managerPtr]() {
                managerPtr->setSensorsEnabled(true);
            }, Qt::BlockingQueuedConnection);
            waitForCondition([&]() { return false; }, 50);

            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d2 0x0000 0 8 0 0 128 128 128 128 120 -80 40 0 0 8192 1 600 400")) == QStringLiteral("OK"));
            waitForCondition([&]() { return false; }, 30);
            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d2 0x0000 0 8 0 0 128 128 128 128 240 -160 80 0 0 8192 1 900 450")) == QStringLiteral("OK"));
            waitForCondition([&]() { return false; }, 30);
            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT d2 0x0000 0 8 0 0 128 128 128 128 0 0 0 0 0 8192 0 900 450")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() { return sensorCount->load() >= 2 && touchpadCount->load() >= 3; }, 2000));
            std::printf("[ViGEmE2E] DS4(v2) DS4_REPORT_EX observed: sensorEvents=%d, touchpadEvents=%d\n",
                        sensorCount->load(), touchpadCount->load());

            QMetaObject::invokeMethod(managerPtr, [managerPtr]() {
                managerPtr->setSensorsEnabled(false);
            }, Qt::BlockingQueuedConnection);

            CHECK(feeder.sendCommand(QStringLiteral("DETACH d2")) == QStringLiteral("OK DETACHED d2"));
            CHECK(waitForCondition([&]() { return !hasDeviceId(ds4v2.instanceId); }, 6000));
        }
        else {
            feeder.sendCommand(QStringLiteral("DETACH d2"));
        }
    }

    // Scenario 5: Multi-device coexistence (X360 0x045E/0x028E + DS4 0x054C/0x05C4 simultaneously).
    {
        syncAcceptVirtualGamepadInput(true);
        CHECK(feeder.sendCommand(QStringLiteral("ATTACH_X360 mx")) == QStringLiteral("OK ATTACHED mx x360 0x045E 0x028E"));
        CHECK(feeder.sendCommand(QStringLiteral("ATTACH_DS4 md")) == QStringLiteral("OK ATTACHED md ds4 0x054C 0x05C4"));

        QkmGamepadDevice mxDev;
        QkmGamepadDevice mdDev;
        const bool bothFound = waitForCondition([&]() {
            return findNewDeviceByVidPid(0x045Eu, 0x028Eu, mxDev)
                && findNewDeviceByVidPid(VIRTUALGAMPAD_VENDORID_DS4, VIRTUALGAMPAD_PRODUCTID_DS4, mdDev,
                                         QSet<quint32>{mxDev.instanceId});
        }, 6000);
        CHECK(bothFound);
        if (bothFound) {
            CHECK(mxDev.instanceId != mdDev.instanceId);
            // Under RAWINPUT=1, HIDAPI (DS4) and RAWINPUT/XInput (X360) may both assign P0 if DS4
            // finishes PnP before X360 claims XInput slot 0; per-instanceId tracking must still
            // keep their keys isolated on independent detach.
            CHECK(mxDev.playerIndex >= 0);
            CHECK(mdDev.playerIndex >= 0);
            std::printf("[ViGEmE2E] Multi-device: X360(id=%u,P%d) + DS4(id=%u,P%d)\n",
                        mxDev.instanceId, mxDev.playerIndex, mdDev.instanceId, mdDev.playerIndex);

            const QString keyX360A = formatLogicalGamepadKey(QStringLiteral("Joy-Key1(A/\u00D7)"), mxDev.playerIndex);
            const QString keyDs4Circle = formatLogicalGamepadKey(QStringLiteral("Joy-Key2(B/\u25CB)"), mdDev.playerIndex);

            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT mx 0x1000 0 0 0 0 0 0")) == QStringLiteral("OK"));
            CHECK(feeder.sendCommand(QStringLiteral("DS4_REPORT md 0x0040 0 8 0 0 128 128 128 128")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return keys.contains(keyX360A) && keys.contains(keyDs4Circle);
            }, 2000));

            // Detach X360 -> X360 key releases, DS4 key remains held!
            CHECK(feeder.sendCommand(QStringLiteral("DETACH mx")) == QStringLiteral("OK DETACHED mx"));
            CHECK(waitForCondition([&]() { return !hasDeviceId(mxDev.instanceId); }, 6000));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return !keys.contains(keyX360A) && keys.contains(keyDs4Circle);
            }, 2000));

            // Detach DS4 -> DS4 key releases cleanly!
            CHECK(feeder.sendCommand(QStringLiteral("DETACH md")) == QStringLiteral("OK DETACHED md"));
            CHECK(waitForCondition([&]() { return !hasDeviceId(mdDev.instanceId); }, 6000));
            CHECK(waitForCondition([&]() {
                const QStringList keys = QKeyMapper_Worker::getPressedRealKeysListSnapshot();
                return !keys.contains(keyDs4Circle);
            }, 2000));
        }
        else {
            feeder.sendCommand(QStringLiteral("DETACH mx"));
            feeder.sendCommand(QStringLiteral("DETACH md"));
        }
    }

    // Scenario 6: Figure 2 six-mapping coexistence (W/S/A/D -> Key2Mouse-* + Joy-LS2Mouse + Joy-RS2Mouse)
    // driven by real ViGEmBus -> SDL3 -> QkmGamepadManager -> independent worker QThread + live 2ms timer.
    {
        syncAcceptVirtualGamepadInput(true);
        CHECK(feeder.sendCommand(QStringLiteral("ATTACH_X360 km6")) == QStringLiteral("OK ATTACHED km6 x360 0x045E 0x028E"));

        QkmGamepadDevice km6Dev;
        const bool km6Found = waitForCondition([&]() {
            return findNewDeviceByVidPid(0x045Eu, 0x028Eu, km6Dev);
        }, 6000);
        CHECK(km6Found);
        if (km6Found) {
            auto makeRow = [](const QString &oriKey, const QString &mapKey) {
                MAP_KEYDATA row;
                row.Original_Key = oriKey;
                row.Mapping_Keys = QStringList{mapKey};
                row.MappingKeys_KeyUp = QStringList{mapKey};
                row.Pure_OriginalKeys = QStringList{oriKey};
                row.Pure_MappingKeys = QStringList{mapKey};
                row.Pure_MappingKeys_KeyUp = QStringList{mapKey};
                row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
                return row;
            };

            QList<MAP_KEYDATA> figure2Rows{
                makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR)),
                makeRow(QStringLiteral("S"), QString::fromLatin1(KEY2MOUSE_DOWN_STR)),
                makeRow(QStringLiteral("A"), QString::fromLatin1(KEY2MOUSE_LEFT_STR)),
                makeRow(QStringLiteral("D"), QString::fromLatin1(KEY2MOUSE_RIGHT_STR)),
                makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR)),
                makeRow(QString::fromLatin1(JOY_RS2MOUSE_STR), QString::fromLatin1(JOY_RS2MOUSE_STR)),
            };

            runtimeCfg.mouseXSpeed = 6;
            runtimeCfg.mouseYSpeed = 8;
            runtimeCfg.mousePollingInterval = 2;
            worker->updateGamepadRuntimeConfig(runtimeCfg);

            QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;
            QKeyMapper::KeyMappingDataList = &figure2Rows;
            QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());

            bool setupOk = false;
            QMetaObject::invokeMethod(worker, [&setupOk, worker]() {
                QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
                QKeyMapper_Worker::s_JoyAxisStateMap.clear();
                QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = INITIAL_PLAYER_INDEX;
                QKeyMapper_Worker::s_Key2Mouse_Up = false;
                QKeyMapper_Worker::s_Key2Mouse_Down = false;
                QKeyMapper_Worker::s_Key2Mouse_Left = false;
                QKeyMapper_Worker::s_Key2Mouse_Right = false;

                QKeyMapper_Worker::s_Key2Mouse_EnableState =
                    worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
                QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap =
                    worker->checkJoy2MouseEnableStateMap(QKeyMapper_Worker::s_Joy2Mouse_SendMethod);

                QTimer *cycleTimer = worker->findChild<QTimer *>(QStringLiteral("Key2MouseCycleTimer"));
                if (cycleTimer != Q_NULLPTR && QKeyMapper_Worker::s_Key2Mouse_EnableState
                    && !QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.isEmpty()) {
                    cycleTimer->start(worker->gamepadRuntimeConfigSnapshot().mousePollingInterval);
                    setupOk = cycleTimer->isActive();
                }
            }, Qt::BlockingQueuedConnection);
            CHECK(setupOk);

            auto expectDeltaObserved = [&](const QPoint &expectedDelta, int timeoutMs) -> bool {
                QkmNativeOutputProbe::reset();
                return waitForCondition([&]() {
                    const QList<QPoint> moves = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
                    return moves.contains(expectedDelta);
                }, timeoutMs);
            };

            // 6a. Stick centered: all 4 WSAD Key2Mouse directions must move mouse cleanly.
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT km6 0x0000 0 0 0 0 0 0")) == QStringLiteral("OK"));
            QKeyMapper_Worker::s_Key2Mouse_Up = true;
            CHECK(expectDeltaObserved(QPoint(0, -8), 500));
            QKeyMapper_Worker::s_Key2Mouse_Up = false;

            QKeyMapper_Worker::s_Key2Mouse_Down = true;
            CHECK(expectDeltaObserved(QPoint(0, 8), 500));
            QKeyMapper_Worker::s_Key2Mouse_Down = false;

            QKeyMapper_Worker::s_Key2Mouse_Left = true;
            CHECK(expectDeltaObserved(QPoint(-6, 0), 500));
            QKeyMapper_Worker::s_Key2Mouse_Left = false;

            QKeyMapper_Worker::s_Key2Mouse_Right = true;
            CHECK(expectDeltaObserved(QPoint(6, 0), 500));
            QKeyMapper_Worker::s_Key2Mouse_Right = false;

            // 6b. Real ViGEmBus -> SDL3 Joy-LS2Mouse (push left stick right).
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT km6 0x0000 0 0 32767 0 0 0")) == QStringLiteral("OK"));
            CHECK(expectDeltaObserved(QPoint(6, 0), 1500));

            // 6c. Simultaneous real ViGEmBus LS right (+6, 0) + Key2Mouse W up (0, -8) -> coalesced (+6, -8).
            QKeyMapper_Worker::s_Key2Mouse_Up = true;
            CHECK(expectDeltaObserved(QPoint(6, -8), 500));
            QKeyMapper_Worker::s_Key2Mouse_Up = false;

            // 6d. Simultaneous real ViGEmBus LS right (+6, 0) + Key2Mouse A left (-6, 0) -> opposite cancel (0 moves).
            QKeyMapper_Worker::s_Key2Mouse_Left = true;
            waitForCondition([]() { return false; }, 25);
            QkmNativeOutputProbe::reset();
            waitForCondition([]() { return false; }, 35);
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());
            QKeyMapper_Worker::s_Key2Mouse_Left = false;

            // 6e. Recenter LS and push RS right + up via real ViGEmBus -> Joy-RS2Mouse moves (+6, -8).
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT km6 0x0000 0 0 0 0 32767 32767")) == QStringLiteral("OK"));
            CHECK(expectDeltaObserved(QPoint(6, -8), 1500));

            // 6f. Recenter RS -> movement stops completely.
            CHECK(feeder.sendCommand(QStringLiteral("X360_REPORT km6 0x0000 0 0 0 0 0 0")) == QStringLiteral("OK"));
            CHECK(waitForCondition([&]() {
                QkmNativeOutputProbe::reset();
                waitForCondition([]() { return false; }, 25);
                return QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty();
            }, 1500));

            std::printf("[ViGEmE2E] Scenario 6 (Figure 2 six-mapping coexistence via ViGEmBus + SDL3 + 2ms timer) verified.\n");

            QMetaObject::invokeMethod(worker, [worker]() {
                if (QTimer *cycleTimer = worker->findChild<QTimer *>(QStringLiteral("Key2MouseCycleTimer"))) {
                    cycleTimer->stop();
                }
                QKeyMapper_Worker::s_Key2Mouse_Up = false;
                QKeyMapper_Worker::s_Key2Mouse_Down = false;
                QKeyMapper_Worker::s_Key2Mouse_Left = false;
                QKeyMapper_Worker::s_Key2Mouse_Right = false;
                QKeyMapper_Worker::s_Key2Mouse_EnableState = false;
                QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
                QKeyMapper_Worker::s_JoyAxisStateMap.clear();
            }, Qt::BlockingQueuedConnection);
            QKeyMapper::KeyMappingDataList = prevList;

            CHECK(feeder.sendCommand(QStringLiteral("DETACH km6")) == QStringLiteral("OK DETACHED km6"));
            CHECK(waitForCondition([&]() { return !hasDeviceId(km6Dev.instanceId); }, 6000));
        }
        else {
            feeder.sendCommand(QStringLiteral("DETACH km6"));
        }
    }

    CHECK(feeder.stop());

    // Deterministic shutdown mirroring main.cpp.
    QMetaObject::invokeMethod(worker, "stopGamepadInputForShutdown", Qt::BlockingQueuedConnection);
    QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::BlockingQueuedConnection);
    QMetaObject::invokeMethod(worker, "shutdownGamepadManager", Qt::BlockingQueuedConnection);
    workerThread.quit();
    workerThread.wait();

    QkmGamepadManager::shutdownSdlOnMainThread();
    CHECK(!QkmGamepadManager::isSdlInitialized());
    CHECK(SDL_WasInit(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD) == 0);
}

void testKey2MouseAndJoy2MouseCoexistence()
{
    auto makeRow = [](const QString &oriKey, const QString &mapKey, int sendMethod = SENDMAPPINGKEY_METHOD_SENDINPUT) {
        MAP_KEYDATA row;
        row.Original_Key = oriKey;
        row.Mapping_Keys = QStringList{mapKey};
        row.MappingKeys_KeyUp = QStringList{mapKey};
        row.Pure_OriginalKeys = QStringList{oriKey};
        row.Pure_MappingKeys = QStringList{mapKey};
        row.Pure_MappingKeys_KeyUp = QStringList{mapKey};
        row.SendMappingKeyMethod = sendMethod;
        return row;
    };

    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;

    QKeyMapper_Worker::GamepadRuntimeConfig cfg;
    cfg.mouseXSpeed = 6;
    cfg.mouseYSpeed = 8;
    cfg.mousePollingInterval = 2;
    worker->updateGamepadRuntimeConfig(cfg);

    auto configureRows = [&](QList<MAP_KEYDATA> &rows) {
        QKeyMapper::KeyMappingDataList = &rows;
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
        QKeyMapper_Worker::s_JoyAxisStateMap.clear();
        QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = INITIAL_PLAYER_INDEX;
        QKeyMapper_Worker::s_Key2Mouse_Up = false;
        QKeyMapper_Worker::s_Key2Mouse_Down = false;
        QKeyMapper_Worker::s_Key2Mouse_Left = false;
        QKeyMapper_Worker::s_Key2Mouse_Right = false;
        QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
        QKeyMapper_Worker::s_Key2Mouse_EnableState =
            worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
        QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap =
            worker->checkJoy2MouseEnableStateMap(QKeyMapper_Worker::s_Joy2Mouse_SendMethod);
    };

    // 1. Control: WSAD only.
    QList<MAP_KEYDATA> wsadOnly{
        makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR)),
        makeRow(QStringLiteral("S"), QString::fromLatin1(KEY2MOUSE_DOWN_STR)),
        makeRow(QStringLiteral("A"), QString::fromLatin1(KEY2MOUSE_LEFT_STR)),
        makeRow(QStringLiteral("D"), QString::fromLatin1(KEY2MOUSE_RIGHT_STR)),
    };
    configureRows(wsadOnly);
    CHECK(QKeyMapper_Worker::s_Key2Mouse_EnableState);
    CHECK(QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.isEmpty());

    QkmNativeOutputProbe::reset();
    QKeyMapper_Worker::s_Key2Mouse_Up = true;
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -8)});
    QKeyMapper_Worker::s_Key2Mouse_Right = true;
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, -8)});

    // 2. Figure 2 exact 6-row table: W/S/A/D -> Key2Mouse-* + Joy-LS2Mouse + Joy-RS2Mouse.
    QList<MAP_KEYDATA> figure2Rows = wsadOnly;
    figure2Rows.append(makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR)));
    figure2Rows.append(makeRow(QString::fromLatin1(JOY_RS2MOUSE_STR), QString::fromLatin1(JOY_RS2MOUSE_STR)));
    configureRows(figure2Rows);
    CHECK(QKeyMapper_Worker::s_Key2Mouse_EnableState);
    CHECK(QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.value(INITIAL_PLAYER_INDEX) == QKeyMapper_Worker::JOY2MOUSE_BOTH);

    // Idle fast-path produces zero output.
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());

    // All 4 keyboard directions + diagonal must work while Joy-LS2Mouse & Joy-RS2Mouse are enabled.
    auto checkSingleKeyDir = [&](QAtomicBool &flag, const QPoint &expected) {
        QKeyMapper_Worker::s_Key2Mouse_Up = false;
        QKeyMapper_Worker::s_Key2Mouse_Down = false;
        QKeyMapper_Worker::s_Key2Mouse_Left = false;
        QKeyMapper_Worker::s_Key2Mouse_Right = false;
        flag = true;
        QkmNativeOutputProbe::reset();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{expected});
        flag = false;
    };
    checkSingleKeyDir(QKeyMapper_Worker::s_Key2Mouse_Up, QPoint(0, -8));
    checkSingleKeyDir(QKeyMapper_Worker::s_Key2Mouse_Down, QPoint(0, 8));
    checkSingleKeyDir(QKeyMapper_Worker::s_Key2Mouse_Left, QPoint(-6, 0));
    checkSingleKeyDir(QKeyMapper_Worker::s_Key2Mouse_Right, QPoint(6, 0));

    // 3. Single Joy-LS2Mouse, single Joy-RS2Mouse, and player-indexed Joy-LS2Mouse@0 / @1 (non-empty axis map).
    for (const QString &joyOri : QStringList{
             QString::fromLatin1(JOY_LS2MOUSE_STR),
             QString::fromLatin1(JOY_RS2MOUSE_STR)}) {
        QList<MAP_KEYDATA> rows = wsadOnly;
        rows.append(makeRow(joyOri, joyOri));
        configureRows(rows);
        QKeyMapper_Worker::s_Key2Mouse_Up = true;
        QkmNativeOutputProbe::reset();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -8)});
    }
    {
        // Populate active full-right left stick for player 1 so @0 mismatch exercises lookup, not empty-map skip.
        Joystick_AxisState p1Axis{};
        p1Axis.left_x = 1.0;
        p1Axis.isvirtual = false;

        QList<MAP_KEYDATA> rowsP0 = wsadOnly;
        rowsP0.append(makeRow(QStringLiteral("Joy-LS2Mouse@0"), QString::fromLatin1(JOY_LS2MOUSE_STR)));
        configureRows(rowsP0);
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(1, p1Axis);
        QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = 1; // mismatched with @0
        QKeyMapper_Worker::s_Key2Mouse_Up = true;
        QkmNativeOutputProbe::reset();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -8)});

        // Matching player 1 mapping must combine both Joy (+6, 0) and Key (0, -8).
        QList<MAP_KEYDATA> rowsP1 = wsadOnly;
        rowsP1.append(makeRow(QStringLiteral("Joy-LS2Mouse@1"), QString::fromLatin1(JOY_LS2MOUSE_STR)));
        configureRows(rowsP1);
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(1, p1Axis);
        QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = 1; // matched with @1
        QKeyMapper_Worker::s_Key2Mouse_Up = true;
        QkmNativeOutputProbe::reset();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, -8)});
    }

    // 4. Strict deadzone boundary (+/-0.25 must NOT move; +/-0.251 MUST move) and must not block Key2Mouse.
    configureRows(figure2Rows);
    Joystick_AxisState axisState{};
    axisState.isvirtual = false;
    axisState.left_x = JOYSTICK2MOUSE_AXIS_PLUS_LOW_THRESHOLD;   // exactly +0.25 -> inactive
    axisState.right_y = JOYSTICK2MOUSE_AXIS_MINUS_LOW_THRESHOLD; // exactly -0.25 -> inactive
    QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);

    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());

    QKeyMapper_Worker::s_Key2Mouse_Up = true;
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -8)});
    QKeyMapper_Worker::s_Key2Mouse_Up = false;

    axisState.left_x = JOYSTICK2MOUSE_AXIS_PLUS_LOW_THRESHOLD + 0.001;
    axisState.right_y = JOYSTICK2MOUSE_AXIS_MINUS_LOW_THRESHOLD - 0.001;
    QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(1, -1)});

    // 5. Same backend simultaneous: orthogonal coalescing & opposite cancellation.
    axisState = Joystick_AxisState();
    axisState.left_x = 1.0; // +6
    QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
    QKeyMapper_Worker::s_Key2Mouse_Up = true; // -8
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, -8)});
    QKeyMapper_Worker::s_Key2Mouse_Up = false;

    QKeyMapper_Worker::s_Key2Mouse_Left = true; // -6 cancels +6
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());
    QKeyMapper_Worker::s_Key2Mouse_Left = false;

    // 6. Cross-backend dispatch & rejection accounting: Joy=SendInput, Key=FakerInput (+ same-title window sync).
#ifdef FAKERINPUT_SUPPORT
    {
        QWidget fakerSyncWin1;
        QWidget fakerSyncWin2;
        const HWND fHwnd1 = reinterpret_cast<HWND>(fakerSyncWin1.winId());
        const HWND fHwnd2 = reinterpret_cast<HWND>(fakerSyncWin2.winId());
        const QList<HWND> fakerTargetWindows{fHwnd1, fHwnd2};

        QList<MAP_KEYDATA> mixedFakerRows{
            makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), SENDMAPPINGKEY_METHOD_FAKERINPUT),
            makeRow(QStringLiteral("A"), QString::fromLatin1(KEY2MOUSE_LEFT_STR), SENDMAPPINGKEY_METHOD_FAKERINPUT),
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR), SENDMAPPINGKEY_METHOD_SENDINPUT),
        };
        configureRows(mixedFakerRows);
        CHECK(QKeyMapper_Worker::s_Joy2Mouse_SendMethod == SENDMAPPINGKEY_METHOD_SENDINPUT);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_SendMethod == SENDMAPPINGKEY_METHOD_FAKERINPUT);

        pfakerinput_client prevClient = QKeyMapper_Worker::s_FakerInputClient;
        const auto prevConnectState = QKeyMapper_Worker::s_FakerInputClient_ConnectState;
        {
            QMutexLocker locker(&QKeyMapper_Worker::s_FakerInputClient_Mutex);
            QKeyMapper_Worker::s_FakerInputClient = qkmProbeFakerInputAlloc();
            QKeyMapper_Worker::s_FakerInputClient_ConnectState = QKeyMapper_Worker::FAKERINPUT_CONNECT_SUCCESS;
        }

        // 6a. Orthogonal cross-backend (both succeed).
        axisState = Joystick_AxisState{};
        axisState.left_x = 1.0; // +6 via SendInput
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
        QKeyMapper_Worker::s_Key2Mouse_Up = true; // -8 via FakerInput

        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, 0)});
        CHECK(QkmNativeOutputProbe::fakerInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -8)});

        // 6b. Opposite cancellation when both backends accept -> net zero, 0 same-title window sync.
        QKeyMapper_Worker::s_Key2Mouse_Up = false;
        QKeyMapper_Worker::s_Key2Mouse_Left = true; // -6 via FakerInput cancels +6 via SendInput
        QKeyMapper::setSameTitleWindowSyncSnapshot(true, fakerTargetWindows);
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, 0)});
        CHECK(QkmNativeOutputProbe::fakerInputRelativeMouseMoves() == QList<QPoint>{QPoint(-6, 0)});
        CHECK(QkmNativeOutputProbe::postedMouseMoves().isEmpty());

        // 6c. KJM-01 regression: Joy (+6,0) accepted by SendInput, Key (-6,0) rejected by disconnected FakerInput
        // -> rejected Key move must NOT cancel accepted Joy move; each same-title window must sync once for (+6,0).
        {
            QMutexLocker locker(&QKeyMapper_Worker::s_FakerInputClient_Mutex);
            QKeyMapper_Worker::s_FakerInputClient = Q_NULLPTR;
            QKeyMapper_Worker::s_FakerInputClient_ConnectState = QKeyMapper_Worker::FAKERINPUT_CONNECT_FAILED;
        }
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, 0)});
        CHECK(QkmNativeOutputProbe::fakerInputRelativeMouseMoves().isEmpty());
        const QList<QkmNativeOutputProbe::PostedMouseMove> partialRejectPosted = QkmNativeOutputProbe::postedMouseMoves();
        CHECK(partialRejectPosted.size() == 2);
        if (partialRejectPosted.size() == 2) {
            CHECK(partialRejectPosted.at(0).hwnd == fHwnd1);
            CHECK(partialRejectPosted.at(1).hwnd == fHwnd2);
        }

        // 6d. Both backends reject (FakerInput disconnected + IbInput disconnected) -> 0 same-title window sync.
        QList<MAP_KEYDATA> bothRejectRows{
            makeRow(QStringLiteral("A"), QString::fromLatin1(KEY2MOUSE_LEFT_STR), SENDMAPPINGKEY_METHOD_IBINPUT),
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR), SENDMAPPINGKEY_METHOD_FAKERINPUT),
        };
        configureRows(bothRejectRows);
        QKeyMapper::setSameTitleWindowSyncSnapshot(true, fakerTargetWindows);
        QkmNativeOutputProbe::clearIbInputClient();
        const quint64 prevIbGenReject = qkmProbeSetWorkerIbInputGeneration(0);
        axisState = Joystick_AxisState{};
        axisState.left_x = 1.0;
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
        QKeyMapper_Worker::s_Key2Mouse_Left = true;
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::fakerInputRelativeMouseMoves().isEmpty());
        CHECK(QkmNativeOutputProbe::ibInputRelativeMouseMoves().isEmpty());
        CHECK(QkmNativeOutputProbe::postedMouseMoves().isEmpty());

        // 6e. Same-backend (both FakerInput disconnected) rejected -> 0 same-title window sync.
        QList<MAP_KEYDATA> sameBackendRejectRows{
            makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), SENDMAPPINGKEY_METHOD_FAKERINPUT),
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR), SENDMAPPINGKEY_METHOD_FAKERINPUT),
        };
        configureRows(sameBackendRejectRows);
        QKeyMapper::setSameTitleWindowSyncSnapshot(true, fakerTargetWindows);
        axisState = Joystick_AxisState{};
        axisState.left_x = 1.0;
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
        QKeyMapper_Worker::s_Key2Mouse_Up = true;
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::resetFakerInput();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::fakerInputRelativeMouseMoves().isEmpty());
        CHECK(QkmNativeOutputProbe::postedMouseMoves().isEmpty());

        qkmProbeSetWorkerIbInputGeneration(prevIbGenReject);
        QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
        {
            QMutexLocker locker(&QKeyMapper_Worker::s_FakerInputClient_Mutex);
            QKeyMapper_Worker::s_FakerInputClient = prevClient;
            QKeyMapper_Worker::s_FakerInputClient_ConnectState = prevConnectState;
        }
    }
#endif

    // 7. IbInput backend: same-backend coalescing + cross-backend (Joy=SendInput, Key=IbInput) + same-title windows + mid-flight stop.
    {
        QWidget dummyWin1;
        QWidget dummyWin2;
        const HWND hwnd1 = reinterpret_cast<HWND>(dummyWin1.winId());
        const HWND hwnd2 = reinterpret_cast<HWND>(dummyWin2.winId());
        const QList<HWND> targetWindows{hwnd1, hwnd2};

        QkmNativeOutputProbe::seedIbInputClient(true, false, false);
        const quint64 prevIbGen = qkmProbeSetWorkerIbInputGeneration(1);

        // 7a. Both Joy and Key on IbInput -> single coalesced IbInput move + 1 postMouseMove per window.
        QList<MAP_KEYDATA> bothIbRows{
            makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), SENDMAPPINGKEY_METHOD_IBINPUT),
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR), SENDMAPPINGKEY_METHOD_IBINPUT),
        };
        configureRows(bothIbRows);
        CHECK(QKeyMapper_Worker::s_Joy2Mouse_SendMethod == SENDMAPPINGKEY_METHOD_IBINPUT);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_SendMethod == SENDMAPPINGKEY_METHOD_IBINPUT);
        QKeyMapper::setSameTitleWindowSyncSnapshot(true, targetWindows);

        axisState = Joystick_AxisState();
        axisState.left_x = 1.0;
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
        QKeyMapper_Worker::s_Key2Mouse_Up = true;

        QkmNativeOutputProbe::reset();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::ibInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, -8)});
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());
        const QList<QkmNativeOutputProbe::PostedMouseMove> sameBackendPosted = QkmNativeOutputProbe::postedMouseMoves();
        CHECK(sameBackendPosted.size() == 2);
        if (sameBackendPosted.size() == 2) {
            CHECK(sameBackendPosted.at(0).hwnd == hwnd1);
            CHECK(sameBackendPosted.at(1).hwnd == hwnd2);
        }

        // 7b. Cross-backend (Joy=SendInput, Key=IbInput): each backend gets its delta, same-title windows STILL get at most 1 postMouseMove per window.
        QList<MAP_KEYDATA> mixedIbRows{
            makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR), SENDMAPPINGKEY_METHOD_IBINPUT),
            makeRow(QStringLiteral("A"), QString::fromLatin1(KEY2MOUSE_LEFT_STR), SENDMAPPINGKEY_METHOD_IBINPUT),
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR), SENDMAPPINGKEY_METHOD_SENDINPUT),
        };
        configureRows(mixedIbRows);
        CHECK(QKeyMapper_Worker::s_Joy2Mouse_SendMethod == SENDMAPPINGKEY_METHOD_SENDINPUT);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_SendMethod == SENDMAPPINGKEY_METHOD_IBINPUT);
        QKeyMapper::setSameTitleWindowSyncSnapshot(true, targetWindows);

        axisState = Joystick_AxisState();
        axisState.left_x = 1.0; // +6 via SendInput
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
        QKeyMapper_Worker::s_Key2Mouse_Up = true; // -8 via IbInput

        QkmNativeOutputProbe::reset();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, 0)});
        CHECK(QkmNativeOutputProbe::ibInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -8)});
        const QList<QkmNativeOutputProbe::PostedMouseMove> crossBackendPosted = QkmNativeOutputProbe::postedMouseMoves();
        CHECK(crossBackendPosted.size() == 2); // 1 per window, NOT 4!
        if (crossBackendPosted.size() == 2) {
            CHECK(crossBackendPosted.at(0).hwnd == hwnd1);
            CHECK(crossBackendPosted.at(1).hwnd == hwnd2);
        }

        // 7c. Cross-backend net-zero cancellation: backends receive their respective deltas, same-title windows receive 0 postMouseMove.
        QKeyMapper_Worker::s_Key2Mouse_Up = false;
        QKeyMapper_Worker::s_Key2Mouse_Left = true; // -6 via IbInput cancels +6 via SendInput
        QkmNativeOutputProbe::reset();
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, 0)});
        CHECK(QkmNativeOutputProbe::ibInputRelativeMouseMoves() == QList<QPoint>{QPoint(-6, 0)});
        CHECK(QkmNativeOutputProbe::postedMouseMoves().isEmpty());

        // 7d. Mid-flight stop guard between first (SendInput) and second (IbInput) sends.
        QKeyMapper_Worker::s_Key2Mouse_Left = false;
        QKeyMapper_Worker::s_Key2Mouse_Up = true;
        QkmNativeOutputProbe::reset();
        QkmNativeOutputProbe::setSendInputMouseMoveObserver([](QPoint) {
            QKeyMapper_Worker::s_MappingInputClosed.storeRelease(true);
        });
        worker->onKey2MouseCycleTimeout();
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, 0)});
        CHECK(QkmNativeOutputProbe::ibInputRelativeMouseMoves().isEmpty());
        CHECK(QkmNativeOutputProbe::postedMouseMoves().isEmpty());
        QkmNativeOutputProbe::setSendInputMouseMoveObserver(nullptr);
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);

        qkmProbeSetWorkerIbInputGeneration(prevIbGen);
        QkmNativeOutputProbe::clearIbInputClient();
        QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    }

    // 8. Virtual blacklisted stick must not block Key2Mouse, and s_MappingInputClosed blocks both.
    configureRows(figure2Rows);
    axisState = Joystick_AxisState();
    axisState.isvirtual = true;
    axisState.left_x = 1.0;
    QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
    QKeyMapper_Worker::s_Key2Mouse_Up = true;
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -8)});

    QKeyMapper_Worker::s_MappingInputClosed.storeRelease(true);
    QkmNativeOutputProbe::reset();
    worker->onKey2MouseCycleTimeout();
    CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());

    // Restore state cleanly.
    QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
    QKeyMapper_Worker::s_Key2Mouse_Up = false;
    QKeyMapper_Worker::s_Key2Mouse_Down = false;
    QKeyMapper_Worker::s_Key2Mouse_Left = false;
    QKeyMapper_Worker::s_Key2Mouse_Right = false;
    QKeyMapper_Worker::s_Key2Mouse_EnableState = false;
    QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
    QKeyMapper_Worker::s_JoyAxisStateMap.clear();
    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    QKeyMapper::KeyMappingDataList = prevList;
}

void testKey2MouseWorkerThreadConcurrencyAndStopRestart()
{
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    QThread *mainThread = QThread::currentThread();
    QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;

    auto makeRow = [](const QString &oriKey, const QString &mapKey) {
        MAP_KEYDATA row;
        row.Original_Key = oriKey;
        row.Mapping_Keys = QStringList{mapKey};
        row.MappingKeys_KeyUp = QStringList{mapKey};
        row.Pure_OriginalKeys = QStringList{oriKey};
        row.Pure_MappingKeys = QStringList{mapKey};
        row.Pure_MappingKeys_KeyUp = QStringList{mapKey};
        row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        return row;
    };

    QList<MAP_KEYDATA> figure2Rows{
        makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR)),
        makeRow(QStringLiteral("S"), QString::fromLatin1(KEY2MOUSE_DOWN_STR)),
        makeRow(QStringLiteral("A"), QString::fromLatin1(KEY2MOUSE_LEFT_STR)),
        makeRow(QStringLiteral("D"), QString::fromLatin1(KEY2MOUSE_RIGHT_STR)),
        makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR)),
        makeRow(QString::fromLatin1(JOY_RS2MOUSE_STR), QString::fromLatin1(JOY_RS2MOUSE_STR)),
    };
    QKeyMapper::KeyMappingDataList = &figure2Rows;

    QWidget dummyWin1;
    QWidget dummyWin2;
    const HWND hwnd1 = reinterpret_cast<HWND>(dummyWin1.winId());
    const HWND hwnd2 = reinterpret_cast<HWND>(dummyWin2.winId());

    QThread workerThread;
    workerThread.setObjectName(QStringLiteral("QkmKey2MouseConcurrencyThread"));
    worker->moveToThread(&workerThread);
    workerThread.start();

    bool timerStarted = false;
    QMetaObject::invokeMethod(worker, [&timerStarted, worker]() {
        QKeyMapper_Worker::GamepadRuntimeConfig cfg;
        cfg.mouseXSpeed = 5;
        cfg.mouseYSpeed = 7;
        cfg.mousePollingInterval = 2;
        worker->updateGamepadRuntimeConfig(cfg);

        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
        QKeyMapper_Worker::s_Key2Mouse_EnableState =
            worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
        QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap =
            worker->checkJoy2MouseEnableStateMap(QKeyMapper_Worker::s_Joy2Mouse_SendMethod);
        Joystick_AxisState st{};
        st.isvirtual = false;
        st.left_x = 1.0;
        QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, st);
        QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = INITIAL_PLAYER_INDEX;
        QKeyMapper_Worker::s_Key2Mouse_Up = true;

        if (QTimer *cycleTimer = worker->findChild<QTimer *>(QStringLiteral("Key2MouseCycleTimer"))) {
            cycleTimer->start(2);
            timerStarted = cycleTimer->isActive();
        }
    }, Qt::BlockingQueuedConnection);
    CHECK(timerStarted);

    // Hammer runtime config & same-title window snapshot updates from main thread while worker 2ms timer fires.
    QkmNativeOutputProbe::reset();
    for (int i = 0; i < 40; ++i) {
        QKeyMapper_Worker::GamepadRuntimeConfig cfg;
        cfg.mouseXSpeed = 4 + (i % 5);
        cfg.mouseYSpeed = 6 + (i % 5);
        cfg.mousePollingInterval = 2;
        worker->updateGamepadRuntimeConfig(cfg);
        if (i % 2 == 0) {
            QKeyMapper::setSameTitleWindowSyncSnapshot(true, QList<HWND>{hwnd1, hwnd2});
        }
        else {
            QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
        }
        QThread::msleep(1);
    }

    const QList<QPoint> liveMoves = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
    CHECK(!liveMoves.isEmpty());
    bool observedCombinedDiagonal = false;
    for (const QPoint &pt : liveMoves) {
        if (pt.x() > 0 && pt.y() < 0) {
            observedCombinedDiagonal = true;
            break;
        }
    }
    CHECK(observedCombinedDiagonal);

    // Interleave stop/restart gates cleanly: once closed, zero residual moves must be emitted.
    for (int cycle = 0; cycle < 3; ++cycle) {
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(true);
        // Barrier on worker thread guarantees any in-flight timeout before close has completed.
        QMetaObject::invokeMethod(worker, []() {}, Qt::BlockingQueuedConnection);
        QkmNativeOutputProbe::reset();
        QThread::msleep(15);
        CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());
        CHECK(QkmNativeOutputProbe::postedMouseMoves().isEmpty());

        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
        QElapsedTimer restartTimer;
        restartTimer.start();
        while (restartTimer.elapsed() < 200 && QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty()) {
            QThread::msleep(2);
        }
        CHECK(!QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());
    }

    // Cleanly stop timer and move worker back to mainThread before joining.
    QMetaObject::invokeMethod(worker, [worker, mainThread]() {
        if (QTimer *cycleTimer = worker->findChild<QTimer *>(QStringLiteral("Key2MouseCycleTimer"))) {
            cycleTimer->stop();
        }
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
        QKeyMapper_Worker::s_Key2Mouse_Up = false;
        QKeyMapper_Worker::s_Key2Mouse_Down = false;
        QKeyMapper_Worker::s_Key2Mouse_Left = false;
        QKeyMapper_Worker::s_Key2Mouse_Right = false;
        QKeyMapper_Worker::s_Key2Mouse_EnableState = false;
        QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
        QKeyMapper_Worker::s_JoyAxisStateMap.clear();
        worker->moveToThread(mainThread);
    }, Qt::BlockingQueuedConnection);

    workerThread.quit();
    workerThread.wait();

    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    QKeyMapper::KeyMappingDataList = prevList;
}

void testSetWorkerKeyHookSeamlessSwitchStopsCycleTimer()
{
    auto makeRow = [](const QString &oriKey, const QString &mapKey) {
        MAP_KEYDATA row;
        row.Original_Key = oriKey;
        row.Mapping_Keys = QStringList{mapKey};
        row.MappingKeys_KeyUp = QStringList{mapKey};
        row.Pure_OriginalKeys = QStringList{oriKey};
        row.Pure_MappingKeys = QStringList{mapKey};
        row.Pure_MappingKeys_KeyUp = QStringList{mapKey};
        row.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        return row;
    };

    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    QThread *mainThread = QThread::currentThread();
    QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;
    const QKeyMapper_Worker::GamepadRuntimeConfig prevCfg = worker->gamepadRuntimeConfigSnapshot();
    const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();

    QList<MAP_KEYDATA> plainRows{
        makeRow(QStringLiteral("A"), QStringLiteral("B")),
    };
    QList<MAP_KEYDATA> keyOnlyRows{
        makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR)),
    };
    QList<MAP_KEYDATA> joyOnlyRows{
        makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR)),
    };
    QList<MAP_KEYDATA> combinedRows{
        makeRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR)),
        makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), QString::fromLatin1(JOY_LS2MOUSE_STR)),
    };

    QThread workerThread;
    workerThread.setObjectName(QStringLiteral("QkmSeamlessSwitchTimerThread"));
    worker->moveToThread(&workerThread);
    workerThread.start();

    QTimer *cycleTimer = nullptr;
    std::atomic<int> timeoutCount{0};
    QMetaObject::Connection timeoutConn;

    QMetaObject::invokeMethod(worker, [&]() {
        cycleTimer = worker->findChild<QTimer *>(QStringLiteral("Key2MouseCycleTimer"));
        if (cycleTimer != nullptr) {
            cycleTimer->stop();
            timeoutConn = QObject::connect(cycleTimer, &QTimer::timeout, worker,
                                           [&timeoutCount]() { timeoutCount.fetch_add(1, std::memory_order_relaxed); },
                                           Qt::DirectConnection);
        }
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STOPPED);
        QKeyMapper_Worker::s_Key2Mouse_Up = false;
        QKeyMapper_Worker::s_Key2Mouse_Down = false;
        QKeyMapper_Worker::s_Key2Mouse_Left = false;
        QKeyMapper_Worker::s_Key2Mouse_Right = false;
        QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    }, Qt::BlockingQueuedConnection);
    CHECK(cycleTimer != nullptr);

    struct SwitchCheckResult {
        bool genConsumed = false;
        bool hookStarted = false;
        bool keyEnabled = false;
        bool joyEnabled = false;
        bool timerActive = false;
        int timerInterval = -1;
    };

    auto seamlessSwitchTo = [&](QList<MAP_KEYDATA> &rows, int pollingMs, int xSpeed = 6, int ySpeed = 8) -> SwitchCheckResult {
        SwitchCheckResult res;
        QKeyMapper_Worker::GamepadRuntimeConfig cfg;
        cfg.mouseXSpeed = xSpeed;
        cfg.mouseYSpeed = ySpeed;
        cfg.mousePollingInterval = pollingMs;
        worker->updateGamepadRuntimeConfig(cfg);

        auto &ibClient = QkmIbInputClient::instance();
        const quint64 gen = ibClient.requestRun();
        CHECK(gen != 0);
        CHECK(ibClient.requestedGeneration() == gen);
        CHECK(ibClient.acceptingInput());

        QMetaObject::invokeMethod(worker, [&]() {
            QKeyMapper::KeyMappingDataList = &rows;
            worker->setWorkerKeyHook(gen);
            res.genConsumed = (ibClient.requestedGeneration() == gen && !ibClient.acceptingInput());
            res.hookStarted = (QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire() == HOOKPROC_STATE_STARTED);
            res.keyEnabled = QKeyMapper_Worker::s_Key2Mouse_EnableState;
            res.joyEnabled = !QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.isEmpty();
            if (cycleTimer != nullptr) {
                res.timerActive = cycleTimer->isActive();
                res.timerInterval = cycleTimer->interval();
            }
        }, Qt::BlockingQueuedConnection);
        return res;
    };

    // 1. Initial start with ordinary rows (no Key2Mouse / Joy2Mouse) -> timer stays inactive.
    {
        const SwitchCheckResult r = seamlessSwitchTo(plainRows, 2);
        CHECK(r.genConsumed);
        CHECK(r.hookStarted);
        CHECK(!r.keyEnabled);
        CHECK(!r.joyEnabled);
        CHECK(!r.timerActive);
    }

    // 2. Seamless switch to Key2Mouse-only (4 ms) -> timer starts at 4 ms and ticks.
    {
        timeoutCount.store(0, std::memory_order_relaxed);
        const SwitchCheckResult r = seamlessSwitchTo(keyOnlyRows, 4);
        CHECK(r.genConsumed);
        CHECK(r.hookStarted);
        CHECK(r.keyEnabled);
        CHECK(!r.joyEnabled);
        CHECK(r.timerActive);
        CHECK(r.timerInterval == 4);

        QElapsedTimer waitTimer;
        waitTimer.start();
        while (waitTimer.elapsed() < 200 && timeoutCount.load(std::memory_order_relaxed) == 0) {
            QThread::msleep(2);
        }
        CHECK(timeoutCount.load(std::memory_order_relaxed) > 0);
    }

    // 3. Core regression #1: Key2Mouse-only -> ordinary rows -> timer MUST stop and emit 0 timeouts.
    {
        const SwitchCheckResult r = seamlessSwitchTo(plainRows, 4);
        CHECK(r.genConsumed);
        CHECK(r.hookStarted);
        CHECK(!r.keyEnabled);
        CHECK(!r.joyEnabled);
        CHECK(!r.timerActive);

        timeoutCount.store(0, std::memory_order_relaxed);
        QThread::msleep(25);
        CHECK(timeoutCount.load(std::memory_order_relaxed) == 0);
    }

    // 4. Mouse-enabled -> mouse-enabled with different interval (Key2Mouse 6 ms -> Joy2Mouse 10 ms),
    //    then Core regression #2: Joy2Mouse-only -> ordinary rows -> timer MUST stop.
    {
        const SwitchCheckResult rKey = seamlessSwitchTo(keyOnlyRows, 6);
        CHECK(rKey.genConsumed);
        CHECK(rKey.hookStarted);
        CHECK(rKey.keyEnabled);
        CHECK(!rKey.joyEnabled);
        CHECK(rKey.timerActive);
        CHECK(rKey.timerInterval == 6);

        const SwitchCheckResult rJoy = seamlessSwitchTo(joyOnlyRows, 10);
        CHECK(rJoy.genConsumed);
        CHECK(rJoy.hookStarted);
        CHECK(!rJoy.keyEnabled);
        CHECK(rJoy.joyEnabled);
        CHECK(rJoy.timerActive);
        CHECK(rJoy.timerInterval == 10);

        const SwitchCheckResult rPlain = seamlessSwitchTo(plainRows, 10);
        CHECK(rPlain.genConsumed);
        CHECK(rPlain.hookStarted);
        CHECK(!rPlain.keyEnabled);
        CHECK(!rPlain.joyEnabled);
        CHECK(!rPlain.timerActive);

        timeoutCount.store(0, std::memory_order_relaxed);
        QThread::msleep(25);
        CHECK(timeoutCount.load(std::memory_order_relaxed) == 0);
    }

    // 5. Seamless switch back to combined Key2Mouse + Joy2Mouse (2 ms) -> timer resumes and emits coalesced (6, -8).
    {
        const SwitchCheckResult r = seamlessSwitchTo(combinedRows, 2, 6, 8);
        CHECK(r.genConsumed);
        CHECK(r.hookStarted);
        CHECK(r.keyEnabled);
        CHECK(r.joyEnabled);
        CHECK(r.timerActive);
        CHECK(r.timerInterval == 2);

        QkmNativeOutputProbe::reset();
        QMetaObject::invokeMethod(worker, []() {
            Joystick_AxisState axisState{};
            axisState.isvirtual = false;
            axisState.left_x = 1.0; // +6
            QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, axisState);
            QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = INITIAL_PLAYER_INDEX;
            QKeyMapper_Worker::s_Key2Mouse_Up = true; // -8
        }, Qt::BlockingQueuedConnection);

        QElapsedTimer waitTimer;
        waitTimer.start();
        bool observedCombined = false;
        while (waitTimer.elapsed() < 200) {
            const QList<QPoint> moves = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
            if (moves.contains(QPoint(6, -8))) {
                observedCombined = true;
                break;
            }
            QThread::msleep(2);
        }
        CHECK(observedCombined);
    }

    // Clean teardown on Worker thread without invoking private resetGlobalSendInputTaskController()
    // or setWorkerKeyUnHook() (which expects a live QKeyMapper main window in clearCustomKeyFlags()).
    QMetaObject::invokeMethod(worker, [&]() {
        if (timeoutConn) {
            QObject::disconnect(timeoutConn);
        }
        if (cycleTimer != nullptr) {
            cycleTimer->stop();
        }
        SendInputTask::clearSendInputTaskControllerMap();
        worker->setWorkerJoystickCaptureStop();
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
        QKeyMapper_Worker::s_Key2Mouse_Up = false;
        QKeyMapper_Worker::s_Key2Mouse_Down = false;
        QKeyMapper_Worker::s_Key2Mouse_Left = false;
        QKeyMapper_Worker::s_Key2Mouse_Right = false;
        QKeyMapper_Worker::s_Key2Mouse_EnableState = false;
        QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
        QKeyMapper_Worker::s_JoyAxisStateMap.clear();
        QKeyMapper_Worker::s_Key2Mouse_SendMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        QKeyMapper_Worker::s_Joy2Mouse_SendMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        QKeyMapper::KeyMappingDataList = prevList;
        worker->moveToThread(mainThread);
    }, Qt::BlockingQueuedConnection);

    workerThread.quit();
    workerThread.wait();

    worker->updateGamepadRuntimeConfig(prevCfg);
    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    QkmNativeOutputProbe::reset();
}

void testKey2MouseAndJoy2MouseItemSpeedOverride()
{
    auto makeRow = [](const QString &oriKey, const QStringList &mapKeys, int xSpeed = MOUSE_SPEED_INHERIT, int ySpeed = MOUSE_SPEED_INHERIT, int sendMethod = SENDMAPPINGKEY_METHOD_SENDINPUT) {
        MAP_KEYDATA row;
        row.Original_Key = oriKey;
        row.Mapping_Keys = mapKeys;
        row.MappingKeys_KeyUp = mapKeys;
        row.Pure_OriginalKeys = QStringList{oriKey};
        row.Pure_MappingKeys = mapKeys;
        row.Pure_MappingKeys_KeyUp = mapKeys;
        row.SendMappingKeyMethod = sendMethod;
        row.Key2Mouse_XSpeed = xSpeed;
        row.Key2Mouse_YSpeed = ySpeed;
        return row;
    };

    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;
    const QKeyMapper_Worker::GamepadRuntimeConfig prevCfg = worker->gamepadRuntimeConfigSnapshot();
    const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
    const auto prevMacros = QKeyMapper::s_MappingMacroList;
    QThread *mainThread = QThread::currentThread();

    QThread workerThread;
    workerThread.setObjectName(QStringLiteral("Stage1AMouseSpeedWorkerThread"));
    worker->moveToThread(&workerThread);
    workerThread.start();

    auto drainSendInput = [&](int timeoutMs = 2000) {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            if (SendInputWorkItem::outstanding() == 0 && SendInputTask::poolsFinished()) {
                return true;
            }
            QThread::msleep(2);
        }
        return SendInputWorkItem::outstanding() == 0 && SendInputTask::poolsFinished();
    };

    auto startTableOnWorker = [&](QList<MAP_KEYDATA> &rows, int profileX, int profileY) -> quint64 {
        QKeyMapper_Worker::GamepadRuntimeConfig cfg;
        cfg.mouseXSpeed = profileX;
        cfg.mouseYSpeed = profileY;
        cfg.mousePollingInterval = 1000;
        worker->updateGamepadRuntimeConfig(cfg);
        quint64 epoch = 0;
        QMetaObject::invokeMethod(worker, [&]() {
            if (QTimer *t = worker->findChild<QTimer *>(QStringLiteral("Key2MouseCycleTimer"))) {
                t->stop();
            }
            QKeyMapper::KeyMappingDataList = &rows;
            QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
            QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
            QKeyMapper_Worker::s_JoyAxisStateMap.clear();
            QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = INITIAL_PLAYER_INDEX;
            QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
            SendInputTask::clearSendInputTaskControllerMap();
            {
                QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                QKeyMapper_Worker::pressedMappingKeysMap.clear();
            }
            QKeyMapper_Worker::clearPressedVirtualKeysList();
            epoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
            QKeyMapper_Worker::s_Key2Mouse_EnableState =
                worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
            QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap =
                worker->checkJoy2MouseEnableStateMap(QKeyMapper_Worker::s_Joy2Mouse_SendMethod);
            SendInputTask::initSendInputTaskControllerMap();
        }, Qt::BlockingQueuedConnection);
        return epoch;
    };

    auto sampleCycleMoves = [&]() -> QList<QPoint> {
        QList<QPoint> moves;
        QMetaObject::invokeMethod(worker, [&]() {
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            moves = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
        }, Qt::BlockingQueuedConnection);
        return moves;
    };

    // 1. Stale epoch intercepted BEFORE SendInputTask creation:
    //    (a) old row resolved before tab switch, not yet queued;
    //    (b) real cross-queue late DOWN/UP arriving after tab switch.
    {
        QList<MAP_KEYDATA> tabA{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 2),
        };
        QList<MAP_KEYDATA> tabB{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 10),
        };

        // (a) Resolved on Tab A (epochA), then switched to Tab B (epochB) before wrapper call.
        const quint64 epochA = startTableOnWorker(tabA, 3, 3);
        const quint64 epochB = startTableOnWorker(tabB, 3, 3);
        CHECK(epochB > epochA);

        QString origW = tabB[0].Original_Key;
        QStringList keysUp = tabB[0].Mapping_Keys;
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_DOWN, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &tabB, {}, epochB);
        CHECK(drainSendInput());
        CHECK(QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -10)});

        // Stale epochA UP resolved before switch must be rejected before touching Tab B's controller/state.
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_UP, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &tabA, {}, epochA);
        CHECK(drainSendInput());
        bool tabBKeyUpSentAfterPreQueueStale = true;
        {
            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
            auto it = SendInputTask::s_SendInputTaskControllerMap.constFind(origW);
            if (it != SendInputTask::s_SendInputTaskControllerMap.cend()) {
                tabBKeyUpSentAfterPreQueueStale = it->task_keyup_sent;
            }
        }
        CHECK(!tabBKeyUpSentAfterPreQueueStale);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -10)});

        // (b) Real cross-queue late DOWN/UP: queue epochA2 events while worker thread is blocked in gate,
        //     switch to Tab B (epochB2) and press Tab B inside gate before queued epochA2 events are dequeued.
        const quint64 epochA2 = startTableOnWorker(tabA, 3, 3);
        QSemaphore workerAtGate(0);
        QSemaphore staleEventsQueued(0);
        quint64 epochB2 = 0;

        QMetaObject::invokeMethod(worker, [&]() {
            workerAtGate.release(1);
            staleEventsQueued.acquire(1);

            QKeyMapper::KeyMappingDataList = &tabB;
            SendInputTask::clearSendInputTaskControllerMap();
            {
                QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                QKeyMapper_Worker::pressedMappingKeysMap.clear();
            }
            QKeyMapper_Worker::clearPressedVirtualKeysList();
            epochB2 = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
            QKeyMapper_Worker::s_Key2Mouse_EnableState =
                worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
            QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap =
                worker->checkJoy2MouseEnableStateMap(QKeyMapper_Worker::s_Joy2Mouse_SendMethod);
            SendInputTask::initSendInputTaskControllerMap();

            // Activate Tab B's row 0 BEFORE the queued epochA2 signals are dequeued.
            worker->onSendInputKeys(0, tabB[0].Mapping_Keys, KEY_DOWN, tabB[0].Original_Key,
                SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &tabB, 0,
                QSharedPointer<SendInputWorkItem>::create(QSharedPointer<KeySequenceContext>(), epochB2));
            QElapsedTimer t;
            t.start();
            while (t.elapsed() < 2000 && !SendInputTask::poolsFinished()) {
                QThread::msleep(2);
            }
        }, Qt::QueuedConnection);

        CHECK(workerAtGate.tryAcquire(1, 2000));
        // Enqueue real cross-queue stale epochA2 DOWN and UP onto workerThread while workerThread is still at epochA2!
        QString staleOrig = tabA[0].Original_Key;
        QStringList staleKeys = tabA[0].Mapping_Keys;
        worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_DOWN, staleOrig, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &tabA, {}, epochA2);
        worker->emit_sendInputKeysSignal_Wrapper(0, staleKeys, KEY_UP, staleOrig, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &tabA, {}, epochA2);
        staleEventsQueued.release(1);

        CHECK(drainSendInput());
        CHECK(epochB2 > epochA2);
        bool tabBKeyUpSentAfterCrossQueueStale = true;
        {
            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
            auto it = SendInputTask::s_SendInputTaskControllerMap.constFind(origW);
            if (it != SendInputTask::s_SendInputTaskControllerMap.cend()) {
                tabBKeyUpSentAfterCrossQueueStale = it->task_keyup_sent;
            }
        }
        CHECK(!tabBKeyUpSentAfterCrossQueueStale);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -10)});

        // Release Tab B row 0 with epochB2 -> cleanly stops.
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_UP, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &tabB, {}, epochB2);
        CHECK(drainSendInput());
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
        CHECK(sampleCycleMoves().isEmpty());
    }

    // 2. Same-direction two rows W(Y=2) & Num8(Y=10): both release orders + single-row sequence cancellation.
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 2),
            makeRow(QStringLiteral("Num8"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 10),
        };
        const quint64 epoch = startTableOnWorker(rows, 3, 3);
        QString origW = rows[0].Original_Key;
        QString origNum8 = rows[1].Original_Key;
        QStringList keysUp = rows[0].Mapping_Keys;

        // Order A: press W(2) -> press Num8(10) -> release W first -> stays 10 -> release Num8 -> stops.
        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_DOWN, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputDownCount(VK_KEY2MOUSE_UP) == 1);
        CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 0);
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -2)});

        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(1, keysUp, KEY_DOWN, origNum8, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputDownCount(VK_KEY2MOUSE_UP) == 0); // 1->2 emits no duplicate native DOWN
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -10)});

        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_UP, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 0);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -10)});

        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(1, keysUp, KEY_UP, origNum8, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 1);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
        CHECK(sampleCycleMoves().isEmpty());

        // Order B: press W(2) -> press Num8(10) -> release Num8 first -> restores 2 -> release W -> stops.
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_DOWN, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        worker->emit_sendInputKeysSignal_Wrapper(1, keysUp, KEY_DOWN, origNum8, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -10)});

        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(1, keysUp, KEY_UP, origNum8, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 0);
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -2)});

        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_UP, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 1);
        CHECK(sampleCycleMoves().isEmpty());

        // Sequence cancellation on row 1 (even though row 1 took 1->2 without native DOWN) must only release row 1,
        // leaving row 0 moving at Y=2 until row 0 releases.
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_DOWN, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -2)});

        QMetaObject::invokeMethod(worker, [&]() {
            QSharedPointer<KeySequenceContext> seq = QSharedPointer<KeySequenceContext>::create();
            seq->row = 1;
            seq->source = &rows;
            seq->key2MouseSessionEpoch = epoch;
            SendInputTaskController seqCtrl = SendInputTask::s_GlobalSendInputTaskController;
            seqCtrl.task_rowindex = 1;
            seqCtrl.activeSequence = seq;
            QkmNativeOutputProbe::reset();
            worker->sendInputKeys(1, QStringList{QString::fromLatin1(KEY2MOUSE_UP_STR)}, KEY_DOWN,
                QStringLiteral("Num8:KeySequence1"), SENDMODE_KEYSEQ_NORMAL, seqCtrl, &rows, 0, epoch);
            CHECK(QkmNativeOutputProbe::sendInputDownCount(VK_KEY2MOUSE_UP) == 0);
            CHECK(seq->heldKeys.contains(QString::fromLatin1(KEY2MOUSE_UP_STR)));
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -10)});

            // Cancel row 1 sequence -> only row 1 removed, row 0 continues at Y=2 with 0 native UPs!
            QkmNativeOutputProbe::reset();
            worker->cleanupInterruptedKeySequenceState(QStringLiteral("Num8"), 1, &rows, 0, seq);
            CHECK(seq->heldKeys.isEmpty());
            CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 0);
            CHECK(QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(0, -2)});
        }, Qt::BlockingQueuedConnection);

        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(0, keysUp, KEY_UP, origW, SENDMODE_NORMAL,
            SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 1);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
    }

    // 3. Cross-axis W(Y=2) + D(X=8), single-row diagonal (6,4), and single-axis inherit (9,0 -> 9, profileY=5).
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 2),
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 8, 0),
            makeRow(QStringLiteral("E"), {QStringLiteral("Key2Mouse-Up+Key2Mouse-Right")}, 6, 4),
            makeRow(QStringLiteral("R"), {QStringLiteral("Key2Mouse-Up+Key2Mouse-Right")}, 9, 0),
        };
        const quint64 epoch = startTableOnWorker(rows, 3, 5);

        worker->emit_sendInputKeysSignal_Wrapper(0, rows[0].Mapping_Keys, KEY_DOWN, rows[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        worker->emit_sendInputKeysSignal_Wrapper(1, rows[1].Mapping_Keys, KEY_DOWN, rows[1].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(8, -2)});
        worker->emit_sendInputKeysSignal_Wrapper(0, rows[0].Mapping_Keys, KEY_UP, rows[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        worker->emit_sendInputKeysSignal_Wrapper(1, rows[1].Mapping_Keys, KEY_UP, rows[1].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(sampleCycleMoves().isEmpty());

        worker->emit_sendInputKeysSignal_Wrapper(2, rows[2].Mapping_Keys, KEY_DOWN, rows[2].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(6, -4)});
        worker->emit_sendInputKeysSignal_Wrapper(2, rows[2].Mapping_Keys, KEY_UP, rows[2].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());

        worker->emit_sendInputKeysSignal_Wrapper(3, rows[3].Mapping_Keys, KEY_DOWN, rows[3].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(9, -5)});
        worker->emit_sendInputKeysSignal_Wrapper(3, rows[3].Mapping_Keys, KEY_UP, rows[3].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &rows, {}, epoch);
        CHECK(drainSendInput());
    }

    // 4. Plain SendInput where Key2Mouse-* ONLY appears inside Macro(...) + false-match guard on macro name.
    {
        QKeyMapper::s_MappingMacroList.clear();
        QKeyMapper::s_MappingMacroList.insert(QStringLiteral("MacroMoveUp"),
            MappingMacroData{QString::fromLatin1(KEY2MOUSE_UP_STR), QString(), QString(), {}});
        QKeyMapper::s_MappingMacroList.insert(QString::fromLatin1(KEY2MOUSE_RIGHT_STR),
            MappingMacroData{QStringLiteral("A"), QString(), QString(), {}});

        QList<MAP_KEYDATA> macroRows{
            makeRow(QStringLiteral("F"), {QStringLiteral("Macro(MacroMoveUp)")}, 0, 11, SENDMAPPINGKEY_METHOD_SENDINPUT),
            makeRow(QStringLiteral("G"), {QStringLiteral("Macro(Key2Mouse-Right)")}, 7, 7, SENDMAPPINGKEY_METHOD_SENDINPUT),
        };
        CHECK(QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(macroRows[0]));
        CHECK(!QKeyMapper_Worker::rowContainsKey2MouseDirection(macroRows[1]));
        CHECK(!QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(macroRows[1]));

        const quint64 epoch = startTableOnWorker(macroRows, 3, 3);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_EnableState);
        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(0, macroRows[0].Mapping_Keys, KEY_DOWN, macroRows[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &macroRows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputDownCount(VK_KEY2MOUSE_UP) == 1);
        CHECK(sampleCycleMoves() == QList<QPoint>{QPoint(0, -11)});

        QkmNativeOutputProbe::reset();
        worker->emit_sendInputKeysSignal_Wrapper(0, macroRows[0].Mapping_Keys, KEY_UP, macroRows[0].Original_Key,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &macroRows, {}, epoch);
        CHECK(drainSendInput());
        CHECK(QkmNativeOutputProbe::sendInputUpCount(VK_KEY2MOUSE_UP) == 1);
        CHECK(sampleCycleMoves().isEmpty());
    }

    // 5. Joy2Mouse independent LS/RS speeds, @0/@1, preserved wildcard-first selection, 0=profile, Disabled skipped.
    {
        // (a) Independent LS(2,4) & RS(12,16) overrides under profile (6,8).
        QList<MAP_KEYDATA> joyRows{
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), {QString::fromLatin1(JOY_LS2MOUSE_STR)}, 2, 4),
            makeRow(QString::fromLatin1(JOY_RS2MOUSE_STR), {QString::fromLatin1(JOY_RS2MOUSE_STR)}, 12, 16),
        };
        CHECK(QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(joyRows[0]));
        CHECK(QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(joyRows[1]));
        startTableOnWorker(joyRows, 6, 8);
        QMetaObject::invokeMethod(worker, [&]() {
            Joystick_AxisState axis{};
            axis.left_x = 1.0;
            axis.left_y = -1.0;
            axis.right_x = 0.0;
            axis.right_y = 0.0;
            QKeyMapper_Worker::s_JoyAxisStateMap[INITIAL_PLAYER_INDEX] = axis;
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            const QList<QPoint> lsOnly = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
            CHECK(lsOnly.size() == 1 && lsOnly.first() == QPoint(2, -4));

            axis.left_x = 0.0;
            axis.left_y = 0.0;
            axis.right_x = 1.0;
            axis.right_y = 1.0;
            QKeyMapper_Worker::s_JoyAxisStateMap[INITIAL_PLAYER_INDEX] = axis;
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            const QList<QPoint> rsOnly = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
            CHECK(rsOnly.size() == 1 && rsOnly.first() == QPoint(12, 16));
        }, Qt::BlockingQueuedConnection);

        // (b) Preserved wildcard-first selection: wildcard LS + @0 RS -> wildcard slot wins, @0 RS does NOT activate.
        QList<MAP_KEYDATA> wildcardAndP0{
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), {QString::fromLatin1(JOY_LS2MOUSE_STR)}, 4, 4),
            makeRow(QStringLiteral("Joy-RS2Mouse@0"), {QString::fromLatin1(JOY_RS2MOUSE_STR)}, 15, 15),
        };
        startTableOnWorker(wildcardAndP0, 6, 8);
        QMetaObject::invokeMethod(worker, [&]() {
            Joystick_AxisState wildAxis{};
            wildAxis.right_x = 1.0; // Only RS deflected on wildcard slot, which only has JOY2MOUSE_LEFT enabled.
            Joystick_AxisState p0Axis{};
            p0Axis.right_x = 1.0;
            QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = 0;
            QKeyMapper_Worker::s_JoyAxisStateMap[INITIAL_PLAYER_INDEX] = wildAxis;
            QKeyMapper_Worker::s_JoyAxisStateMap[0] = p0Axis;
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves().isEmpty());
        }, Qt::BlockingQueuedConnection);

        // (c) Explicit players @0 vs @1 + Disabled row skipped.
        MAP_KEYDATA disabledP0 = makeRow(QStringLiteral("Joy-LS2Mouse@0"), {QString::fromLatin1(JOY_LS2MOUSE_STR)}, 99, 99);
        disabledP0.Disabled = true;
        QList<MAP_KEYDATA> multiPlayer{
            disabledP0,
            makeRow(QStringLiteral("Joy-LS2Mouse@0"), {QString::fromLatin1(JOY_LS2MOUSE_STR)}, 5, 0),
            makeRow(QStringLiteral("Joy-LS2Mouse@1"), {QString::fromLatin1(JOY_LS2MOUSE_STR)}, 14, 15),
        };
        startTableOnWorker(multiPlayer, 6, 8);
        QMetaObject::invokeMethod(worker, [&]() {
            Joystick_AxisState axis{};
            axis.left_x = 1.0;
            axis.left_y = 1.0;
            QKeyMapper_Worker::s_JoyAxisStateMap[0] = axis;
            QKeyMapper_Worker::s_JoyAxisStateMap[1] = axis;

            QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = 0;
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(5, 8)});

            QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = 1;
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(14, 15)});
        }, Qt::BlockingQueuedConnection);

        // (d) Old config with (0, 0) override matches profile speed (6, 8) identically.
        QList<MAP_KEYDATA> inheritRows{
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), {QString::fromLatin1(JOY_LS2MOUSE_STR)}, 0, 0),
        };
        startTableOnWorker(inheritRows, 6, 8);
        QMetaObject::invokeMethod(worker, [&]() {
            Joystick_AxisState axis{};
            axis.left_x = 1.0;
            axis.left_y = -1.0;
            QKeyMapper_Worker::s_JoyAxisStateMap[INITIAL_PLAYER_INDEX] = axis;
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(6, -8)});
        }, Qt::BlockingQueuedConnection);
    }

    // Restore worker & global state cleanly.
    QMetaObject::invokeMethod(worker, [&]() {
        SendInputTask::clearSendInputTaskControllerMap();
        {
            QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
            QKeyMapper_Worker::pressedMappingKeysMap.clear();
        }
        QKeyMapper_Worker::clearPressedVirtualKeysList();
        QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::s_Key2Mouse_EnableState = false;
        QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
        QKeyMapper_Worker::s_JoyAxisStateMap.clear();
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
        QKeyMapper::KeyMappingDataList = prevList;
        worker->moveToThread(mainThread);
    }, Qt::BlockingQueuedConnection);

    workerThread.quit();
    workerThread.wait();

    QKeyMapper::s_MappingMacroList = prevMacros;
    worker->updateGamepadRuntimeConfig(prevCfg);
    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    QkmNativeOutputProbe::reset();
}

void testKey2MouseDynamicSpeedOverride()
{
    using namespace QKeyMapperConstants;
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();

    // 1. Parser valid & invalid bounds + splitMappingKeyString pure-key preservation.
    {
        Key2MouseSpeedSpec spec{};
        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[5]"), &spec));
        CHECK(spec.xSpeed == 5 && spec.ySpeed == 5 && spec.canonicalKey == QStringLiteral("X=5,Y=5"));

        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[1]"), &spec));
        CHECK(spec.xSpeed == 1 && spec.ySpeed == 1 && spec.canonicalKey == QStringLiteral("X=1,Y=1"));

        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[99]"), &spec));
        CHECK(spec.xSpeed == 99 && spec.ySpeed == 99 && spec.canonicalKey == QStringLiteral("X=99,Y=99"));

        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[8,4]"), &spec));
        CHECK(spec.xSpeed == 8 && spec.ySpeed == 4 && spec.canonicalKey == QStringLiteral("X=8,Y=4"));

        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[X=8,Y=4]"), &spec));
        CHECK(spec.xSpeed == 8 && spec.ySpeed == 4 && spec.canonicalKey == QStringLiteral("X=8,Y=4"));

        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[y=4, x=8]"), &spec));
        CHECK(spec.xSpeed == 8 && spec.ySpeed == 4 && spec.canonicalKey == QStringLiteral("X=8,Y=4"));

        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[X=8]"), &spec));
        CHECK(spec.xSpeed == 8 && spec.ySpeed == 0 && spec.canonicalKey == QStringLiteral("X=8"));

        CHECK(QKeyMapper_Worker::parseKey2MouseSpeedSpec(QStringLiteral("Key2Mouse-Speed[Y=4]"), &spec));
        CHECK(spec.xSpeed == 0 && spec.ySpeed == 4 && spec.canonicalKey == QStringLiteral("Y=4"));

        const QStringList invalidSpecs{
            QStringLiteral("Key2Mouse-Speed"),
            QStringLiteral("↑Key2Mouse-Speed"),
            QStringLiteral("Key2Mouse-Speed[]"),
            QStringLiteral("Key2Mouse-Speed[ ]"),
            QStringLiteral("Key2Mouse-Speed[0]"),
            QStringLiteral("Key2Mouse-Speed[0,5]"),
            QStringLiteral("Key2Mouse-Speed[5,0]"),
            QStringLiteral("Key2Mouse-Speed[X=0]"),
            QStringLiteral("Key2Mouse-Speed[Y=0]"),
            QStringLiteral("Key2Mouse-Speed[05]"),
            QStringLiteral("Key2Mouse-Speed[X=08]"),
            QStringLiteral("Key2Mouse-Speed[100]"),
            QStringLiteral("Key2Mouse-Speed[-5]"),
            QStringLiteral("Key2Mouse-Speed[+5]"),
            QStringLiteral("Key2Mouse-Speed[50%]"),
            QStringLiteral("Key2Mouse-Speed[1,2,3]"),
            QStringLiteral("Key2Mouse-Speed[5,Y=4]"),
            QStringLiteral("Key2Mouse-Speed[X=5,4]"),
            QStringLiteral("Key2Mouse-Speed[X=5,X=6]"),
            QStringLiteral("Key2Mouse-Speed[x=5,X=6]"),
            QStringLiteral("Key2Mouse-Speed[Z=5]"),
            QStringLiteral("Key2Mouse-Speed[5,]"),
            QStringLiteral("Key2Mouse-Speed[,5]"),
            QStringLiteral("Key2Mouse-Speed[X==5]"),
            QStringLiteral("Key2Mouse-Up"),
        };
        for (const QString &bad : invalidSpecs) {
            CHECK(!QKeyMapper_Worker::parseKey2MouseSpeedSpec(bad, &spec));
        }

        // Pure-key extraction must preserve [spec] (never strip [5] as vJoy pushlevel or keep ⏱400 / prefix).
        const QStringList pure1 = splitMappingKeyString(QStringLiteral("↓Key2Mouse-Speed[5]⏱400+Mouse-R"), SPLIT_WITH_PLUS, true);
        CHECK(pure1 == (QStringList{QStringLiteral("Key2Mouse-Speed[5]"), QStringLiteral("Mouse-R")}));
        const QStringList pure2 = splitMappingKeyString(QStringLiteral("↑Key2Mouse-Speed[X=1,Y=2]"), SPLIT_WITH_PLUS, true);
        CHECK(pure2 == QStringList{QStringLiteral("Key2Mouse-Speed[X=1,Y=2]")});
    }

    auto makeRow = [](const QString &ori, const QStringList &maps, int xSpd = 0, int ySpd = 0,
                      int method = SENDMAPPINGKEY_METHOD_SENDINPUT, bool disabled = false) {
        MAP_KEYDATA row;
        row.Original_Key = ori;
        row.Mapping_Keys = maps;
        row.MappingKeys_KeyUp = maps;
        row.Pure_OriginalKeys = QStringList{ori};
        row.Pure_MappingKeys = splitMappingKeyString(maps.join(QString::fromUtf8(SEPARATOR_NEXTARROW)), SPLIT_WITH_PLUSANDNEXT, true);
        row.Pure_MappingKeys_KeyUp = row.Pure_MappingKeys;
        row.Key2Mouse_XSpeed = xSpd;
        row.Key2Mouse_YSpeed = ySpd;
        row.SendMappingKeyMethod = method;
        row.Disabled = disabled;
        return row;
    };

    const QKeyMapper_Worker::GamepadRuntimeConfig prevCfg = worker->gamepadRuntimeConfigSnapshot();
    QList<MAP_KEYDATA> *const prevList = QKeyMapper::KeyMappingDataList;
    const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();

    QThread *const mainThread = QThread::currentThread();
    QThread workerThread;
    workerThread.start();
    worker->moveToThread(&workerThread);

    QKeyMapper_Worker::GamepadRuntimeConfig cfg = prevCfg;
    cfg.mouseXSpeed = 3;
    cfg.mouseYSpeed = 3;
    worker->updateGamepadRuntimeConfig(cfg);
    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());

    auto configureTable = [&](QList<MAP_KEYDATA> &rows) -> quint64 {
        quint64 newEpoch = 0;
        QMetaObject::invokeMethod(worker, [&]() {
            SendInputTask::clearSendInputTaskControllerMap();
            {
                QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                QKeyMapper_Worker::pressedMappingKeysMap.clear();
            }
            QKeyMapper_Worker::clearPressedVirtualKeysList();
            QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
            QKeyMapper::KeyMappingDataList = &rows;
            newEpoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
            QKeyMapper_Worker::s_Key2Mouse_EnableState = worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
            QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap = worker->checkJoy2MouseEnableStateMap(QKeyMapper_Worker::s_Joy2Mouse_SendMethod);
            QKeyMapper_Worker::s_JoyAxisStateMap.clear();
            QKeyMapper_Worker::s_LastJoyAxisPlayerIndex = INITIAL_PLAYER_INDEX;
        }, Qt::BlockingQueuedConnection);
        return newEpoch;
    };

    auto dispatchAndWait = [&](int row, const QStringList &keys, int dir, const QString &ori,
                               QList<MAP_KEYDATA> *table, quint64 epoch,
                               int sendMode = SENDMODE_NORMAL) {
        QStringList keysCopy = keys;
        QString oriCopy = ori;
        worker->emit_sendInputKeysSignal_Wrapper(row, keysCopy, dir, oriCopy, sendMode,
            SENDVIRTUALKEY_STATE_NORMAL, table, {}, epoch);
        QMetaObject::invokeMethod(worker, [&]() {
            QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
            const QString realKey = ori.contains(QLatin1Char(':')) ? ori.left(ori.indexOf(QLatin1Char(':'))) : ori;
            auto it = SendInputTask::s_SendInputTaskControllerMap.find(realKey);
            if (it != SendInputTask::s_SendInputTaskControllerMap.end() && it->task_threadpool != Q_NULLPTR) {
                QThreadPool *pool = it->task_threadpool;
                lock.unlock();
                pool->waitForDone(3000);
            }
        }, Qt::BlockingQueuedConnection);
    };

    auto tickMoves = [&]() -> QList<QPoint> {
        QList<QPoint> moves;
        QMetaObject::invokeMethod(worker, [&]() {
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            moves = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
        }, Qt::BlockingQueuedConnection);
        return moves;
    };

    auto setJoyLS = [&](qreal x, qreal y) {
        QMetaObject::invokeMethod(worker, [&]() {
            if (x == 0.0 && y == 0.0) {
                QKeyMapper_Worker::s_JoyAxisStateMap.clear();
            }
            else {
                Joystick_AxisState st{};
                st.left_x = x;
                st.left_y = y;
                QKeyMapper_Worker::s_JoyAxisStateMap.insert(INITIAL_PLAYER_INDEX, st);
            }
        }, Qt::BlockingQueuedConnection);
    };

    // 2. Per-axis reverse scan + 3-layer precedence over Key2Mouse AND Joy-LS2Mouse.
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 2),          // row 0: Y=2
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 8, 0),       // row 1: X=8
            makeRow(QString::fromLatin1(JOY_LS2MOUSE_STR), {QString::fromLatin1(JOY_LS2MOUSE_STR)}, 6, 6), // row 2: 6/6
            makeRow(QStringLiteral("F1"), {QStringLiteral("Key2Mouse-Speed[10]")}),               // row 3: locked 10/10
            makeRow(QStringLiteral("L-Shift"), {QStringLiteral("Key2Mouse-Speed[X=1]")}),         // row 4: hold X=1
            makeRow(QStringLiteral("A"), {QString::fromLatin1(KEY2MOUSE_LEFT_STR)}, 0, 0),        // row 5: profile
            makeRow(QStringLiteral("S"), {QString::fromLatin1(KEY2MOUSE_DOWN_STR)}, 0, 0),        // row 6: profile
        };
        const quint64 ep = configureTable(rows);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_EnableState);

        // Baseline: W+D -> (+8, -2), Joy-LS -> (+6, +6)
        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_DOWN, QStringLiteral("W"), &rows, ep);
        dispatchAndWait(1, rows[1].Mapping_Keys, KEY_DOWN, QStringLiteral("D"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(8, -2)});

        // Lock F1([10]) -> W+D becomes (+10, -10)
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_DOWN, QStringLiteral("F1"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(10, -10)});

        // Hold L-Shift([X=1]) while F1([10]) locked -> per-axis reverse scan gives X=1, Y=10 -> (+1, -10)
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("L-Shift"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, -10)});

        // Release L-Shift -> restores F1([10]) -> (+10, -10)
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("L-Shift"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(10, -10)});

        // Unlock F1 -> restores item overrides (+8, -2)
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_UP, QStringLiteral("F1"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(8, -2)});

        // Hold L-Shift([X=1]) alone -> X=1 (dynamic), Y=2 (item override) -> (+1, -2)
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("L-Shift"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, -2)});
        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_UP, QStringLiteral("W"), &rows, ep);
        dispatchAndWait(1, rows[1].Mapping_Keys, KEY_UP, QStringLiteral("D"), &rows, ep);

        // With profile-inheriting A+S and [X=1] held -> X=1 (dynamic), Y=3 (profile) -> (-1, +3)
        dispatchAndWait(5, rows[5].Mapping_Keys, KEY_DOWN, QStringLiteral("A"), &rows, ep);
        dispatchAndWait(6, rows[6].Mapping_Keys, KEY_DOWN, QStringLiteral("S"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(-1, 3)});
        dispatchAndWait(5, rows[5].Mapping_Keys, KEY_UP, QStringLiteral("A"), &rows, ep);
        dispatchAndWait(6, rows[6].Mapping_Keys, KEY_UP, QStringLiteral("S"), &rows, ep);
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("L-Shift"), &rows, ep);

        // Joy-LS2Mouse (6/6) with 3-layer stack: 6/6 -> F1[10] => 10/10 -> +L-Shift[X=1] => 1/10 -> -L-Shift => 10/10 -> -F1 => 6/6
        setJoyLS(1.0, 1.0);
        CHECK(tickMoves() == QList<QPoint>{QPoint(6, 6)});
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_DOWN, QStringLiteral("F1"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(10, 10)});
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("L-Shift"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 10)});
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("L-Shift"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(10, 10)});
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_UP, QStringLiteral("F1"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(6, 6)});
        setJoyLS(0.0, 0.0);
    }

    // 3. Cross-row ↓/↑/⇧ matches ONLY persistentHold == true (never clears another row's physical hold or Lock).
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 0, 0),       // row 0: profile 3
            makeRow(QStringLiteral("F1"), {QStringLiteral("Key2Mouse-Speed[1,1]")}),              // row 1: locked (persistentHold=false)
            makeRow(QStringLiteral("L-Alt"), {QStringLiteral("Key2Mouse-Speed[1,1]")}),           // row 2: physical hold (persistentHold=false)
            makeRow(QStringLiteral("F2"), {QStringLiteral("↓Key2Mouse-Speed[1,1]")}),             // row 3: explicit ↓ (persistentHold=true)
            makeRow(QStringLiteral("F3"), {QStringLiteral("↑Key2Mouse-Speed[1,1]")}),             // row 4: explicit ↑
            makeRow(QStringLiteral("F4"), {QStringLiteral("⇧Key2Mouse-Speed[1]")}),               // row 5: explicit ⇧ (canonical X=1,Y=1)
        };
        const quint64 ep = configureTable(rows);
        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_DOWN, QStringLiteral("D"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, 0)});

        // 3a. Locked row 1 must NOT be cleared by cross-row ↑ or ⇧.
        dispatchAndWait(1, rows[1].Mapping_Keys, KEY_DOWN, QStringLiteral("F1"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("F3"), &rows, ep);
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("F3"), &rows, ep);
        dispatchAndWait(5, rows[5].Mapping_Keys, KEY_DOWN, QStringLiteral("F4"), &rows, ep);
        dispatchAndWait(5, rows[5].Mapping_Keys, KEY_UP, QStringLiteral("F4"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});

        // 3b. Adding row 3 (↓ persistentHold=true), then ↑ removes ONLY row 3; second ↑ STILL preserves locked row 1.
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_DOWN, QStringLiteral("F2"), &rows, ep);
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_UP, QStringLiteral("F2"), &rows, ep);
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("F3"), &rows, ep);
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("F3"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("F3"), &rows, ep);
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("F3"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});
        dispatchAndWait(1, rows[1].Mapping_Keys, KEY_UP, QStringLiteral("F1"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, 0)});

        // 3c. Physically held row 2 must NOT be cleared by cross-row ↑.
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_DOWN, QStringLiteral("L-Alt"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("F3"), &rows, ep);
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("F3"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_UP, QStringLiteral("L-Alt"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, 0)});

        // 3d. Standalone ↓ on row 3 IS cleanly released by ⇧ on row 5 using equivalent spec [1] vs [1,1].
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_DOWN, QStringLiteral("F2"), &rows, ep);
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_UP, QStringLiteral("F2"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});
        dispatchAndWait(5, rows[5].Mapping_Keys, KEY_DOWN, QStringLiteral("F4"), &rows, ep);
        dispatchAndWait(5, rows[5].Mapping_Keys, KEY_UP, QStringLiteral("F4"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, 0)});

        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_UP, QStringLiteral("D"), &rows, ep);
    }

    // 4. Toggle (↕ / ⇳) + Combination key (Mouse-R+Key2Mouse-Speed[1,1]).
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 0, 0),
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 0),
            makeRow(QStringLiteral("F5"), {QStringLiteral("↕Key2Mouse-Speed[2,4]")}),
            makeRow(QStringLiteral("Mouse-X1"), {QStringLiteral("Mouse-R+Key2Mouse-Speed[1,1]")}),
            makeRow(QStringLiteral("F6"), {QStringLiteral("Key2Mouse-Speed[2,4]")}), // locked same spec
        };
        const quint64 ep = configureTable(rows);
        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_DOWN, QStringLiteral("D"), &rows, ep);
        dispatchAndWait(1, rows[1].Mapping_Keys, KEY_DOWN, QStringLiteral("W"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, -3)});

        // Toggle ON -> release F5 must KEEP (2,4) active; second press toggles OFF back to (3,3).
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_DOWN, QStringLiteral("F5"), &rows, ep);
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_UP, QStringLiteral("F5"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(2, -4)});
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_DOWN, QStringLiteral("F5"), &rows, ep);
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_UP, QStringLiteral("F5"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, -3)});

        // Toggle must NOT steal another row's locked entry of the same spec.
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("F6"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(2, -4)});
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_DOWN, QStringLiteral("F5"), &rows, ep);
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_UP, QStringLiteral("F5"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(2, -4)});
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_DOWN, QStringLiteral("F5"), &rows, ep);
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_UP, QStringLiteral("F5"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(2, -4)});
        dispatchAndWait(4, rows[4].Mapping_Keys, KEY_UP, QStringLiteral("F6"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, -3)});

        // Combination Mouse-R+Key2Mouse-Speed[1,1]: emits exactly 1 SendInput (Mouse-R) on DOWN and 1 on UP, while overriding speed.
        // Simulate LowLevelMouseHookProc recording virtual Mouse-R press since QkmNativeOutputProbe intercepts native SendInput.
        QkmNativeOutputProbe::reset();
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_DOWN, QStringLiteral("Mouse-X1"), &rows, ep);
        CHECK(QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 1);
        QKeyMapper_Worker::appendPressedVirtualKeyIfAbsent(QStringLiteral("Mouse-R"));
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, -1)});
        QkmNativeOutputProbe::reset();
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_UP, QStringLiteral("Mouse-X1"), &rows, ep);
        CHECK(QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 1);
        QKeyMapper_Worker::removePressedVirtualKey(QStringLiteral("Mouse-R"));
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, -3)});

        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_UP, QStringLiteral("D"), &rows, ep);
        dispatchAndWait(1, rows[1].Mapping_Keys, KEY_UP, QStringLiteral("W"), &rows, ep);
    }

    // 5. Codex Section 6 acceptance: interrupting a speed-override sequence revokes ONLY that sequence's override,
    //    never affecting another row's locked tier (different OR identical speed spec).
    {
        QList<MAP_KEYDATA> rows{
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 0, 0),
            makeRow(QStringLiteral("Q"), {QStringLiteral("Key2Mouse-Speed[1,1]⏱400"), QStringLiteral("A")}),
            makeRow(QStringLiteral("F1"), {QStringLiteral("Key2Mouse-Speed[10]")}),
            makeRow(QStringLiteral("F2"), {QStringLiteral("Key2Mouse-Speed[1,1]")}),
            makeRow(QStringLiteral("E"), {QStringLiteral("↓Key2Mouse-Speed[2,2]"), QStringLiteral("B⏱400"), QStringLiteral("↑Key2Mouse-Speed[2,2]")}),
        };
        const quint64 ep = configureTable(rows);
        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_DOWN, QStringLiteral("D"), &rows, ep);
        // Lock F1([10]).
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_DOWN, QStringLiteral("F1"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(10, 0)});

        // 5a. Sequence Q holds Key2Mouse-Speed[1,1] in step 1 -> interrupted -> revokes Q's [1,1], F1's locked [10] stays intact.
        QMetaObject::invokeMethod(worker, [&]() {
            auto seq = QSharedPointer<KeySequenceContext>::create();
            seq->source = &rows;
            seq->row = 1;
            seq->key2MouseSessionEpoch = ep;
            SendInputTaskController ctrl = SendInputTask::s_GlobalSendInputTaskController;
            ctrl.activeSequence = seq;
            worker->sendInputKeys(1, QStringList{QStringLiteral("Key2Mouse-Speed[1,1]")}, KEY_DOWN,
                QStringLiteral("Q:KeySequence1"), SENDMODE_KEYSEQ_NORMAL, ctrl, &rows, 0, ep);
            CHECK(seq->heldKeys.contains(QStringLiteral("Key2Mouse-Speed[1,1]")));
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(1, 0)});

            worker->cleanupInterruptedKeySequenceState(QStringLiteral("Q"), 1, &rows, 0, seq);
            CHECK(seq->heldKeys.isEmpty());
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(10, 0)});
        }, Qt::BlockingQueuedConnection);

        // 5b. Multi-step sequence E runs ↓Key2Mouse-Speed[2,2] (Step 1 DOWN+UP finished), then is interrupted mid-Step 2 ->
        //     revokes E's [2,2] via sequence->heldKeys sweep without touching F1's locked [10].
        QMetaObject::invokeMethod(worker, [&]() {
            auto seq = QSharedPointer<KeySequenceContext>::create();
            seq->source = &rows;
            seq->row = 4;
            seq->key2MouseSessionEpoch = ep;
            SendInputTaskController ctrl = SendInputTask::s_GlobalSendInputTaskController;
            ctrl.activeSequence = seq;
            worker->sendInputKeys(4, QStringList{QStringLiteral("↓Key2Mouse-Speed[2,2]")}, KEY_DOWN,
                QStringLiteral("E:KeySequence1"), SENDMODE_KEYSEQ_NORMAL, ctrl, &rows, 0, ep);
            worker->sendInputKeys(4, QStringList{QStringLiteral("↓Key2Mouse-Speed[2,2]")}, KEY_UP,
                QStringLiteral("E:KeySequence1"), SENDMODE_KEYSEQ_NORMAL, ctrl, &rows, 0, ep);
            CHECK(seq->heldKeys.contains(QStringLiteral("Key2Mouse-Speed[2,2]")));
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(2, 0)});

            // Interrupt after Step 1 already removed its pressedMappingKeysMap entry (simulating break during Step 2).
            worker->cleanupInterruptedKeySequenceState(QStringLiteral("E"), 4, &rows, 0, seq);
            CHECK(seq->heldKeys.isEmpty());
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(10, 0)});
        }, Qt::BlockingQueuedConnection);

        // 5c. Same-value isolation: unlock F1([10]), lock F2([1,1]), run & interrupt Q([1,1]) -> F2's locked [1,1] stays active!
        dispatchAndWait(2, rows[2].Mapping_Keys, KEY_UP, QStringLiteral("F1"), &rows, ep);
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_DOWN, QStringLiteral("F2"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(1, 0)});
        QMetaObject::invokeMethod(worker, [&]() {
            auto seq = QSharedPointer<KeySequenceContext>::create();
            seq->source = &rows;
            seq->row = 1;
            seq->key2MouseSessionEpoch = ep;
            SendInputTaskController ctrl = SendInputTask::s_GlobalSendInputTaskController;
            ctrl.activeSequence = seq;
            worker->sendInputKeys(1, QStringList{QStringLiteral("Key2Mouse-Speed[1,1]")}, KEY_DOWN,
                QStringLiteral("Q:KeySequence1"), SENDMODE_KEYSEQ_NORMAL, ctrl, &rows, 0, ep);
            worker->cleanupInterruptedKeySequenceState(QStringLiteral("Q"), 1, &rows, 0, seq);
            CHECK(seq->heldKeys.isEmpty());
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(1, 0)});
        }, Qt::BlockingQueuedConnection);
        dispatchAndWait(3, rows[3].Mapping_Keys, KEY_UP, QStringLiteral("F2"), &rows, ep);
        CHECK(tickMoves() == QList<QPoint>{QPoint(3, 0)});

        dispatchAndWait(0, rows[0].Mapping_Keys, KEY_UP, QStringLiteral("D"), &rows, ep);
    }

    // 6. Real cross-queue tab-switch Epoch isolation + clearKey2MouseActiveState reset + non-movement checkKey2MouseEnableState & IbInput guard.
    {
        QList<MAP_KEYDATA> speedOnlyRows{
            makeRow(QStringLiteral("L-Shift"), {QStringLiteral("Key2Mouse-Speed[5]")}, 0, 0, SENDMAPPINGKEY_METHOD_IBINPUT),
        };
        configureTable(speedOnlyRows);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_EnableState);
        CHECK(!QKeyMapper_Worker::rowContainsKey2MouseDirection(speedOnlyRows[0]));
        CHECK(!QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(speedOnlyRows[0]));
        CHECK(QkmIbInputValidation::movementGroup(speedOnlyRows[0]) == -1);

        QList<MAP_KEYDATA> tabA{
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 0, 0),
            makeRow(QStringLiteral("L-Shift"), {QStringLiteral("Key2Mouse-Speed[1,1]")}),
        };
        QList<MAP_KEYDATA> tabB{
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 0, 0),
            makeRow(QStringLiteral("L-Shift"), {QStringLiteral("Key2Mouse-Speed[9,9]")}),
        };
        const quint64 epochA = configureTable(tabA);

        QSemaphore workerEntered;
        QSemaphore releaseWorker;
        QMetaObject::invokeMethod(worker, [&]() {
            workerEntered.release();
            releaseWorker.acquire();
        }, Qt::QueuedConnection);
        workerEntered.acquire();

        // Queue Tab A's L-Shift DOWN+UP while worker is blocked, then switch to Tab B before old events drain.
        QStringList tabAKeysDown = tabA[1].Mapping_Keys;
        QString tabAOriDown = QStringLiteral("L-Shift");
        worker->emit_sendInputKeysSignal_Wrapper(1, tabAKeysDown, KEY_DOWN, tabAOriDown,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &tabA, {}, epochA);
        QStringList tabAKeysUp = tabA[1].Mapping_Keys;
        QString tabAOriUp = QStringLiteral("L-Shift");
        worker->emit_sendInputKeysSignal_Wrapper(1, tabAKeysUp, KEY_UP, tabAOriUp,
            SENDMODE_NORMAL, SENDVIRTUALKEY_STATE_NORMAL, &tabA, {}, epochA);

        const quint64 epochB = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        CHECK(epochB > epochA);
        QKeyMapper::KeyMappingDataList = &tabB;
        releaseWorker.release();

        // Activate Tab B's D and L-Shift([9,9]); stale Tab A DOWN/UP must not pollute or cancel Tab B.
        QMetaObject::invokeMethod(worker, [&]() {
            QKeyMapper_Worker::s_Key2Mouse_EnableState = worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
        }, Qt::BlockingQueuedConnection);
        dispatchAndWait(0, tabB[0].Mapping_Keys, KEY_DOWN, QStringLiteral("D"), &tabB, epochB);
        dispatchAndWait(1, tabB[1].Mapping_Keys, KEY_DOWN, QStringLiteral("L-Shift"), &tabB, epochB);
        CHECK(tickMoves() == QList<QPoint>{QPoint(9, 0)});

        // clearKey2MouseActiveState (invoked by clearCustomKeyFlags) must reset dynamic speed overrides cleanly.
        QMetaObject::invokeMethod(worker, [&]() {
            QKeyMapper_Worker::clearKey2MouseActiveState();
            QKeyMapper_Worker::s_Key2Mouse_Right.storeRelease(true);
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            CHECK(QkmNativeOutputProbe::sendInputRelativeMouseMoves() == QList<QPoint>{QPoint(3, 0)});
            QKeyMapper_Worker::s_Key2Mouse_Right.storeRelease(false);
        }, Qt::BlockingQueuedConnection);
    }

    // Restore worker & global state cleanly.
    QMetaObject::invokeMethod(worker, [&]() {
        SendInputTask::clearSendInputTaskControllerMap();
        {
            QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
            QKeyMapper_Worker::pressedMappingKeysMap.clear();
        }
        QKeyMapper_Worker::clearPressedVirtualKeysList();
        QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::s_Key2Mouse_EnableState = false;
        QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
        QKeyMapper_Worker::s_JoyAxisStateMap.clear();
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
        QKeyMapper::KeyMappingDataList = prevList;
        worker->moveToThread(mainThread);
    }, Qt::BlockingQueuedConnection);

    workerThread.quit();
    workerThread.wait();

    worker->updateGamepadRuntimeConfig(prevCfg);
    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    QkmNativeOutputProbe::reset();
}

void testKey2MouseReviewFixesMso02AndMso03()
{
    using namespace QKeyMapperConstants;
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();

    auto makeRow = [](const QString &ori, const QStringList &maps, int xSpd = 0, int ySpd = 0,
                      int method = SENDMAPPINGKEY_METHOD_SENDINPUT, bool burst = false) {
        MAP_KEYDATA row;
        row.Original_Key = ori;
        row.Mapping_Keys = maps;
        row.MappingKeys_KeyUp = maps;
        row.Pure_OriginalKeys = QStringList{ori};
        row.Pure_MappingKeys = splitMappingKeyString(maps.join(QString::fromUtf8(SEPARATOR_NEXTARROW)), SPLIT_WITH_PLUSANDNEXT, true);
        row.Pure_MappingKeys_KeyUp = row.Pure_MappingKeys;
        row.Key2Mouse_XSpeed = xSpd;
        row.Key2Mouse_YSpeed = ySpd;
        row.SendMappingKeyMethod = method;
        row.Burst = burst;
        row.BurstPressTime = 40;
        row.BurstReleaseTime = 40;
        return row;
    };

    const QKeyMapper_Worker::GamepadRuntimeConfig prevCfg = worker->gamepadRuntimeConfigSnapshot();
    const QList<MAP_KEYDATA> prevActiveList = QKeyMapper::s_ActiveKeyMappingDataList;
    QList<MAP_KEYDATA> *const prevList = QKeyMapper::KeyMappingDataList;
    const HWND prevHwnd = QKeyMapper::s_CurrentMappingHWND;
    const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();

    QThread *const mainThread = QThread::currentThread();
    QThread workerThread;
    workerThread.start();
    worker->moveToThread(&workerThread);

    QKeyMapper_Worker::GamepadRuntimeConfig cfg = prevCfg;
    cfg.mouseXSpeed = 3;
    cfg.mouseYSpeed = 3;
    worker->updateGamepadRuntimeConfig(cfg);
    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());

    auto resetWorkerRuntime = [&](QList<MAP_KEYDATA> *table) -> quint64 {
        quint64 newEpoch = 0;
        QMetaObject::invokeMethod(worker, [&]() {
            {
                QMutexLocker locker(&QKeyMapper_Worker::s_BurstKeyTimerMutex);
                qDeleteAll(QKeyMapper_Worker::s_BurstKeyPressTimerMap);
                QKeyMapper_Worker::s_BurstKeyPressTimerMap.clear();
                qDeleteAll(QKeyMapper_Worker::s_BurstKeyTimerMap);
                QKeyMapper_Worker::s_BurstKeyTimerMap.clear();
            }
            SendInputTask::clearSendInputTaskControllerMap();
            {
                QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
                QKeyMapper_Worker::pressedMappingKeysMap.clear();
            }
            QKeyMapper_Worker::clearPressedVirtualKeysList();
            QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
            QKeyMapper::KeyMappingDataList = table;
            newEpoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
            QKeyMapper_Worker::s_Key2Mouse_EnableState = worker->checkKey2MouseEnableState(QKeyMapper_Worker::s_Key2Mouse_SendMethod);
            QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
            QKeyMapper_Worker::s_JoyAxisStateMap.clear();
        }, Qt::BlockingQueuedConnection);
        return newEpoch;
    };

    auto drainWorkerAndPools = [&]() {
        QMetaObject::invokeMethod(worker, [&]() {
            QList<QThreadPool *> pools;
            {
                QMutexLocker lock(&SendInputTask::s_SendInputTaskControllerMapMutex);
                for (const auto &ctrl : std::as_const(SendInputTask::s_SendInputTaskControllerMap)) {
                    if (ctrl.task_threadpool != Q_NULLPTR) {
                        pools.append(ctrl.task_threadpool);
                    }
                }
            }
            for (QThreadPool *pool : pools) {
                pool->waitForDone(3000);
            }
        }, Qt::BlockingQueuedConnection);
        // Second round-trip drains any queued signals emitted by just-finished tasks.
        QMetaObject::invokeMethod(worker, []() {}, Qt::BlockingQueuedConnection);
    };

    auto tickMoves = [&]() -> QList<QPoint> {
        QList<QPoint> moves;
        QMetaObject::invokeMethod(worker, [&]() {
            QkmNativeOutputProbe::reset();
            worker->onKey2MouseCycleTimeout();
            moves = QkmNativeOutputProbe::sendInputRelativeMouseMoves();
        }, Qt::BlockingQueuedConnection);
        return moves;
    };

    // MSO-02: First-hop hookBurstAndLockProc queued startBurstKeyTimer_Signal across in-place active-list reuse.
    {
        QKeyMapper::s_ActiveKeyMappingDataList = QList<MAP_KEYDATA>{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_UP_STR)}, 0, 0, SENDMAPPINGKEY_METHOD_SENDINPUT, true),
        };
        const quint64 epochA = resetWorkerRuntime(&QKeyMapper::s_ActiveKeyMappingDataList);
        QkmNativeOutputProbe::reset();

        QSemaphore workerEntered;
        QSemaphore releaseWorker;
        QMetaObject::invokeMethod(worker, [&]() {
            workerEntered.release();
            releaseWorker.acquire();
        }, Qt::QueuedConnection);
        workerEntered.acquire();

        // First hop from hookBurstAndLockProc queues startBurstKeyTimer_Signal bound to epochA on index 0.
        const int proc = QKeyMapper_Worker::hookBurstAndLockProc(QStringLiteral("W"), KEY_DOWN);
        CHECK(proc == KEY_PROC_BURST);

        // Before Worker consumes the queued burst start, tab switch reuses s_ActiveKeyMappingDataList in place for row 0 = E->Key2Mouse-Right.
        QKeyMapper::s_ActiveKeyMappingDataList = QList<MAP_KEYDATA>{
            makeRow(QStringLiteral("E"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 0, 0, SENDMAPPINGKEY_METHOD_SENDINPUT, true),
        };
        const quint64 epochB = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        CHECK(epochB > epochA);
        releaseWorker.release();

        drainWorkerAndPools();
        CHECK(QkmNativeOutputProbe::counts().value(QStringLiteral("SendInput")).toInt() == 0);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Up.loadAcquire());
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves().isEmpty());
        QMetaObject::invokeMethod(worker, [&]() {
            QMutexLocker locker(&QKeyMapper_Worker::s_BurstKeyTimerMutex);
            CHECK(QKeyMapper_Worker::s_BurstKeyTimerMap.isEmpty());
            CHECK(QKeyMapper_Worker::s_BurstKeyPressTimerMap.isEmpty());
        }, Qt::BlockingQueuedConnection);

        // Stale epochA stopBurstKeyTimer_Signal must not tear down an active epochC burst timer on the same key.
        QKeyMapper::s_ActiveKeyMappingDataList = QList<MAP_KEYDATA>{
            makeRow(QStringLiteral("W"), {QStringLiteral("B")}, 0, 0, SENDMAPPINGKEY_METHOD_SENDINPUT, true),
        };
        const quint64 epochC = resetWorkerRuntime(&QKeyMapper::s_ActiveKeyMappingDataList);
        CHECK(epochC > epochB);
        QMetaObject::invokeMethod(worker, [&]() {
            QKeyMapper_Worker::startBurstKeyTimer(QStringLiteral("W"), 0, &QKeyMapper::s_ActiveKeyMappingDataList, epochC);
        }, Qt::BlockingQueuedConnection);
        drainWorkerAndPools();
        emit worker->stopBurstKeyTimer_Signal(QStringLiteral("W"), 0, &QKeyMapper::s_ActiveKeyMappingDataList, epochA);
        drainWorkerAndPools();
        QMetaObject::invokeMethod(worker, [&]() {
            QMutexLocker locker(&QKeyMapper_Worker::s_BurstKeyTimerMutex);
            CHECK(QKeyMapper_Worker::s_BurstKeyTimerMap.contains(QStringLiteral("W")));
        }, Qt::BlockingQueuedConnection);
        QMetaObject::invokeMethod(worker, [&]() {
            QKeyMapper_Worker::stopBurstKeyTimer(QStringLiteral("W"), 0, &QKeyMapper::s_ActiveKeyMappingDataList, epochC);
        }, Qt::BlockingQueuedConnection);
        drainWorkerAndPools();
    }

    // MSO-03: SendMessage Key2Mouse row must never activate desktop relative cursor moves (with or without HWND),
    // while ordinary SendInput Key2Mouse rows continue to move the cursor normally.
    {
        QWidget dummyTargetWindow;
        const HWND dummyHwnd = reinterpret_cast<HWND>(dummyTargetWindow.winId());
        CHECK(dummyHwnd != NULL);

        QList<MAP_KEYDATA> sendMsgOnlyRows{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 8, 0, SENDMAPPINGKEY_METHOD_SENDMESSAGE, false),
        };
        const quint64 epNull = resetWorkerRuntime(&sendMsgOnlyRows);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_EnableState);

        auto dispatchRow = [&](int row, const QStringList &keys, int dir, const QString &ori, QList<MAP_KEYDATA> *table, quint64 ep) {
            QStringList keysCopy = keys;
            QString oriCopy = ori;
            worker->emit_sendInputKeysSignal_Wrapper(row, keysCopy, dir, oriCopy, SENDMODE_NORMAL,
                SENDVIRTUALKEY_STATE_NORMAL, table, {}, ep);
            drainWorkerAndPools();
        };

        // 3a. SendMessage with NULL target HWND.
        QKeyMapper::s_CurrentMappingHWND = NULL;
        QkmNativeOutputProbe::reset();
        dispatchRow(0, sendMsgOnlyRows[0].Mapping_Keys, KEY_DOWN, QStringLiteral("W"), &sendMsgOnlyRows, epNull);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves().isEmpty());
        dispatchRow(0, sendMsgOnlyRows[0].Mapping_Keys, KEY_UP, QStringLiteral("W"), &sendMsgOnlyRows, epNull);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves().isEmpty());

        // 3b. SendMessage with a live target HWND.
        QKeyMapper::s_CurrentMappingHWND = dummyHwnd;
        QkmNativeOutputProbe::reset();
        dispatchRow(0, sendMsgOnlyRows[0].Mapping_Keys, KEY_DOWN, QStringLiteral("W"), &sendMsgOnlyRows, epNull);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves().isEmpty());
        dispatchRow(0, sendMsgOnlyRows[0].Mapping_Keys, KEY_UP, QStringLiteral("W"), &sendMsgOnlyRows, epNull);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves().isEmpty());

        // 3c. Mixed table: SendMessage W still produces zero desktop moves while ordinary SendInput D moves normally.
        QList<MAP_KEYDATA> mixedRows{
            makeRow(QStringLiteral("W"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 9, 0, SENDMAPPINGKEY_METHOD_SENDMESSAGE, false),
            makeRow(QStringLiteral("D"), {QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}, 7, 0, SENDMAPPINGKEY_METHOD_SENDINPUT, false),
        };
        const quint64 epMixed = resetWorkerRuntime(&mixedRows);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_EnableState);

        dispatchRow(0, mixedRows[0].Mapping_Keys, KEY_DOWN, QStringLiteral("W"), &mixedRows, epMixed);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves().isEmpty());

        dispatchRow(1, mixedRows[1].Mapping_Keys, KEY_DOWN, QStringLiteral("D"), &mixedRows, epMixed);
        CHECK(QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves() == QList<QPoint>{QPoint(7, 0)});

        dispatchRow(1, mixedRows[1].Mapping_Keys, KEY_UP, QStringLiteral("D"), &mixedRows, epMixed);
        dispatchRow(0, mixedRows[0].Mapping_Keys, KEY_UP, QStringLiteral("W"), &mixedRows, epMixed);
        CHECK(!QKeyMapper_Worker::s_Key2Mouse_Right.loadAcquire());
        CHECK(tickMoves().isEmpty());
    }

    // Restore worker & global state cleanly.
    QMetaObject::invokeMethod(worker, [&]() {
        {
            QMutexLocker locker(&QKeyMapper_Worker::s_BurstKeyTimerMutex);
            qDeleteAll(QKeyMapper_Worker::s_BurstKeyPressTimerMap);
            QKeyMapper_Worker::s_BurstKeyPressTimerMap.clear();
            qDeleteAll(QKeyMapper_Worker::s_BurstKeyTimerMap);
            QKeyMapper_Worker::s_BurstKeyTimerMap.clear();
        }
        SendInputTask::clearSendInputTaskControllerMap();
        {
            QMutexLocker lock(&QKeyMapper_Worker::s_PressedMappingKeysMapMutex);
            QKeyMapper_Worker::pressedMappingKeysMap.clear();
        }
        QKeyMapper_Worker::clearPressedVirtualKeysList();
        QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::s_Key2Mouse_EnableState = false;
        QKeyMapper_Worker::s_Joy2Mouse_EnableStateMap.clear();
        QKeyMapper_Worker::s_JoyAxisStateMap.clear();
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
        QKeyMapper::s_CurrentMappingHWND = prevHwnd;
        QKeyMapper::s_ActiveKeyMappingDataList = prevActiveList;
        QKeyMapper::KeyMappingDataList = prevList;
        worker->moveToThread(mainThread);
    }, Qt::BlockingQueuedConnection);

    workerThread.quit();
    workerThread.wait();

    worker->updateGamepadRuntimeConfig(prevCfg);
    QKeyMapper::setSameTitleWindowSyncSnapshot(false, QList<HWND>());
    QkmNativeOutputProbe::reset();
}

#ifdef VIGEM_CLIENT_SUPPORT
void testMouse2vJoySingleRowRoutingAndCompute()
{
    std::printf("Running testMouse2vJoySingleRowRoutingAndCompute...\n");
    using namespace QKeyMapperConstants;

    const auto makeM2vRow = [](const QString &ori, const QString &map, int xSens = MOUSE2VJOY_SENSITIVITY_INHERIT,
                               int ySens = MOUSE2VJOY_SENSITIVITY_INHERIT, bool disabled = false) {
        MAP_KEYDATA row;
        row.Original_Key = ori;
        row.Mapping_Keys = QStringList{map};
        row.Pure_MappingKeys = splitMappingKeyString(map, SPLIT_WITH_PLUSANDNEXT, true);
        row.MappingKeys_KeyUp = row.Mapping_Keys;
        row.Pure_MappingKeys_KeyUp = row.Pure_MappingKeys;
        row.Mouse2vJoy_XSensitivity = xSens;
        row.Mouse2vJoy_YSensitivity = ySens;
        row.Disabled = disabled;
        return row;
    };

    // 1. Key parsing & strict mutual exclusion with Key2Mouse/Joy2Mouse eligibility.
    bool isLeft = false;
    int mouseIdx = -99;
    CHECK(QKeyMapper_Worker::parseMouse2vJoyOriginalKey(QStringLiteral("vJoy-Mouse2LS"), &isLeft, &mouseIdx)
        && isLeft && mouseIdx == INITIAL_MOUSE_INDEX);
    CHECK(QKeyMapper_Worker::parseMouse2vJoyOriginalKey(QStringLiteral("vJoy-Mouse2RS@3"), &isLeft, &mouseIdx)
        && !isLeft && mouseIdx == 3);
    CHECK(!QKeyMapper_Worker::parseMouse2vJoyOriginalKey(QStringLiteral("vJoy-Mouse2RS@10")));
    CHECK(!QKeyMapper_Worker::parseMouse2vJoyOriginalKey(QStringLiteral("Joy-LS2Mouse")));

    MAP_KEYDATA lsRow = makeM2vRow(QStringLiteral("vJoy-Mouse2LS"), QStringLiteral("vJoy-Mouse2LS@0"), 150, -1);
    MAP_KEYDATA rsRow = makeM2vRow(QStringLiteral("vJoy-Mouse2RS"), QStringLiteral("vJoy-Mouse2RS@2"), 500, 400);
    MAP_KEYDATA k2mRow = makeM2vRow(QStringLiteral("W"), QString::fromLatin1(KEY2MOUSE_UP_STR));
    CHECK(QKeyMapper_Worker::rowSupportsMouse2vJoySensitivityOverride(lsRow));
    CHECK(!QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(lsRow));
    CHECK(!QKeyMapper_Worker::rowSupportsMouse2vJoySensitivityOverride(k2mRow));
    CHECK(QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(k2mRow));

    // 2. Shared pure table builder & routing: independent per-stick 4-bit target masks (D2) + split L/R sensitivities.
    {
        auto makeViGEmReportList = [](int count) {
            QList<ViGEm_ReportData> list;
            list.reserve(count);
            for (int i = 0; i < count; ++i) {
                list.append(ViGEm_ReportData{});
            }
            return list;
        };

        MAP_KEYDATA disabledFirst = makeM2vRow(QStringLiteral("vJoy-Mouse2LS"), QStringLiteral("vJoy-Mouse2LS@1"), 999, 999, true);
        MAP_KEYDATA dupLsSecond = makeM2vRow(QStringLiteral("vJoy-Mouse2LS"), QStringLiteral("vJoy-Mouse2LS@3"), 888, 888, false);
        MAP_KEYDATA mouse0Ls = makeM2vRow(QStringLiteral("vJoy-Mouse2LS@0"), QStringLiteral("vJoy-Mouse2LS@1"), 250, 200);
        const QList<MAP_KEYDATA> rows{disabledFirst, lsRow, rsRow, dupLsSecond, mouse0Ls};
        const QHash<int, QKeyMapper_Worker::Mouse2vJoyData> stateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(rows);
        CHECK(stateMap.contains(INITIAL_MOUSE_INDEX) && stateMap.contains(0));

        // Wildcard entry: LS target @0 + RS target @2 -> independent per-stick masks (left=0x01, right=0x04),
        // while L/R sensitivities remain independent and first active row wins (disabled row skipped, dup ignored).
        int resolvedIdx = 99;
        QKeyMapper_Worker::Mouse2vJoyData resolved{};
        CHECK(QKeyMapper_Worker::resolveMouse2vJoyTargetForMove(stateMap, 0, resolvedIdx, resolved));
        CHECK(resolvedIdx == INITIAL_MOUSE_INDEX);
        CHECK(resolved.gamepad_index == 0);
        CHECK(resolved.left_target_mask == 0x01u && resolved.right_target_mask == 0x04u);
        CHECK(resolved.allTargetMask() == 0x05u);
        CHECK(resolved.states == QKeyMapper_Worker::MOUSE2VJOY_BOTH);
        CHECK(resolved.statesForTarget(0) == QKeyMapper_Worker::MOUSE2VJOY_LEFT);
        CHECK(resolved.statesForTarget(1) == QKeyMapper_Worker::MOUSE2VJOY_NONE);
        CHECK(resolved.statesForTarget(2) == QKeyMapper_Worker::MOUSE2VJOY_RIGHT);
        CHECK(resolved.leftSensitivity.xSensitivity == 150 && resolved.leftSensitivity.ySensitivity == -1);
        CHECK(resolved.rightSensitivity.xSensitivity == 500 && resolved.rightSensitivity.ySensitivity == 400);

        // Actual report update in Direct Mode: target 0 receives LS=(150, profile 300), target 2 receives RS=(500, 400).
        QList<ViGEm_ReportData> reports = makeViGEmReportList(3);
        Mouse2vJoyMoveConfigSnapshot cfg;
        cfg.profileXSensitivity = 300;
        cfg.profileYSensitivity = 300;
        cfg.directMode = true;
        CHECK(QKeyMapper_Worker::computeMouse2vJoyReportUpdate(10, 5, resolved, cfg, {}, reports[0], resolved.statesForTarget(0)));
        CHECK(QKeyMapper_Worker::computeMouse2vJoyReportUpdate(10, 5, resolved, cfg, {}, reports[2], resolved.statesForTarget(2)));
        CHECK(reports[0].xusb_report.sThumbLX == 1500 && reports[0].xusb_report.sThumbLY == -1500);
        CHECK(reports[0].xusb_report.sThumbRX == 0 && reports[0].xusb_report.sThumbRY == 0);
        CHECK(reports[1].xusb_report.sThumbLX == 0 && reports[1].xusb_report.sThumbRX == 0);
        CHECK(reports[2].xusb_report.sThumbLX == 0 && reports[2].xusb_report.sThumbLY == 0);
        CHECK(reports[2].xusb_report.sThumbRX == 5000 && reports[2].xusb_report.sThumbRY == -2000);

        // Specific mouse-only routing (@0 and @1 without wildcard).
        MAP_KEYDATA m1Rs = makeM2vRow(QStringLiteral("vJoy-Mouse2RS@1"), QStringLiteral("vJoy-Mouse2RS@0"), 700, 600);
        const auto specificMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList({mouse0Ls, m1Rs});
        CHECK(QKeyMapper_Worker::resolveMouse2vJoyTargetForMove(specificMap, 0, resolvedIdx, resolved)
            && resolvedIdx == 0 && resolved.gamepad_index == 1 && resolved.left_target_mask == 0x02u && resolved.leftSensitivity.xSensitivity == 250);
        CHECK(QKeyMapper_Worker::resolveMouse2vJoyTargetForMove(specificMap, 1, resolvedIdx, resolved)
            && resolvedIdx == 1 && resolved.gamepad_index == 0 && resolved.right_target_mask == 0x01u && resolved.rightSensitivity.xSensitivity == 700);
        CHECK(!QKeyMapper_Worker::resolveMouse2vJoyTargetForMove(specificMap, 2, resolvedIdx, resolved));
    }

    // 3. Independent L/R compute in Non-Direct & Direct Modes, non-zero initial offset, 0-axis behavior, radius clamp, and 50000 overflow guard.
    {
        QKeyMapper_Worker::Mouse2vJoyData dualEntry;
        dualEntry.states = QKeyMapper_Worker::MOUSE2VJOY_BOTH;
        dualEntry.leftSensitivity = {100, 200};
        dualEntry.rightSensitivity = {4000, 8000};

        // Non-Direct Mode: Left and Right compute independently (no longer sharing leftX/leftY).
        ViGEm_ReportData nonDirectReport;
        Mouse2vJoyMoveConfigSnapshot nonDirectCfg;
        nonDirectCfg.profileXSensitivity = 300;
        nonDirectCfg.profileYSensitivity = 300;
        nonDirectCfg.directMode = false;
        CHECK(QKeyMapper_Worker::computeMouse2vJoyReportUpdate(20, 10, dualEntry, nonDirectCfg, {}, nonDirectReport));
        CHECK(nonDirectReport.xusb_report.sThumbLX > 0 && nonDirectReport.xusb_report.sThumbRX > nonDirectReport.xusb_report.sThumbLX);
        CHECK(nonDirectReport.xusb_report.sThumbLY < 0 && nonDirectReport.xusb_report.sThumbRY < nonDirectReport.xusb_report.sThumbLY);

        // Non-zero initial offset + single-axis 0:
        // (a) Non-Direct Mode sets the 0-sensitivity axis to 0 while other axis moves.
        ViGEm_ReportData nonDirectZeroAxis;
        nonDirectZeroAxis.xusb_report.sThumbLX = 10000;
        nonDirectZeroAxis.xusb_report.sThumbLY = 12000;
        QKeyMapper_Worker::Mouse2vJoyData zeroYEntry;
        zeroYEntry.states = QKeyMapper_Worker::MOUSE2VJOY_LEFT;
        zeroYEntry.leftSensitivity = {4000, 0};
        CHECK(QKeyMapper_Worker::computeMouse2vJoyReportUpdate(20, 20, zeroYEntry, nonDirectCfg, {}, nonDirectZeroAxis));
        CHECK(nonDirectZeroAxis.xusb_report.sThumbLX > 0 && nonDirectZeroAxis.xusb_report.sThumbLY == 0);

        // (b) Direct Mode with non-zero initial offset + Y=0 + radius clamp: Y does not accumulate delta_y,
        // but radius clamping still scales (X, Y) together if vector exceeds radius limit!
        ViGEm_ReportData directZeroAxis;
        directZeroAxis.xusb_report.sThumbLX = 20000;
        directZeroAxis.xusb_report.sThumbLY = 20000;
        Mouse2vJoyMoveConfigSnapshot directCfg;
        directCfg.directMode = true;
        CHECK(QKeyMapper_Worker::computeMouse2vJoyReportUpdate(10, 50, zeroYEntry, directCfg, {}, directZeroAxis));
        // Unclamped would be X=min(32767, 20000+40000)=32767, Y=20000 (unchanged by delta_y);
        // circular radius clamp scales (32767, 20000) radially -> Y remains positive and < 20000, X > Y!
        CHECK(directZeroAxis.xusb_report.sThumbLX > directZeroAxis.xusb_report.sThumbLY);
        CHECK(directZeroAxis.xusb_report.sThumbLY > 0 && directZeroAxis.xusb_report.sThumbLY < 20000);

        // (c) Left stick (0,0) + Right stick (300,300) with non-zero initial Left & Keyboard input source:
        // Left thumb and ls_input_source MUST remain untouched while Right updates normally.
        ViGEm_ReportData partialZeroReport;
        partialZeroReport.xusb_report.sThumbLX = 8000;
        partialZeroReport.xusb_report.sThumbLY = -6000;
        QKEYMAPPER_ATOMIC_STORE_RELAXED(partialZeroReport.ls_input_source, static_cast<int>(VJoyStickInputSource::Keyboard));
        QKeyMapper_Worker::Mouse2vJoyData leftZeroRightActive;
        leftZeroRightActive.states = QKeyMapper_Worker::MOUSE2VJOY_BOTH;
        leftZeroRightActive.leftSensitivity = {0, 0};
        leftZeroRightActive.rightSensitivity = {300, 300};
        CHECK(QKeyMapper_Worker::computeMouse2vJoyReportUpdate(10, -5, leftZeroRightActive, directCfg, {}, partialZeroReport));
        CHECK(partialZeroReport.xusb_report.sThumbLX == 8000 && partialZeroReport.xusb_report.sThumbLY == -6000);
        CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(partialZeroReport.ls_input_source) == static_cast<int>(VJoyStickInputSource::Keyboard));
        CHECK(partialZeroReport.xusb_report.sThumbRX == 3000 && partialZeroReport.xusb_report.sThumbRY == 1500);
        CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(partialZeroReport.rs_input_source) == static_cast<int>(VJoyStickInputSource::Mouse));

        // (d) Both sticks (0,0) -> returns false, touches nothing.
        QKeyMapper_Worker::Mouse2vJoyData bothZero;
        bothZero.states = QKeyMapper_Worker::MOUSE2VJOY_BOTH;
        bothZero.leftSensitivity = {0, 0};
        bothZero.rightSensitivity = {0, 0};
        CHECK(!QKeyMapper_Worker::computeMouse2vJoyReportUpdate(10, 10, bothZero, directCfg, {}, partialZeroReport));
        CHECK(partialZeroReport.xusb_report.sThumbRX == 3000 && partialZeroReport.xusb_report.sThumbRY == 1500);

        // (e) Inversion + extreme 50000 sensitivity * huge delta (100000): qint64 prevents 32-bit signed overflow.
        ViGEm_ReportData extremeReport;
        QKeyMapper_Worker::Mouse2vJoyData maxSensEntry;
        maxSensEntry.states = QKeyMapper_Worker::MOUSE2VJOY_RIGHT;
        maxSensEntry.rightSensitivity = {VIRTUAL_JOYSTICK_SENSITIVITY_MAX, VIRTUAL_JOYSTICK_SENSITIVITY_MAX};
        Mouse2vJoyMoveConfigSnapshot invertCfg;
        invertCfg.directMode = true;
        invertCfg.invertX = true;
        invertCfg.invertY = true;
        CHECK(QKeyMapper_Worker::computeMouse2vJoyReportUpdate(100000, -100000, maxSensEntry, invertCfg, {}, extremeReport));
        // invertX flips +100000 -> -100000 => negative X; invertY flips -100000 -> +100000 => -delta_y negative Y.
        CHECK(extremeReport.xusb_report.sThumbRX < -20000 && extremeReport.xusb_report.sThumbRY < -20000);
    }
}

void testMouse2vJoyDynamicSpeedAndAdsCombo()
{
    std::printf("Running testMouse2vJoyDynamicSpeedAndAdsCombo...\n");
    using namespace QKeyMapperConstants;

    // 1. Parser valid & invalid matrix (0..50000).
    {
        Mouse2vJoySpeedSpec spec{};
        CHECK(QKeyMapper_Worker::parseMouse2vJoySpeedSpec(QStringLiteral("Mouse2vJoy-Speed[0]"), &spec)
            && spec.xSensitivity == 0 && spec.ySensitivity == 0 && spec.canonicalKey == QStringLiteral("X=0,Y=0"));
        CHECK(QKeyMapper_Worker::parseMouse2vJoySpeedSpec(QStringLiteral("Mouse2vJoy-Speed[300]"), &spec)
            && spec.xSensitivity == 300 && spec.ySensitivity == 300 && spec.canonicalKey == QStringLiteral("X=300,Y=300"));
        CHECK(QKeyMapper_Worker::parseMouse2vJoySpeedSpec(QStringLiteral("Mouse2vJoy-Speed[50000]"), &spec)
            && spec.xSensitivity == 50000 && spec.ySensitivity == 50000);
        CHECK(QKeyMapper_Worker::parseMouse2vJoySpeedSpec(QStringLiteral("Mouse2vJoy-Speed[400,200]"), &spec)
            && spec.xSensitivity == 400 && spec.ySensitivity == 200 && spec.canonicalKey == QStringLiteral("X=400,Y=200"));
        CHECK(QKeyMapper_Worker::parseMouse2vJoySpeedSpec(QStringLiteral("Mouse2vJoy-Speed[y=0, x=150]"), &spec)
            && spec.xSensitivity == 150 && spec.ySensitivity == 0 && spec.canonicalKey == QStringLiteral("X=150,Y=0"));
        CHECK(QKeyMapper_Worker::parseMouse2vJoySpeedSpec(QStringLiteral("Mouse2vJoy-Speed[X=200]"), &spec)
            && spec.xSensitivity == 200 && spec.ySensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT && spec.canonicalKey == QStringLiteral("X=200"));
        CHECK(QKeyMapper_Worker::parseMouse2vJoySpeedSpec(QStringLiteral("Mouse2vJoy-Speed[Y=0]"), &spec)
            && spec.xSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT && spec.ySensitivity == 0 && spec.canonicalKey == QStringLiteral("Y=0"));

        const QStringList invalidSpecs{
            QStringLiteral("Mouse2vJoy-Speed"),
            QStringLiteral("Mouse2vJoy-Speed[]"),
            QStringLiteral("Mouse2vJoy-Speed[00]"),
            QStringLiteral("Mouse2vJoy-Speed[05]"),
            QStringLiteral("Mouse2vJoy-Speed[-1]"),
            QStringLiteral("Mouse2vJoy-Speed[50001]"),
            QStringLiteral("Mouse2vJoy-Speed[50%]"),
            QStringLiteral("Mouse2vJoy-Speed[X=100,X=200]"),
            QStringLiteral("Mouse2vJoy-Speed[Z=100]"),
            QStringLiteral("Mouse2vJoy-Speed[100,200,300]"),
            QStringLiteral("Mouse2vJoy-Speed[100,Y=200]"),
            QStringLiteral("Mouse2vJoy-Speed[100,]"),
        };
        for (const QString &bad : invalidSpecs) {
            CHECK(!QKeyMapper_Worker::parseMouse2vJoySpeedSpec(bad, &spec));
        }

        // Shared splitMappingKeyString pure-key preservation (Codex #4): must NOT strip [300] as pushlevel!
        const QStringList pureSplit = splitMappingKeyString(
            QStringLiteral("↓Mouse2vJoy-Speed[300]⏱400+Mouse-R"), SPLIT_WITH_PLUSANDNEXT, true);
        CHECK(pureSplit.contains(QStringLiteral("Mouse2vJoy-Speed[300]")));
        CHECK(pureSplit.contains(QStringLiteral("Mouse-R")));
    }

    // 2. Real sendInputKeys dispatch: FPS ADS combo "vJoy-Key11(LT)+Mouse2vJoy-Speed[120]", 3-layer fallback,
    //    prefixes (↓ / ↑ / ⇧ / ↕ / ⇳ / ⇵ / ！), sequence interruption isolation, and clearCustomKeyFlags reset.
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;
    const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
    const auto prevCfg = worker->gamepadRuntimeConfigSnapshot();
    const auto prevEnableMap = QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap;

    QList<ViGEm_ReportData> offlineReports;
    offlineReports.append(ViGEm_ReportData{});
    QKeyMapper_Worker::setMouse2vJoyOfflineTestReports(&offlineReports);
    auto restoreGuard = qScopeGuard([&]() {
        QKeyMapper_Worker::setMouse2vJoyOfflineTestReports(Q_NULLPTR);
        SendInputTask::clearSendInputTaskControllerMap();
        QKeyMapper_Worker::clearPressedVirtualKeysList();
        QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = prevEnableMap;
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
        QKeyMapper::KeyMappingDataList = prevList;
        worker->updateGamepadRuntimeConfig(prevCfg);
        worker->stopMouse2vJoyResetTimerMap();
    });

    auto cfg = prevCfg;
    cfg.mouse2vJoyXSensitivity = 300;
    cfg.mouse2vJoyYSensitivity = 300;
    cfg.mouse2vJoyDirectMode = true;
    cfg.mouse2vJoyInvertX = false;
    cfg.mouse2vJoyInvertY = false;
    cfg.mouse2vJoyRecenterTimeoutMs = 0;
    worker->updateGamepadRuntimeConfig(cfg);

    const auto makeRow = [](const QString &ori, const QString &map) {
        MAP_KEYDATA r;
        r.Original_Key = ori;
        r.Mapping_Keys = splitMappingKeyString(map, SPLIT_WITH_NEXT);
        r.Pure_MappingKeys = splitMappingKeyString(map, SPLIT_WITH_PLUSANDNEXT, true);
        r.MappingKeys_KeyUp = r.Mapping_Keys;
        r.Pure_MappingKeys_KeyUp = r.Pure_MappingKeys;
        return r;
    };

    MAP_KEYDATA rsHipfire = makeRow(QStringLiteral("vJoy-Mouse2RS"), QStringLiteral("vJoy-Mouse2RS@0"));
    rsHipfire.Mouse2vJoy_XSensitivity = 500;
    rsHipfire.Mouse2vJoy_YSensitivity = 400;

    QList<MAP_KEYDATA> rows{
        rsHipfire,                                                                   // row 0: RS hipfire (500, 400)
        makeRow(QStringLiteral("Mouse-R"), QStringLiteral("vJoy-Key11(LT)+Mouse2vJoy-Speed[120]")),  // row 1: FPS ADS combo
        makeRow(QStringLiteral("F1"), QStringLiteral("Mouse2vJoy-Speed[100]")),      // row 2: Lock/hold 100
        makeRow(QStringLiteral("F2"), QStringLiteral("Mouse2vJoy-Speed[Y=0]")),      // row 3: single-axis Y=0
        makeRow(QStringLiteral("F3"), QStringLiteral("↓Mouse2vJoy-Speed[200]")),     // row 4: persistent DOWN
        makeRow(QStringLiteral("F4"), QStringLiteral("↑Mouse2vJoy-Speed[200]")),     // row 5: cross-row UP (persistent only)
        makeRow(QStringLiteral("F5"), QStringLiteral("↑Mouse2vJoy-Speed[100]")),     // row 6: cross-row UP vs physical hold
        makeRow(QStringLiteral("F6"), QStringLiteral("↕Mouse2vJoy-Speed[250]")),     // row 7: toggle
        makeRow(QStringLiteral("F7"), QStringLiteral("！Mouse2vJoy-Speed[999]")),    // row 8: full-width exclusion prefix
        makeRow(QStringLiteral("F8"), QStringLiteral("Mouse2vJoy-Speed[300]")),      // row 9: locked 300
        makeRow(QStringLiteral("Q"), QStringLiteral("↓Mouse2vJoy-Speed[300]⏱400+Mouse-R")), // row 10: interruptible seq
    };
    QKeyMapper::KeyMappingDataList = &rows;
    QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(rows);
    const quint64 ep = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
    QKeyMapper_Worker::publishMouse2vJoySessionState(true, false);
    QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);

    const auto probeRightStick = [&](int dx, int dy) -> QPoint {
        offlineReports[0] = ViGEm_ReportData{};
        worker->onMouseMove(dx, dy, INITIAL_MOUSE_INDEX, ep);
        return QPoint(offlineReports[0].xusb_report.sThumbRX, offlineReports[0].xusb_report.sThumbRY);
    };

    const SendInputTaskController baseCtrl = SendInputTask::s_GlobalSendInputTaskController;

    // 2a. FPS ADS combo ("vJoy-Key11(LT)+Mouse2vJoy-Speed[120]"): hipfire (500,400) -> ADS (120,120) -> release restores (500,400).
    CHECK(probeRightStick(10, 10) == QPoint(5000, -4000));
    worker->sendInputKeys(1, rows[1].Mapping_Keys, KEY_DOWN, QStringLiteral("Mouse-R"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(1200, -1200));
    worker->sendInputKeys(1, rows[1].Mapping_Keys, KEY_UP, QStringLiteral("Mouse-R"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(5000, -4000));

    // 2b. Per-axis LIFO stack: hold [100] then hold [Y=0] -> (100, 0); release [Y=0] -> (100, 100).
    worker->sendInputKeys(2, rows[2].Mapping_Keys, KEY_DOWN, QStringLiteral("F1"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(1000, -1000));
    worker->sendInputKeys(3, rows[3].Mapping_Keys, KEY_DOWN, QStringLiteral("F2"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(1000, 0));
    worker->sendInputKeys(3, rows[3].Mapping_Keys, KEY_UP, QStringLiteral("F2"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(1000, -1000));

    // 2c. Cross-row ↑ must NOT cancel row 2's non-persistent physical/Lock hold [100],
    //     but MUST cancel row 4's explicit persistent ↓[200].
    worker->sendInputKeys(6, rows[6].Mapping_Keys, KEY_DOWN, QStringLiteral("F5"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(1000, -1000)); // row 2 untouched!
    worker->sendInputKeys(4, rows[4].Mapping_Keys, KEY_DOWN, QStringLiteral("F3"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(2000, -2000));
    worker->sendInputKeys(5, rows[5].Mapping_Keys, KEY_DOWN, QStringLiteral("F4"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(1000, -1000)); // persistent ↓[200] released, falls back to row 2 [100]
    worker->sendInputKeys(2, rows[2].Mapping_Keys, KEY_UP, QStringLiteral("F1"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(5000, -4000));

    // 2d. Toggle ↕[250] and full-width exclusion prefix ！[999] (must NOT activate).
    worker->sendInputKeys(7, rows[7].Mapping_Keys, KEY_DOWN, QStringLiteral("F6"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    worker->sendInputKeys(7, rows[7].Mapping_Keys, KEY_UP, QStringLiteral("F6"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(2500, -2500));
    worker->sendInputKeys(8, rows[8].Mapping_Keys, KEY_DOWN, QStringLiteral("F7"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(2500, -2500)); // ！exclusion ignored
    worker->sendInputKeys(7, rows[7].Mapping_Keys, KEY_DOWN, QStringLiteral("F6"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    worker->sendInputKeys(7, rows[7].Mapping_Keys, KEY_UP, QStringLiteral("F6"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(5000, -4000));

    // 2e. Sequence interruption isolation: Row 9 locks [300]; Row 10 sequence runs ↓Mouse2vJoy-Speed[300] and is interrupted
    //     -> ONLY Row 10's entry is cleared; Row 9's locked [300] MUST remain active!
    worker->sendInputKeys(9, rows[9].Mapping_Keys, KEY_DOWN, QStringLiteral("F8"), SENDMODE_NORMAL, baseCtrl, &rows, 0, ep);
    CHECK(probeRightStick(10, 10) == QPoint(3000, -3000));
    {
        auto seq = QSharedPointer<KeySequenceContext>::create();
        seq->source = &rows;
        seq->row = 10;
        seq->key2MouseSessionEpoch = ep;
        SendInputTaskController seqCtrl = baseCtrl;
        seqCtrl.activeSequence = seq;
        worker->sendInputKeys(10, QStringList{QStringLiteral("↓Mouse2vJoy-Speed[300]")}, KEY_DOWN,
            QStringLiteral("Q:KeySequence1"), SENDMODE_KEYSEQ_NORMAL, seqCtrl, &rows, 0, ep);
        CHECK(seq->heldKeys.contains(QStringLiteral("Mouse2vJoy-Speed[300]")));
        worker->cleanupInterruptedKeySequenceState(QStringLiteral("Q"), 10, &rows, 0, seq);
        CHECK(seq->heldKeys.isEmpty());
        CHECK(probeRightStick(10, 10) == QPoint(3000, -3000)); // Row 9's locked [300] preserved!
    }

    // 2f. clearMouse2vJoyActiveState (called by clearCustomKeyFlags) clears active dynamic overrides.
    QKeyMapper_Worker::clearMouse2vJoyActiveState();
    CHECK(probeRightStick(10, 10) == QPoint(5000, -4000));
}

void testMouse2vJoyHookSessionIsolationAndDriverlessFixture()
{
    std::printf("Running testMouse2vJoyHookSessionIsolationAndDriverlessFixture...\n");
    using namespace QKeyMapperConstants;

    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;
    const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
    const auto prevCfg = worker->gamepadRuntimeConfigSnapshot();
    const auto prevEnableMap = QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap;

    QList<ViGEm_ReportData> offlineReports;
    offlineReports.append(ViGEm_ReportData{});
    QKeyMapper_Worker::setMouse2vJoyOfflineTestReports(&offlineReports);
    auto restoreGuard = qScopeGuard([&]() {
        QKeyMapper_Worker::setMouse2vJoyOfflineTestReports(Q_NULLPTR);
        worker->stopMouse2vJoyResetTimerMap();
        QKeyMapper_Worker::clearPressedVirtualKeysList();
        QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = prevEnableMap;
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
        QKeyMapper::KeyMappingDataList = prevList;
        worker->updateGamepadRuntimeConfig(prevCfg);
        if (!QKeyMapper_Worker::pressedvJoyLStickKeysList.isEmpty()) {
            QKeyMapper_Worker::pressedvJoyLStickKeysList[0].clear();
        }
        if (!QKeyMapper_Worker::pressedvJoyRStickKeysList.isEmpty()) {
            QKeyMapper_Worker::pressedvJoyRStickKeysList[0].clear();
        }
    });

    while (QKeyMapper_Worker::pressedvJoyLStickKeysList.size() < 1) {
        QKeyMapper_Worker::pressedvJoyLStickKeysList.append(OrderedMap<QString, BYTE>());
    }
    while (QKeyMapper_Worker::pressedvJoyRStickKeysList.size() < 1) {
        QKeyMapper_Worker::pressedvJoyRStickKeysList.append(OrderedMap<QString, BYTE>());
    }
    while (QKeyMapper_Worker::s_vJoyExcludedLStickDirectionsList.size() < 1) {
        QKeyMapper_Worker::s_vJoyExcludedLStickDirectionsList.append(QStringList());
    }
    while (QKeyMapper_Worker::s_vJoyExcludedRStickDirectionsList.size() < 1) {
        QKeyMapper_Worker::s_vJoyExcludedRStickDirectionsList.append(QStringList());
    }
    QKeyMapper_Worker::pressedvJoyLStickKeysList[0].clear();
    QKeyMapper_Worker::pressedvJoyRStickKeysList[0].clear();

    // 1. Codex Condition 1: LockCursor initial baseline vs unlocked baseline first valid delta.
    {
        auto cfg = prevCfg;
        cfg.mouse2vJoyLockCursor = true;
        worker->updateGamepadRuntimeConfig(cfg);
        CHECK(QKeyMapper_Worker::mouse2vJoyLockCursorEnabled());

        const quint64 lockEpoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::publishMouse2vJoySessionState(true, true, QPoint(1919, 1079));

        bool swallow = false, shouldEmit = false;
        QPoint delta;
        quint64 emitEpoch = 0;
        CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(1934, 1069), INITIAL_MOUSE_INDEX, false, lockEpoch, swallow, shouldEmit, delta, emitEpoch));
        CHECK(swallow && shouldEmit && delta == QPoint(15, -10) && emitEpoch == lockEpoch);
        // Because LockCursor swallows, baseline stays at (1919, 1079) for next move!
        CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(1929, 1074), INITIAL_MOUSE_INDEX, false, lockEpoch, swallow, shouldEmit, delta, emitEpoch));
        CHECK(swallow && shouldEmit && delta == QPoint(10, -5) && emitEpoch == lockEpoch);

        // Unlocked cursor: first move initializes baseline with delta=(0,0), second move produces delta=(15,-10).
        cfg.mouse2vJoyLockCursor = false;
        worker->updateGamepadRuntimeConfig(cfg);
        CHECK(!QKeyMapper_Worker::mouse2vJoyLockCursorEnabled());

        const quint64 unlockEpoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::publishMouse2vJoySessionState(true, false);
        CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(100, 100), INITIAL_MOUSE_INDEX, false, unlockEpoch, swallow, shouldEmit, delta, emitEpoch));
        CHECK(!swallow && shouldEmit && delta == QPoint(0, 0) && emitEpoch == unlockEpoch);
        CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(115, 90), INITIAL_MOUSE_INDEX, false, unlockEpoch, swallow, shouldEmit, delta, emitEpoch));
        CHECK(!swallow && shouldEmit && delta == QPoint(15, -10) && emitEpoch == unlockEpoch);
    }

    // 2. Codex Condition 2 & Hook ownership: "A captures epochA & pauses -> switch to B -> resume A ->
    //    verify A leaves zero baseline / Hold / pressedVirtualKeysList residue and B's first move & first Hold press/release succeed".
    {
        auto cfg = prevCfg;
        cfg.mouse2vJoyLockCursor = false;
        cfg.mouse2vJoyDirectMode = true;
        cfg.mouse2vJoyXSensitivity = 300;
        cfg.mouse2vJoyYSensitivity = 300;
        cfg.mouse2vJoyRecenterTimeoutMs = 500;
        worker->updateGamepadRuntimeConfig(cfg);

        MAP_KEYDATA rowB;
        rowB.Original_Key = QStringLiteral("vJoy-Mouse2RS");
        rowB.Mapping_Keys = QStringList{QStringLiteral("vJoy-Mouse2RS@0")};
        rowB.Mouse2vJoy_XSensitivity = 200;
        rowB.Mouse2vJoy_YSensitivity = 200;
        QList<MAP_KEYDATA> tableB{rowB};
        QKeyMapper::KeyMappingDataList = &tableB;

        const quint64 epochA = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        QKeyMapper_Worker::publishMouse2vJoySessionState(true, false);
        // Simulate Hook A callbacks capturing epochA and pausing here...

        // Worker switches to Table B:
        QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(tableB);
        const quint64 epochB = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
        CHECK(epochB > epochA);
        QKeyMapper_Worker::publishMouse2vJoySessionState(true, false);
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);

        // Resume paused Table A mouse callback with stale coordinate (999, 999): MUST be rejected!
        bool swallow = false, shouldEmit = false;
        QPoint delta;
        quint64 emitEpoch = 0;
        CHECK(!QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(999, 999), INITIAL_MOUSE_INDEX, false, epochA, swallow, shouldEmit, delta, emitEpoch));
        CHECK(!shouldEmit);

        // Resume paused Table A Interception mouse callback: MUST be rejected!
        CHECK(!QKeyMapper_Worker::processInterceptionMouseMoveForMouse2vJoy(
            INITIAL_MOUSE_INDEX, false, epochA, swallow, shouldEmit, emitEpoch));
        CHECK(!shouldEmit);

        // Resume paused Table A keyboard Hold KEY_DOWN callback: MUST be rejected and leave NO pressedVirtualKeysList entry!
        bool emitTimer = false, startTimer = false;
        quint64 holdEmitEpoch = 0;
        CHECK(!QKeyMapper_Worker::handleMouse2vJoyHoldKeyHookEvent(
            KEY_DOWN, epochA, true, emitTimer, startTimer, holdEmitEpoch));
        CHECK(!emitTimer);
        CHECK(!QKeyMapper_Worker::s_Mouse2vJoy_Hold);
        CHECK(!QKeyMapper_Worker::isPressedVirtualKeysContains(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR)));

        // Now Table B executes its first baseline move (100,100) and first valid delta move (115,90) -> exact (15,-10)!
        CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(100, 100), INITIAL_MOUSE_INDEX, false, epochB, swallow, shouldEmit, delta, emitEpoch));
        CHECK(shouldEmit && delta == QPoint(0, 0) && emitEpoch == epochB);
        CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(115, 90), INITIAL_MOUSE_INDEX, false, epochB, swallow, shouldEmit, delta, emitEpoch));
        CHECK(shouldEmit && delta == QPoint(15, -10) && emitEpoch == epochB);

        // Now Table B presses & releases Mouse2vJoy-Hold for the first time -> both MUST succeed cleanly!
        CHECK(QKeyMapper_Worker::handleMouse2vJoyHoldKeyHookEvent(
            KEY_DOWN, epochB, true, emitTimer, startTimer, holdEmitEpoch));
        CHECK(emitTimer && !startTimer && holdEmitEpoch == epochB);
        CHECK(QKeyMapper_Worker::s_Mouse2vJoy_Hold);
        CHECK(QKeyMapper_Worker::isPressedVirtualKeysContains(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR)));

        // While Hold is active in Table B, mouse move is suppressed.
        CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
            QPoint(125, 80), INITIAL_MOUSE_INDEX, false, epochB, swallow, shouldEmit, delta, emitEpoch));
        CHECK(!shouldEmit);

        CHECK(QKeyMapper_Worker::handleMouse2vJoyHoldKeyHookEvent(
            KEY_UP, epochB, true, emitTimer, startTimer, holdEmitEpoch));
        CHECK(emitTimer && startTimer && holdEmitEpoch == epochB);
        CHECK(!QKeyMapper_Worker::s_Mouse2vJoy_Hold);
        CHECK(!QKeyMapper_Worker::isPressedVirtualKeysContains(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR)));

        // 3. Codex Condition 3: Real queued signals (stale A rejected + positive B mutates report & starts/stops timers)
        //    + recenter timeout with non-zero dual-stick & keyboard direction takeover on shared report.
        offlineReports[0] = ViGEm_ReportData{};
        worker->stopMouse2vJoyResetTimerMap();

        // Queue all 4 stale Table A async artifacts against active Table B (epochB):
        emit worker->onMouseMove_Signal(20, -10, INITIAL_MOUSE_INDEX, epochA);
        emit worker->startMouse2vJoyResetTimer_Signal(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR), INITIAL_MOUSE_INDEX, epochA);
        emit worker->stopMouse2vJoyResetTimer_Signal(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR), INITIAL_MOUSE_INDEX, epochA);
        const SendInputTaskController ctrl = SendInputTask::s_GlobalSendInputTaskController;
        worker->sendInputKeys(0, QStringList{QStringLiteral("Mouse2vJoy-Speed[999]")}, KEY_DOWN,
            QStringLiteral("F1"), SENDMODE_NORMAL, ctrl, &tableB, 0, epochA);
        QCoreApplication::processEvents();
        CHECK(offlineReports[0].xusb_report.sThumbRX == 0 && offlineReports[0].xusb_report.sThumbRY == 0);
        CHECK(!worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));
        CHECK(QKeyMapper_Worker::snapshotMouse2vJoyDynamicAxisOverride().xSensitivity == MOUSE2VJOY_SENSITIVITY_INHERIT);

        // Positive control on the SAME fixture: Table B's valid epochB events MUST mutate report AND start/stop timer!
        emit worker->onMouseMove_Signal(15, -10, INITIAL_MOUSE_INDEX, epochB);
        QCoreApplication::processEvents();
        CHECK(offlineReports[0].xusb_report.sThumbRX == 3000 && offlineReports[0].xusb_report.sThumbRY == 2000);
        CHECK(worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));

        // Stale Table A stop signal must NOT stop Table B's running timer.
        emit worker->stopMouse2vJoyResetTimer_Signal(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR), INITIAL_MOUSE_INDEX, epochA);
        QCoreApplication::processEvents();
        CHECK(worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));

        // Valid Table B stop & start timer signals MUST actually stop and restart the timer.
        emit worker->stopMouse2vJoyResetTimer_Signal(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR), INITIAL_MOUSE_INDEX, epochB);
        QCoreApplication::processEvents();
        CHECK(!worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));

        emit worker->startMouse2vJoyResetTimer_Signal(QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR), INITIAL_MOUSE_INDEX, epochB);
        QCoreApplication::processEvents();
        CHECK(worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));

        // Dual-stick recenter & keyboard takeover on shared report:
        // Left (0,0), Right (200,200), non-zero initial Left (9000, -5000).
        MAP_KEYDATA lsZero;
        lsZero.Original_Key = QStringLiteral("vJoy-Mouse2LS");
        lsZero.Mapping_Keys = QStringList{QStringLiteral("vJoy-Mouse2LS@0")};
        lsZero.Mouse2vJoy_XSensitivity = 0;
        lsZero.Mouse2vJoy_YSensitivity = 0;
        QList<MAP_KEYDATA> dualTable{lsZero, rowB};
        QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(dualTable);

        offlineReports[0] = ViGEm_ReportData{};
        offlineReports[0].xusb_report.sThumbLX = 9000;
        offlineReports[0].xusb_report.sThumbLY = -5000;
        worker->onMouseMove(10, 0, INITIAL_MOUSE_INDEX, epochB);
        CHECK(offlineReports[0].xusb_report.sThumbLX == 9000 && offlineReports[0].xusb_report.sThumbRX == 2000);
        CHECK(worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));

        // Case A: Hold suppresses recenter timeout.
        QKeyMapper_Worker::s_Mouse2vJoy_Hold = true;
        worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
        CHECK(offlineReports[0].xusb_report.sThumbRX == 2000 && offlineReports[0].xusb_report.sThumbLX == 9000);
        QKeyMapper_Worker::s_Mouse2vJoy_Hold = false;

        // Case B: Recenter timeout without keyboard takeover zeroes both enabled sticks on that mouse.
        worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
        CHECK(offlineReports[0].xusb_report.sThumbLX == 0 && offlineReports[0].xusb_report.sThumbLY == 0);
        CHECK(offlineReports[0].xusb_report.sThumbRX == 0 && offlineReports[0].xusb_report.sThumbRY == 0);

        // Case C: Recenter timeout WITH keyboard LS-Right held -> ViGEmClient_CheckJoysticksReportData keeps LS-Right (32767) while RS zeroes!
        offlineReports[0].xusb_report.sThumbRX = 4000;
        QKeyMapper_Worker::pressedvJoyLStickKeysList[0].insert(QStringLiteral("LS-Right"), 255);
        worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
        CHECK(offlineReports[0].xusb_report.sThumbLX == 32767 && offlineReports[0].xusb_report.sThumbLY == 0);
        CHECK(offlineReports[0].xusb_report.sThumbRX == 0 && offlineReports[0].xusb_report.sThumbRY == 0);
        QKeyMapper_Worker::pressedvJoyLStickKeysList[0].clear();

        // Case D: Dynamic [0] (both sticks effective 0) does NOT disturb an already running recenter timer.
        worker->onMouseMove(10, 0, INITIAL_MOUSE_INDEX, epochB);
        CHECK(worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));
        worker->sendInputKeys(0, QStringList{QStringLiteral("Mouse2vJoy-Speed[0]")}, KEY_DOWN,
            QStringLiteral("F9"), SENDMODE_NORMAL, ctrl, &dualTable, 0, epochB);
        const SHORT rxBeforeZeroMove = offlineReports[0].xusb_report.sThumbRX;
        worker->onMouseMove(50, 50, INITIAL_MOUSE_INDEX, epochB);
        CHECK(offlineReports[0].xusb_report.sThumbRX == rxBeforeZeroMove);
        CHECK(worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));

        // 4. M2V-02 concurrent overlap: Hook low-level mouse move overlapping with stop & switch transitions
        //    (all coordinate state lives strictly under s_Mouse2vJoyStateMutex, with legacy unsynchronized QPoint copies removed).
        {
            std::atomic<bool> stopReader{false};
            QThread *hookSimThread = QThread::create([&stopReader]() {
                int x = 100;
                while (!stopReader.load(std::memory_order_acquire)) {
                    const quint64 ep = QKeyMapper_Worker::currentKey2MouseSessionEpoch();
                    bool sw = false, sh = false;
                    QPoint d;
                    quint64 em = 0;
                    QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
                        QPoint(x++, 100), INITIAL_MOUSE_INDEX, false, ep, sw, sh, d, em);
                }
            });
            hookSimThread->start();
            for (int iter = 0; iter < 40; ++iter) {
                QKeyMapper_Worker::publishMouse2vJoySessionState(false);
                QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
                QKeyMapper_Worker::publishMouse2vJoySessionState(true, false);
                QThread::yieldCurrentThread();
            }
            stopReader.store(true, std::memory_order_release);
            hookSimThread->wait();
            delete hookSimThread;

            // After concurrent switch storm, a fresh session produces clean exact first delta.
            QKeyMapper_Worker::publishMouse2vJoySessionState(false);
            const quint64 cleanEpoch = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
            QKeyMapper_Worker::publishMouse2vJoySessionState(true, false);
            bool sw = false, sh = false;
            QPoint d;
            quint64 em = 0;
            CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
                QPoint(200, 200), INITIAL_MOUSE_INDEX, false, cleanEpoch, sw, sh, d, em)
                && sh && d == QPoint(0, 0) && em == cleanEpoch);
            CHECK(QKeyMapper_Worker::processLowLevelMouseMoveForMouse2vJoy(
                QPoint(212, 195), INITIAL_MOUSE_INDEX, false, cleanEpoch, sw, sh, d, em)
                && sh && d == QPoint(12, -5) && em == cleanEpoch);
        }
    }
}
void testJoy2vJoyMultiTargetValidationAndDispatch()
{
    const QStringList savedValidOri = QItemSetupDialog::s_valiedOriginalKeyList;
    const QStringList savedValidMap = QItemSetupDialog::s_valiedMappingKeyList;
    const auto savedMacros = QKeyMapper::s_MappingMacroList;
    const auto savedUniversalMacros = QKeyMapper::s_UniversalMappingMacroList;
    auto restoreStaticState = qScopeGuard([&]() {
        QItemSetupDialog::s_valiedOriginalKeyList = savedValidOri;
        QItemSetupDialog::s_valiedMappingKeyList = savedValidMap;
        QKeyMapper::s_MappingMacroList = savedMacros;
        QKeyMapper::s_UniversalMappingMacroList = savedUniversalMacros;
    });

    // Populate minimal realistic key whitelists for standalone QKeyMapper validation calls.
    const QStringList baseValidOri{
        QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("F1"),
        QStringLiteral("F13"), QStringLiteral("Mouse-L"), QStringLiteral("Joy-LS-Right"),
        QStringLiteral("Joy-LS_2vJoyLS"), QStringLiteral("Joy-RS_2vJoyRS"),
        QStringLiteral("Joy-LS_2vJoyRS"), QStringLiteral("Joy-RS_2vJoyLS"),
        QStringLiteral("Joy-Key11(LT)_2vJoyLT"), QStringLiteral("Joy-Key12(RT)_2vJoyRT"),
        QStringLiteral("vJoy-Mouse2LS"), QStringLiteral("vJoy-Mouse2RS"),
        QStringLiteral("Joy-LS2Mouse"), QStringLiteral("Joy-RS2Mouse"),
    };
    QStringList baseValidMap = baseValidOri;
    baseValidMap.append(QStringLiteral("Key2Mouse-Up"));
    baseValidMap.append(QStringLiteral("Gyro2Mouse-Move"));
    baseValidMap.append(QStringLiteral("Gyro2Mouse-Hold"));
    baseValidMap.append(QStringLiteral("vJoy-Key1(A)"));
    QItemSetupDialog::s_valiedOriginalKeyList = baseValidOri;
    QItemSetupDialog::s_valiedMappingKeyList = baseValidMap;

    MappingMacroData m1Data;
    m1Data.MappingMacro = QStringLiteral("A");
    QKeyMapper::s_MappingMacroList.insert(QStringLiteral("M1"), m1Data);
    QKeyMapper::s_UniversalMappingMacroList.insert(QStringLiteral("M1"), m1Data);

    const QString J = QStringLiteral("Joy-RS_2vJoyRS");
    const QString K = QStringLiteral("Joy-LS_2vJoyLS");
    const QString LS2RS = QStringLiteral("Joy-LS_2vJoyRS");
    const QString RS2LS = QStringLiteral("Joy-RS_2vJoyLS");
    const QString LT = QStringLiteral("Joy-Key11(LT)_2vJoyLT");
    const QString RT = QStringLiteral("Joy-Key12(RT)_2vJoyRT");
    const QString NEXT = QString::fromUtf8(SEPARATOR_NEXTARROW);

    // -------------------------------------------------------------------------
    // 1. Stateless pure parser contract (NotSpecial vs 4 error states & custom allowedBaseKeys)
    // -------------------------------------------------------------------------
    {
        const auto emptyRes = QKeyMapper_Worker::parseJoy2vJoyMappingSegment(QString());
        CHECK(emptyRes.status == QKeyMapper_Worker::SpecialVJoyParseStatus::NotSpecial);
        CHECK(emptyRes.targetMask == 0u);
        CHECK(emptyRes.invalidToken.isEmpty());

        const auto ordRes = QKeyMapper_Worker::parseJoy2vJoyMappingSegment(QStringLiteral("A+B"));
        CHECK(ordRes.status == QKeyMapper_Worker::SpecialVJoyParseStatus::NotSpecial);
        CHECK(ordRes.targetMask == 0u);
        CHECK(ordRes.invalidToken.isEmpty());

        const auto emptyTokRes = QKeyMapper_Worker::parseJoy2vJoyMappingSegment(QStringLiteral("+") + J + QStringLiteral("@0"));
        CHECK(emptyTokRes.status == QKeyMapper_Worker::SpecialVJoyParseStatus::EmptyToken);
        CHECK(emptyTokRes.targetMask == 0u && !emptyTokRes.invalidToken.isEmpty());

        const auto dupRes = QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J + QStringLiteral("+") + J + QStringLiteral("@0"));
        CHECK(dupRes.status == QKeyMapper_Worker::SpecialVJoyParseStatus::DuplicateTarget);
        CHECK(dupRes.targetMask == 0u && !dupRes.invalidToken.isEmpty() && dupRes.duplicateIndex == 0);

        const auto mixRes = QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J + QStringLiteral("@0+A"));
        CHECK(mixRes.status == QKeyMapper_Worker::SpecialVJoyParseStatus::MixedTokens);
        CHECK(mixRes.targetMask == 0u && !mixRes.invalidToken.isEmpty());

        const auto invRes = QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J + QStringLiteral("@4"));
        CHECK(invRes.status == QKeyMapper_Worker::SpecialVJoyParseStatus::InvalidToken);
        CHECK(invRes.targetMask == 0u && !invRes.invalidToken.isEmpty());

        // Custom allowedBaseKeys (future Phase 2 Mouse2vJoy reuse without mutable global cache)
        const QStringList customBases{QStringLiteral("vJoy-Mouse2LS"), QStringLiteral("vJoy-Mouse2RS")};
        const auto customOk = QKeyMapper_Worker::parseSpecialVJoyMultiTargetSegment(
            QStringLiteral("vJoy-Mouse2LS@0+vJoy-Mouse2LS@2"), customBases);
        CHECK(customOk.status == QKeyMapper_Worker::SpecialVJoyParseStatus::Valid);
        CHECK(customOk.baseKey == QStringLiteral("vJoy-Mouse2LS") && customOk.targetMask == 0x05u);
        const auto customMix = QKeyMapper_Worker::parseSpecialVJoyMultiTargetSegment(
            QStringLiteral("vJoy-Mouse2LS@0+vJoy-Mouse2RS@1"), customBases);
        CHECK(customMix.status == QKeyMapper_Worker::SpecialVJoyParseStatus::MixedTokens && customMix.targetMask == 0u);

        // parseJoy2vJoyOriginalKey checks player range 0..9 and rejects @10 / suffixes.
        QString parsedBase;
        int parsedPlayer = -99;
        CHECK(QKeyMapper_Worker::parseJoy2vJoyOriginalKey(J, &parsedBase, &parsedPlayer)
            && parsedBase == J && parsedPlayer == INITIAL_PLAYER_INDEX);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyOriginalKey(J + QStringLiteral("@0"), &parsedBase, &parsedPlayer)
            && parsedBase == J && parsedPlayer == 0);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyOriginalKey(J + QStringLiteral("@9"), &parsedBase, &parsedPlayer)
            && parsedBase == J && parsedPlayer == 9);
        CHECK(!QKeyMapper_Worker::parseJoy2vJoyOriginalKey(J + QStringLiteral("@10")));
        CHECK(!QKeyMapper_Worker::parseJoy2vJoyOriginalKey(J + QStringLiteral("⏲500")));
        CHECK(!QKeyMapper_Worker::parseJoy2vJoyOriginalKey(J + QStringLiteral("✖300")));
    }

    // -------------------------------------------------------------------------
    // 2. All 24 syntax classes, complete-row validation, macro validation,
    //    3-field classifier (balanced tokenizer), and decoupled hidden KeyUp policy/mechanism
    // -------------------------------------------------------------------------
    {
        auto checkRow = [](const QString &ori, const QStringList &press, const QStringList &up, bool allowEmptyUp = true) {
            return QKeyMapper::validateCompleteMappingRowKeys(ori, press, up, INITIAL_ROW_INDEX, allowEmptyUp);
        };

        // Classes 1-6: valid single & multi-target combinations across channels
        CHECK(checkRow(J, {J}, {J}).isValid);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J).targetMask == 0x01u);
        CHECK(checkRow(J + QStringLiteral("@0"), {J + QStringLiteral("@1")}, {J + QStringLiteral("@1")}).isValid);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J + QStringLiteral("@1")).targetMask == 0x02u);
        CHECK(checkRow(J, {J + QStringLiteral("@0+") + J + QStringLiteral("@1")}, {}).isValid);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J + QStringLiteral("@0+") + J + QStringLiteral("@1")).targetMask == 0x03u);
        CHECK(checkRow(J, {J + QStringLiteral("+") + J + QStringLiteral("@1")}, {}).isValid);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J + QStringLiteral("+") + J + QStringLiteral("@1")).targetMask == 0x03u);
        CHECK(checkRow(J, {J + QStringLiteral("@3+") + J + QStringLiteral("@1+") + J + QStringLiteral("@0")}, {}).isValid);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(J + QStringLiteral("@3+") + J + QStringLiteral("@1+") + J + QStringLiteral("@0")).targetMask == 0x0Bu);
        const QString all4LT = LT + QStringLiteral("@0+") + LT + QStringLiteral("@1+") + LT + QStringLiteral("@2+") + LT + QStringLiteral("@3");
        CHECK(checkRow(LT, {all4LT}, {all4LT}).isValid);
        CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(all4LT).targetMask == 0x0Fu);

        // Class 7: standalone segment valid, complete row still requires matching left, macro rejects
        {
            QString standaloneSeg = K + QStringLiteral("@0+") + K + QStringLiteral("@2");
            CHECK(QKeyMapper::validateMappingKeyString(standaloneSeg).isValid);
        }
        CHECK(!checkRow(J, {K + QStringLiteral("@0+") + K + QStringLiteral("@2")}, {}).isValid);
        QString macroSeg = K + QStringLiteral("@0+") + K + QStringLiteral("@2");
        CHECK(!QKeyMapper::validateMacroContentString(macroSeg).isValid);

        // Class 8: opaque text actions & balanced-parenthesis tokenizer (R5-P3-02)
        CHECK(checkRow(QStringLiteral("A"), {QStringLiteral("SendText(") + J + QStringLiteral("@0+") + J + QStringLiteral("@1") + NEXT + QStringLiteral("A)")}, {}).isValid);
        CHECK(checkRow(QStringLiteral("A"), {QStringLiteral("PasteText(") + J + QStringLiteral("@0\n") + J + QStringLiteral("@1)")}, {}).isValid);
        CHECK(checkRow(QStringLiteral("A"), {QStringLiteral("B")}, {QStringLiteral("SendText(") + J + QStringLiteral("@0)")}).isValid);
        const QString balancedSendText = QStringLiteral("B+SendText(x+") + J + QStringLiteral("@0+y)");
        CHECK(checkRow(QStringLiteral("A"), {balancedSendText}, {}).isValid);
        CHECK(!QKeyMapper::rowTouchesJoy2vJoyChannel(QStringLiteral("A"), {balancedSendText}, {}));
        CHECK(!QKeyMapper::rowTouchesJoy2vJoyChannel(QStringLiteral("A"), {QStringLiteral("B")}, {QStringLiteral("SendText(") + J + QStringLiteral("@0)")}));
        CHECK(QKeyMapper::rowTouchesJoy2vJoyChannel(QStringLiteral("A"), {QStringLiteral("B")}, {J + QStringLiteral("@0"), J + QStringLiteral("@1")}));

        // Class 9: empty strings, empty lists, empty '+' tokens -> all rejected, never fallback to @0
        CHECK(!checkRow(J, {}, {}).isValid);
        CHECK(!checkRow(J, {QString()}, {}).isValid);
        CHECK(!checkRow(J, {J}, {}, false).isValid);
        CHECK(!checkRow(J, {J}, {QString()}, false).isValid);
        for (const QString &badEmpty : {QStringLiteral("+") + J + QStringLiteral("@0"),
                                        J + QStringLiteral("@0+"),
                                        J + QStringLiteral("@0++") + J + QStringLiteral("@1")}) {
            CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(badEmpty).targetMask == 0u);
            CHECK(!checkRow(J, {badEmpty}, {}).isValid);
        }

        // Classes 10-11: duplicate targets (explicit and omitted-@0 collisions)
        for (const QString &dup : {J + QStringLiteral("@0+") + J + QStringLiteral("@0"),
                                   J + QStringLiteral("+") + J,
                                   J + QStringLiteral("+") + J + QStringLiteral("@0"),
                                   J + QStringLiteral("@0+") + J}) {
            CHECK(QKeyMapper_Worker::parseJoy2vJoyMappingSegment(dup).targetMask == 0u);
            CHECK(!checkRow(J, {dup}, {}).isValid);
        }

        // Class 12: index range and malformed '@' suffixes
        for (const QString &badIdx : {QStringLiteral("@4"), QStringLiteral("@00"), QStringLiteral("@-1"),
                                      QStringLiteral("@a"), QStringLiteral("@"), QStringLiteral("@@0"), QStringLiteral("@0@1")}) {
            CHECK(!checkRow(J, {J + badIdx}, {}).isValid);
        }
        CHECK(checkRow(J + QStringLiteral("@9"), {J + QStringLiteral("@3")}, {}).isValid);
        CHECK(!checkRow(J + QStringLiteral("@10"), {J + QStringLiteral("@3")}, {}).isValid);

        // Class 13: cross-type non-existent base keys
        CHECK(!checkRow(QStringLiteral("A"), {QStringLiteral("Joy-LS_2vJoyLT")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A"), {QStringLiteral("Joy-Key11(LT)_2vJoyRT")}, {}).isValid);
        {
            QString crossTypeSeg = QStringLiteral("Joy-LS_2vJoyLT");
            CHECK(!QKeyMapper::validateMappingKeyString(crossTypeSeg).isValid);
        }
        CHECK(!checkRow(QStringLiteral("Joy-LS_2vJoyLT"), {J}, {}).isValid);

        // Class 14: 7 prefixes + raw LF/CRLF/trailing newline (Q8536 MultilineOption closure)
        for (const char *pfx : {PREFIX_SEND_DOWN, PREFIX_SEND_UP, PREFIX_SEND_TOGGLE,
                                PREFIX_SEND_FORCE_UP, PREFIX_SEND_FORCE_TOGGLE, PREFIX_SEND_BOTH, PREFIX_SEND_EXCLUSION}) {
            CHECK(!checkRow(J, {QString::fromUtf8(pfx) + J}, {}).isValid);
        }
        {
            const QString rawLfSendText = J + QStringLiteral("\nSendText(ok)");
            const QString rawCrlf = J + QStringLiteral("\r\n");
            const QString rawTrailingLf = J + QStringLiteral("\n");
            const QString validMultilineSendText = QStringLiteral("SendText(a\nb)");
            CHECK(!QKeyMapper::validateMappingKeyString(rawLfSendText, splitMappingKeyString(rawLfSendText, SPLIT_WITH_NEXT), INITIAL_ROW_INDEX).isValid);
            CHECK(!QKeyMapper::validateMappingKeyString(rawCrlf, splitMappingKeyString(rawCrlf, SPLIT_WITH_NEXT), INITIAL_ROW_INDEX).isValid);
            CHECK(!QKeyMapper::validateMappingKeyString(rawTrailingLf, splitMappingKeyString(rawTrailingLf, SPLIT_WITH_NEXT), INITIAL_ROW_INDEX).isValid);
            CHECK(QKeyMapper::validateMappingKeyString(validMultilineSendText, splitMappingKeyString(validMultilineSendText, SPLIT_WITH_NEXT), INITIAL_ROW_INDEX).isValid);
        }

        // Classes 15-16: wait times and push values
        for (const QString &badWaitPush : {J + QStringLiteral("⏱50"),
                                           J + QStringLiteral("@0⏱(50~70)"),
                                           J + QStringLiteral("@0+") + J + QStringLiteral("@1⏱50"),
                                           J + QStringLiteral("[100]"),
                                           J + QStringLiteral("[100]@0"),
                                           J + QStringLiteral("@0[100]"),
                                           J + QStringLiteral("@0+") + J + QStringLiteral("[100]@1")}) {
            CHECK(!checkRow(J, {badWaitPush}, {}).isValid);
        }

        // Classes 17-18: mixed ordinary and cross-channel combinations
        for (const QString &mixed : {J + QStringLiteral("@0+A"), QStringLiteral("A+") + J + QStringLiteral("@0"),
                                     K + QStringLiteral("@0+") + LS2RS + QStringLiteral("@1"),
                                     K + QStringLiteral("@0+") + J + QStringLiteral("@1"),
                                     K + QStringLiteral("@0+") + LT + QStringLiteral("@1")}) {
            CHECK(!checkRow(J, {mixed}, {}).isValid);
            CHECK(!checkRow(K, {mixed}, {}).isValid);
        }

        // Class 19: multi-segment sequences + empty segment non-empty placeholder
        for (const QString &seqBad : {J + QStringLiteral("@0") + NEXT + J + QStringLiteral("@1"),
                                      J + NEXT + NEXT + J,
                                      QStringLiteral("A") + NEXT + J,
                                      J + NEXT + QStringLiteral("A"),
                                      J + QStringLiteral("@0") + NEXT,
                                      NEXT + J + QStringLiteral("@0")}) {
            const QStringList segs = splitMappingKeyString(seqBad, SPLIT_WITH_NEXT);
            const ValidationResult vr = QKeyMapper::validateMappingKeyString(seqBad, segs, INITIAL_ROW_INDEX, J);
            CHECK(!vr.isValid);
            CHECK(!vr.errorMessage.contains(QStringLiteral("\"\"")));
        }

        // Class 20: Repeat / OnlyOnce wrappers + ordinary positive control
        CHECK(!checkRow(J, {QStringLiteral("Repeat{A}x2")}, {}).isValid);
        CHECK(!checkRow(J, {QStringLiteral("OnlyOnce{A}")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A"), {QStringLiteral("Repeat{") + J + QStringLiteral("}x2")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A"), {QStringLiteral("OnlyOnce{") + J + QStringLiteral("}")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A"), {QStringLiteral("Repeat{Repeat{") + J + QStringLiteral("@0}x2}x2")}, {}).isValid);
        CHECK(checkRow(QStringLiteral("A"), {QStringLiteral("Repeat{B}x2")}, {}).isValid);

        // Class 21: Macro / SendText mixing + macro content validation + positive controls
        for (const QString &macroMix : {J + QStringLiteral("@0+Macro(M1)"),
                                        QStringLiteral("Macro(M1)+") + J + QStringLiteral("@0"),
                                        QStringLiteral("UniversalMacro(M1)+") + J + QStringLiteral("@0"),
                                        J + QStringLiteral("@0+SendText(hi)"),
                                        QStringLiteral("SendText(hi)+") + J + QStringLiteral("@0")}) {
            CHECK(!checkRow(J, {macroMix}, {}).isValid);
        }
        QString badMacro = J + QStringLiteral("@0+") + J + QStringLiteral("@1");
        CHECK(!QKeyMapper::validateMacroContentString(badMacro).isValid);
        QString goodMacro = QStringLiteral("SendText(") + J + QStringLiteral(")");
        CHECK(QKeyMapper::validateMacroContentString(goodMacro).isValid);
        CHECK(checkRow(QStringLiteral("A"), {QStringLiteral("Macro(M1)")}, {}).isValid);

        // Class 22: bidirectional mismatch + KeyUp-only Joy mismatch + ordinary combo positive control
        CHECK(!checkRow(J, {QStringLiteral("A")}, {}).isValid);
        CHECK(!checkRow(J, {QStringLiteral("A+B")}, {}).isValid);
        CHECK(!checkRow(J, {K + QStringLiteral("@0")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A"), {J + QStringLiteral("@0")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A"), {J + QStringLiteral("@0+") + J + QStringLiteral("@1")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A+B"), {J + QStringLiteral("@0+") + J + QStringLiteral("@1")}, {}).isValid);
        CHECK(!checkRow(QStringLiteral("A"), {QStringLiteral("B")}, {J + QStringLiteral("@0"), J + QStringLiteral("@1")}).isValid);
        CHECK(checkRow(QStringLiteral("A+B"), {QStringLiteral("A+B")}, {}).isValid);

        // Class 23: combo original key containing Joy2vJoy (both orders)
        CHECK(!QKeyMapper::validateOriginalKeyString(J + QStringLiteral("@0+A"), INITIAL_ROW_INDEX, QStringLiteral("B")).isValid);
        CHECK(!QKeyMapper::validateOriginalKeyString(QStringLiteral("A+") + J + QStringLiteral("@0"), INITIAL_ROW_INDEX, QStringLiteral("B")).isValid);

        // Class 24: timed suffixes on 6-channel original keys
        for (const QString &timed : {J + QStringLiteral("⏲500"), J + QStringLiteral("✖300"),
                                     J + QStringLiteral("@0⏲500"), J + QStringLiteral("@9✖300")}) {
            CHECK(!QKeyMapper::validateOriginalKeyString(timed, INITIAL_ROW_INDEX, J).isValid);
        }

        // Decoupled hidden KeyUp auto-backfill policy & mechanism (D5)
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(J, SENDTIMING_NORMAL) == QKeyMapper::HiddenKeyUpAutoBackfillPolicy::Joy2vJoySameBase);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(J, SENDTIMING_KEYUP) == QKeyMapper::HiddenKeyUpAutoBackfillPolicy::None);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("vJoy-Mouse2LS"), SENDTIMING_NORMAL) == QKeyMapper::HiddenKeyUpAutoBackfillPolicy::Mouse2vJoySameBase);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("A"), SENDTIMING_NORMAL) == QKeyMapper::HiddenKeyUpAutoBackfillPolicy::None);
        // Same-base legal legacy KeyUp with different mask -> DO NOT overwrite (D5)
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(J, {J + QStringLiteral("@0+") + J + QStringLiteral("@1")}, {J + QStringLiteral("@2")}, SENDTIMING_NORMAL));
        // Cross-base or invalid legacy KeyUp -> DO backfill
        CHECK(QKeyMapper::shouldAutoBackfillHiddenKeyUp(J, {J + QStringLiteral("@0+") + J + QStringLiteral("@1")}, {K + QStringLiteral("@0")}, SENDTIMING_NORMAL));
        CHECK(QKeyMapper::shouldAutoBackfillHiddenKeyUp(J, {J + QStringLiteral("@0+") + J + QStringLiteral("@1")}, {QStringLiteral("A+B")}, SENDTIMING_NORMAL));
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(J, {J + QStringLiteral("@0+") + J + QStringLiteral("@1")}, {QStringLiteral("A+B")}, SENDTIMING_KEYUP));

        MAP_KEYDATA bfRow;
        bfRow.Original_Key = J;
        bfRow.Mapping_Keys = QStringList{J + QStringLiteral("@0+") + J + QStringLiteral("@2")};
        bfRow.MappingKeys_KeyUp = QStringList{QStringLiteral("A+B")};
        bfRow.MappingKeys_KeyUp_Comments = QStringList{QStringLiteral("stale")};
        QKeyMapper::syncMappingRowPureKeys(bfRow);
        QKeyMapper::applyKeyUpBackfillFromPressMapping(bfRow);
        CHECK(bfRow.MappingKeys_KeyUp == bfRow.Mapping_Keys);
        CHECK(bfRow.Pure_MappingKeys_KeyUp == bfRow.Pure_MappingKeys);
        CHECK(bfRow.MappingKeys_KeyUp_Comments.isEmpty());

        // isJoy2vJoyRowActivatable distinguishes D9 press-only Joy rows vs isolated KeyUp-only ordinary rows
        MAP_KEYDATA d9Row;
        d9Row.Original_Key = J;
        d9Row.Mapping_Keys = QStringList{J + QStringLiteral("@0")};
        d9Row.MappingKeys_KeyUp = QStringList{J + QStringLiteral("@0"), J + QStringLiteral("@1")};
        CHECK(QKeyMapper::isJoy2vJoyRowActivatable(d9Row));

        MAP_KEYDATA ordBadUpRow;
        ordBadUpRow.Original_Key = QStringLiteral("A");
        ordBadUpRow.Mapping_Keys = QStringList{QStringLiteral("B")};
        ordBadUpRow.MappingKeys_KeyUp = QStringList{J + QStringLiteral("@0"), J + QStringLiteral("@1")};
        CHECK(!QKeyMapper::isJoy2vJoyRowActivatable(ordBadUpRow));

        MAP_KEYDATA ordSendTextUpRow = ordBadUpRow;
        ordSendTextUpRow.MappingKeys_KeyUp = QStringList{QStringLiteral("SendText(") + J + QStringLiteral("@0)")};
        CHECK(QKeyMapper::isJoy2vJoyRowActivatable(ordSendTextUpRow));
    }

    // -------------------------------------------------------------------------
    // 3. Routing build (all 15 masks x 6 channels, wildcard priority, disabled/invalid guards),
    //    independent Worker/IbInput scanner positive & negative controls (R4-P2-04 / R5-P2-03),
    //    and Acceptance Criterion 2 routing check
    // -------------------------------------------------------------------------
    {
        auto makeMaskMapping = [](const QString &base, quint8 mask) {
            QStringList tokens;
            for (int gp = 0; gp < VIRTUAL_GAMEPAD_NUMBER_MAX; ++gp) {
                if ((mask & static_cast<quint8>(1u << gp)) != 0) {
                    tokens.append(QStringLiteral("%1@%2").arg(base).arg(gp));
                }
            }
            return tokens.join(QStringLiteral("+"));
        };

        const QStringList all6{K, J, LS2RS, RS2LS, LT, RT};
        for (quint8 mask = 1; mask <= 0x0Fu; ++mask) {
            QList<MAP_KEYDATA> rows;
            for (const QString &base : all6) {
                MAP_KEYDATA r;
                r.Original_Key = base;
                r.Mapping_Keys = QStringList{makeMaskMapping(base, mask)};
                rows.append(r);
            }
            const auto map = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList(rows);
            CHECK(map.contains(INITIAL_PLAYER_INDEX));
            const auto &st = map.value(INITIAL_PLAYER_INDEX);
            CHECK(st.ls2ls_target_mask == mask && st.rs2rs_target_mask == mask
                && st.ls2rs_target_mask == mask && st.rs2ls_target_mask == mask
                && st.lt_target_mask == mask && st.rt_target_mask == mask);
        }

        // Disabled, empty, invalid wildcard MUST NOT shadow specific @0; valid wildcard takes whole-state priority.
        MAP_KEYDATA badWild;
        badWild.Original_Key = J;
        badWild.Mapping_Keys = QStringList{QStringLiteral("A+B")};
        MAP_KEYDATA emptyWild;
        emptyWild.Original_Key = K;
        emptyWild.Mapping_Keys = QStringList{};
        MAP_KEYDATA disWild;
        disWild.Original_Key = LT;
        disWild.Mapping_Keys = QStringList{LT + QStringLiteral("@1")};
        disWild.Disabled = true;
        MAP_KEYDATA p0Valid;
        p0Valid.Original_Key = J + QStringLiteral("@0");
        p0Valid.Mapping_Keys = QStringList{J + QStringLiteral("@2")};

        const auto mapNoWild = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList({badWild, emptyWild, disWild, p0Valid});
        CHECK(!mapNoWild.contains(INITIAL_PLAYER_INDEX));
        int resolvedPlayer = -99;
        QKeyMapper_Worker::Joy2vJoyState resolvedState;
        CHECK(QKeyMapper_Worker::resolveJoy2vJoyTargetForPlayer(mapNoWild, 0, resolvedPlayer, resolvedState));
        CHECK(resolvedPlayer == 0 && resolvedState.rs2rs_target_mask == 0x04u);

        // Adding a valid wildcard on LT shadows p0's whole state (D2 whole-state wildcard priority).
        MAP_KEYDATA validWild;
        validWild.Original_Key = LT;
        validWild.Mapping_Keys = QStringList{LT + QStringLiteral("@3")};
        const auto mapWithWild = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList({validWild, p0Valid});
        CHECK(QKeyMapper_Worker::resolveJoy2vJoyTargetForPlayer(mapWithWild, 0, resolvedPlayer, resolvedState));
        CHECK(resolvedPlayer == INITIAL_PLAYER_INDEX && resolvedState.lt_target_mask == 0x08u && resolvedState.rs2rs_target_mask == 0u);

        // Independent Worker/IbInput scanner positive & negative controls (separate fixtures per R5-P2-03)
        QList<MAP_KEYDATA> *savedListPtr = QKeyMapper::KeyMappingDataList;
        auto restoreListPtr = qScopeGuard([&]() {
            QKeyMapper::KeyMappingDataList = savedListPtr;
        });

        // (a) Gyro2Mouse-Move / Gyro2Mouse-Hold in legacy KeyUp of Joy row MUST be ignored (returns true = always active)
        QKeyMapper_Worker *gyroWorker = QKeyMapper_Worker::getInstance();
        MAP_KEYDATA joyWithGyroMoveUp;
        joyWithGyroMoveUp.Original_Key = J;
        joyWithGyroMoveUp.Mapping_Keys = QStringList{J + QStringLiteral("@0")};
        joyWithGyroMoveUp.MappingKeys_KeyUp = QStringList{QString::fromLatin1(GYRO2MOUSE_MOVE_KEY_STR)};
        QKeyMapper::syncMappingRowPureKeys(joyWithGyroMoveUp);
        QList<MAP_KEYDATA> gyroNegFixture1{joyWithGyroMoveUp};
        QKeyMapper::KeyMappingDataList = &gyroNegFixture1;
        CHECK(gyroWorker->checkGyro2MouseMoveActiveState());

        MAP_KEYDATA joyWithGyroHoldUp = joyWithGyroMoveUp;
        joyWithGyroHoldUp.MappingKeys_KeyUp = QStringList{QString::fromLatin1(GYRO2MOUSE_HOLD_KEY_STR)};
        QKeyMapper::syncMappingRowPureKeys(joyWithGyroHoldUp);
        QList<MAP_KEYDATA> gyroNegFixture2{joyWithGyroHoldUp};
        QKeyMapper::KeyMappingDataList = &gyroNegFixture2;
        CHECK(gyroWorker->checkGyro2MouseMoveActiveState());

        // (b) Separate positive control: ordinary enabled row with Gyro2Mouse-Move MUST return false
        MAP_KEYDATA ordGyroMove;
        ordGyroMove.Original_Key = QStringLiteral("F1");
        ordGyroMove.Mapping_Keys = QStringList{QString::fromLatin1(GYRO2MOUSE_MOVE_KEY_STR)};
        QKeyMapper::syncMappingRowPureKeys(ordGyroMove);
        QList<MAP_KEYDATA> gyroPosFixture{ordGyroMove};
        QKeyMapper::KeyMappingDataList = &gyroPosFixture;
        CHECK(!gyroWorker->checkGyro2MouseMoveActiveState());

        // (c) IbInput enabled ordinary row positive control + Joy row retaining legacy KeyUp=Key2Mouse-Up
        MAP_KEYDATA joyWithK2mUp;
        joyWithK2mUp.Original_Key = J;
        joyWithK2mUp.Mapping_Keys = QStringList{J + QStringLiteral("@0")};
        joyWithK2mUp.MappingKeys_KeyUp = QStringList{QString::fromLatin1(KEY2MOUSE_UP_STR)};
        joyWithK2mUp.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        QKeyMapper::syncMappingRowPureKeys(joyWithK2mUp);
        CHECK(!QKeyMapper_Worker::rowSupportsMouseMoveSpeedOverride(joyWithK2mUp));

        MAP_KEYDATA ibOrdRow;
        ibOrdRow.Original_Key = QStringLiteral("F1");
        ibOrdRow.Mapping_Keys = QStringList{QString::fromLatin1(KEY2MOUSE_UP_STR)};
        ibOrdRow.MappingKeys_KeyUp = QStringList{QString::fromLatin1(KEY2MOUSE_UP_STR)};
        ibOrdRow.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_IBINPUT;
        QKeyMapper::syncMappingRowPureKeys(ibOrdRow);

        const QList<MAP_KEYDATA> expandedWithJoy = QkmIbInputValidation::expandedRows({ibOrdRow, joyWithK2mUp});
        CHECK(expandedWithJoy.size() == 2);
        CHECK(QkmIbInputValidation::movementGroup(expandedWithJoy.at(1)) < 0);
        CHECK(QkmIbInputValidation::mixedMovementError(expandedWithJoy, {}).isEmpty());

        // Positive control for mixedMovementError: ordinary SENDINPUT Key2Mouse row DOES trigger mixedMovementError
        MAP_KEYDATA ordSendInputK2m;
        ordSendInputK2m.Original_Key = QStringLiteral("F2");
        ordSendInputK2m.Mapping_Keys = QStringList{QString::fromLatin1(KEY2MOUSE_UP_STR)};
        ordSendInputK2m.SendMappingKeyMethod = SENDMAPPINGKEY_METHOD_SENDINPUT;
        QKeyMapper::syncMappingRowPureKeys(ordSendInputK2m);
        const QList<MAP_KEYDATA> expandedMixed = QkmIbInputValidation::expandedRows({ibOrdRow, ordSendInputK2m});
        CHECK(!QkmIbInputValidation::mixedMovementError(expandedMixed, {}).isEmpty());
    }

    // -------------------------------------------------------------------------
    // 4. Offline ViGEm fixture: targetAvailable, submitCounts, 3 trigger modes,
    //    Acceptance Criterion 2 routing, F13 same-condition positive control,
    //    and public slot disconnect/update/remap/blacklist recenter + teardown order
    // -------------------------------------------------------------------------
    {
        QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
        const auto savedMap = QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap;
        const auto savedCfg = worker->gamepadRuntimeConfigSnapshot();
        const bool savedClosed = QKeyMapper_Worker::s_MappingInputClosed.loadAcquire();
        QList<MAP_KEYDATA> *savedListPtr = QKeyMapper::KeyMappingDataList;

        // Qt 5.15.2 / Qt 6.8.3 portable QList builders (Qt 5 QList has no (size) or (size, value) constructors).
        auto makeZeroReports = [](int count) {
            QList<ViGEm_ReportData> list;
            list.reserve(count);
            for (int i = 0; i < count; ++i) {
                list.append(ViGEm_ReportData{});
            }
            return list;
        };
        auto makeZeroCounts = [](int count) {
            QList<int> list;
            list.reserve(count);
            for (int i = 0; i < count; ++i) {
                list.append(0);
            }
            return list;
        };

        // Containers constructed BEFORE the cleanup scope guard (strict teardown order).
        QList<ViGEm_ReportData> reports = makeZeroReports(4);
        QList<int> submitCounts = makeZeroCounts(4);
        QList<bool> targetAvailable{true, true, true, true};

        QkmGamepadDevice dev0;
        dev0.instanceId = 9101U;
        dev0.playerIndex = 0;
        dev0.isGamepad = true;
        dev0.blacklisted = false;
        dev0.name = QStringLiteral("Joy2vJoyTestPad0");

        QkmGamepadDevice devBlack;
        devBlack.instanceId = 9102U;
        devBlack.playerIndex = 1;
        devBlack.isGamepad = true;
        devBlack.blacklisted = true;
        devBlack.name = QStringLiteral("Joy2vJoyTestBlackPad1");

        auto cleanupOffline = qScopeGuard([&]() {
            // Stop sources / recenter first, NEVER hold ViGEm mutex while draining, then clear fixture pointers.
            worker->onJoystickRemoved(dev0);
            worker->onJoystickRemoved(devBlack);
            QCoreApplication::processEvents();
            QKeyMapper_Worker::setViGEmOfflineTestReports(Q_NULLPTR);
            QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = savedMap;
            worker->updateGamepadRuntimeConfig(savedCfg);
            QKeyMapper_Worker::s_MappingInputClosed.storeRelease(savedClosed);
            QKeyMapper::KeyMappingDataList = savedListPtr;
        });

        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);

        // Acceptance Criterion 2 routing check: source press=J@0, Up=J@1 -> active routing uses press (@0 only)
        MAP_KEYDATA ac2Row;
        ac2Row.Original_Key = J;
        ac2Row.Mapping_Keys = QStringList{J + QStringLiteral("@0")};
        ac2Row.MappingKeys_KeyUp = QStringList{J + QStringLiteral("@1")};
        QKeyMapper::syncMappingRowPureKeys(ac2Row);
        QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList({ac2Row});
        QKeyMapper_Worker::setViGEmOfflineTestReports(&reports, &submitCounts, &targetAvailable);

        worker->onJoystickAdded(dev0);
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
        CHECK(reports[0].xusb_report.sThumbRX == 32767 && submitCounts[0] == 1);
        CHECK(reports[1].xusb_report.sThumbRX == 0 && submitCounts[1] == 0);
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, 0.0, GameControllerEvent, dev0});
        CHECK(reports[0].xusb_report.sThumbRX == 0 && submitCounts[0] == 2);

        // Multi-target fanout with middle targets unavailable: {false, true, false, true}
        MAP_KEYDATA fanoutRS;
        fanoutRS.Original_Key = J;
        fanoutRS.Mapping_Keys = QStringList{J + QStringLiteral("@0+") + J + QStringLiteral("@1+") + J + QStringLiteral("@2+") + J + QStringLiteral("@3")};
        MAP_KEYDATA fanoutLS;
        fanoutLS.Original_Key = K;
        fanoutLS.Mapping_Keys = QStringList{K + QStringLiteral("@0+") + K + QStringLiteral("@1+") + K + QStringLiteral("@3")};
        MAP_KEYDATA fanoutLT;
        fanoutLT.Original_Key = LT;
        fanoutLT.Mapping_Keys = QStringList{LT + QStringLiteral("@0+") + LT + QStringLiteral("@1+") + LT + QStringLiteral("@2+") + LT + QStringLiteral("@3")};
        MAP_KEYDATA fanoutRT;
        fanoutRT.Original_Key = RT;
        fanoutRT.Mapping_Keys = QStringList{RT + QStringLiteral("@1+") + RT + QStringLiteral("@3")};
        QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList({fanoutRS, fanoutLS, fanoutLT, fanoutRT});

        reports = makeZeroReports(4);
        submitCounts = makeZeroCounts(4);
        targetAvailable = QList<bool>{false, true, false, true};
        QKeyMapper_Worker::setViGEmOfflineTestReports(&reports, &submitCounts, &targetAvailable);

        // Single X event increments submitCount by exactly 1 on available targets (@1, @3); Y inversion exact.
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
        CHECK(submitCounts == QList<int>({0, 1, 0, 1}));
        CHECK(reports[0].xusb_report.sThumbRX == 0 && reports[1].xusb_report.sThumbRX == 32767
            && reports[2].xusb_report.sThumbRX == 0 && reports[3].xusb_report.sThumbRX == 32767);

        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_VERTICAL, 1.0, GameControllerEvent, dev0});
        CHECK(submitCounts == QList<int>({0, 2, 0, 2}));
        // Y axis is inverted on XUSB thumbsticks (+1.0 down -> -32767)
        CHECK(reports[1].xusb_report.sThumbRY == -32767 && reports[3].xusb_report.sThumbRY == -32767);

        // Short reports/counts/targetAvailable boundary safety (lengths 0..2, nullptr counts/avail)
        {
            QList<ViGEm_ReportData> emptyReports;
            QKeyMapper_Worker::setViGEmOfflineTestReports(&emptyReports, Q_NULLPTR, Q_NULLPTR);
            worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, -1.0, GameControllerEvent, dev0});

            QList<ViGEm_ReportData> twoReports = makeZeroReports(2);
            QList<int> oneCount = makeZeroCounts(1);
            QList<bool> oneAvail{true};
            QKeyMapper_Worker::setViGEmOfflineTestReports(&twoReports, &oneCount, &oneAvail);
            worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, -1.0, GameControllerEvent, dev0});
            CHECK(twoReports[0].xusb_report.sThumbRX == -32767 && oneCount[0] == 1);
            CHECK(twoReports[1].xusb_report.sThumbRX == 0); // Beyond targetAvailable size -> treated as unavailable

            // Old setter clears submitCounts & targetAvailable pointers cleanly
            QKeyMapper_Worker::setMouse2vJoyOfflineTestReports(&twoReports);
            worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
            CHECK(twoReports[0].xusb_report.sThumbRX == 32767 && twoReports[1].xusb_report.sThumbRX == 32767);
            CHECK(oneCount[0] == 1); // Old submitCounts pointer was cleared
        }

        // Restore 4-target fixture & test all 3 trigger modes + clamping + ordinary PressButton non-shortcut
        reports = makeZeroReports(4);
        submitCounts = makeZeroCounts(4);
        targetAvailable = QList<bool>{true, true, true, true};
        QKeyMapper_Worker::setViGEmOfflineTestReports(&reports, &submitCounts, &targetAvailable);

        // Mode 1: GameControllerEvent (0.0 -> 1.0)
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, 0.5, GameControllerEvent, dev0});
        CHECK(reports[0].xusb_report.bLeftTrigger == 128 && reports[3].xusb_report.bLeftTrigger == 128);
        CHECK(submitCounts == QList<int>({1, 1, 1, 1}));

        // Mode 2: Raw JoystickEvent (-1.0 -> 1.0)
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RT_BUTTON, 0.0, JoystickEvent, dev0});
        CHECK(reports[0].xusb_report.bRightTrigger == 0 && reports[1].xusb_report.bRightTrigger == 128
            && reports[3].xusb_report.bRightTrigger == 128);

        // Mode 3: Raw centered trigger (rawLtRestNearZero = true -> converted to 0..1 GameControllerEvent)
        QkmGamepadDevice centeredRawDev = dev0;
        centeredRawDev.rawLtRestNearZero = true;
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, 1.0, JoystickEvent, centeredRawDev});
        CHECK(reports[0].xusb_report.bLeftTrigger == 255 && reports[3].xusb_report.bLeftTrigger == 255);
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, 0.0, JoystickEvent, centeredRawDev});
        CHECK(reports[0].xusb_report.bLeftTrigger == 0 && reports[3].xusb_report.bLeftTrigger == 0);

        // Ordinary ViGEmClient_PressButton ("vJoy-Key1(A)") must NOT hit Joy2vJoy trigger shortcut
        const QList<int> countsBeforeOrdinaryBtn = submitCounts;
        worker->ViGEmClient_PressButton(QStringLiteral("vJoy-Key1(A)"), AUTO_ADJUST_NONE, 0, INITIAL_PLAYER_INDEX);
        CHECK(submitCounts == countsBeforeOrdinaryBtn);

        // F13 same-condition positive control (no OS input):
        // Dedicated inner scope ensures KeyMappingDataList is restored BEFORE f13Table is destroyed.
        {
            MAP_KEYDATA f13Row;
            f13Row.Original_Key = QStringLiteral("Joy-LS-Right");
            f13Row.Mapping_Keys = QStringList{QStringLiteral("F13")};
            QList<MAP_KEYDATA> f13Table{f13Row};
            QKeyMapper::KeyMappingDataList = &f13Table;
            const auto savedRouteForF13 = QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap;
            auto restoreF13Binding = qScopeGuard([&]() {
                QKeyMapper::KeyMappingDataList = savedListPtr;
                QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = savedRouteForF13;
            });

            // Step A: without Joy2vJoy route, pushing LS right activates logical digital "Joy-LS-Right"
            QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap.clear();
            worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
            CHECK(QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Right@0")));
            CHECK(QKeyMapper_Worker::getPressedRealKeysListRemoveMultiInputSnapshot().contains(QStringLiteral("Joy-LS-Right")));
            worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, 0.0, GameControllerEvent, dev0});
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Right@0")));
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListRemoveMultiInputSnapshot().contains(QStringLiteral("Joy-LS-Right")));

            // Step B: with valid LS route AND ALL targets unavailable, SAME axis event is consumed (does NOT fall back to digital F13!)
            QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = savedRouteForF13;
            targetAvailable = QList<bool>{false, false, false, false};
            submitCounts = makeZeroCounts(4);
            worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListSnapshot().contains(QStringLiteral("Joy-LS-Right@0")));
            CHECK(!QKeyMapper_Worker::getPressedRealKeysListRemoveMultiInputSnapshot().contains(QStringLiteral("Joy-LS-Right")));
            CHECK(submitCounts == QList<int>({0, 0, 0, 0}));
            worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, 0.0, GameControllerEvent, dev0});
        }

        // Public slot disconnect / update / remap recenter + blacklist policy isolation + s_MappingInputClosed guard
        targetAvailable = QList<bool>{true, true, true, true};
        reports = makeZeroReports(4);
        submitCounts = makeZeroCounts(4);

        // onJoystickRemoved recenters all routed targets
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LT_BUTTON, 1.0, GameControllerEvent, dev0});
        CHECK(reports[0].xusb_report.sThumbLX == 32767 && reports[3].xusb_report.sThumbLX == 32767);
        CHECK(reports[0].xusb_report.bLeftTrigger == 255 && reports[3].xusb_report.bLeftTrigger == 255);
        worker->onJoystickRemoved(dev0);
        CHECK(reports[0].xusb_report.sThumbLX == 0 && reports[1].xusb_report.sThumbLX == 0 && reports[3].xusb_report.sThumbLX == 0);
        CHECK(reports[0].xusb_report.bLeftTrigger == 0 && reports[3].xusb_report.bLeftTrigger == 0);

        // onJoystickUpdated & onJoystickRemapped recenter all routed targets
        worker->onJoystickAdded(dev0);
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
        CHECK(reports[0].xusb_report.sThumbRX == 32767 && reports[3].xusb_report.sThumbRX == 32767);
        QkmGamepadDevice dev0Updated = dev0;
        dev0Updated.playerIndex = 2;
        worker->onJoystickUpdated(dev0Updated);
        CHECK(reports[0].xusb_report.sThumbRX == 0 && reports[3].xusb_report.sThumbRX == 0);

        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, -1.0, GameControllerEvent, dev0Updated});
        CHECK(reports[0].xusb_report.sThumbRX == -32767 && reports[3].xusb_report.sThumbRX == -32767);
        worker->onJoystickRemapped(dev0Updated);
        CHECK(reports[0].xusb_report.sThumbRX == 0 && reports[3].xusb_report.sThumbRX == 0);
        worker->onJoystickRemoved(dev0Updated);

        // Blacklist policy toggle recenters ONLY blacklisted device (non-overlapping targets @0 vs @2)
        MAP_KEYDATA p0Route;
        p0Route.Original_Key = K + QStringLiteral("@0");
        p0Route.Mapping_Keys = QStringList{K + QStringLiteral("@0")};
        MAP_KEYDATA p1Route;
        p1Route.Original_Key = K + QStringLiteral("@1");
        p1Route.Mapping_Keys = QStringList{K + QStringLiteral("@2")};
        QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList({p0Route, p1Route});
        auto cfg = savedCfg;
        cfg.acceptVirtualGamepadInput = true;
        worker->updateGamepadRuntimeConfig(cfg);

        worker->onJoystickAdded(dev0);
        worker->onJoystickAdded(devBlack);
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, 1.0, GameControllerEvent, dev0});
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -1.0, GameControllerEvent, devBlack});
        CHECK(reports[0].xusb_report.sThumbLX == 32767 && reports[2].xusb_report.sThumbLX == -32767);

        cfg.acceptVirtualGamepadInput = false;
        worker->updateGamepadRuntimeConfig(cfg);
        // Blacklisted devBlack (@2) recentered; non-blacklisted dev0 (@0) stays untouched!
        CHECK(reports[2].xusb_report.sThumbLX == 0);
        CHECK(reports[0].xusb_report.sThumbLX == 32767);

        // s_MappingInputClosed blocks new Joy2vJoy reports
        const int countBeforeClosed = submitCounts[0];
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(true);
        worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -1.0, GameControllerEvent, dev0});
        CHECK(submitCounts[0] == countBeforeClosed && reports[0].xusb_report.sThumbLX == 32767);
        QKeyMapper_Worker::s_MappingInputClosed.storeRelease(false);
    }
}

void testMouse2vJoyMultiTargetValidationAndDispatch()
{
    std::printf("Running testMouse2vJoyMultiTargetValidationAndDispatch...\n");
    using namespace QKeyMapperConstants;

    const QStringList savedValidOri = QItemSetupDialog::s_valiedOriginalKeyList;
    const QStringList savedValidMap = QItemSetupDialog::s_valiedMappingKeyList;
    const auto savedMacros = QKeyMapper::s_MappingMacroList;
    const auto savedUniversalMacros = QKeyMapper::s_UniversalMappingMacroList;
    auto restoreStaticState = qScopeGuard([&]() {
        QItemSetupDialog::s_valiedOriginalKeyList = savedValidOri;
        QItemSetupDialog::s_valiedMappingKeyList = savedValidMap;
        QKeyMapper::s_MappingMacroList = savedMacros;
        QKeyMapper::s_UniversalMappingMacroList = savedUniversalMacros;
    });

    QItemSetupDialog::s_valiedOriginalKeyList = QStringList{
        QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("E"),
        QStringLiteral("F1"), QStringLiteral("P"), QStringLiteral("Q"), QStringLiteral("W"),
        QStringLiteral("X"), QStringLiteral("Mouse-L"), QStringLiteral("Mouse-R"),
        QStringLiteral("Mouse-WheelUp"),
        QStringLiteral("SendOnMappingStart"), QStringLiteral("SendOnMappingStop"), QStringLiteral("SendOnSwitchTab"),
        QStringLiteral("Joy-LS2Mouse"), QStringLiteral("Joy-RS2Mouse"),
        QStringLiteral("Joy-Gyro2Mouse"), QStringLiteral("Joy-Touchpad2Mouse"),
        QStringLiteral("Joy-LS_2vJoyLS"), QStringLiteral("Joy-RS_2vJoyRS"),
        QStringLiteral("Joy-LS_2vJoyRS"), QStringLiteral("Joy-RS_2vJoyLS"),
        QStringLiteral("Joy-Key11(LT)_2vJoyLT"), QStringLiteral("Joy-Key12(RT)_2vJoyRT"),
        QStringLiteral("vJoy-Mouse2LS"), QStringLiteral("vJoy-Mouse2RS"),
    };
    QItemSetupDialog::s_valiedMappingKeyList = QStringList{
        QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("P"),
        QStringLiteral("Q"), QStringLiteral("Block"), QStringLiteral("Mouse2vJoy-Hold"),
        QStringLiteral("vJoy-LS-Up"), QStringLiteral("vJoy-Key1(A)"), QStringLiteral("vJoy-Key11(LT)"),
        QStringLiteral("vJoy-LS-Radius"), QStringLiteral("vJoy-RS-Radius"),
        QStringLiteral("Joy-LS2Mouse"), QStringLiteral("Joy-RS2Mouse"),
        QStringLiteral("Joy-Gyro2Mouse"), QStringLiteral("Joy-Touchpad2Mouse"),
        QStringLiteral("Joy-LS_2vJoyLS"), QStringLiteral("Joy-RS_2vJoyRS"),
        QStringLiteral("Joy-LS_2vJoyRS"), QStringLiteral("Joy-RS_2vJoyLS"),
        QStringLiteral("Joy-Key11(LT)_2vJoyLT"), QStringLiteral("Joy-Key12(RT)_2vJoyRT"),
        QStringLiteral("vJoy-Mouse2LS"), QStringLiteral("vJoy-Mouse2RS"),
    };

    const QString L = QStringLiteral("vJoy-Mouse2LS");
    const QString R = QStringLiteral("vJoy-Mouse2RS");
    const QString NEXT = QString::fromUtf8(SEPARATOR_NEXTARROW);

    // 1. 24-category syntax matrix for vJoy-Mouse2LS / vJoy-Mouse2RS
    {
        auto validRow = [](const QString &ori, const QString &map, const QString &up = QString()) -> bool {
            const QStringList mapSegs = map.isEmpty() ? QStringList{} : splitMappingKeyString(map, SPLIT_WITH_NEXT);
            const QStringList upSegs = up.isEmpty() ? mapSegs : splitMappingKeyString(up, SPLIT_WITH_NEXT);
            return QKeyMapper::validateCompleteMappingRowKeys(ori, mapSegs, upSegs, INITIAL_ROW_INDEX, false).isValid;
        };

        // Valid single & multi-target forms
        CHECK(validRow(L, L));
        CHECK(validRow(L, L + QStringLiteral("@0")));
        CHECK(validRow(L + QStringLiteral("@2"), L + QStringLiteral("@0+") + L + QStringLiteral("@1")));
        CHECK(validRow(R, R + QStringLiteral("+") + R + QStringLiteral("@2+") + R + QStringLiteral("@3")));
        CHECK(validRow(R + QStringLiteral("@9"), R + QStringLiteral("@0+") + R + QStringLiteral("@1+") + R + QStringLiteral("@2+") + R + QStringLiteral("@3")));
        // D5: valid same-base KeyUp with different target mask is accepted
        CHECK(validRow(L, L + QStringLiteral("@0+") + L + QStringLiteral("@1"), L + QStringLiteral("@2")));

        // Duplicates (including omitted @0 + explicit @0)
        CHECK(!validRow(L, L + QStringLiteral("+") + L + QStringLiteral("@0")));
        CHECK(!validRow(L, L + QStringLiteral("@0+") + L));
        CHECK(!validRow(L, L + QStringLiteral("+") + L));
        CHECK(!validRow(R, R + QStringLiteral("@1+") + R + QStringLiteral("@1")));

        // Cross-base, cross-family, and ordinary-key mixing
        CHECK(!validRow(L, L + QStringLiteral("@0+") + R + QStringLiteral("@1")));
        CHECK(!validRow(L, L + QStringLiteral("@0+Joy-LS_2vJoyLS@1")));
        CHECK(!validRow(L, L + QStringLiteral("@0+A")));
        CHECK(!validRow(L, QStringLiteral("A+") + L + QStringLiteral("@0")));
        CHECK(!validRow(L, R + QStringLiteral("@0")));

        // Prefixes, wait times, brackets, out-of-range, leading zeros
        CHECK(!validRow(L, QStringLiteral("↓") + L + QStringLiteral("@0")));
        CHECK(!validRow(L, QStringLiteral("↑") + L));
        CHECK(!validRow(L, QStringLiteral("！") + L + QStringLiteral("@1")));
        CHECK(!validRow(L, L + QStringLiteral("@0⏱50")));
        CHECK(!validRow(L, L + QStringLiteral("@0⏱(50~80)")));
        CHECK(!validRow(L, L + QStringLiteral("@4")));
        CHECK(!validRow(L, L + QStringLiteral("@00")));
        CHECK(!validRow(L, L + QStringLiteral("[100]")));

        // Empty '+' tokens & multi-segment sequences
        CHECK(!validRow(L, QStringLiteral("+") + L + QStringLiteral("@0")));
        CHECK(!validRow(L, L + QStringLiteral("@0+")));
        CHECK(!validRow(L, L + QStringLiteral("@0++") + L + QStringLiteral("@1")));
        CHECK(!validRow(L, L + QStringLiteral("@0") + NEXT + QStringLiteral("A")));
        CHECK(!validRow(L, QStringLiteral("A") + NEXT + L + QStringLiteral("@0")));
        CHECK(!validRow(QStringLiteral("A"), L + QStringLiteral("@0") + NEXT + QStringLiteral("B")));

        // Wrappers & Macros
        CHECK(!validRow(QStringLiteral("A"), QStringLiteral("Repeat{") + L + QStringLiteral("@0}x2")));
        CHECK(!validRow(QStringLiteral("A"), QStringLiteral("OnlyOnce{") + R + QStringLiteral("@1}")));
        QString badMacro = L + QStringLiteral("@0");
        CHECK(!QKeyMapper::validateMacroContentString(badMacro).isValid);
        QString badMultiMacro = L + QStringLiteral("@0+") + L + QStringLiteral("@1");
        CHECK(!QKeyMapper::validateMacroContentString(badMultiMacro).isValid);
        QString goodSendTextMacro = QStringLiteral("SendText(") + L + QStringLiteral("@0+") + L + QStringLiteral("@1)");
        CHECK(QKeyMapper::validateMacroContentString(goodSendTextMacro).isValid);

        // Original-key time suffix, combination, and ordinary-original-key mismatch
        CHECK(!validRow(L + QStringLiteral("⏲500"), L + QStringLiteral("@0")));
        CHECK(!validRow(R + QStringLiteral("✖300"), R + QStringLiteral("@1")));
        CHECK(!validRow(QStringLiteral("A+") + L, L + QStringLiteral("@0")));
        CHECK(!validRow(QStringLiteral("A+") + L + QStringLiteral("@0"), L + QStringLiteral("@0")));
        CHECK(!validRow(QStringLiteral("A"), L));
        CHECK(!validRow(QStringLiteral("A"), L + QStringLiteral("@0")));
        CHECK(!validRow(QStringLiteral("A"), L + QStringLiteral("@0+") + L + QStringLiteral("@1")));
        // Explicit invalid KeyUp rejected on complete row check
        CHECK(!validRow(L, L + QStringLiteral("@0+") + L + QStringLiteral("@1"), QStringLiteral("P")));
        CHECK(!validRow(QStringLiteral("A"), QStringLiteral("B"), L + QStringLiteral("@0")));

        // Positive contrasts: normal vJoy-* keys, Mouse2vJoy-Speed/Hold, and SendText remain completely valid!
        CHECK(validRow(QStringLiteral("W"), QStringLiteral("vJoy-LS-Up@1")));
        CHECK(validRow(QStringLiteral("Q"), QStringLiteral("vJoy-Key1(A)@0")));
        CHECK(validRow(QStringLiteral("E"), QStringLiteral("vJoy-LS-Radius[120]@0")));
        CHECK(validRow(QStringLiteral("Mouse-R"), QStringLiteral("vJoy-Key11(LT)+Mouse2vJoy-Speed[120]")));
        CHECK(validRow(QStringLiteral("X"), QStringLiteral("Mouse2vJoy-Hold")));
        CHECK(validRow(QStringLiteral("F1"), QStringLiteral("SendText(") + L + QStringLiteral("@0+") + L + QStringLiteral("@1)")));
        CHECK(!QKeyMapper::rowTouchesSpecialVJoyChannel(QStringLiteral("F1"), {QStringLiteral("SendText(") + L + QStringLiteral("@0)")}, {}));
    }

    // 2. HiddenKeyUpAutoBackfillPolicy matrix across all 12 SpecialOriginalKeysList + strict exclusions
    {
        using Policy = QKeyMapper::HiddenKeyUpAutoBackfillPolicy;
        // Joy2vJoy (6)
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-LS_2vJoyLS"), SENDTIMING_NORMAL) == Policy::Joy2vJoySameBase);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-Key12(RT)_2vJoyRT@1"), SENDTIMING_NORMAL) == Policy::Joy2vJoySameBase);
        // Mouse2vJoy (2)
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(L, SENDTIMING_NORMAL) == Policy::Mouse2vJoySameBase);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(R + QStringLiteral("@3"), SENDTIMING_NORMAL) == Policy::Mouse2vJoySameBase);
        CHECK(QKeyMapper::shouldAutoBackfillHiddenKeyUp(L, {L + QStringLiteral("@0+") + L + QStringLiteral("@1")}, {QStringLiteral("P")}, SENDTIMING_NORMAL));
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(L, {L + QStringLiteral("@0+") + L + QStringLiteral("@1")}, {L + QStringLiteral("@2")}, SENDTIMING_NORMAL));
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(L, {L + QStringLiteral("@0")}, {QStringLiteral("P")}, SENDTIMING_KEYUP));

        // Joy2Mouse (4)
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-LS2Mouse"), SENDTIMING_NORMAL) == Policy::ExactPairedSpecialKey);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-LS2Mouse@2"), SENDTIMING_NORMAL) == Policy::ExactPairedSpecialKey);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-RS2Mouse@0"), SENDTIMING_NORMAL) == Policy::ExactPairedSpecialKey);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-Gyro2Mouse"), SENDTIMING_NORMAL) == Policy::ExactPairedSpecialKey);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-Touchpad2Mouse@1"), SENDTIMING_NORMAL) == Policy::ExactPairedSpecialKey);
        // Joy-Gyro2Mouse forbids @ index suffix
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Joy-Gyro2Mouse@0"), SENDTIMING_NORMAL) == Policy::None);
        CHECK(QKeyMapper::shouldAutoBackfillHiddenKeyUp(QStringLiteral("Joy-LS2Mouse"), {QStringLiteral("Joy-LS2Mouse")}, {QStringLiteral("P")}, SENDTIMING_NORMAL));
        CHECK(QKeyMapper::shouldAutoBackfillHiddenKeyUp(QStringLiteral("Joy-LS2Mouse@2"), {QStringLiteral("Joy-LS2Mouse")}, {QStringLiteral("P")}, SENDTIMING_NORMAL));
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(QStringLiteral("Joy-LS2Mouse"), {QStringLiteral("Joy-LS2Mouse")}, {QStringLiteral("Joy-LS2Mouse")}, SENDTIMING_NORMAL));
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(QStringLiteral("Joy-LS2Mouse"), {QStringLiteral("Joy-LS2Mouse@0")}, {QStringLiteral("P")}, SENDTIMING_NORMAL));
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(QStringLiteral("Joy-LS2Mouse"), {QStringLiteral("Joy-LS2Mouse")}, {QStringLiteral("P")}, SENDTIMING_NORMAL_AND_KEYUP));

        // Strict exclusions: SendOnMapping*, Mouse-Wheel*, ordinary keys / Block
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("SendOnMappingStart"), SENDTIMING_NORMAL) == Policy::None);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("SendOnMappingStop"), SENDTIMING_NORMAL) == Policy::None);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("SendOnSwitchTab"), SENDTIMING_NORMAL) == Policy::None);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Mouse-WheelUp"), SENDTIMING_NORMAL) == Policy::None);
        CHECK(QKeyMapper::hiddenKeyUpAutoBackfillPolicyForRow(QStringLiteral("Q"), SENDTIMING_NORMAL) == Policy::None);
        CHECK(!QKeyMapper::shouldAutoBackfillHiddenKeyUp(QStringLiteral("Q"), {QStringLiteral("Block")}, {QStringLiteral("P")}, SENDTIMING_NORMAL));
    }

    // 3. Offline multi-target dispatch: Non-Direct custom radius, Direct Mode, intermediate unavailable,
    //    zero-sensitivity skip, per-stick-per-target recenter reset, and keyboard takeover isolation.
    {
        QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
        QList<MAP_KEYDATA> *prevList = QKeyMapper::KeyMappingDataList;
        const int prevHookState = QKeyMapper_Worker::s_AtomicHookProcState.loadAcquire();
        const auto prevCfg = worker->gamepadRuntimeConfigSnapshot();
        const auto prevEnableMap = QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap;

        QList<ViGEm_ReportData> reports;
        QList<int> submitCounts;
        QList<bool> targetAvailable;
        for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
            reports.append(ViGEm_ReportData{});
            submitCounts.append(0);
            targetAvailable.append(true);
        }

        while (QKeyMapper_Worker::pressedvJoyLStickKeysList.size() < VIRTUAL_GAMEPAD_NUMBER_MAX) {
            QKeyMapper_Worker::pressedvJoyLStickKeysList.append(OrderedMap<QString, BYTE>());
        }
        while (QKeyMapper_Worker::pressedvJoyRStickKeysList.size() < VIRTUAL_GAMEPAD_NUMBER_MAX) {
            QKeyMapper_Worker::pressedvJoyRStickKeysList.append(OrderedMap<QString, BYTE>());
        }
        while (QKeyMapper_Worker::s_vJoyExcludedLStickDirectionsList.size() < VIRTUAL_GAMEPAD_NUMBER_MAX) {
            QKeyMapper_Worker::s_vJoyExcludedLStickDirectionsList.append(QStringList());
        }
        while (QKeyMapper_Worker::s_vJoyExcludedRStickDirectionsList.size() < VIRTUAL_GAMEPAD_NUMBER_MAX) {
            QKeyMapper_Worker::s_vJoyExcludedRStickDirectionsList.append(QStringList());
        }

        QKeyMapper_Worker::setViGEmOfflineTestReports(&reports, &submitCounts, &targetAvailable);
        auto restoreRuntime = qScopeGuard([&]() {
            QKeyMapper_Worker::setViGEmOfflineTestReports(Q_NULLPTR, Q_NULLPTR, Q_NULLPTR);
            worker->stopMouse2vJoyResetTimerMap();
            QKeyMapper_Worker::clearMouse2vJoyActiveState();
            QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);
            QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = prevEnableMap;
            QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(prevHookState);
            QKeyMapper::KeyMappingDataList = prevList;
            worker->updateGamepadRuntimeConfig(prevCfg);
            for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
                QKeyMapper_Worker::pressedvJoyLStickKeysList[i].clear();
                QKeyMapper_Worker::pressedvJoyRStickKeysList[i].clear();
            }
        });

        auto makeRow = [](const QString &ori, const QString &map, int sx, int sy, bool disabled = false) {
            MAP_KEYDATA r;
            r.Original_Key = ori;
            r.Mapping_Keys = splitMappingKeyString(map, SPLIT_WITH_NEXT);
            r.MappingKeys_KeyUp = r.Mapping_Keys;
            r.Mouse2vJoy_XSensitivity = sx;
            r.Mouse2vJoy_YSensitivity = sy;
            r.Disabled = disabled;
            return r;
        };

        // LS -> @0 + @1 (sens 300, 300), RS -> @1 + @3 (sens 600, 600), plus dirty row on mouse @2 (must NOT create ghost entry)
        QList<MAP_KEYDATA> rows{
            makeRow(L, L + QStringLiteral("@0+") + L + QStringLiteral("@1"), 300, 300),
            makeRow(R, R + QStringLiteral("@1+") + R + QStringLiteral("@3"), 600, 600),
            makeRow(L + QStringLiteral("@2"), QStringLiteral("A"), 300, 300),
            makeRow(L + QStringLiteral("@3"), L + QStringLiteral("@0"), 300, 300, true),
        };
        const auto stateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(rows);
        CHECK(stateMap.size() == 1 && stateMap.contains(INITIAL_MOUSE_INDEX) && !stateMap.contains(2) && !stateMap.contains(3));
        const auto &entry = stateMap.value(INITIAL_MOUSE_INDEX);
        CHECK(entry.left_target_mask == 0x03u && entry.right_target_mask == 0x0Au && entry.allTargetMask() == 0x0Bu);
        CHECK(entry.gamepad_index == 0);
        CHECK(entry.statesForTarget(0) == QKeyMapper_Worker::MOUSE2VJOY_LEFT);
        CHECK(entry.statesForTarget(1) == QKeyMapper_Worker::MOUSE2VJOY_BOTH);
        CHECK(entry.statesForTarget(2) == QKeyMapper_Worker::MOUSE2VJOY_NONE);
        CHECK(entry.statesForTarget(3) == QKeyMapper_Worker::MOUSE2VJOY_RIGHT);

        QKeyMapper::KeyMappingDataList = &rows;
        QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = stateMap;
        QKeyMapper_Worker::s_AtomicHookProcState.storeRelease(HOOKPROC_STATE_STARTED);
        const quint64 ep = QKeyMapper_Worker::advanceKey2MouseSessionEpoch(true);

        // 3a. Non-Direct Mode with default radius on @0/@3 vs custom LS radius (128) on @1
        auto cfg = prevCfg;
        cfg.mouse2vJoyDirectMode = false;
        cfg.mouse2vJoyXSensitivity = 300;
        cfg.mouse2vJoyYSensitivity = 300;
        cfg.mouse2vJoyInvertX = false;
        cfg.mouse2vJoyInvertY = false;
        cfg.mouse2vJoyRecenterTimeoutMs = 200;
        worker->updateGamepadRuntimeConfig(cfg);

        QKEYMAPPER_ATOMIC_STORE_RELAXED(reports[1].custom_radius_ls_right, 128u);
        QKEYMAPPER_ATOMIC_STORE_RELAXED(reports[1].custom_radius_ls_up, 128u);
        worker->onMouseMove(250, -150, INITIAL_MOUSE_INDEX, ep);
        CHECK(submitCounts[0] == 1 && submitCounts[1] == 1 && submitCounts[2] == 0 && submitCounts[3] == 1);
        CHECK(reports[0].xusb_report.sThumbLX > 16500 && reports[0].xusb_report.sThumbLY > 0
            && reports[0].xusb_report.sThumbRX == 0 && reports[0].xusb_report.sThumbRY == 0);
        CHECK(reports[1].xusb_report.sThumbLX > 0 && reports[1].xusb_report.sThumbLX <= 16450
            && reports[1].xusb_report.sThumbLX < reports[0].xusb_report.sThumbLX);
        CHECK(reports[1].xusb_report.sThumbRX > 0 && reports[1].xusb_report.sThumbRX == reports[3].xusb_report.sThumbRX);
        CHECK(reports[1].xusb_report.sThumbRY > 0 && reports[1].xusb_report.sThumbRY == reports[3].xusb_report.sThumbRY);
        CHECK(reports[2].xusb_report.sThumbLX == 0 && reports[2].xusb_report.sThumbRX == 0);
        CHECK(reports[3].xusb_report.sThumbLX == 0 && reports[3].xusb_report.sThumbLY == 0);
        CHECK(worker->isMouse2vJoyResetTimerActive(INITIAL_MOUSE_INDEX));

        // 3b. Intermediate target unavailable (@1 offline): @0 and @3 still succeed without aborting loop!
        for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
            reports[i] = ViGEm_ReportData{};
            submitCounts[i] = 0;
            targetAvailable[i] = (i != 1);
        }
        worker->onMouseMove(20, 0, INITIAL_MOUSE_INDEX, ep);
        CHECK(submitCounts[0] == 1 && submitCounts[1] == 0 && submitCounts[2] == 0 && submitCounts[3] == 1);
        CHECK(reports[0].xusb_report.sThumbLX > 0 && reports[1].xusb_report.sThumbLX == 0 && reports[3].xusb_report.sThumbRX > 0);

        // 3c. Direct Mode + zero-sensitivity skip: LS=(0,0) on @0, RS=(200,200) on @1 -> @0 gets ZERO ViGEm submit!
        cfg.mouse2vJoyDirectMode = true;
        worker->updateGamepadRuntimeConfig(cfg);
        QList<MAP_KEYDATA> splitZeroRows{
            makeRow(L, L + QStringLiteral("@0"), 0, 0),
            makeRow(R, R + QStringLiteral("@1"), 200, 200),
        };
        QKeyMapper::KeyMappingDataList = &splitZeroRows;
        QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(splitZeroRows);
        for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
            reports[i] = ViGEm_ReportData{};
            submitCounts[i] = 0;
            targetAvailable[i] = true;
        }
        worker->onMouseMove(10, -5, INITIAL_MOUSE_INDEX, ep);
        CHECK(submitCounts[0] == 0 && submitCounts[1] == 1);
        CHECK(reports[0].xusb_report.sThumbLX == 0 && reports[1].xusb_report.sThumbRX == 2000 && reports[1].xusb_report.sThumbRY == 1000);

        // 3d. Per-stick-per-target recenter reset + unrelated-stick preservation + keyboard takeover isolation + Hold suppress
        QList<MAP_KEYDATA> splitResetRows{
            makeRow(L, L + QStringLiteral("@0"), 200, 200),
            makeRow(R, R + QStringLiteral("@1"), 200, 200),
        };
        QKeyMapper::KeyMappingDataList = &splitResetRows;
        QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(splitResetRows);
        for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
            reports[i] = ViGEm_ReportData{};
            submitCounts[i] = 0;
        }
        // Seed non-mouse sticks: @0 has RS=7777 (Mouse source), @1 has LS=8888 (Mouse source) + keyboard RS-Right held
        reports[0].xusb_report.sThumbLX = 3000;
        reports[0].xusb_report.sThumbRX = 7777;
        QKEYMAPPER_ATOMIC_STORE_RELAXED(reports[0].rs_input_source, static_cast<int>(VJoyStickInputSource::Mouse));
        reports[1].xusb_report.sThumbLX = 8888;
        reports[1].xusb_report.sThumbRX = 4000;
        QKEYMAPPER_ATOMIC_STORE_RELAXED(reports[1].ls_input_source, static_cast<int>(VJoyStickInputSource::Mouse));
        QKeyMapper_Worker::pressedvJoyRStickKeysList[1].insert(QStringLiteral("RS-Right"), 255);

        // Hold suppresses reset on all targets
        QKeyMapper_Worker::s_Mouse2vJoy_Hold = true;
        worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
        CHECK(submitCounts[0] == 0 && submitCounts[1] == 0 && reports[0].xusb_report.sThumbLX == 3000);
        QKeyMapper_Worker::s_Mouse2vJoy_Hold = false;

        // Release Hold -> reset zeroes ONLY @0 LS (keeps @0 RS=7777) and @1 keeps LS=8888 while keyboard takeover sets @1 RS=32767!
        worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
        CHECK(submitCounts[0] == 1 && submitCounts[1] == 1);
        CHECK(reports[0].xusb_report.sThumbLX == 0 && reports[0].xusb_report.sThumbLY == 0);
        CHECK(reports[0].xusb_report.sThumbRX == 7777);
        CHECK(reports[1].xusb_report.sThumbLX == 8888);
        CHECK(reports[1].xusb_report.sThumbRX == 32767 && reports[1].xusb_report.sThumbRY == 0);
        QKeyMapper_Worker::pressedvJoyRStickKeysList[1].clear();

        // 3e. M2V-01 regression: Joy2vJoy writes unselected stick (default Keyboard input source) while Mouse2vJoy
        //     controls the OTHER stick across multiple targets -> timeout reset MUST preserve unselected stick's
        //     coordinates AND input source (both LS-mouse/RS-joy and RS-mouse/LS-joy), allow keyboard takeover on
        //     the selected stick, submit once per hit target, and submit zero times while Hold is active.
        {
            const auto savedJoyRoute = QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap;
            const auto savedAxisMap = QKeyMapper_Worker::s_JoyAxisStateMap;
            auto restoreJoy2vJoy = qScopeGuard([&]() {
                QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = savedJoyRoute;
                QKeyMapper_Worker::s_JoyAxisStateMap = savedAxisMap;
                for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
                    QKeyMapper_Worker::pressedvJoyLStickKeysList[i].clear();
                    QKeyMapper_Worker::pressedvJoyRStickKeysList[i].clear();
                }
            });

            QkmGamepadDevice joyDev;
            joyDev.instanceId = 9901U;
            joyDev.playerIndex = 0;
            joyDev.isGamepad = true;
            joyDev.blacklisted = false;
            joyDev.name = QStringLiteral("Mouse2vJoyM2V01Pad0");

            const int kbSource = static_cast<int>(VJoyStickInputSource::Keyboard);
            const int mouseSource = static_cast<int>(VJoyStickInputSource::Mouse);

            // Direction A: Mouse controls LS -> @0+@1, physical Joy-RS_2vJoyRS drives RS -> @1.
            {
                QList<MAP_KEYDATA> coRows{
                    makeRow(L, L + QStringLiteral("@0+") + L + QStringLiteral("@1"), 200, 200),
                    makeRow(QStringLiteral("Joy-RS_2vJoyRS"), QStringLiteral("Joy-RS_2vJoyRS@1"), -1, -1),
                };
                QKeyMapper::KeyMappingDataList = &coRows;
                QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(coRows);
                QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList(coRows);
                QKeyMapper_Worker::s_JoyAxisStateMap.clear();
                for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
                    reports[i] = ViGEm_ReportData{};
                    submitCounts[i] = 0;
                    targetAvailable[i] = true;
                }

                // Real Joy2vJoy RS axis write on @1 (keeps rs_input_source == Keyboard).
                worker->onJoystickAdded(joyDev);
                worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_HORIZONTAL, 0.75, GameControllerEvent, joyDev});
                worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_RS_VERTICAL, -0.5, GameControllerEvent, joyDev});
                const SHORT joyRx = reports[1].xusb_report.sThumbRX;
                const SHORT joyRy = reports[1].xusb_report.sThumbRY;
                CHECK(joyRx > 20000 && joyRy > 10000);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[1].rs_input_source) == kbSource);

                // Mouse moves LS on @0 and @1, then recenter timeout fires.
                submitCounts = QList<int>{0, 0, 0, 0};
                worker->onMouseMove(15, -10, INITIAL_MOUSE_INDEX, ep);
                CHECK(submitCounts == QList<int>({1, 1, 0, 0}));
                CHECK(reports[0].xusb_report.sThumbLX == 3000 && reports[1].xusb_report.sThumbLX == 3000);
                CHECK(reports[1].xusb_report.sThumbRX == joyRx && reports[1].xusb_report.sThumbRY == joyRy);

                // Hold suppresses timeout completely (0 submits).
                submitCounts = QList<int>{0, 0, 0, 0};
                QKeyMapper_Worker::s_Mouse2vJoy_Hold = true;
                worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
                CHECK(submitCounts == QList<int>({0, 0, 0, 0}));
                CHECK(reports[0].xusb_report.sThumbLX == 3000 && reports[1].xusb_report.sThumbLX == 3000);
                QKeyMapper_Worker::s_Mouse2vJoy_Hold = false;

                // Timeout without keyboard direction: LS recenters on @0 & @1; @1 RS value & Keyboard source stay intact!
                worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
                CHECK(submitCounts == QList<int>({1, 1, 0, 0}));
                CHECK(reports[0].xusb_report.sThumbLX == 0 && reports[0].xusb_report.sThumbLY == 0);
                CHECK(reports[1].xusb_report.sThumbLX == 0 && reports[1].xusb_report.sThumbLY == 0);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[1].ls_input_source) == mouseSource);
                CHECK(reports[1].xusb_report.sThumbRX == joyRx && reports[1].xusb_report.sThumbRY == joyRy);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[1].rs_input_source) == kbSource);

                // Timeout WITH keyboard LS-Left held on @1: @1 LS yields to keyboard (-32767 after radius clamp), @1 RS still intact!
                submitCounts = QList<int>{0, 0, 0, 0};
                QKeyMapper_Worker::pressedvJoyLStickKeysList[1].insert(QStringLiteral("LS-Left"), 255);
                worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
                CHECK(submitCounts == QList<int>({1, 1, 0, 0}));
                CHECK(reports[0].xusb_report.sThumbLX == 0 && reports[0].xusb_report.sThumbLY == 0);
                CHECK(reports[1].xusb_report.sThumbLX == -XINPUT_THUMB_MAX && reports[1].xusb_report.sThumbLY == 0);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[1].ls_input_source) == kbSource);
                CHECK(reports[1].xusb_report.sThumbRX == joyRx && reports[1].xusb_report.sThumbRY == joyRy);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[1].rs_input_source) == kbSource);
                QKeyMapper_Worker::pressedvJoyLStickKeysList[1].clear();
                worker->onJoystickRemoved(joyDev);
            }

            // Direction B (mirror): Mouse controls RS -> @0+@1, physical Joy-LS_2vJoyLS drives LS -> @0.
            {
                QList<MAP_KEYDATA> coRows{
                    makeRow(R, R + QStringLiteral("@0+") + R + QStringLiteral("@1"), 200, 200),
                    makeRow(QStringLiteral("Joy-LS_2vJoyLS"), QStringLiteral("Joy-LS_2vJoyLS@0"), -1, -1),
                };
                QKeyMapper::KeyMappingDataList = &coRows;
                QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(coRows);
                QKeyMapper_Worker::s_Joy2vJoy_EnableStateMap = QKeyMapper_Worker::buildJoy2vJoyEnableStateMapFromList(coRows);
                QKeyMapper_Worker::s_JoyAxisStateMap.clear();
                for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
                    reports[i] = ViGEm_ReportData{};
                    submitCounts[i] = 0;
                    targetAvailable[i] = true;
                }

                // Real Joy2vJoy LS axis write on @0 (keeps ls_input_source == Keyboard).
                worker->onJoystickAdded(joyDev);
                worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_HORIZONTAL, -0.75, GameControllerEvent, joyDev});
                worker->onJoystickAxisEvent(QkmGamepadAxisEvent{JOYSTICK_AXIS_LS_VERTICAL, 0.5, GameControllerEvent, joyDev});
                const SHORT joyLx = reports[0].xusb_report.sThumbLX;
                const SHORT joyLy = reports[0].xusb_report.sThumbLY;
                CHECK(joyLx < -20000 && joyLy < -10000);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[0].ls_input_source) == kbSource);

                // Mouse moves RS on @0 and @1, then recenter timeout fires.
                submitCounts = QList<int>{0, 0, 0, 0};
                worker->onMouseMove(-12, 8, INITIAL_MOUSE_INDEX, ep);
                CHECK(submitCounts == QList<int>({1, 1, 0, 0}));
                CHECK(reports[0].xusb_report.sThumbRX == -2400 && reports[1].xusb_report.sThumbRX == -2400);
                CHECK(reports[0].xusb_report.sThumbLX == joyLx && reports[0].xusb_report.sThumbLY == joyLy);

                // Hold suppresses timeout completely (0 submits).
                submitCounts = QList<int>{0, 0, 0, 0};
                QKeyMapper_Worker::s_Mouse2vJoy_Hold = true;
                worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
                CHECK(submitCounts == QList<int>({0, 0, 0, 0}));
                QKeyMapper_Worker::s_Mouse2vJoy_Hold = false;

                // Timeout without keyboard direction: RS recenters on @0 & @1; @0 LS value & Keyboard source stay intact!
                worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
                CHECK(submitCounts == QList<int>({1, 1, 0, 0}));
                CHECK(reports[0].xusb_report.sThumbRX == 0 && reports[0].xusb_report.sThumbRY == 0);
                CHECK(reports[1].xusb_report.sThumbRX == 0 && reports[1].xusb_report.sThumbRY == 0);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[0].rs_input_source) == mouseSource);
                CHECK(reports[0].xusb_report.sThumbLX == joyLx && reports[0].xusb_report.sThumbLY == joyLy);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[0].ls_input_source) == kbSource);

                // Timeout WITH keyboard RS-Up held on @0: @0 RS yields to keyboard (32767), @0 LS still intact!
                submitCounts = QList<int>{0, 0, 0, 0};
                QKeyMapper_Worker::pressedvJoyRStickKeysList[0].insert(QStringLiteral("RS-Up"), 255);
                worker->onMouse2vJoyResetTimeoutForMap(INITIAL_MOUSE_INDEX);
                CHECK(submitCounts == QList<int>({1, 1, 0, 0}));
                CHECK(reports[0].xusb_report.sThumbRX == 0 && reports[0].xusb_report.sThumbRY == 32767);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[0].rs_input_source) == kbSource);
                CHECK(reports[1].xusb_report.sThumbRX == 0 && reports[1].xusb_report.sThumbRY == 0);
                CHECK(reports[0].xusb_report.sThumbLX == joyLx && reports[0].xusb_report.sThumbLY == joyLy);
                CHECK(QKEYMAPPER_ATOMIC_LOAD_RELAXED(reports[0].ls_input_source) == kbSource);
                QKeyMapper_Worker::pressedvJoyRStickKeysList[0].clear();
                worker->onJoystickRemoved(joyDev);
            }
        }

        // 3f. M2V-03 regression: legacy 4-arg ViGEmClient_Mouse2JoystickUpdate filters strictly to targeted stick only
        {
            QList<MAP_KEYDATA> splitRows{
                makeRow(L, L + QStringLiteral("@0"), 200, 200),
                makeRow(R, R + QStringLiteral("@2"), 200, 200),
            };
            QKeyMapper::KeyMappingDataList = &splitRows;
            QKeyMapper_Worker::s_Mouse2vJoy_EnableStateMap = QKeyMapper_Worker::buildMouse2vJoyEnableStateMapFromList(splitRows);
            for (int i = 0; i < VIRTUAL_GAMEPAD_NUMBER_MAX; ++i) {
                reports[i] = ViGEm_ReportData{};
                submitCounts[i] = 0;
                targetAvailable[i] = true;
            }
            // Targeted @0 must ONLY update LS on @0 (must NOT fall back to writing RS on @0!).
            worker->ViGEmClient_Mouse2JoystickUpdate(10, -5, INITIAL_MOUSE_INDEX, 0);
            CHECK(submitCounts == QList<int>({1, 0, 0, 0}));
            CHECK(reports[0].xusb_report.sThumbLX == 2000 && reports[0].xusb_report.sThumbLY == 1000);
            CHECK(reports[0].xusb_report.sThumbRX == 0 && reports[0].xusb_report.sThumbRY == 0);
            // Non-targeted @1 must produce zero submits.
            worker->ViGEmClient_Mouse2JoystickUpdate(10, -5, INITIAL_MOUSE_INDEX, 1);
            CHECK(submitCounts == QList<int>({1, 0, 0, 0}));
        }
    }
}
#endif

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QString vigemFeederPath;
    QString rawInputSetting;
    bool joy2vJoyOnly = false;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QStringLiteral("--vigem-e2e") && i + 1 < argc) {
            vigemFeederPath = QString::fromLocal8Bit(argv[++i]);
        }
        else if (arg == QStringLiteral("--rawinput") && i + 1 < argc) {
            rawInputSetting = QString::fromLocal8Bit(argv[++i]);
        }
        else if (arg == QStringLiteral("--joy2vjoy-only")) {
            joy2vJoyOnly = true;
        }
    }

    if (!vigemFeederPath.isEmpty()) {
        testViGEmRealDriverE2E(vigemFeederPath, rawInputSetting);
        if (g_failures > 0) {
            std::fprintf(stderr, "QKeyMapperGamepadTest (--vigem-e2e) FAILED with %d failure(s).\n", g_failures);
            return 1;
        }
        std::printf("QKeyMapperGamepadTest (--vigem-e2e) PASSED (all assertions green).\n");
        return 0;
    }

    if (joy2vJoyOnly) {
        CHECK(!QkmGamepadManager::isSdlInitialized());
#ifdef VIGEM_CLIENT_SUPPORT
        testJoy2vJoyMultiTargetValidationAndDispatch();
        testMouse2vJoyMultiTargetValidationAndDispatch();
        testMouse2vJoySingleRowRoutingAndCompute();
        testMouse2vJoyDynamicSpeedAndAdsCombo();
        testMouse2vJoyHookSessionIsolationAndDriverlessFixture();
#endif
        CHECK(!QkmGamepadManager::isSdlInitialized());
        QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
        worker->stopGamepadInputForShutdown();
        QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::DirectConnection);
        if (g_failures > 0) {
            std::fprintf(stderr, "QKeyMapperGamepadTest (--joy2vjoy-only) FAILED with %d failure(s).\n", g_failures);
            return 1;
        }
        std::printf("QKeyMapperGamepadTest (--joy2vjoy-only) PASSED (all assertions green, zero SDL init).\n");
        return 0;
    }

    testPureMappingsAndHelpers();
    testSensorTimestampSafetyAndIsolation();
    testRawJoystickPovAntiStuckAndMultiDevice();
    testSdl3VirtualGamepadAndBacklogAndAsan();
    testGamepadMappingDatabases();
    testStageBSensorPairingAndSubpixel();
    testA8ReconcileSnapshotAndRemapAndRawTriggerBF2();
    testKey2MouseAndJoy2MouseCoexistence();
    testKey2MouseWorkerThreadConcurrencyAndStopRestart();
    testSetWorkerKeyHookSeamlessSwitchStopsCycleTimer();
    testKey2MouseAndJoy2MouseItemSpeedOverride();
    testKey2MouseDynamicSpeedOverride();
    testKey2MouseReviewFixesMso02AndMso03();
#ifdef VIGEM_CLIENT_SUPPORT
    testJoy2vJoyMultiTargetValidationAndDispatch();
    testMouse2vJoyMultiTargetValidationAndDispatch();
    testMouse2vJoySingleRowRoutingAndCompute();
    testMouse2vJoyDynamicSpeedAndAdsCombo();
    testMouse2vJoyHookSessionIsolationAndDriverlessFixture();
#endif

    // Shut down worker input tasks while QApplication is still alive (mirrors main.cpp).
    QKeyMapper_Worker *worker = QKeyMapper_Worker::getInstance();
    worker->stopGamepadInputForShutdown();
    QMetaObject::invokeMethod(worker, "shutdownSendInputTasks", Qt::DirectConnection);
    worker->shutdownGamepadManager();

    if (g_failures > 0) {
        std::fprintf(stderr, "QKeyMapperGamepadTest FAILED with %d failure(s).\n", g_failures);
        return 1;
    }

    std::printf("QKeyMapperGamepadTest PASSED (all assertions green).\n");
    return 0;
}
