#include "qkm_gamepad_manager.h"
#include "../qkeymapper_constants.h"

#include <QAtomicInteger>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QTimer>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr int kEventBatchSize = 64;
constexpr int kMaxEventsPerPoll = 512;
constexpr qint64 kMaxPollBudgetUs = 4000;
constexpr qint64 kReconcileIntervalMs = 500;
constexpr qint64 kWallJumpReconcileThresholdMs = 2000;
constexpr qint64 kMaxExternalMappingFileBytes = 4 * 1024 * 1024;
constexpr int kMaxPendingGyroPollAge = 1;
constexpr float kRadToDeg = 57.29577951308232f;
constexpr float kAccelToGs = 1.0f / SDL_STANDARD_GRAVITY;
constexpr qreal kRawTriggerZeroRestBand = 0.15;
constexpr qreal kRawTriggerNegOneThreshold = -0.85;
constexpr qreal kRawTriggerZeroSettleDelta = 0.02;
constexpr int kRawTriggerZeroSettlePolls = 3;

#ifdef DEBUG_LOGOUT_ON
constexpr size_t kPollIntervalSampleCapacity = 1024;
constexpr qint64 kDiagSummaryIntervalMs = 10000;
#endif

QAtomicInteger<int> &sdlInitFlag()
{
    static QAtomicInteger<int> initialized(0);
    return initialized;
}

QMutex &snapshotMutex()
{
    static QMutex mutex;
    return mutex;
}

QList<QkmGamepadDevice> &snapshotStorage()
{
    static QList<QkmGamepadDevice> storage;
    return storage;
}

QkmGamepadManager::MappingLoadStats &bundledDbStatsStorage()
{
    static QkmGamepadManager::MappingLoadStats stats;
    return stats;
}

QkmGamepadManager::MappingLoadStats &externalDbStatsStorage()
{
    static QkmGamepadManager::MappingLoadStats stats;
    return stats;
}

bool isValid32HexGuid(const QByteArray &token)
{
    if (token.size() != 32) {
        return false;
    }
    for (int i = 0; i < 32; ++i) {
        const unsigned char ch = static_cast<unsigned char>(token.at(i));
        const bool isHex = (ch >= '0' && ch <= '9')
            || (ch >= 'a' && ch <= 'f')
            || (ch >= 'A' && ch <= 'F');
        if (!isHex) {
            return false;
        }
    }
    return true;
}

QString toZeroCrcGuidKey(const QString &guidLower)
{
    if (guidLower.size() != 32) {
        return guidLower;
    }
    QString zeroed = guidLower;
    zeroed[4] = QLatin1Char('0');
    zeroed[5] = QLatin1Char('0');
    zeroed[6] = QLatin1Char('0');
    zeroed[7] = QLatin1Char('0');
    return zeroed;
}

bool hasZeroCrc(const QString &guidLower)
{
    return guidLower.size() == 32
        && guidLower.at(4) == QLatin1Char('0')
        && guidLower.at(5) == QLatin1Char('0')
        && guidLower.at(6) == QLatin1Char('0')
        && guidLower.at(7) == QLatin1Char('0');
}

bool isMappingLineApplicableToWindows(const QByteArray &line)
{
    // If a "platform:<name>" field is present, accept only Windows (case-insensitive).
    // Lines omitting "platform:" are accepted as platform-agnostic local user entries.
    int pos = 0;
    const int len = line.size();
    while (pos < len) {
        int nextComma = line.indexOf(',', pos);
        if (nextComma < 0) {
            nextComma = len;
        }
        const QByteArray field = line.mid(pos, nextComma - pos).trimmed();
        if (field.size() > 9
            && qstrnicmp(field.constData(), "platform:", 9) == 0) {
            const QByteArray plat = field.mid(9).trimmed();
            return (plat.size() == 7 && qstrnicmp(plat.constData(), "Windows", 7) == 0);
        }
        pos = nextComma + 1;
    }
    return true;
}

void collectCurrentSdlMappingGuids(QSet<QString> &exactGuids, QSet<QString> &zeroCrcGuids)
{
    exactGuids.clear();
    zeroCrcGuids.clear();
    int mappingCount = 0;
    char **mappings = SDL_GetGamepadMappings(&mappingCount);
    if (mappings == nullptr) {
        return;
    }
    for (int i = 0; i < mappingCount; ++i) {
        const char *entry = mappings[i];
        if (entry == nullptr) {
            continue;
        }
        const QByteArray raw(entry);
        const int comma = raw.indexOf(',');
        if (comma != 32) {
            continue;
        }
        const QByteArray guidBytes = raw.left(32);
        if (!isValid32HexGuid(guidBytes)) {
            continue;
        }
        const QString guidLower = QString::fromLatin1(guidBytes).toLower();
        exactGuids.insert(guidLower);
        zeroCrcGuids.insert(toZeroCrcGuidKey(guidLower));
    }
    SDL_free(mappings);
}

qreal normalizeAxisValue(Sint16 rawValue)
{
    return qBound<qreal>(-1.0, static_cast<qreal>(rawValue) / 32767.0, 1.0);
}

QString utf8OrEmpty(const char *str)
{
    return (str != nullptr) ? QString::fromUtf8(str) : QString();
}

} // namespace

QkmGamepadManager::QkmGamepadManager(QObject *parent)
    : QObject(parent)
{
    m_currentPollIntervalMs = QKeyMapperConstants::GAMEPAD_POLL_INTERVAL_NO_DEVICE_MS;
#ifdef DEBUG_LOGOUT_ON
    m_pollIntervalSamplesUs.reserve(kPollIntervalSampleCapacity);
#endif
}

QkmGamepadManager::~QkmGamepadManager()
{
    stopAndCloseAll();
}

bool QkmGamepadManager::initializeSdlOnMainThread()
{
    if (sdlInitFlag().loadAcquire() != 0) {
        return true;
    }

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS, "auto");

    const bool ok = SDL_Init(SDL_INIT_GAMEPAD);
    if (!ok) {
#ifdef DEBUG_LOGOUT_ON
        qWarning().noquote() << "[QkmGamepadManager] SDL_Init(SDL_INIT_GAMEPAD) failed:" << utf8OrEmpty(SDL_GetError());
#endif
        return false;
    }

    sdlInitFlag().storeRelease(1);
#ifdef DEBUG_LOGOUT_ON
    qDebug().noquote() << "[QkmGamepadManager] SDL3 initialized (version"
                       << SDL_VERSIONNUM_MAJOR(SDL_GetVersion()) << "."
                       << SDL_VERSIONNUM_MINOR(SDL_GetVersion()) << "."
                       << SDL_VERSIONNUM_MICRO(SDL_GetVersion()) << ")";
#endif

    // Layer 2: Bundled mdqinc/SDL_GameControllerDB Windows supplemental mappings.
    // Supplement-only: never overrides any GUID already in SDL3's built-in database.
    const MappingLoadStats bundledStats = loadGamepadMappingsFromPath(
        bundledCommunityDatabaseResourcePath(), /*supplementOnly=*/true);

    // Layer 3: Optional external user database (<AppDir>/gamepad/gamecontrollerdb.txt).
    // Highest precedence: can add new mappings and override built-in/bundled mappings.
    MappingLoadStats externalStats;
    const QString externalPath = externalUserDatabaseFilePath();
    if (!externalPath.isEmpty()) {
        externalStats = loadGamepadMappingsFromPath(externalPath, /*supplementOnly=*/false);
    }

    {
        QMutexLocker locker(&snapshotMutex());
        bundledDbStatsStorage() = bundledStats;
        externalDbStatsStorage() = externalStats;
    }

#ifdef DEBUG_LOGOUT_ON
    qInfo().nospace().noquote()
        << "[QkmGamepadManager] Bundled community DB: found=" << (bundledStats.fileFound ? 1 : 0)
        << ", added=" << bundledStats.addedCount
        << ", updated=" << bundledStats.updatedCount
        << ", skippedExisting=" << bundledStats.skippedExistingCount
        << ", skippedOtherPlatform=" << bundledStats.skippedOtherPlatformCount
        << ", skippedInvalid=" << bundledStats.skippedInvalidCount;
    qInfo().nospace().noquote()
        << "[QkmGamepadManager] External user DB (" << externalPath << "): found="
        << (externalStats.fileFound ? 1 : 0)
        << ", added=" << externalStats.addedCount
        << ", updated=" << externalStats.updatedCount
        << ", skippedOtherPlatform=" << externalStats.skippedOtherPlatformCount
        << ", skippedInvalid=" << externalStats.skippedInvalidCount;
#endif
    return true;
}

void QkmGamepadManager::shutdownSdlOnMainThread()
{
    {
        QMutexLocker locker(&snapshotMutex());
        snapshotStorage().clear();
        bundledDbStatsStorage() = MappingLoadStats();
        externalDbStatsStorage() = MappingLoadStats();
    }

    if (sdlInitFlag().testAndSetOrdered(1, 0)) {
        SDL_Quit();
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "[QkmGamepadManager] SDL3 shut down cleanly.";
#endif
    }
}

bool QkmGamepadManager::isSdlInitialized()
{
    return sdlInitFlag().loadAcquire() != 0;
}

QString QkmGamepadManager::bundledCommunityDatabaseResourcePath()
{
    return QStringLiteral(":/gamepad/gamecontrollerdb_windows.txt");
}

QString QkmGamepadManager::externalUserDatabaseFilePath()
{
    if (QCoreApplication::instance() == Q_NULLPTR) {
        return QString();
    }
    return QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("gamepad/gamecontrollerdb.txt"));
}

QkmGamepadManager::MappingLoadStats QkmGamepadManager::loadGamepadMappingsFromPath(
    const QString &path, bool supplementOnly)
{
    MappingLoadStats stats;
    if (!isSdlInitialized() || path.isEmpty()) {
        return stats;
    }

    const bool isQtResource = path.startsWith(QLatin1Char(':'));
    if (!isQtResource) {
        const QFileInfo fi(path);
        if (!fi.exists() || !fi.isFile()) {
            return stats;
        }
        stats.fileFound = true;
        if (fi.size() > kMaxExternalMappingFileBytes) {
#ifdef DEBUG_LOGOUT_ON
            qWarning().noquote() << "[QkmGamepadManager] Ignoring oversized external gamepad DB ("
                                 << fi.size() << "bytes):" << path;
#endif
            stats.skippedInvalidCount = 1;
            return stats;
        }
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return stats;
    }
    stats.fileFound = true;
    const QByteArray content = file.readAll();
    file.close();

    QSet<QString> existingExactGuids;
    QSet<QString> existingZeroCrcGuids;
    if (supplementOnly) {
        collectCurrentSdlMappingGuids(existingExactGuids, existingZeroCrcGuids);
    }

    int pos = 0;
    const int totalLen = content.size();
    // Strip optional UTF-8 BOM (common when users edit with Windows Notepad).
    if (totalLen >= 3
        && static_cast<unsigned char>(content.at(0)) == 0xEF
        && static_cast<unsigned char>(content.at(1)) == 0xBB
        && static_cast<unsigned char>(content.at(2)) == 0xBF) {
        pos = 3;
    }

    while (pos < totalLen) {
        int lineEnd = content.indexOf('\n', pos);
        if (lineEnd < 0) {
            lineEnd = totalLen;
        }
        const QByteArray line = content.mid(pos, lineEnd - pos).trimmed();
        pos = lineEnd + 1;

        if (line.isEmpty() || line.startsWith('#')) {
            continue;
        }

        const int firstComma = line.indexOf(',');
        const int secondComma = (firstComma > 0) ? line.indexOf(',', firstComma + 1) : -1;
        if (firstComma <= 0 || secondComma <= firstComma + 1 || secondComma >= line.size() - 1) {
            ++stats.skippedInvalidCount;
            continue;
        }

        if (!isMappingLineApplicableToWindows(line)) {
            ++stats.skippedOtherPlatformCount;
            continue;
        }

        if (supplementOnly) {
            const QByteArray guidBytes = line.left(firstComma).trimmed();
            if (!isValid32HexGuid(guidBytes)) {
                ++stats.skippedInvalidCount;
                continue;
            }
            const QString guidLower = QString::fromLatin1(guidBytes).toLower();
            if (existingExactGuids.contains(guidLower)
                || (hasZeroCrc(guidLower) && existingZeroCrcGuids.contains(guidLower))) {
                ++stats.skippedExistingCount;
                continue;
            }

            const int addResult = SDL_AddGamepadMapping(line.constData());
            if (addResult > 0) {
                ++stats.addedCount;
                existingExactGuids.insert(guidLower);
                existingZeroCrcGuids.insert(toZeroCrcGuidKey(guidLower));
            } else if (addResult == 0) {
                // Defensive: SDL matched an existing entry despite our GUID pre-check.
                ++stats.updatedCount;
            } else {
                ++stats.skippedInvalidCount;
            }
        } else {
            const int addResult = SDL_AddGamepadMapping(line.constData());
            if (addResult > 0) {
                ++stats.addedCount;
            } else if (addResult == 0) {
                ++stats.updatedCount;
            } else {
                ++stats.skippedInvalidCount;
            }
        }
    }

    return stats;
}

QkmGamepadManager::MappingLoadStats QkmGamepadManager::lastBundledDatabaseStats()
{
    QMutexLocker locker(&snapshotMutex());
    return bundledDbStatsStorage();
}

QkmGamepadManager::MappingLoadStats QkmGamepadManager::lastExternalDatabaseStats()
{
    QMutexLocker locker(&snapshotMutex());
    return externalDbStatsStorage();
}

QList<QkmGamepadDevice> QkmGamepadManager::deviceSnapshots()
{
    QMutexLocker locker(&snapshotMutex());
    return snapshotStorage();
}

int QkmGamepadManager::mapSdlGamepadButton(int sdlGamepadButton)
{
    // U1 = B: unified SDL3 physical diamond face-button semantics.
    switch (sdlGamepadButton) {
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return 0;   // CONTROLLER_BUTTON_A
    case SDL_GAMEPAD_BUTTON_EAST:
        return 1;   // CONTROLLER_BUTTON_B
    case SDL_GAMEPAD_BUTTON_WEST:
        return 2;   // CONTROLLER_BUTTON_X
    case SDL_GAMEPAD_BUTTON_NORTH:
        return 3;   // CONTROLLER_BUTTON_Y
    case SDL_GAMEPAD_BUTTON_BACK:
        return 4;   // CONTROLLER_BUTTON_BACK
    case SDL_GAMEPAD_BUTTON_GUIDE:
        return 5;   // CONTROLLER_BUTTON_GUIDE
    case SDL_GAMEPAD_BUTTON_START:
        return 6;   // CONTROLLER_BUTTON_START
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:
        return 7;   // CONTROLLER_BUTTON_LEFTSTICK
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        return 8;   // CONTROLLER_BUTTON_RIGHTSTICK
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return 9;   // CONTROLLER_BUTTON_LEFTSHOULDER
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return 10;  // CONTROLLER_BUTTON_RIGHTSHOULDER
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return 11;  // CONTROLLER_BUTTON_DPAD_UP
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return 12;  // CONTROLLER_BUTTON_DPAD_DOWN
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return 13;  // CONTROLLER_BUTTON_DPAD_LEFT
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return 14;  // CONTROLLER_BUTTON_DPAD_RIGHT
    case SDL_GAMEPAD_BUTTON_MISC1:
        return 15;  // CONTROLLER_BUTTON_MISC1
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1:
        return 16;  // CONTROLLER_BUTTON_PADDLE1
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1:
        return 17;  // CONTROLLER_BUTTON_PADDLE2
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2:
        return 18;  // CONTROLLER_BUTTON_PADDLE3
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2:
        return 19;  // CONTROLLER_BUTTON_PADDLE4
    case SDL_GAMEPAD_BUTTON_TOUCHPAD:
        return 20;  // CONTROLLER_BUTTON_TOUCHPAD
    default:
        return -1;
    }
}

int QkmGamepadManager::mapSdlGamepadAxis(int sdlGamepadAxis)
{
    switch (sdlGamepadAxis) {
    case SDL_GAMEPAD_AXIS_LEFTX:
        return QKeyMapperConstants::JOYSTICK_AXIS_LS_HORIZONTAL;
    case SDL_GAMEPAD_AXIS_LEFTY:
        return QKeyMapperConstants::JOYSTICK_AXIS_LS_VERTICAL;
    case SDL_GAMEPAD_AXIS_RIGHTX:
        return QKeyMapperConstants::JOYSTICK_AXIS_RS_HORIZONTAL;
    case SDL_GAMEPAD_AXIS_RIGHTY:
        return QKeyMapperConstants::JOYSTICK_AXIS_RS_VERTICAL;
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
        return QKeyMapperConstants::JOYSTICK_AXIS_LT_BUTTON;
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
        return QKeyMapperConstants::JOYSTICK_AXIS_RT_BUTTON;
    default:
        return -1;
    }
}

int QkmGamepadManager::mapSdlJoystickHatAngle(quint8 sdlHatValue)
{
    switch (sdlHatValue) {
    case SDL_HAT_UP:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_UP;
    case SDL_HAT_RIGHTUP:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_R_UP;
    case SDL_HAT_RIGHT:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_RIGHT;
    case SDL_HAT_RIGHTDOWN:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_R_DOWN;
    case SDL_HAT_DOWN:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_DOWN;
    case SDL_HAT_LEFTDOWN:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_L_DOWN;
    case SDL_HAT_LEFT:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_LEFT;
    case SDL_HAT_LEFTUP:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_L_UP;
    default:
        return QKeyMapperConstants::JOYSTICK_POV_ANGLE_RELEASE;
    }
}

QkmGamepadPowerLevel QkmGamepadManager::mapPowerLevel(int connectionState, int powerState, int percent)
{
    if (connectionState == static_cast<int>(SDL_JOYSTICK_CONNECTION_WIRED)
        || powerState == static_cast<int>(SDL_POWERSTATE_NO_BATTERY)) {
        return QkmGamepadPowerLevel::Wired;
    }
    if (powerState == static_cast<int>(SDL_POWERSTATE_CHARGED)) {
        return QkmGamepadPowerLevel::Full;
    }
    if (percent >= 0) {
        // SDL 3.4.22 maps XInput/RAWINPUT 4-level battery states to 10/40/70/100%.
        if (percent <= 10) {
            return QkmGamepadPowerLevel::Empty;
        }
        if (percent <= 40) {
            return QkmGamepadPowerLevel::Low;
        }
        if (percent <= 70) {
            return QkmGamepadPowerLevel::Medium;
        }
        return QkmGamepadPowerLevel::Full;
    }
    if (powerState == static_cast<int>(SDL_POWERSTATE_CHARGING)) {
        return QkmGamepadPowerLevel::Medium;
    }
    return QkmGamepadPowerLevel::Unknown;
}

quint64 QkmGamepadManager::nanosecondsToMilliseconds(quint64 timestampNs)
{
    return timestampNs / 1000000ULL;
}

int QkmGamepadManager::computePollIntervalMs(bool hasEffectiveDevice, bool mappingActive)
{
    if (!hasEffectiveDevice) {
        return QKeyMapperConstants::GAMEPAD_POLL_INTERVAL_NO_DEVICE_MS;
    }
    return mappingActive
        ? QKeyMapperConstants::GAMEPAD_POLL_INTERVAL_ACTIVE_MS
        : QKeyMapperConstants::GAMEPAD_POLL_INTERVAL_IDLE_MS;
}

void QkmGamepadManager::SensorFramePairer::reset()
{
    hasPendingGyro = false;
    pendingGyro[0] = 0.0f;
    pendingGyro[1] = 0.0f;
    pendingGyro[2] = 0.0f;
    pendingGyroTimestampNs = 0;
    pendingGyroPollAge = 0;

    hasLastAccel = false;
    lastAccel[0] = 0.0f;
    lastAccel[1] = 0.0f;
    lastAccel[2] = 0.0f;
    lastAccelTimestampNs = 0;

    lastEmittedTimestampNs = 0;
}

int QkmGamepadManager::SensorFramePairer::feedAccel(
    float ax, float ay, float az, quint64 timestampNs,
    QkmGamepadSensorEvent &outFrame)
{
    if (timestampNs == 0) {
        return 0;
    }
    if (hasLastAccel && timestampNs <= lastAccelTimestampNs) {
        // Ignore duplicate or out-of-order / backward ACCEL sample so first-seen gravity reference is preserved.
        return 0;
    }

    int emitted = 0;
    if (hasPendingGyro) {
        if (timestampNs == pendingGyroTimestampNs) {
            // Exact same-timestamp match (SDL3 HIDAPI GYRO-first then ACCEL order).
            outFrame.gyroX = pendingGyro[0];
            outFrame.gyroY = pendingGyro[1];
            outFrame.gyroZ = pendingGyro[2];
            outFrame.accelX = ax;
            outFrame.accelY = ay;
            outFrame.accelZ = az;
            outFrame.timestampNs = timestampNs;
            outFrame.sensorType = QkmGamepadSensorType::Gyro;
            lastEmittedTimestampNs = timestampNs;
            hasPendingGyro = false;
            pendingGyroTimestampNs = 0;
            pendingGyroPollAge = 0;
            emitted = 1;
        } else if (timestampNs > pendingGyroTimestampNs) {
            // A newer ACCEL arrived before any ACCEL matched the older pending GYRO:
            // flush the older GYRO with the previous ACCEL before updating lastAccel.
            outFrame.gyroX = pendingGyro[0];
            outFrame.gyroY = pendingGyro[1];
            outFrame.gyroZ = pendingGyro[2];
            outFrame.accelX = hasLastAccel ? lastAccel[0] : 0.0f;
            outFrame.accelY = hasLastAccel ? lastAccel[1] : 0.0f;
            outFrame.accelZ = hasLastAccel ? lastAccel[2] : 0.0f;
            outFrame.timestampNs = pendingGyroTimestampNs;
            outFrame.sensorType = QkmGamepadSensorType::Gyro;
            lastEmittedTimestampNs = pendingGyroTimestampNs;
            hasPendingGyro = false;
            pendingGyroTimestampNs = 0;
            pendingGyroPollAge = 0;
            emitted = 1;
        }
    }

    lastAccel[0] = ax;
    lastAccel[1] = ay;
    lastAccel[2] = az;
    lastAccelTimestampNs = timestampNs;
    hasLastAccel = true;
    return emitted;
}

int QkmGamepadManager::SensorFramePairer::feedGyro(
    float gx, float gy, float gz, quint64 timestampNs,
    bool deviceHasAccel, const float fallbackAccel[3], bool hasFallbackAccel,
    QkmGamepadSensorEvent outFrames[2])
{
    if (timestampNs == 0) {
        return 0;
    }
    if (lastEmittedTimestampNs != 0 && timestampNs <= lastEmittedTimestampNs) {
        // Ignore duplicate or backward GYRO timestamps.
        return 0;
    }
    if (hasPendingGyro && timestampNs <= pendingGyroTimestampNs) {
        // Ignore duplicate or backward GYRO relative to pending sample.
        return 0;
    }

    int emitted = 0;
    const auto resolveFallbackAccel = [this, fallbackAccel, hasFallbackAccel](float out[3]) {
        if (hasLastAccel) {
            out[0] = lastAccel[0];
            out[1] = lastAccel[1];
            out[2] = lastAccel[2];
        } else if (hasFallbackAccel && fallbackAccel != nullptr) {
            out[0] = fallbackAccel[0];
            out[1] = fallbackAccel[1];
            out[2] = fallbackAccel[2];
        } else {
            out[0] = 0.0f;
            out[1] = 0.0f;
            out[2] = 0.0f;
        }
    };

    // If an older GYRO was waiting for its ACCEL and a newer GYRO arrived, flush the older GYRO first.
    if (hasPendingGyro) {
        float acc[3] = {0.0f, 0.0f, 0.0f};
        resolveFallbackAccel(acc);
        outFrames[emitted].gyroX = pendingGyro[0];
        outFrames[emitted].gyroY = pendingGyro[1];
        outFrames[emitted].gyroZ = pendingGyro[2];
        outFrames[emitted].accelX = acc[0];
        outFrames[emitted].accelY = acc[1];
        outFrames[emitted].accelZ = acc[2];
        outFrames[emitted].timestampNs = pendingGyroTimestampNs;
        outFrames[emitted].sensorType = QkmGamepadSensorType::Gyro;
        lastEmittedTimestampNs = pendingGyroTimestampNs;
        hasPendingGyro = false;
        pendingGyroTimestampNs = 0;
        pendingGyroPollAge = 0;
        ++emitted;
    }

    if (!deviceHasAccel) {
        outFrames[emitted].gyroX = gx;
        outFrames[emitted].gyroY = gy;
        outFrames[emitted].gyroZ = gz;
        outFrames[emitted].accelX = 0.0f;
        outFrames[emitted].accelY = 0.0f;
        outFrames[emitted].accelZ = 0.0f;
        outFrames[emitted].timestampNs = timestampNs;
        outFrames[emitted].sensorType = QkmGamepadSensorType::Gyro;
        lastEmittedTimestampNs = timestampNs;
        ++emitted;
        return emitted;
    }

    if (hasLastAccel && lastAccelTimestampNs >= timestampNs) {
        // Exact same-timestamp match (ACCEL arrived before GYRO) or ACCEL already ahead:
        // emit immediately with the latest ACCEL without stalling for an older ACCEL that cannot arrive.
        outFrames[emitted].gyroX = gx;
        outFrames[emitted].gyroY = gy;
        outFrames[emitted].gyroZ = gz;
        outFrames[emitted].accelX = lastAccel[0];
        outFrames[emitted].accelY = lastAccel[1];
        outFrames[emitted].accelZ = lastAccel[2];
        outFrames[emitted].timestampNs = timestampNs;
        outFrames[emitted].sensorType = QkmGamepadSensorType::Gyro;
        lastEmittedTimestampNs = timestampNs;
        ++emitted;
        return emitted;
    }

    // Wait briefly for the matching ACCEL with identical sensor_timestamp (SDL3 HIDAPI order).
    hasPendingGyro = true;
    pendingGyro[0] = gx;
    pendingGyro[1] = gy;
    pendingGyro[2] = gz;
    pendingGyroTimestampNs = timestampNs;
    pendingGyroPollAge = 0;
    return emitted;
}

bool QkmGamepadManager::SensorFramePairer::flushIfAged(
    int maxPollAge, const float fallbackAccel[3], bool hasFallbackAccel,
    QkmGamepadSensorEvent &outFrame)
{
    if (!hasPendingGyro) {
        return false;
    }
    if (pendingGyroPollAge < maxPollAge) {
        ++pendingGyroPollAge;
        return false;
    }

    float acc[3] = {0.0f, 0.0f, 0.0f};
    if (hasLastAccel) {
        acc[0] = lastAccel[0];
        acc[1] = lastAccel[1];
        acc[2] = lastAccel[2];
    } else if (hasFallbackAccel && fallbackAccel != nullptr) {
        acc[0] = fallbackAccel[0];
        acc[1] = fallbackAccel[1];
        acc[2] = fallbackAccel[2];
    }

    outFrame.gyroX = pendingGyro[0];
    outFrame.gyroY = pendingGyro[1];
    outFrame.gyroZ = pendingGyro[2];
    outFrame.accelX = acc[0];
    outFrame.accelY = acc[1];
    outFrame.accelZ = acc[2];
    outFrame.timestampNs = pendingGyroTimestampNs;
    outFrame.sensorType = QkmGamepadSensorType::Gyro;
    lastEmittedTimestampNs = pendingGyroTimestampNs;
    hasPendingGyro = false;
    pendingGyroTimestampNs = 0;
    pendingGyroPollAge = 0;
    return true;
}

void QkmGamepadManager::setVirtualGamepadDetector(VirtualGamepadDetector detector)
{
    m_virtualGamepadDetector = std::move(detector);
}

void QkmGamepadManager::setAcceptVirtualGamepadInput(bool accept)
{
    if (m_acceptVirtualGamepadInput == accept) {
        return;
    }
    m_acceptVirtualGamepadInput = accept;
    refreshAdaptivePollInterval();
}

void QkmGamepadManager::setMappingActive(bool active)
{
    if (m_mappingActive == active) {
        return;
    }
    m_mappingActive = active;
    refreshAdaptivePollInterval();
#ifdef DEBUG_LOGOUT_ON
    if (!active && m_diagStats.pollCount > 0) {
        logDiagnosticsSummary("mapping_stopped");
    }
#endif
}

void QkmGamepadManager::setSensorsEnabled(bool enabled)
{
    m_sensorsRequested = enabled;
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        applySensorState(it.value());
    }
}

bool QkmGamepadManager::toggleDeviceSensorDisabled(quint32 instanceId)
{
    auto it = m_devices.find(instanceId);
    if (it == m_devices.end()) {
        return false;
    }

    InternalDevice &dev = it.value();
    if (dev.info.blacklisted || !dev.info.hasGyro || dev.gamepad == Q_NULLPTR) {
        return false;
    }

    dev.info.sensorDisabled = !dev.info.sensorDisabled;
    applySensorState(dev);
    publishSnapshots(m_devices);
    emit deviceUpdated(dev.info);
    return true;
}

void QkmGamepadManager::startPolling()
{
    if (m_pollingActive) {
        return;
    }
    if (!isSdlInitialized()) {
        return;
    }

    if (m_pollTimer == Q_NULLPTR) {
        m_pollTimer = new QTimer(this);
        m_pollTimer->setTimerType(Qt::PreciseTimer);
        QObject::connect(m_pollTimer, &QTimer::timeout, this, &QkmGamepadManager::onPollTimeout);
    }

    m_pollingActive = true;
    m_reconcileTimer.start();
    m_wallJumpTimer.start();
#ifdef DEBUG_LOGOUT_ON
    m_hasLastPollTime = false;
    m_diagSummaryTimer.start();
#endif

    // Initial reconciliation picks up devices connected before the worker loop started.
    reconcileDevicesNow();
    refreshAdaptivePollInterval();
    m_pollTimer->setInterval(m_currentPollIntervalMs);
    m_pollTimer->start();
}

void QkmGamepadManager::stopPolling()
{
    m_pollingActive = false;
    m_backlogScheduled = false;
    m_reconcilePending = false;
    m_consecutiveBacklogPolls = 0;
    if (m_pollTimer != Q_NULLPTR) {
        m_pollTimer->stop();
    }
}

void QkmGamepadManager::stopAndCloseAll()
{
    stopPolling();
    m_sensorsRequested = false;

#ifdef DEBUG_LOGOUT_ON
    if (m_diagStats.pollCount > 0) {
        logDiagnosticsSummary("shutdown");
    }
#endif

    const QList<quint32> openIds = m_devices.keys();
    for (quint32 instanceId : openIds) {
        closeDevice(instanceId, /*emitRemoved=*/false);
    }
    m_devices.clear();
    publishSnapshots(m_devices);
}

void QkmGamepadManager::pollNow()
{
    if (!isSdlInitialized()) {
        return;
    }
    pollInternal(/*callUpdateJoysticks=*/true);
}

void QkmGamepadManager::reconcileDevicesNow()
{
    if (!isSdlInitialized()) {
        return;
    }

#ifdef DEBUG_LOGOUT_ON
    ++m_diagStats.reconcileCount;
#endif

    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    if (ids == nullptr) {
        // Never misinterpret an SDL_GetJoysticks failure as all devices removed.
#ifdef DEBUG_LOGOUT_ON
        ++m_diagStats.reconcileFailureCount;
        qWarning().noquote() << "[QkmGamepadManager] SDL_GetJoysticks failed during reconcile:" << utf8OrEmpty(SDL_GetError());
#endif
        return;
    }

    QSet<quint32> presentIds;
    presentIds.reserve(count);
    for (int i = 0; i < count; ++i) {
        if (ids[i] != 0) {
            presentIds.insert(static_cast<quint32>(ids[i]));
        }
    }
    SDL_free(ids);

    bool snapshotChanged = false;
    QList<QkmGamepadDevice> updatedDevices;

    // Remove devices that disappeared without a delivered REMOVED event.
    const QList<quint32> existingIds = m_devices.keys();
    for (quint32 existingId : existingIds) {
        if (!presentIds.contains(existingId)) {
            closeDevice(existingId, /*emitRemoved=*/true);
            snapshotChanged = true;
        }
    }

    // Open newly present devices and refresh dynamic properties on existing devices.
    for (quint32 presentId : std::as_const(presentIds)) {
        auto it = m_devices.find(presentId);
        if (it == m_devices.end()) {
            if (openDevice(presentId, /*emitBaseline=*/true)) {
                snapshotChanged = true;
            }
        } else {
            InternalDevice &dev = it.value();
            const int oldPlayerIndex = dev.info.playerIndex;
            const QkmGamepadPowerLevel oldPower = dev.info.powerLevel;
            const int oldPercent = dev.info.powerPercent;

            SDL_Joystick *js = activeJoystickHandle(dev);
            if (js != nullptr) {
                dev.info.playerIndex = (dev.gamepad != nullptr)
                    ? SDL_GetGamepadPlayerIndex(dev.gamepad)
                    : SDL_GetJoystickPlayerIndex(js);
                int percent = -1;
                const SDL_PowerState powerState = SDL_GetJoystickPowerInfo(js, &percent);
                const SDL_JoystickConnectionState connState = SDL_GetJoystickConnectionState(js);
                dev.info.powerPercent = percent;
                dev.info.powerLevel = mapPowerLevel(static_cast<int>(connState), static_cast<int>(powerState), percent);
            }

            const bool rawTriggerChanged = (!dev.info.isGamepad
                && (!dev.rawLtCal.probedInitial || !dev.rawRtCal.probedInitial))
                ? probeRawTriggerRestState(dev)
                : false;

            if (dev.info.playerIndex != oldPlayerIndex
                || dev.info.powerLevel != oldPower
                || dev.info.powerPercent != oldPercent
                || rawTriggerChanged) {
                snapshotChanged = true;
                updatedDevices.append(dev.info);
            }
        }
    }

    // A8: publish the complete updated snapshot before notifying direct observers via deviceUpdated().
    if (snapshotChanged) {
        publishSnapshots(m_devices);
        refreshAdaptivePollInterval();
    }

    for (const QkmGamepadDevice &updated : std::as_const(updatedDevices)) {
        emit deviceUpdated(updated);
    }
}

void QkmGamepadManager::onPollTimeout()
{
    if (!m_pollingActive || !isSdlInitialized()) {
        return;
    }

#ifdef DEBUG_LOGOUT_ON
    if (m_hasLastPollTime) {
        const qint64 elapsedUs = m_lastPollTimer.nsecsElapsed() / 1000;
        if (elapsedUs >= 0) {
            recordPollIntervalUs(static_cast<quint64>(elapsedUs));
        }
    }
    m_lastPollTimer.restart();
    m_hasLastPollTime = true;
#endif

    pollInternal(/*callUpdateJoysticks=*/true);
}

void QkmGamepadManager::drainBacklog()
{
    m_backlogScheduled = false;
    if (!m_pollingActive || !isSdlInitialized()) {
        return;
    }
    pollInternal(/*callUpdateJoysticks=*/false);
}

SDL_Joystick *QkmGamepadManager::activeJoystickHandle(const InternalDevice &dev)
{
    return (dev.gamepad != nullptr) ? SDL_GetGamepadJoystick(dev.gamepad) : dev.rawJoystick;
}

void QkmGamepadManager::publishSnapshots(const QHash<quint32, InternalDevice> &devices)
{
    QList<QkmGamepadDevice> list;
    list.reserve(devices.size());
    for (auto it = devices.cbegin(); it != devices.cend(); ++it) {
        list.append(it.value().info);
    }
    std::sort(list.begin(), list.end(), [](const QkmGamepadDevice &a, const QkmGamepadDevice &b) {
        const bool aValidPlayer = (a.playerIndex >= QKeyMapperConstants::JOYSTICK_PLAYER_INDEX_MIN
            && a.playerIndex <= QKeyMapperConstants::JOYSTICK_PLAYER_INDEX_MAX);
        const bool bValidPlayer = (b.playerIndex >= QKeyMapperConstants::JOYSTICK_PLAYER_INDEX_MIN
            && b.playerIndex <= QKeyMapperConstants::JOYSTICK_PLAYER_INDEX_MAX);
        if (aValidPlayer != bValidPlayer) {
            return aValidPlayer;
        }
        if (aValidPlayer && a.playerIndex != b.playerIndex) {
            return a.playerIndex < b.playerIndex;
        }
        return a.instanceId < b.instanceId;
    });

    QMutexLocker locker(&snapshotMutex());
    snapshotStorage() = std::move(list);
}

bool QkmGamepadManager::queryFallbackAccel(const InternalDevice &dev, float outAccel[3])
{
    if (!dev.info.hasAccel || dev.gamepad == nullptr || outAccel == nullptr) {
        return false;
    }
    float rawAccel[3] = {0.0f, 0.0f, 0.0f};
    if (!SDL_GetGamepadSensorData(dev.gamepad, SDL_SENSOR_ACCEL, rawAccel, 3)) {
        return false;
    }
    outAccel[0] = rawAccel[0] * kAccelToGs;
    outAccel[1] = rawAccel[1] * kAccelToGs;
    outAccel[2] = rawAccel[2] * kAccelToGs;
    return true;
}

void QkmGamepadManager::RawTriggerAxisCalibration::reset()
{
    probedInitial = false;
    confirmedNegOne = false;
    confirmedZero = false;
    restNearZero = false;
    zeroSettleAnchor = 0.0;
    zeroSettlePolls = 0;
}

bool QkmGamepadManager::RawTriggerAxisCalibration::observeInitial(qreal initVal)
{
    const bool prevRestNearZero = restNearZero;
    probedInitial = true;
    confirmedNegOne = false;
    confirmedZero = false;
    zeroSettlePolls = 0;
    if (initVal <= kRawTriggerNegOneThreshold) {
        confirmedNegOne = true;
        restNearZero = false;
    } else if (std::fabs(initVal) <= kRawTriggerZeroRestBand) {
        // Tentative zero-centered rest until settled across kRawTriggerZeroSettlePolls main polls.
        restNearZero = true;
        zeroSettleAnchor = initVal;
    } else {
        // Deflected initial value (e.g. plugged in pressed/held): keep legacy default until rest is observed.
        restNearZero = false;
    }
    return (restNearZero != prevRestNearZero);
}

bool QkmGamepadManager::RawTriggerAxisCalibration::observeSample(qreal val)
{
    if (confirmedNegOne || confirmedZero) {
        return false;
    }
    if (val <= kRawTriggerNegOneThreshold) {
        confirmedNegOne = true;
        zeroSettlePolls = 0;
        if (restNearZero) {
            restNearZero = false;
            return true;
        }
        return false;
    }
    if (std::fabs(val) > kRawTriggerZeroRestBand) {
        zeroSettlePolls = 0;
    }
    return false;
}

bool QkmGamepadManager::RawTriggerAxisCalibration::observePollTick(qreal currentVal)
{
    if (!probedInitial || confirmedNegOne || confirmedZero) {
        return false;
    }
    if (currentVal <= kRawTriggerNegOneThreshold) {
        confirmedNegOne = true;
        zeroSettlePolls = 0;
        if (restNearZero) {
            restNearZero = false;
            return true;
        }
        return false;
    }
    if (std::fabs(currentVal) <= kRawTriggerZeroRestBand) {
        if (zeroSettlePolls == 0 || std::fabs(currentVal - zeroSettleAnchor) > kRawTriggerZeroSettleDelta) {
            zeroSettleAnchor = currentVal;
            zeroSettlePolls = 1;
        } else {
            ++zeroSettlePolls;
            if (zeroSettlePolls >= kRawTriggerZeroSettlePolls) {
                confirmedZero = true;
                if (!restNearZero) {
                    restNearZero = true;
                    return true;
                }
                return false;
            }
        }
    } else {
        zeroSettlePolls = 0;
    }
    return false;
}

bool QkmGamepadManager::probeRawTriggerRestState(InternalDevice &dev)
{
    if (dev.gamepad != nullptr || dev.rawJoystick == nullptr) {
        return false;
    }

    bool changed = false;
    Sint16 initVal = 0;
    if (!dev.rawLtCal.probedInitial
        && dev.info.numAxes > QKeyMapperConstants::JOYSTICK_AXIS_LT_BUTTON
        && SDL_GetJoystickAxisInitialState(
            dev.rawJoystick, QKeyMapperConstants::JOYSTICK_AXIS_LT_BUTTON, &initVal)) {
        dev.rawLtCal.observeInitial(normalizeAxisValue(initVal));
        if (dev.info.rawLtRestNearZero != dev.rawLtCal.restNearZero) {
            dev.info.rawLtRestNearZero = dev.rawLtCal.restNearZero;
            changed = true;
        }
    }
    if (!dev.rawRtCal.probedInitial
        && dev.info.numAxes > QKeyMapperConstants::JOYSTICK_AXIS_RT_BUTTON
        && SDL_GetJoystickAxisInitialState(
            dev.rawJoystick, QKeyMapperConstants::JOYSTICK_AXIS_RT_BUTTON, &initVal)) {
        dev.rawRtCal.observeInitial(normalizeAxisValue(initVal));
        if (dev.info.rawRtRestNearZero != dev.rawRtCal.restNearZero) {
            dev.info.rawRtRestNearZero = dev.rawRtCal.restNearZero;
            changed = true;
        }
    }
    return changed;
}

void QkmGamepadManager::updateRawTriggerRestCalibration()
{
    struct PendingReeval
    {
        quint32 instanceId = 0;
        int axis = 0;
        qreal value = 0.0;
    };

    bool snapshotChanged = false;
    QList<PendingReeval> pendingReevals;

    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        InternalDevice &dev = it.value();
        if (dev.gamepad != nullptr || dev.rawJoystick == nullptr) {
            continue;
        }

        if (!dev.rawLtCal.probedInitial || !dev.rawRtCal.probedInitial) {
            if (probeRawTriggerRestState(dev)) {
                snapshotChanged = true;
            }
        }

        auto checkAxis = [&](int axis, RawTriggerAxisCalibration &cal, bool &infoFlag) {
            if (dev.info.numAxes <= axis || !cal.probedInitial || cal.confirmedNegOne || cal.confirmedZero) {
                return;
            }
            const qreal curVal = normalizeAxisValue(SDL_GetJoystickAxis(dev.rawJoystick, axis));
            if (cal.observePollTick(curVal)) {
                infoFlag = cal.restNearZero;
                snapshotChanged = true;
                pendingReevals.append(PendingReeval{dev.info.instanceId, axis, curVal});
            }
        };

        checkAxis(QKeyMapperConstants::JOYSTICK_AXIS_LT_BUTTON, dev.rawLtCal, dev.info.rawLtRestNearZero);
        checkAxis(QKeyMapperConstants::JOYSTICK_AXIS_RT_BUTTON, dev.rawRtCal, dev.info.rawRtRestNearZero);
    }

    if (snapshotChanged) {
        publishSnapshots(m_devices);
    }
    for (const PendingReeval &item : std::as_const(pendingReevals)) {
        auto devIt = m_devices.constFind(item.instanceId);
        if (devIt == m_devices.constEnd()) {
            continue;
        }
        QkmGamepadAxisEvent ev;
        ev.axis = item.axis;
        ev.value = item.value;
        ev.eventType = JoystickEvent;
        ev.device = devIt.value().info;
        emit axisEvent(ev);
    }
}

void QkmGamepadManager::emitPairedSensorFrame(const InternalDevice &dev, QkmGamepadSensorEvent &frame)
{
    frame.device = dev.info;
#ifdef DEBUG_LOGOUT_ON
    ++m_diagStats.sensorSampleCount;
#endif
    emit sensorEvent(frame);
}

void QkmGamepadManager::flushAgedPendingSensors()
{
    if (!m_sensorsRequested) {
        return;
    }
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        InternalDevice &dev = it.value();
        if (!dev.info.isGamepad || dev.info.sensorDisabled || !dev.sensorPairer.hasPendingGyro) {
            continue;
        }
        float fallbackAccel[3] = {0.0f, 0.0f, 0.0f};
        const bool hasFallback = (!dev.sensorPairer.hasLastAccel)
            && queryFallbackAccel(dev, fallbackAccel);
        QkmGamepadSensorEvent flushed;
        if (dev.sensorPairer.flushIfAged(kMaxPendingGyroPollAge, fallbackAccel, hasFallback, flushed)) {
            emitPairedSensorFrame(dev, flushed);
        }
    }
}

void QkmGamepadManager::pollInternal(bool callUpdateJoysticks)
{
    bool reconcileNeeded = false;

    if (callUpdateJoysticks) {
        if (m_wallJumpTimer.isValid() && m_wallJumpTimer.restart() >= kWallJumpReconcileThresholdMs) {
            reconcileNeeded = true;
        }

#ifdef DEBUG_LOGOUT_ON
        QElapsedTimer updateTimer;
        updateTimer.start();
#endif
        SDL_UpdateJoysticks();
#ifdef DEBUG_LOGOUT_ON
        const quint64 updateUs = static_cast<quint64>(qMax<qint64>(0, updateTimer.nsecsElapsed() / 1000));
        ++m_diagStats.pollCount;
        m_diagStats.updateTotalUs += updateUs;
        if (updateUs > m_diagStats.updateMaxUs) {
            m_diagStats.updateMaxUs = updateUs;
        }
#endif
    }

    QElapsedTimer processTimer;
    processTimer.start();

    SDL_Event batch[kEventBatchSize];
    int processedTotal = 0;
    bool hitBacklog = false;
    bool peepFailed = false;

    while (processedTotal < kMaxEventsPerPoll) {
        const int fetched = SDL_PeepEvents(
            batch,
            kEventBatchSize,
            SDL_GETEVENT,
            SDL_EVENT_JOYSTICK_AXIS_MOTION,
            SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED);

        if (fetched < 0) {
#ifdef DEBUG_LOGOUT_ON
            ++m_diagStats.peepErrorCount;
            qWarning().noquote() << "[QkmGamepadManager] SDL_PeepEvents failed:" << utf8OrEmpty(SDL_GetError());
#endif
            peepFailed = true;
            reconcileNeeded = true;
            break;
        }

        if (fetched == 0) {
            break;
        }

        for (int i = 0; i < fetched; ++i) {
            handleSdlEvent(batch[i], reconcileNeeded);
            ++processedTotal;
        }

        if (fetched < kEventBatchSize) {
            break;
        }

        if (processedTotal >= kMaxEventsPerPoll || (processTimer.nsecsElapsed() / 1000) >= kMaxPollBudgetUs) {
            hitBacklog = true;
            break;
        }
    }

    // Bounded fallback flush for any pending GYRO that did not receive a matching ACCEL.
    flushAgedPendingSensors();
    if (callUpdateJoysticks) {
        updateRawTriggerRestCalibration();
    }

#ifdef DEBUG_LOGOUT_ON
    const quint64 processUs = static_cast<quint64>(qMax<qint64>(0, processTimer.nsecsElapsed() / 1000));
    m_diagStats.processTotalUs += processUs;
    if (processUs > m_diagStats.processMaxUs) {
        m_diagStats.processMaxUs = processUs;
    }
    m_diagStats.totalEventsProcessed += static_cast<quint64>(processedTotal);
    if (static_cast<quint64>(processedTotal) > m_diagStats.maxBatchEvents) {
        m_diagStats.maxBatchEvents = static_cast<quint64>(processedTotal);
    }
    if (hitBacklog) {
        ++m_diagStats.backlogHitCount;
    }
#endif

    // Defer destructive device reconciliation while queued SDL events remain unprocessed so tail
    // button/remove events for an unplugged device are delivered in order before closing it.
    // Retain a bounded consecutive-backlog cap and immediate recovery on SDL_PeepEvents failure.
    constexpr int kMaxDeferredBacklogPolls = 8;
    if (reconcileNeeded || !m_reconcileTimer.isValid() || m_reconcileTimer.elapsed() >= kReconcileIntervalMs) {
        m_reconcilePending = true;
    }
    if (hitBacklog) {
        ++m_consecutiveBacklogPolls;
    } else {
        m_consecutiveBacklogPolls = 0;
    }

    if (m_reconcilePending
        && (!hitBacklog || peepFailed || m_consecutiveBacklogPolls >= kMaxDeferredBacklogPolls)) {
        m_reconcilePending = false;
        m_consecutiveBacklogPolls = 0;
        m_reconcileTimer.restart();
        reconcileDevicesNow();
    }

    if (hitBacklog && m_pollingActive && !m_backlogScheduled) {
        m_backlogScheduled = true;
        QMetaObject::invokeMethod(this, &QkmGamepadManager::drainBacklog, Qt::QueuedConnection);
    }

#ifdef DEBUG_LOGOUT_ON
    if (m_diagSummaryTimer.isValid() && m_diagSummaryTimer.elapsed() >= kDiagSummaryIntervalMs) {
        m_diagSummaryTimer.restart();
        if (m_diagStats.pollCount > 0) {
            logDiagnosticsSummary("periodic");
        }
    }
#endif
}

bool QkmGamepadManager::handleSdlEvent(const SDL_Event &event, bool &reconcileNeeded)
{
    switch (event.type) {
    case SDL_EVENT_JOYSTICK_ADDED:
    {
        const quint32 instanceId = static_cast<quint32>(event.jdevice.which);
        if (instanceId == 0) {
            return false;
        }
        if (!m_devices.contains(instanceId)) {
            if (!openDevice(instanceId, /*emitBaseline=*/true)) {
                reconcileNeeded = true;
            }
        }
        return true;
    }

    case SDL_EVENT_JOYSTICK_REMOVED:
    {
        const quint32 instanceId = static_cast<quint32>(event.jdevice.which);
        closeDevice(instanceId, /*emitRemoved=*/true);
        return true;
    }

    case SDL_EVENT_GAMEPAD_ADDED:
    {
        handleGamepadAddedEvent(static_cast<quint32>(event.gdevice.which));
        return true;
    }

    case SDL_EVENT_GAMEPAD_REMOVED:
    {
        handleGamepadRemovedEvent(static_cast<quint32>(event.gdevice.which));
        return true;
    }

    case SDL_EVENT_GAMEPAD_REMAPPED:
    {
        handleGamepadRemappedEvent(static_cast<quint32>(event.gdevice.which));
        reconcileNeeded = true;
        return true;
    }

    case SDL_EVENT_JOYSTICK_BATTERY_UPDATED:
    {
        const quint32 instanceId = static_cast<quint32>(event.jbattery.which);
        auto it = m_devices.find(instanceId);
        if (it == m_devices.end()) {
            reconcileNeeded = true;
            return false;
        }

        InternalDevice &dev = it.value();
        SDL_Joystick *js = activeJoystickHandle(dev);
        const SDL_JoystickConnectionState connState = (js != nullptr)
            ? SDL_GetJoystickConnectionState(js)
            : SDL_JOYSTICK_CONNECTION_UNKNOWN;
        dev.info.powerPercent = event.jbattery.percent;
        dev.info.powerLevel = mapPowerLevel(
            static_cast<int>(connState),
            static_cast<int>(event.jbattery.state),
            event.jbattery.percent);
        publishSnapshots(m_devices);

        QkmGamepadBatteryEvent out;
        out.powerLevel = dev.info.powerLevel;
        out.powerPercent = dev.info.powerPercent;
        out.device = dev.info;
        emit batteryEvent(out);
        return true;
    }

    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
    {
        const quint32 instanceId = static_cast<quint32>(event.gbutton.which);
        auto it = m_devices.constFind(instanceId);
        if (it == m_devices.constEnd()) {
            reconcileNeeded = true;
            return false;
        }
        const int mappedButton = mapSdlGamepadButton(static_cast<int>(event.gbutton.button));
        if (mappedButton < 0) {
            return false;
        }

        QkmGamepadButtonEvent out;
        out.button = mappedButton;
        out.pressed = event.gbutton.down;
        out.eventType = GameControllerEvent;
        out.device = it.value().info;
#ifdef DEBUG_LOGOUT_ON
        ++m_diagStats.buttonEdgeCount;
#endif
        emit buttonEvent(out);
        return true;
    }

    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    {
        const quint32 instanceId = static_cast<quint32>(event.gaxis.which);
        auto it = m_devices.constFind(instanceId);
        if (it == m_devices.constEnd()) {
            reconcileNeeded = true;
            return false;
        }
        const int mappedAxis = mapSdlGamepadAxis(static_cast<int>(event.gaxis.axis));
        if (mappedAxis < 0) {
            return false;
        }

        QkmGamepadAxisEvent out;
        out.axis = mappedAxis;
        out.value = normalizeAxisValue(event.gaxis.value);
        out.eventType = GameControllerEvent;
        out.device = it.value().info;
        emit axisEvent(out);
        return true;
    }

    case SDL_EVENT_GAMEPAD_SENSOR_UPDATE:
    {
        const quint32 instanceId = static_cast<quint32>(event.gsensor.which);
        auto it = m_devices.find(instanceId);
        if (it == m_devices.end()) {
            reconcileNeeded = true;
            return false;
        }

        InternalDevice &dev = it.value();
        if (!dev.info.isGamepad || dev.info.sensorDisabled || !m_sensorsRequested) {
            return false;
        }

        if (event.gsensor.sensor == SDL_SENSOR_ACCEL) {
            QkmGamepadSensorEvent paired;
            const int emitted = dev.sensorPairer.feedAccel(
                event.gsensor.data[0] * kAccelToGs,
                event.gsensor.data[1] * kAccelToGs,
                event.gsensor.data[2] * kAccelToGs,
                static_cast<quint64>(event.gsensor.sensor_timestamp),
                paired);
            if (emitted > 0) {
                emitPairedSensorFrame(dev, paired);
            }
            return true;
        }

        if (event.gsensor.sensor == SDL_SENSOR_GYRO) {
            float fallbackAccel[3] = {0.0f, 0.0f, 0.0f};
            const bool hasFallback = (!dev.sensorPairer.hasLastAccel)
                && queryFallbackAccel(dev, fallbackAccel);
            QkmGamepadSensorEvent outFrames[2];
            const int emitted = dev.sensorPairer.feedGyro(
                event.gsensor.data[0] * kRadToDeg,
                event.gsensor.data[1] * kRadToDeg,
                event.gsensor.data[2] * kRadToDeg,
                static_cast<quint64>(event.gsensor.sensor_timestamp),
                dev.info.hasAccel,
                fallbackAccel,
                hasFallback,
                outFrames);
            for (int i = 0; i < emitted; ++i) {
                emitPairedSensorFrame(dev, outFrames[i]);
            }
            return true;
        }
        return false;
    }

    case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
    case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
    case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
    {
        const quint32 instanceId = static_cast<quint32>(event.gtouchpad.which);
        auto it = m_devices.constFind(instanceId);
        if (it == m_devices.constEnd()) {
            reconcileNeeded = true;
            return false;
        }

        QkmGamepadTouchpadEvent out;
        out.touchpad = static_cast<int>(event.gtouchpad.touchpad);
        out.finger = static_cast<int>(event.gtouchpad.finger);
        out.x = static_cast<qreal>(event.gtouchpad.x);
        out.y = static_cast<qreal>(event.gtouchpad.y);
        out.pressure = static_cast<qreal>(event.gtouchpad.pressure);
        out.timestampMs = nanosecondsToMilliseconds(static_cast<quint64>(event.gtouchpad.timestamp));
        if (event.type == SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN) {
            out.eventType = TouchpadEventDown;
        } else if (event.type == SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION) {
            out.eventType = TouchpadEventMotion;
        } else {
            out.eventType = TouchpadEventUp;
        }
        out.device = it.value().info;
        emit touchpadEvent(out);
        return true;
    }

    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
    case SDL_EVENT_JOYSTICK_BUTTON_UP:
    {
        const quint32 instanceId = static_cast<quint32>(event.jbutton.which);
        auto it = m_devices.constFind(instanceId);
        if (it == m_devices.constEnd()) {
            reconcileNeeded = true;
            return false;
        }
        // Filter raw joystick events when the device is handled via the SDL_Gamepad path.
        if (it.value().info.isGamepad) {
            return false;
        }

        QkmGamepadButtonEvent out;
        out.button = static_cast<int>(event.jbutton.button);
        out.pressed = event.jbutton.down;
        out.eventType = JoystickEvent;
        out.device = it.value().info;
#ifdef DEBUG_LOGOUT_ON
        ++m_diagStats.buttonEdgeCount;
#endif
        emit buttonEvent(out);
        return true;
    }

    case SDL_EVENT_JOYSTICK_AXIS_MOTION:
    {
        const quint32 instanceId = static_cast<quint32>(event.jaxis.which);
        auto it = m_devices.find(instanceId);
        if (it == m_devices.end()) {
            reconcileNeeded = true;
            return false;
        }
        InternalDevice &dev = it.value();
        if (dev.info.isGamepad) {
            return false;
        }

        const int axis = static_cast<int>(event.jaxis.axis);
        const qreal normalizedVal = normalizeAxisValue(event.jaxis.value);
        if (axis == QKeyMapperConstants::JOYSTICK_AXIS_LT_BUTTON
            || axis == QKeyMapperConstants::JOYSTICK_AXIS_RT_BUTTON) {
            bool changed = false;
            if (!dev.rawLtCal.probedInitial || !dev.rawRtCal.probedInitial) {
                changed = probeRawTriggerRestState(dev);
            }
            if (axis == QKeyMapperConstants::JOYSTICK_AXIS_LT_BUTTON) {
                if (dev.rawLtCal.observeSample(normalizedVal)) {
                    dev.info.rawLtRestNearZero = dev.rawLtCal.restNearZero;
                    changed = true;
                }
            } else {
                if (dev.rawRtCal.observeSample(normalizedVal)) {
                    dev.info.rawRtRestNearZero = dev.rawRtCal.restNearZero;
                    changed = true;
                }
            }
            if (changed) {
                publishSnapshots(m_devices);
            }
        }

        QkmGamepadAxisEvent out;
        out.axis = axis;
        out.value = normalizedVal;
        out.eventType = JoystickEvent;
        out.device = dev.info;
        emit axisEvent(out);
        return true;
    }

    case SDL_EVENT_JOYSTICK_HAT_MOTION:
    {
        const quint32 instanceId = static_cast<quint32>(event.jhat.which);
        auto it = m_devices.constFind(instanceId);
        if (it == m_devices.constEnd()) {
            reconcileNeeded = true;
            return false;
        }
        if (it.value().info.isGamepad) {
            return false;
        }

        QkmGamepadPOVEvent out;
        out.pov = static_cast<int>(event.jhat.hat);
        out.angle = mapSdlJoystickHatAngle(event.jhat.value);
        out.device = it.value().info;
        emit povEvent(out);
        return true;
    }

    case SDL_EVENT_JOYSTICK_UPDATE_COMPLETE:
    case SDL_EVENT_GAMEPAD_UPDATE_COMPLETE:
    case SDL_EVENT_JOYSTICK_BALL_MOTION:
    case SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED:
        return true;

    default:
        return false;
    }
}

bool QkmGamepadManager::openDevice(quint32 instanceId, bool emitBaseline)
{
    if (instanceId == 0 || m_devices.contains(instanceId)) {
        return false;
    }

#ifdef DEBUG_LOGOUT_ON
    QElapsedTimer openTimer;
    openTimer.start();
#endif

    InternalDevice dev;
    const SDL_JoystickID sdlId = static_cast<SDL_JoystickID>(instanceId);
    if (SDL_IsGamepad(sdlId)) {
        dev.gamepad = SDL_OpenGamepad(sdlId);
    }
    if (dev.gamepad == nullptr) {
        dev.rawJoystick = SDL_OpenJoystick(sdlId);
    }

#ifdef DEBUG_LOGOUT_ON
    const quint64 openUs = static_cast<quint64>(qMax<qint64>(0, openTimer.nsecsElapsed() / 1000));
    ++m_diagStats.deviceOpenCount;
    if (openUs > m_diagStats.deviceOpenMaxUs) {
        m_diagStats.deviceOpenMaxUs = openUs;
    }
#endif

    if (dev.gamepad == nullptr && dev.rawJoystick == nullptr) {
#ifdef DEBUG_LOGOUT_ON
        qWarning().noquote() << "[QkmGamepadManager] Failed to open joystick instanceId=" << instanceId
                             << "error:" << utf8OrEmpty(SDL_GetError());
#endif
        return false;
    }

    populateDeviceMetadata(dev, instanceId);
    applySensorState(dev);

    auto insertedIt = m_devices.insert(instanceId, dev);
    publishSnapshots(m_devices);
    refreshAdaptivePollInterval();

    emit deviceAdded(insertedIt.value().info);

    if (emitBaseline) {
        emitInitialBaseline(insertedIt.value());
    }
    return true;
}

void QkmGamepadManager::closeDevice(quint32 instanceId, bool emitRemoved)
{
    auto it = m_devices.find(instanceId);
    if (it == m_devices.end()) {
        return;
    }

    InternalDevice dev = it.value();
    m_devices.erase(it);

#ifdef DEBUG_LOGOUT_ON
    QElapsedTimer closeTimer;
    closeTimer.start();
#endif

    if (dev.gamepad != nullptr) {
        if (dev.sensorsActive) {
            if (dev.info.hasGyro) {
                SDL_SetGamepadSensorEnabled(dev.gamepad, SDL_SENSOR_GYRO, false);
            }
            if (dev.info.hasAccel) {
                SDL_SetGamepadSensorEnabled(dev.gamepad, SDL_SENSOR_ACCEL, false);
            }
        }
        // Borrowed SDL_Joystick* from SDL_GetGamepadJoystick() is closed by SDL_CloseGamepad().
        SDL_CloseGamepad(dev.gamepad);
        dev.gamepad = nullptr;
    } else if (dev.rawJoystick != nullptr) {
        SDL_CloseJoystick(dev.rawJoystick);
        dev.rawJoystick = nullptr;
    }

#ifdef DEBUG_LOGOUT_ON
    const quint64 closeUs = static_cast<quint64>(qMax<qint64>(0, closeTimer.nsecsElapsed() / 1000));
    ++m_diagStats.deviceCloseCount;
    if (closeUs > m_diagStats.deviceCloseMaxUs) {
        m_diagStats.deviceCloseMaxUs = closeUs;
    }
#endif

    publishSnapshots(m_devices);
    refreshAdaptivePollInterval();

    if (emitRemoved) {
        emit deviceRemoved(dev.info);
    }
}

void QkmGamepadManager::handleGamepadAddedEvent(quint32 instanceId)
{
    if (instanceId == 0) {
        return;
    }

    auto it = m_devices.find(instanceId);
    if (it == m_devices.end()) {
        openDevice(instanceId, /*emitBaseline=*/true);
        return;
    }

    if (it.value().info.isGamepad) {
        return;
    }

    // Upgrade raw joystick -> mapped SDL_Gamepad cleanly so worker releases prior raw state.
    const bool prevSensorDisabled = it.value().info.sensorDisabled;
    closeDevice(instanceId, /*emitRemoved=*/true);
    if (openDevice(instanceId, /*emitBaseline=*/true)) {
        auto upgradedIt = m_devices.find(instanceId);
        if (upgradedIt != m_devices.end() && prevSensorDisabled) {
            upgradedIt.value().info.sensorDisabled = true;
            applySensorState(upgradedIt.value());
            publishSnapshots(m_devices);
            emit deviceUpdated(upgradedIt.value().info);
        }
    }
}

void QkmGamepadManager::handleGamepadRemovedEvent(quint32 instanceId)
{
    auto it = m_devices.find(instanceId);
    if (it == m_devices.end() || !it.value().info.isGamepad) {
        return;
    }

    // Close the SDL_Gamepad handle first, then check if the underlying joystick is still attached
    // (mapping removal vs physical unplug).
    closeDevice(instanceId, /*emitRemoved=*/true);

    const SDL_JoystickID sdlId = static_cast<SDL_JoystickID>(instanceId);
    if (!SDL_IsGamepad(sdlId)) {
        SDL_Joystick *raw = SDL_OpenJoystick(sdlId);
        if (raw != nullptr) {
            InternalDevice dev;
            dev.rawJoystick = raw;
            populateDeviceMetadata(dev, instanceId);
            auto insertedIt = m_devices.insert(instanceId, dev);
            publishSnapshots(m_devices);
            refreshAdaptivePollInterval();
            emit deviceAdded(insertedIt.value().info);
            emitInitialBaseline(insertedIt.value());
        }
    }
}

void QkmGamepadManager::handleGamepadRemappedEvent(quint32 instanceId)
{
    auto it = m_devices.find(instanceId);
    if (it == m_devices.end()) {
        openDevice(instanceId, /*emitBaseline=*/true);
        return;
    }

    InternalDevice &dev = it.value();
    const bool prevSensorDisabled = dev.info.sensorDisabled;
    dev.sensorPairer.reset();
    populateDeviceMetadata(dev, instanceId);
    dev.info.sensorDisabled = prevSensorDisabled;
    applySensorState(dev);
    publishSnapshots(m_devices);
    emit deviceRemapped(dev.info);
    emit deviceUpdated(dev.info);
}

void QkmGamepadManager::populateDeviceMetadata(InternalDevice &dev, quint32 instanceId)
{
    SDL_Joystick *js = activeJoystickHandle(dev);

    dev.info.instanceId = instanceId;
    dev.info.isGamepad = (dev.gamepad != nullptr);
    dev.info.playerIndex = (dev.gamepad != nullptr)
        ? SDL_GetGamepadPlayerIndex(dev.gamepad)
        : (js != nullptr ? SDL_GetJoystickPlayerIndex(js) : -1);

    QString name = (dev.gamepad != nullptr)
        ? utf8OrEmpty(SDL_GetGamepadName(dev.gamepad))
        : QString();
    if (name.isEmpty() && js != nullptr) {
        name = utf8OrEmpty(SDL_GetJoystickName(js));
    }
    dev.info.name = name;

    QString serial = (dev.gamepad != nullptr)
        ? utf8OrEmpty(SDL_GetGamepadSerial(dev.gamepad))
        : QString();
    if (serial.isEmpty() && js != nullptr) {
        serial = utf8OrEmpty(SDL_GetJoystickSerial(js));
    }
    dev.info.serial = serial;

    dev.info.vendorId = (dev.gamepad != nullptr)
        ? static_cast<quint16>(SDL_GetGamepadVendor(dev.gamepad))
        : (js != nullptr ? static_cast<quint16>(SDL_GetJoystickVendor(js)) : 0);
    dev.info.productId = (dev.gamepad != nullptr)
        ? static_cast<quint16>(SDL_GetGamepadProduct(dev.gamepad))
        : (js != nullptr ? static_cast<quint16>(SDL_GetJoystickProduct(js)) : 0);

    if (js != nullptr) {
        dev.info.numAxes = qMax(0, SDL_GetNumJoystickAxes(js));
        dev.info.numButtons = qMax(0, SDL_GetNumJoystickButtons(js));
        dev.info.numPovs = qMax(0, SDL_GetNumJoystickHats(js));

        int percent = -1;
        const SDL_PowerState powerState = SDL_GetJoystickPowerInfo(js, &percent);
        const SDL_JoystickConnectionState connState = SDL_GetJoystickConnectionState(js);
        dev.info.powerPercent = percent;
        dev.info.powerLevel = mapPowerLevel(static_cast<int>(connState), static_cast<int>(powerState), percent);
    } else {
        dev.info.numAxes = 0;
        dev.info.numButtons = 0;
        dev.info.numPovs = 0;
        dev.info.powerPercent = -1;
        dev.info.powerLevel = QkmGamepadPowerLevel::Unknown;
    }

    if (dev.gamepad != nullptr) {
        dev.info.hasGyro = SDL_GamepadHasSensor(dev.gamepad, SDL_SENSOR_GYRO);
        dev.info.hasAccel = SDL_GamepadHasSensor(dev.gamepad, SDL_SENSOR_ACCEL);
        dev.info.rawLtRestNearZero = false;
        dev.info.rawRtRestNearZero = false;
        dev.rawLtCal.reset();
        dev.rawRtCal.reset();
    } else {
        dev.info.hasGyro = false;
        dev.info.hasAccel = false;
        dev.info.rawLtRestNearZero = false;
        dev.info.rawRtRestNearZero = false;
        dev.rawLtCal.reset();
        dev.rawRtCal.reset();
        probeRawTriggerRestState(dev);
    }

    bool isVirtual = false;
    if (m_virtualGamepadDetector) {
        isVirtual = m_virtualGamepadDetector(dev.info.vendorId, dev.info.productId, dev.info.serial);
    }
#ifdef SDL_VIRTUALGAMEPAD_IGNORE
    if (SDL_IsJoystickVirtual(static_cast<SDL_JoystickID>(instanceId))) {
        isVirtual = true;
    }
#endif
    dev.info.blacklisted = isVirtual;
}

void QkmGamepadManager::applySensorState(InternalDevice &dev)
{
    if (dev.gamepad == nullptr) {
        dev.sensorsActive = false;
        dev.sensorPairer.reset();
        return;
    }

    const bool shouldEnable = m_sensorsRequested && !dev.info.blacklisted && !dev.info.sensorDisabled;
    if (dev.info.hasGyro) {
        SDL_SetGamepadSensorEnabled(dev.gamepad, SDL_SENSOR_GYRO, shouldEnable);
    }
    if (dev.info.hasAccel) {
        SDL_SetGamepadSensorEnabled(dev.gamepad, SDL_SENSOR_ACCEL, shouldEnable);
    }

    dev.sensorsActive = shouldEnable;
    if (!shouldEnable) {
        dev.sensorPairer.reset();
    }
}

void QkmGamepadManager::emitInitialBaseline(const InternalDevice &dev)
{
    if (dev.gamepad != nullptr) {
        for (int btn = SDL_GAMEPAD_BUTTON_SOUTH; btn <= SDL_GAMEPAD_BUTTON_TOUCHPAD; ++btn) {
            if (SDL_GetGamepadButton(dev.gamepad, static_cast<SDL_GamepadButton>(btn))) {
                const int mapped = mapSdlGamepadButton(btn);
                if (mapped >= 0) {
                    QkmGamepadButtonEvent out;
                    out.button = mapped;
                    out.pressed = true;
                    out.eventType = GameControllerEvent;
                    out.device = dev.info;
                    emit buttonEvent(out);
                }
            }
        }
        for (int axis = SDL_GAMEPAD_AXIS_LEFTX; axis < SDL_GAMEPAD_AXIS_COUNT; ++axis) {
            const qreal val = normalizeAxisValue(SDL_GetGamepadAxis(dev.gamepad, static_cast<SDL_GamepadAxis>(axis)));
            if (std::fabs(val) >= QKeyMapperConstants::JOYSTICK_AXIS_NEAR_ZERO_THRESHOLD) {
                const int mapped = mapSdlGamepadAxis(axis);
                if (mapped >= 0) {
                    QkmGamepadAxisEvent out;
                    out.axis = mapped;
                    out.value = val;
                    out.eventType = GameControllerEvent;
                    out.device = dev.info;
                    emit axisEvent(out);
                }
            }
        }
    } else if (dev.rawJoystick != nullptr) {
        for (int btn = 0; btn < dev.info.numButtons; ++btn) {
            if (SDL_GetJoystickButton(dev.rawJoystick, btn)) {
                QkmGamepadButtonEvent out;
                out.button = btn;
                out.pressed = true;
                out.eventType = JoystickEvent;
                out.device = dev.info;
                emit buttonEvent(out);
            }
        }
        for (int hat = 0; hat < dev.info.numPovs; ++hat) {
            const Uint8 hatVal = SDL_GetJoystickHat(dev.rawJoystick, hat);
            if (hatVal != SDL_HAT_CENTERED) {
                QkmGamepadPOVEvent out;
                out.pov = hat;
                out.angle = mapSdlJoystickHatAngle(hatVal);
                out.device = dev.info;
                emit povEvent(out);
            }
        }
    }
}

void QkmGamepadManager::refreshAdaptivePollInterval()
{
    const int targetInterval = computePollIntervalMs(hasEffectiveDevice(), m_mappingActive);
    if (targetInterval == m_currentPollIntervalMs) {
        return;
    }

    m_currentPollIntervalMs = targetInterval;
    if (m_pollTimer != Q_NULLPTR && m_pollingActive) {
        m_pollTimer->setInterval(m_currentPollIntervalMs);
    }

#ifdef DEBUG_LOGOUT_ON
    qDebug().nospace() << "[QkmGamepadManager] Adaptive poll interval switched to "
                       << m_currentPollIntervalMs << "ms (devices=" << m_devices.size()
                       << ", mappingActive=" << m_mappingActive << ")";
#endif
}

bool QkmGamepadManager::hasEffectiveDevice() const
{
    if (m_devices.isEmpty()) {
        return false;
    }
    if (m_acceptVirtualGamepadInput) {
        return true;
    }
    for (auto it = m_devices.cbegin(); it != m_devices.cend(); ++it) {
        if (!it.value().info.blacklisted) {
            return true;
        }
    }
    return false;
}

#ifdef DEBUG_LOGOUT_ON
void QkmGamepadManager::recordPollIntervalUs(quint64 intervalUs)
{
    if (intervalUs > m_diagStats.pollIntervalMaxUs) {
        m_diagStats.pollIntervalMaxUs = intervalUs;
    }
    if (m_pollIntervalSamplesUs.size() < kPollIntervalSampleCapacity) {
        m_pollIntervalSamplesUs.push_back(intervalUs);
    } else {
        m_pollIntervalSamplesUs[m_pollIntervalWriteIndex] = intervalUs;
        m_pollIntervalWriteIndex = (m_pollIntervalWriteIndex + 1) % kPollIntervalSampleCapacity;
    }
}

QkmGamepadDiagnosticsStats QkmGamepadManager::diagnosticsStats() const
{
    QkmGamepadDiagnosticsStats stats = m_diagStats;
    if (!m_pollIntervalSamplesUs.empty()) {
        std::vector<quint64> sorted = m_pollIntervalSamplesUs;
        std::sort(sorted.begin(), sorted.end());
        const auto percentile = [&sorted](double ratio) -> quint64 {
            const size_t idx = static_cast<size_t>(std::floor(ratio * static_cast<double>(sorted.size() - 1)));
            return sorted[qMin(idx, sorted.size() - 1)];
        };
        stats.pollIntervalP50Us = percentile(0.50);
        stats.pollIntervalP95Us = percentile(0.95);
        stats.pollIntervalP99Us = percentile(0.99);
    }
    return stats;
}

void QkmGamepadManager::logDiagnosticsSummary(const char *reason)
{
    const QkmGamepadDiagnosticsStats stats = diagnosticsStats();
    const double avgUpdateUs = (stats.pollCount > 0)
        ? (static_cast<double>(stats.updateTotalUs) / static_cast<double>(stats.pollCount))
        : 0.0;
    const double avgProcessUs = (stats.pollCount > 0)
        ? (static_cast<double>(stats.processTotalUs) / static_cast<double>(stats.pollCount))
        : 0.0;

    qInfo().nospace().noquote()
        << "[QkmGamepadManager][Diag:" << (reason ? reason : "summary") << "] "
        << "intervalMs=" << m_currentPollIntervalMs
        << ", devices=" << m_devices.size()
        << ", polls=" << stats.pollCount
        << ", pollGapUs(P50/P95/P99/Max)="
        << stats.pollIntervalP50Us << "/" << stats.pollIntervalP95Us << "/"
        << stats.pollIntervalP99Us << "/" << stats.pollIntervalMaxUs
        << ", updateUs(avg/max)=" << QString::number(avgUpdateUs, 'f', 1) << "/" << stats.updateMaxUs
        << ", procUs(avg/max)=" << QString::number(avgProcessUs, 'f', 1) << "/" << stats.processMaxUs
        << ", events=" << stats.totalEventsProcessed
        << ", maxBatch=" << stats.maxBatchEvents
        << ", backlog=" << stats.backlogHitCount
        << ", peepErr=" << stats.peepErrorCount
        << ", open(cnt/maxUs)=" << stats.deviceOpenCount << "/" << stats.deviceOpenMaxUs
        << ", close(cnt/maxUs)=" << stats.deviceCloseCount << "/" << stats.deviceCloseMaxUs
        << ", btnEdges=" << stats.buttonEdgeCount
        << ", sensorSamples=" << stats.sensorSampleCount
        << ", reconcile(cnt/fail)=" << stats.reconcileCount << "/" << stats.reconcileFailureCount;
}
#endif
