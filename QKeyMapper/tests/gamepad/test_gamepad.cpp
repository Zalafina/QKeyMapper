#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QProcess>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>

#include <SDL3/SDL.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>

#include "gamepad/qkm_gamepad_manager.h"
#include "qkeymapper_constants.h"
#include "qkeymapper_worker.h"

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

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QString vigemFeederPath;
    QString rawInputSetting;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QStringLiteral("--vigem-e2e") && i + 1 < argc) {
            vigemFeederPath = QString::fromLocal8Bit(argv[++i]);
        }
        else if (arg == QStringLiteral("--rawinput") && i + 1 < argc) {
            rawInputSetting = QString::fromLocal8Bit(argv[++i]);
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

    testPureMappingsAndHelpers();
    testSensorTimestampSafetyAndIsolation();
    testRawJoystickPovAntiStuckAndMultiDevice();
    testSdl3VirtualGamepadAndBacklogAndAsan();
    testGamepadMappingDatabases();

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
