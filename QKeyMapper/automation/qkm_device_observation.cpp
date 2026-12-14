#include "qkm_device_observation.h"
#include "qkm_pair_store.h"
#include "../qkeymapper_constants.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QRegularExpression>

namespace QkmAutomation {
namespace {

QJsonValue optionalBoolJson(const std::optional<bool> &value)
{
    return value.has_value() ? QJsonValue(*value) : QJsonValue(QJsonValue::Null);
}

QJsonValue optionalIntJson(const std::optional<int> &value)
{
    return value.has_value() ? QJsonValue(*value) : QJsonValue(QJsonValue::Null);
}

QJsonValue hex16OrNull(quint16 value)
{
    if (value == 0) return QJsonValue(QJsonValue::Null);
    return QStringLiteral("0x") + QString::number(value, 16).toUpper().rightJustified(4, QLatin1Char('0'));
}

QJsonValue nonEmptySanitizedOrNull(const QString &value)
{
    const QString cleaned = sanitizeDeviceText(value);
    return cleaned.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(cleaned);
}

QJsonArray deviceLimitations()
{
    return {
        QStringLiteral("read_only_observation_no_driver_install_or_reconnect"),
        QStringLiteral("standard_mode_performs_read_only_setupdi_and_driver_file_version_checks"),
        QStringLiteral("no_device_initialization_or_driver_checks_in_demo_mode"),
        QStringLiteral("device_serials_raw_labels_and_unknown_hardware_ids_redacted"),
        QStringLiteral("gamepad_classification_identifies_known_vigem_blacklist_only"),
        QStringLiteral("cached_interception_device_list_not_live_refreshed"),
        QStringLiteral("device_availability_does_not_authorize_run_or_device_mutation"),
    };
}

QString normalizePowerLevel(const QString &level)
{
    static const QStringList known{
        QStringLiteral("wired"), QStringLiteral("full"), QStringLiteral("medium"),
        QStringLiteral("low"), QStringLiteral("empty"), QStringLiteral("unknown")
    };
    return known.contains(level) ? level : QStringLiteral("unknown");
}

QString normalizeConnectState(const QString &state)
{
    static const QStringList known{
        QStringLiteral("disconnected"), QStringLiteral("connect_failed"),
        QStringLiteral("connecting"), QStringLiteral("connected")
    };
    return known.contains(state) ? state : QStringLiteral("disconnected");
}

struct InterceptionDriverClassification {
    QString driverState;
    bool rebootRequired = false;
    bool rebootFlagSet = false;
};

InterceptionDriverClassification classifyInterceptionDriverState(
    bool demoMode,
    bool rebootRequiredFlag,
    bool contextLoaded,
    const std::optional<bool> &driverFilePresent)
{
    if (demoMode) {
        return {QStringLiteral("unavailable_in_demo"), false, false};
    }
    if (rebootRequiredFlag) {
        return {QStringLiteral("reboot_required"), true, true};
    }
    if (contextLoaded) {
        return {QStringLiteral("available"), false, false};
    }
    if (driverFilePresent.value_or(false)) {
        return {QStringLiteral("reboot_required"), true, false};
    }
    return {QStringLiteral("unavailable"), false, false};
}

QJsonArray serializeInterceptionDevices(
    const QList<InterceptionDeviceSnapshot> &devices,
    const std::optional<int> &lastOperatedDevice,
    int &populatedCountOut,
    int &disabledCountOut)
{
    populatedCountOut = 0;
    disabledCountOut = 0;
    QJsonArray out;
    const int lastOpId = (lastOperatedDevice.has_value() && *lastOperatedDevice > 0) ? *lastOperatedDevice : 0;
    for (const auto &dev : devices) {
        const bool populated = dev.populated
            || !dev.rawHardwareId.trimmed().isEmpty()
            || !dev.rawDescription.trimmed().isEmpty();
        if (!populated) continue;
        ++populatedCountOut;
        if (dev.disabled) ++disabledCountOut;
        const QString modelId = extractSafeHardwareModelId(dev.rawHardwareId);
        // Never emit raw OS/USB descriptor strings (rawDescription/rawManufacturer/rawProductName).
        out.append(QJsonObject{
            {QStringLiteral("slot_index"), dev.slotIndex},
            {QStringLiteral("interception_device_id"), dev.interceptionDeviceId},
            {QStringLiteral("hardware_model_id"), modelId.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(modelId)},
            {QStringLiteral("vendor_id_hex"), hex16OrNull(dev.vendorId)},
            {QStringLiteral("product_id_hex"), hex16OrNull(dev.productId)},
            {QStringLiteral("catalog_vendor_name"), nonEmptySanitizedOrNull(dev.catalogVendorName)},
            {QStringLiteral("catalog_product_name"), nonEmptySanitizedOrNull(dev.catalogProductName)},
            {QStringLiteral("disabled"), dev.disabled},
            {QStringLiteral("is_last_operated"), lastOpId > 0 && dev.interceptionDeviceId == lastOpId},
        });
    }
    return out;
}

} // namespace

QJsonObject devicesSnapshotCapability()
{
    return {
        {QStringLiteral("id"), QStringLiteral("devices.read")},
        {QStringLiteral("method"), QStringLiteral("qkm_query")},
        {QStringLiteral("required_scopes"), int(Read)},
        {QStringLiteral("read_only"), true},
        {QStringLiteral("arguments_schema"), QJsonObject{
            {QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("additionalProperties"), false},
            {QStringLiteral("required"), QJsonArray{QStringLiteral("entity")}},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("entity"), QJsonObject{{QStringLiteral("const"), QStringLiteral("devices")}}},
            }},
        }},
        {QStringLiteral("max_snapshot_bytes"), MaxDevicesSnapshotBytes},
        {QStringLiteral("max_gamepads"), MaxObservedGamepads},
        {QStringLiteral("limitations"), deviceLimitations()},
    };
}

bool validateDevicesQueryArguments(const QJsonObject &arguments, QString &errorCodeOut, QString &messageOut)
{
    errorCodeOut.clear();
    messageOut.clear();
    if (arguments.size() != 1) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("qkm_query(entity=devices) accepts only the entity argument; offset, limit and other parameters are disallowed.");
        return false;
    }
    const QJsonValue entity = arguments.value(QStringLiteral("entity"));
    if (!entity.isString() || entity.toString() != QLatin1String("devices")) {
        errorCodeOut = QStringLiteral("invalid_arguments");
        messageOut = QStringLiteral("Entity must be devices.");
        return false;
    }
    return true;
}

QString sanitizeDeviceText(const QString &value, int maxCodeUnits)
{
    if (maxCodeUnits <= 0) return {};
    QString cleaned;
    cleaned.reserve(qMin(int(value.size()), maxCodeUnits));
    const int len = int(value.size());
    for (int i = 0; i < len; ++i) {
        const QChar ch = value.at(i);
        if (ch.isHighSurrogate()) {
            if (i + 1 < len && value.at(i + 1).isLowSurrogate()) {
                if (int(cleaned.size()) + 2 > maxCodeUnits) {
                    break;
                }
                cleaned.append(ch);
                cleaned.append(value.at(i + 1));
                ++i;
            }
            // Drop unpaired high surrogates so Qt JSON never emits lone \uD800..\uDBFF.
            continue;
        }
        if (ch.isLowSurrogate()) {
            // Drop unpaired low surrogates so Qt JSON never emits lone \uDC00..\uDFFF.
            continue;
        }
        const ushort code = ch.unicode();
        if (code == '\r' || code == '\n' || code == '\t') {
            if (int(cleaned.size()) + 1 > maxCodeUnits) break;
            cleaned.append(QLatin1Char(' '));
        } else if (code < 0x20 || code == 0x7F) {
            continue;
        } else {
            if (int(cleaned.size()) + 1 > maxCodeUnits) break;
            cleaned.append(ch);
        }
        if (int(cleaned.size()) >= maxCodeUnits) break;
    }
    return cleaned.trimmed();
}

QString extractSafeHardwareModelId(const QString &rawHardwareId)
{
    const QString trimmed = rawHardwareId.trimmed();
    if (trimmed.isEmpty()) return {};
    const int firstSlash = trimmed.indexOf(QLatin1Char('\\'));
    if (firstSlash <= 0 || firstSlash + 1 >= trimmed.size()) return {};
    const QString bus = trimmed.left(firstSlash).toUpper();
    const int secondSlash = trimmed.indexOf(QLatin1Char('\\'), firstSlash + 1);
    const QString modelSegment = (secondSlash > firstSlash
        ? trimmed.mid(firstSlash + 1, secondSlash - firstSlash - 1)
        : trimmed.mid(firstSlash + 1)).toUpper();
    if (modelSegment.isEmpty()) return {};

    if (bus == QLatin1String("HID") || bus == QLatin1String("USB")
        || bus == QLatin1String("BTHENUM") || bus == QLatin1String("BTHLEDEVICE")) {
        static const QRegularExpression vidRegex(QStringLiteral(R"((?:^|&)VID_([0-9A-F]{4})(?:&|$))"));
        static const QRegularExpression pidRegex(QStringLiteral(R"((?:^|&)PID_([0-9A-F]{4})(?:&|$))"));
        static const QRegularExpression miRegex(QStringLiteral(R"((?:^|&)MI_([0-9A-F]{2})(?:&|$))"));
        const auto vidMatch = vidRegex.match(modelSegment);
        const auto pidMatch = pidRegex.match(modelSegment);
        if (!vidMatch.hasMatch() || !pidMatch.hasMatch()) return {};
        QString result = bus + QStringLiteral("\\VID_") + vidMatch.captured(1)
            + QStringLiteral("&PID_") + pidMatch.captured(1);
        const auto miMatch = miRegex.match(modelSegment);
        if (miMatch.hasMatch()) {
            result += QStringLiteral("&MI_") + miMatch.captured(1);
        }
        return result;
    }

    if (bus == QLatin1String("ACPI")) {
        static const QRegularExpression acpiRegex(QStringLiteral(R"(^(PNP[0-9A-F]{4}|[A-Z]{3}[0-9A-F]{4})$)"));
        const auto acpiMatch = acpiRegex.match(modelSegment);
        if (!acpiMatch.hasMatch()) return {};
        return QStringLiteral("ACPI\\") + acpiMatch.captured(1);
    }

    return {};
}

DeviceObservationInput collectDeviceObservationInput(
    bool demoMode,
    const QString &guiState,
    const DeviceObservationInput &memoryConfigBase,
    const DeviceObservationCollectors &collectors)
{
    DeviceObservationInput result = memoryConfigBase;
    result.demoMode = demoMode;
    result.guiState = guiState;

    if (demoMode) {
        // Configuration-only demo must never invoke SDL, SetupDi, or driver probes.
        result.gamepads.sdlInitialized = false;
        result.gamepads.items.clear();

        result.vigem.driverInstalled.reset();
        result.vigem.connectState = QStringLiteral("disconnected");
        result.vigem.available = false;
        for (auto &slot : result.vigem.configuredSlots) {
            slot.attached = false;
        }

        result.fakerInput.driverInstalled.reset();
        result.fakerInput.connectState = QStringLiteral("disconnected");
        result.fakerInput.available = false;

        result.interception.driverFilePresent.reset();
        result.interception.contextLoaded = false;
        result.interception.rebootRequiredFlag = false;
        result.interception.interceptActive = false;
        result.interception.libusbAvailable = false;
        result.interception.lastOperatedKeyboardDevice.reset();
        result.interception.lastOperatedMouseDevice.reset();
        result.interception.keyboards.clear();
        result.interception.mice.clear();
        return result;
    }

    if (collectors.collectGamepads) collectors.collectGamepads(result);
    if (collectors.collectVirtualBackends) collectors.collectVirtualBackends(result);
    if (collectors.collectInterception) collectors.collectInterception(result);
    return result;
}

DeviceObservationResult buildDevicesSnapshot(
    const DeviceObservationInput &input,
    const QString &sampledAtUtc)
{
    const QString timestamp = sampledAtUtc.isEmpty()
        ? QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)
        : sampledAtUtc;

    int nonBlacklistedCount = 0;
    int virtualBlacklistedCount = 0;
    QJsonArray gamepadItems;
    const int totalGamepads = int(input.gamepads.items.size());
    for (int i = 0; i < totalGamepads; ++i) {
        const auto &gp = input.gamepads.items.at(i);
        if (gp.isVirtualBlacklisted) ++virtualBlacklistedCount;
        else ++nonBlacklistedCount;
        if (i >= MaxObservedGamepads) continue;

        const bool validPlayer = gp.playerIndex >= QKeyMapperConstants::JOYSTICK_PLAYER_INDEX_MIN
            && gp.playerIndex <= QKeyMapperConstants::JOYSTICK_PLAYER_INDEX_MAX;
        QString gyroState = QStringLiteral("none");
        if (gp.hasGyro && !gp.isVirtualBlacklisted) {
            gyroState = gp.sensorDisabled ? QStringLiteral("disabled") : QStringLiteral("enabled");
        }
        const bool hasName = gp.hasName || !gp.rawName.trimmed().isEmpty();
        // Raw SDL device name and raw serial are never emitted.
        gamepadItems.append(QJsonObject{
            {QStringLiteral("index"), gp.index},
            {QStringLiteral("instance_id"), static_cast<qint64>(gp.instanceId)},
            {QStringLiteral("player_index"), validPlayer ? QJsonValue(gp.playerIndex) : QJsonValue(QJsonValue::Null)},
            {QStringLiteral("player_suffix"), validPlayer
                ? QJsonValue(QStringLiteral("@") + QString::number(gp.playerIndex))
                : QJsonValue(QJsonValue::Null)},
            {QStringLiteral("vendor_id_hex"), hex16OrNull(gp.vendorId)},
            {QStringLiteral("product_id_hex"), hex16OrNull(gp.productId)},
            {QStringLiteral("has_name"), hasName},
            {QStringLiteral("has_serial"), gp.hasSerial},
            {QStringLiteral("catalog_vendor_name"), nonEmptySanitizedOrNull(gp.catalogVendorName)},
            {QStringLiteral("catalog_product_name"), nonEmptySanitizedOrNull(gp.catalogProductName)},
            {QStringLiteral("axes_count"), qMax(0, gp.axesCount)},
            {QStringLiteral("buttons_count"), qMax(0, gp.buttonsCount)},
            {QStringLiteral("povs_count"), qMax(0, gp.povsCount)},
            {QStringLiteral("power_level"), normalizePowerLevel(gp.powerLevel)},
            {QStringLiteral("has_gyro"), gp.hasGyro},
            {QStringLiteral("has_accel"), gp.hasAccel},
            {QStringLiteral("sensor_disabled"), gp.sensorDisabled},
            {QStringLiteral("gyro_state"), gyroState},
            {QStringLiteral("is_virtual_blacklisted"), gp.isVirtualBlacklisted},
        });
    }
    const QJsonObject gamepadsJson{
        {QStringLiteral("sdl_initialized"), input.gamepads.sdlInitialized},
        {QStringLiteral("classification_scope"), QStringLiteral("known_vigem_blacklist_only")},
        {QStringLiteral("total_count"), totalGamepads},
        {QStringLiteral("non_blacklisted_count"), nonBlacklistedCount},
        {QStringLiteral("virtual_blacklisted_count"), virtualBlacklistedCount},
        {QStringLiteral("max_items"), MaxObservedGamepads},
        {QStringLiteral("truncated"), totalGamepads > MaxObservedGamepads},
        {QStringLiteral("items"), gamepadItems},
    };

    QJsonArray configuredSlotsJson;
    int activeTargetCount = 0;
    for (const auto &slot : input.vigem.configuredSlots) {
        if (slot.attached) ++activeTargetCount;
        configuredSlotsJson.append(QJsonObject{
            {QStringLiteral("index"), slot.index},
            {QStringLiteral("type"), sanitizeDeviceText(slot.type, 32)},
            {QStringLiteral("attached"), slot.attached},
        });
    }
    const QString vigemConnectState = normalizeConnectState(input.vigem.connectState);
    const QJsonObject vigemJson{
        {QStringLiteral("compiled_support"), input.vigem.compiledSupport},
        {QStringLiteral("driver_installed"), optionalBoolJson(input.vigem.driverInstalled)},
        {QStringLiteral("connect_state"), vigemConnectState},
        {QStringLiteral("available"), input.vigem.available && vigemConnectState == QLatin1String("connected")},
        {QStringLiteral("virtual_gamepad_enabled"), input.vigem.virtualGamepadEnabled},
        {QStringLiteral("enable_control_available"), input.vigem.enableControlAvailable},
        {QStringLiteral("accept_virtual_gamepad_input"), input.vigem.acceptVirtualGamepadInput},
        {QStringLiteral("configured_count"), int(input.vigem.configuredSlots.size())},
        {QStringLiteral("active_target_count"), activeTargetCount},
        {QStringLiteral("max_slots"), input.vigem.maxSlots > 0 ? input.vigem.maxSlots : QKeyMapperConstants::VIRTUAL_GAMEPAD_NUMBER_MAX},
        {QStringLiteral("configured_slots"), configuredSlotsJson},
        {QStringLiteral("manual_install_required_when_unavailable"), true},
    };

    const QString fakerConnectState = normalizeConnectState(input.fakerInput.connectState);
    const QJsonObject fakerJson{
        {QStringLiteral("compiled_support"), input.fakerInput.compiledSupport},
        {QStringLiteral("driver_installed"), optionalBoolJson(input.fakerInput.driverInstalled)},
        {QStringLiteral("connect_state"), fakerConnectState},
        {QStringLiteral("available"), input.fakerInput.available && fakerConnectState == QLatin1String("connected")},
        {QStringLiteral("mcp_start_mapping_blocked"), true},
        {QStringLiteral("manual_install_required_when_unavailable"), true},
    };

    const QJsonObject ibInputJson{
        {QStringLiteral("compiled_support"), input.ibInput.compiledSupport},
        {QStringLiteral("preferred_backend"), sanitizeDeviceText(input.ibInput.preferredBackend, 32)},
        {QStringLiteral("unavailable_policy"), sanitizeDeviceText(input.ibInput.unavailablePolicy, 32)},
        {QStringLiteral("connected"), input.ibInput.connected},
        {QStringLiteral("actual_backend"), nonEmptySanitizedOrNull(input.ibInput.actualBackend)},
        {QStringLiteral("release_incomplete"), input.ibInput.releaseIncomplete},
        {QStringLiteral("probe_active"), input.ibInput.probeActive},
        {QStringLiteral("detailed_diagnostics_entity"), QStringLiteral("diagnostics")},
    };

    int populatedKeyboardCount = 0;
    int disabledKeyboardCount = 0;
    const QJsonArray keyboardsJson = serializeInterceptionDevices(
        input.interception.keyboards, input.interception.lastOperatedKeyboardDevice,
        populatedKeyboardCount, disabledKeyboardCount);
    int populatedMouseCount = 0;
    int disabledMouseCount = 0;
    const QJsonArray miceJson = serializeInterceptionDevices(
        input.interception.mice, input.interception.lastOperatedMouseDevice,
        populatedMouseCount, disabledMouseCount);

    const InterceptionDriverClassification icClass = classifyInterceptionDriverState(
        input.demoMode, input.interception.rebootRequiredFlag,
        input.interception.contextLoaded, input.interception.driverFilePresent);

    const QJsonObject interceptionJson{
        {QStringLiteral("driver_state"), icClass.driverState},
        {QStringLiteral("driver_file_present"), optionalBoolJson(input.interception.driverFilePresent)},
        {QStringLiteral("context_loaded"), input.interception.contextLoaded},
        {QStringLiteral("reboot_required"), icClass.rebootRequired},
        {QStringLiteral("reboot_flag_set"), icClass.rebootFlagSet},
        {QStringLiteral("intercept_active"), input.interception.interceptActive},
        {QStringLiteral("multi_input_enabled"), input.interception.multiInputEnabled},
        {QStringLiteral("filter_keys_enabled"), input.interception.filterKeysEnabled},
        {QStringLiteral("libusb_available"), input.interception.libusbAvailable},
        {QStringLiteral("keyboard_slot_capacity"), qMax(0, input.interception.keyboardSlotCapacity)},
        {QStringLiteral("mouse_slot_capacity"), qMax(0, input.interception.mouseSlotCapacity)},
        {QStringLiteral("populated_keyboard_count"), populatedKeyboardCount},
        {QStringLiteral("populated_mouse_count"), populatedMouseCount},
        {QStringLiteral("disabled_keyboard_count"), disabledKeyboardCount},
        {QStringLiteral("disabled_mouse_count"), disabledMouseCount},
        {QStringLiteral("disabled_keyboard_config_count"), qMax(0, input.interception.disabledKeyboardConfigCount)},
        {QStringLiteral("disabled_mouse_config_count"), qMax(0, input.interception.disabledMouseConfigCount)},
        {QStringLiteral("selected_keyboard_index"), optionalIntJson(input.interception.selectedKeyboardIndex)},
        {QStringLiteral("selected_mouse_index"), optionalIntJson(input.interception.selectedMouseIndex)},
        {QStringLiteral("keyboards"), keyboardsJson},
        {QStringLiteral("mice"), miceJson},
    };

    const QJsonObject payload{
        {QStringLiteral("schema_version"), 1},
        {QStringLiteral("entity"), QStringLiteral("devices")},
        {QStringLiteral("sampled_at_utc"), timestamp},
        {QStringLiteral("runtime"), QJsonObject{
            {QStringLiteral("gui_state"), sanitizeDeviceText(input.guiState, 32)},
            {QStringLiteral("demo_mode"), input.demoMode},
            {QStringLiteral("observation_scope"), input.demoMode
                ? QStringLiteral("configuration_only_demo")
                : QStringLiteral("standard")},
        }},
        {QStringLiteral("gamepads"), gamepadsJson},
        {QStringLiteral("virtual_backends"), QJsonObject{
            {QStringLiteral("vigem"), vigemJson},
            {QStringLiteral("fakerinput"), fakerJson},
            {QStringLiteral("ibinput"), ibInputJson},
        }},
        {QStringLiteral("interception"), interceptionJson},
        {QStringLiteral("limitations"), deviceLimitations()},
    };

    if (QJsonDocument(payload).toJson(QJsonDocument::Compact).size() > MaxDevicesSnapshotBytes) {
        return {{}, QStringLiteral("result_too_large"),
            QStringLiteral("Device observation snapshot exceeds the 12 KiB output budget.")};
    }
    return {payload, {}, {}};
}

} // namespace QkmAutomation
