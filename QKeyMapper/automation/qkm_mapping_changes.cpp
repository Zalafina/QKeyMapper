#include "qkm_mapping_changes.h"
#include "qkm_auth_proof.h"
#include "qkm_macro_backup.h"
#include "qkm_pair_store.h"
#include "qkm_source_snapshot.h"
#include "../qkeymapper_constants.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QSet>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace QkmAutomation {
namespace {
constexpr MappingRowMove RowMoves[] = {MappingRowMove::Up, MappingRowMove::Down, MappingRowMove::Top, MappingRowMove::Bottom};
constexpr int CustomNotificationPositionMin = QKeyMapperConstants::NOTIFICATION_POSITION_NONE;
constexpr int CustomNotificationPositionMax = QKeyMapperConstants::NOTIFICATION_POSITION_BOTTOM_RIGHT;
constexpr int WindowMatchModeMin = QKeyMapperConstants::WINDOWINFO_MATCH_INDEX_MIN;
constexpr int WindowMatchModeMax = QKeyMapperConstants::WINDOWINFO_MATCH_INDEX_MAX;
constexpr int WindowMatchTextMaxLength = WindowMatchStateTextMaxCodeUnits;

QString sampleTime() { return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs); }
bool operationPending(const QJsonObject &operation)
{
    const auto status = operation.value(QStringLiteral("status"));
    return status == QLatin1String("applying") || status == QLatin1String("waiting_cleanup");
}
QJsonObject saveOperationTarget(const MappingChangePreview &preview)
{
    return {{QStringLiteral("instance_id"), preview.owner.instance}, {QStringLiteral("group"), preview.save->settingName},
        {QStringLiteral("save_revision"), preview.save->revision}};
}
QJsonObject removalOperationTarget(const MappingChangePreview &preview)
{
    return {{QStringLiteral("instance_id"), preview.owner.instance},
        {QStringLiteral("source_revision"), preview.removal->sourceRevision},
        {QStringLiteral("source_tab_ref"), preview.removal->sourceTabRef}};
}

QByteArray decodeBackupDocument(const QJsonValue &value, int maxBytes)
{
    const auto encoded = value.toString();
    const int encodedLimit = ((maxBytes + 2) / 3) * 4;
    if (encoded.isEmpty() || encoded.size() > encodedLimit) return {};
    const auto bytes = encoded.toLatin1();
    auto decoded = QByteArray::fromBase64Encoding(bytes, QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || decoded.decoded.isEmpty() || decoded.decoded.size() > maxBytes || decoded.decoded.toBase64() != bytes)
        return {};
    return std::move(decoded.decoded);
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseGyroGamepadAndPanelUpdates(const QJsonObject &arguments,
    bool gyro2MouseOptionsPreview, bool gamepadThresholdsPreview,
    bool gamepadTouchpadPreview, bool acceptVirtualGamepadInputPreview,
    bool vbuttonPanelPreview, MappingUpdateArguments &update, const char *&errorOut)
{
    const auto fail = [&](const char *message) {
        errorOut = message;
        return false;
    };
    if (gyro2MouseOptionsPreview) {
        using namespace QKeyMapperConstants;
        const auto raw = arguments.value(QStringLiteral("gyro2mouse_options"));
        const auto fields = raw.toObject();
        if (!raw.isObject() || fields.isEmpty())
            return fail("Provide at least one gyro2mouse option.");
        const QSet<QString> allowedGyroKeys{
            QStringLiteral("mouse_x_source"), QStringLiteral("mouse_y_source"),
            QStringLiteral("mouse_x_revert"), QStringLiteral("mouse_y_revert")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowedGyroKeys.contains(it.key()))
                return fail("Unknown gyro2mouse_options field.");
        }
        const auto parseSource = [](const QJsonObject &obj, const QString &key, std::optional<int> &target) -> bool {
            if (!obj.contains(key)) return true;
            const auto val = obj.value(key);
            const int parsed = val.toInt(GYRO2MOUSE_MOUSE_INPUT_SOURCE_GYRO_X - 1);
            if (!val.isDouble() || val.toDouble() != parsed
                || parsed < GYRO2MOUSE_MOUSE_INPUT_SOURCE_GYRO_X
                || parsed > GYRO2MOUSE_MOUSE_INPUT_SOURCE_GYRO_Z) {
                return false;
            }
            target = parsed;
            return true;
        };
        const auto parseBoolField = [](const QJsonObject &obj, const QString &key, std::optional<bool> &target) -> bool {
            if (!obj.contains(key)) return true;
            const auto val = obj.value(key);
            if (!val.isBool()) return false;
            target = val.toBool();
            return true;
        };
        if (!parseSource(fields, QStringLiteral("mouse_x_source"), update.gyro2MouseXSource)
            || !parseSource(fields, QStringLiteral("mouse_y_source"), update.gyro2MouseYSource))
            return fail("gyro2mouse axis sources must be integers between 0 and 2.");
        if (!parseBoolField(fields, QStringLiteral("mouse_x_revert"), update.gyro2MouseXRevert)
            || !parseBoolField(fields, QStringLiteral("mouse_y_revert"), update.gyro2MouseYRevert))
            return fail("gyro2mouse revert flags must be booleans.");
    }
    if (gamepadThresholdsPreview) {
        using namespace QKeyMapperConstants;
        const auto raw = arguments.value(QStringLiteral("gamepad_thresholds"));
        const auto groups = raw.toObject();
        if (!raw.isObject() || groups.isEmpty())
            return fail("Provide at least one gamepad threshold group (lt, rt, ls, rs).");
        const QSet<QString> allowedGroups{
            QStringLiteral("lt"), QStringLiteral("rt"), QStringLiteral("ls"), QStringLiteral("rs")};
        for (auto it = groups.constBegin(); it != groups.constEnd(); ++it) {
            if (!allowedGroups.contains(it.key()))
                return fail("Unknown gamepad threshold group.");
        }
        const auto parseThresholdGroup = [&](const QString &groupKey, const QString &pressKey, const QString &lightKey,
                                             std::optional<int> &pressTarget, std::optional<int> &lightTarget,
                                             std::optional<int> &releaseTarget) -> bool {
            if (!groups.contains(groupKey)) return true;
            const auto groupVal = groups.value(groupKey);
            const auto fields = groupVal.toObject();
            if (!groupVal.isObject() || fields.isEmpty()) return false;
            for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                if (it.key() != pressKey && it.key() != lightKey && it.key() != QStringLiteral("release"))
                    return false;
            }
            const auto parsePct = [&](const QString &fieldKey, std::optional<int> &target) -> bool {
                if (!fields.contains(fieldKey)) return true;
                const auto val = fields.value(fieldKey);
                const int parsed = val.toInt(GAMEPAD_THRESHOLD_PERCENT_MIN - 1);
                if (!val.isDouble() || val.toDouble() != parsed
                    || parsed < GAMEPAD_THRESHOLD_PERCENT_MIN || parsed > GAMEPAD_THRESHOLD_PERCENT_MAX)
                    return false;
                target = parsed;
                return true;
            };
            if (!parsePct(pressKey, pressTarget) || !parsePct(lightKey, lightTarget)
                || !parsePct(QStringLiteral("release"), releaseTarget))
                return false;
            if (releaseTarget && lightTarget && *releaseTarget > *lightTarget) return false;
            if (lightTarget && pressTarget && *lightTarget > *pressTarget) return false;
            if (releaseTarget && pressTarget && *releaseTarget > *pressTarget) return false;
            return true;
        };
        if (!parseThresholdGroup(QStringLiteral("lt"), QStringLiteral("press"), QStringLiteral("light_press"),
                update.gamepadLtPress, update.gamepadLtLightPress, update.gamepadLtRelease)
            || !parseThresholdGroup(QStringLiteral("rt"), QStringLiteral("press"), QStringLiteral("light_press"),
                update.gamepadRtPress, update.gamepadRtLightPress, update.gamepadRtRelease)
            || !parseThresholdGroup(QStringLiteral("ls"), QStringLiteral("push"), QStringLiteral("light_push"),
                update.gamepadLsPush, update.gamepadLsLightPush, update.gamepadLsRelease)
            || !parseThresholdGroup(QStringLiteral("rs"), QStringLiteral("push"), QStringLiteral("light_push"),
                update.gamepadRsPush, update.gamepadRsLightPush, update.gamepadRsRelease)) {
            return fail("Each gamepad threshold group must contain valid 0..100 integer fields with release <= light <= press/push.");
        }
    }
    if (gamepadTouchpadPreview) {
        using namespace QKeyMapperConstants;
        const auto raw = arguments.value(QStringLiteral("gamepad_touchpad"));
        const auto fields = raw.toObject();
        if (!raw.isObject() || fields.isEmpty())
            return fail("Provide at least one gamepad touchpad field (x_speed, y_speed, invert_x, invert_y).");
        const QSet<QString> allowedFields{
            QStringLiteral("x_speed"), QStringLiteral("y_speed"),
            QStringLiteral("invert_x"), QStringLiteral("invert_y")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowedFields.contains(it.key()))
                return fail("Unknown gamepad touchpad field.");
        }
        const auto parseSpeed = [&](const QString &key, std::optional<double> &target) -> bool {
            if (!fields.contains(key)) return true;
            const auto val = fields.value(key);
            if (!val.isDouble()) return false;
            const double d = val.toDouble();
            if (!std::isfinite(d) || d < GAMEPAD_TOUCHPAD_SPEED_MIN || d > GAMEPAD_TOUCHPAD_SPEED_MAX)
                return false;
            if (std::abs(d * 100.0 - std::round(d * 100.0)) > 1e-6)
                return false;
            double canonical = std::round(d * 100.0) / 100.0;
            if (canonical == 0.0) canonical = 0.0;
            target = canonical;
            return true;
        };
        const auto parseBoolField = [&](const QString &key, std::optional<bool> &target) -> bool {
            if (!fields.contains(key)) return true;
            const auto val = fields.value(key);
            if (!val.isBool()) return false;
            target = val.toBool();
            return true;
        };
        if (!parseSpeed(QStringLiteral("x_speed"), update.gamepadTouchpadXSpeed)
            || !parseSpeed(QStringLiteral("y_speed"), update.gamepadTouchpadYSpeed)) {
            return fail("Gamepad touchpad speeds must be finite numbers in 0..200 with at most 2 decimal places.");
        }
        if (!parseBoolField(QStringLiteral("invert_x"), update.gamepadTouchpadInvertX)
            || !parseBoolField(QStringLiteral("invert_y"), update.gamepadTouchpadInvertY)) {
            return fail("Gamepad touchpad invert flags must be booleans.");
        }
    }
    if (acceptVirtualGamepadInputPreview) {
        const auto value = arguments.value(QStringLiteral("accept_virtual_gamepad_input"));
        if (!value.isBool()) return fail("Provide an explicit boolean accept_virtual_gamepad_input.");
        update.acceptVirtualGamepadInput = value.toBool();
    }
    if (vbuttonPanelPreview) {
        using namespace QKeyMapperConstants;
        const auto raw = arguments.value(QStringLiteral("vbutton_panel"));
        const auto fields = raw.toObject();
        if (!raw.isObject() || fields.isEmpty())
            return fail("Provide at least one VButton panel setting field.");
        const QSet<QString> allowedFields{
            QStringLiteral("columns"), QStringLiteral("max_rows"),
            QStringLiteral("button_width"), QStringLiteral("button_height"),
            QStringLiteral("opacity"), QStringLiteral("always_on_top"),
            QStringLiteral("default_show"), QStringLiteral("margin"),
            QStringLiteral("radius"), QStringLiteral("drag_enabled"),
            QStringLiteral("reference_point"), QStringLiteral("offset_x"),
            QStringLiteral("offset_y"), QStringLiteral("font_size"),
            QStringLiteral("font_weight"), QStringLiteral("font_family"),
            QStringLiteral("bg_color"), QStringLiteral("button_color"),
            QStringLiteral("pressed_color"), QStringLiteral("locked_color"),
            QStringLiteral("text_color")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowedFields.contains(it.key()))
                return fail("Unknown VButton panel field.");
        }
        const auto parseBoundedInt = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
            if (!fields.contains(key)) return true;
            const auto val = fields.value(key);
            const int parsed = val.toInt(minVal - 1);
            if (!val.isDouble() || val.toDouble() != parsed || parsed < minVal || parsed > maxVal)
                return false;
            target = parsed;
            return true;
        };
        const auto parseBoolField = [&](const QString &key, std::optional<bool> &target) -> bool {
            if (!fields.contains(key)) return true;
            const auto val = fields.value(key);
            if (!val.isBool()) return false;
            target = val.toBool();
            return true;
        };
        const auto parseColorHex = [&](const QString &key, int digits, std::optional<QString> &target) -> bool {
            if (!fields.contains(key)) return true;
            const auto val = fields.value(key);
            if (!val.isString()) return false;
            const QString color = val.toString();
            const QString hex = color.mid(1).toLower();
            if (!color.startsWith(QLatin1Char('#')) || !isLowerHex(hex, digits))
                return false;
            target = QLatin1Char('#') + hex;
            return true;
        };
        VButtonPanelUpdate panel;
        if (!parseBoundedInt(QStringLiteral("columns"), 1, 20, panel.columns)
            || !parseBoundedInt(QStringLiteral("max_rows"), 2, 999, panel.maxRows)
            || !parseBoundedInt(QStringLiteral("button_width"), 4, 640, panel.buttonWidth)
            || !parseBoundedInt(QStringLiteral("button_height"), 4, 640, panel.buttonHeight)
            || !parseBoundedInt(QStringLiteral("margin"), 0, 50, panel.margin)
            || !parseBoundedInt(QStringLiteral("radius"), 0, 100, panel.radius)
            || !parseBoundedInt(QStringLiteral("reference_point"), FLOATINGWINDOW_REFERENCEPOINT_MIN, FLOATINGWINDOW_REFERENCEPOINT_MAX, panel.referencePoint)
            || !parseBoundedInt(QStringLiteral("offset_x"), -50000, 50000, panel.offsetX)
            || !parseBoundedInt(QStringLiteral("offset_y"), -50000, 50000, panel.offsetY)
            || !parseBoundedInt(QStringLiteral("font_size"), VBTNPANEL_BTNFONTSIZE_MIN, VBTNPANEL_BTNFONTSIZE_MAX, panel.fontSize)
            || !parseBoundedInt(QStringLiteral("font_weight"), VBTNPANEL_FONT_WEIGHT_MIN, VBTNPANEL_FONT_WEIGHT_MAX, panel.fontWeight)) {
            return fail("VButton panel integer field is invalid or out of range.");
        }
        if (fields.contains(QStringLiteral("opacity"))) {
            const auto val = fields.value(QStringLiteral("opacity"));
            if (!val.isDouble()) return fail("VButton panel opacity must be a number between 0.10 and 1.00 with at most 2 decimals.");
            const double d = val.toDouble();
            if (!std::isfinite(d) || d < 0.10 || d > 1.00 || std::abs(d * 100.0 - std::round(d * 100.0)) > 1e-6)
                return fail("VButton panel opacity must be a finite number in 0.10..1.00 with at most 2 decimal places.");
            panel.opacity = std::round(d * 100.0) / 100.0;
        }
        if (!parseBoolField(QStringLiteral("always_on_top"), panel.alwaysOnTop)
            || !parseBoolField(QStringLiteral("default_show"), panel.defaultShow)
            || !parseBoolField(QStringLiteral("drag_enabled"), panel.dragEnabled)) {
            return fail("VButton panel boolean fields must be booleans.");
        }
        if (fields.contains(QStringLiteral("font_family"))) {
            const auto val = fields.value(QStringLiteral("font_family"));
            if (!val.isString()) return fail("VButton panel font_family must be a string.");
            const QString s = val.toString();
            if (s.size() > 255 || s.contains(QChar(0)) || s.contains(QLatin1Char('\r')) || s.contains(QLatin1Char('\n')))
                return fail("VButton panel font_family must be single-line and at most 255 characters.");
            panel.fontFamily = s.trimmed();
        }
        if (!parseColorHex(QStringLiteral("bg_color"), 8, panel.bgColor))
            return fail("VButton panel bg_color must be a #AARRGGBB hex string.");
        if (!parseColorHex(QStringLiteral("button_color"), 6, panel.buttonColor)
            || !parseColorHex(QStringLiteral("pressed_color"), 6, panel.pressedColor)
            || !parseColorHex(QStringLiteral("locked_color"), 6, panel.lockedColor)
            || !parseColorHex(QStringLiteral("text_color"), 6, panel.textColor)) {
            return fail("VButton panel button/pressed/locked/text colors must be #RRGGBB hex strings.");
        }
        update.vbuttonPanel = panel;
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseNotificationStyleUpdate(const QJsonObject &arguments,
    NotificationStyleUpdate &styleOut, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto fail = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const auto raw = arguments.value(QStringLiteral("notification_style"));
    const auto fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty())
        return fail("Provide at least one notification_style field.");
    const QSet<QString> allowedFields{
        QStringLiteral("font_color"), QStringLiteral("background_color"),
        QStringLiteral("font_family"), QStringLiteral("font_size"),
        QStringLiteral("font_weight"), QStringLiteral("font_italic"),
        QStringLiteral("display_duration"), QStringLiteral("fade_in_duration"),
        QStringLiteral("fade_out_duration"), QStringLiteral("border_radius"),
        QStringLiteral("padding"), QStringLiteral("opacity"),
        QStringLiteral("x_offset"), QStringLiteral("y_offset")};
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key()))
            return fail("Unknown notification_style field.");
    }
    const auto parseBoundedInt = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        const int parsed = val.toInt(minVal - 1);
        if (!val.isDouble() || val.toDouble() != parsed || parsed < minVal || parsed > maxVal)
            return false;
        target = parsed;
        return true;
    };
    const auto parseColorHex = [&](const QString &key, int digits, std::optional<QString> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        if (!val.isString()) return false;
        const QString color = val.toString();
        const QString hex = color.mid(1).toLower();
        if (!color.startsWith(QLatin1Char('#')) || !isLowerHex(hex, digits))
            return false;
        target = QLatin1Char('#') + hex;
        return true;
    };
    if (!parseColorHex(QStringLiteral("font_color"), 6, styleOut.fontColor))
        return fail("notification_style font_color must be a #RRGGBB hex string.");
    if (!parseColorHex(QStringLiteral("background_color"), 8, styleOut.backgroundColor))
        return fail("notification_style background_color must be a #AARRGGBB hex string.");
    if (fields.contains(QStringLiteral("font_family"))) {
        const auto val = fields.value(QStringLiteral("font_family"));
        if (!val.isString()) return fail("notification_style font_family must be a string.");
        const QString s = val.toString();
        if (s.size() > 255 || s.contains(QChar(0)) || s.contains(QLatin1Char('\r')) || s.contains(QLatin1Char('\n')))
            return fail("notification_style font_family must be single-line and at most 255 characters.");
        styleOut.fontFamily = s.trimmed();
    }
    if (!parseBoundedInt(QStringLiteral("font_size"), NOTIFICATION_FONT_SIZE_MIN, NOTIFICATION_FONT_SIZE_MAX, styleOut.fontSize)
        || !parseBoundedInt(QStringLiteral("font_weight"), NOTIFICATION_FONT_WEIGHT_MIN, NOTIFICATION_FONT_WEIGHT_MAX, styleOut.fontWeight)
        || !parseBoundedInt(QStringLiteral("display_duration"), NOTIFICATION_DURATION_MIN, NOTIFICATION_DURATION_MAX, styleOut.displayDuration)
        || !parseBoundedInt(QStringLiteral("fade_in_duration"), NOTIFICATION_DURATION_MIN, NOTIFICATION_DURATION_MAX, styleOut.fadeInDuration)
        || !parseBoundedInt(QStringLiteral("fade_out_duration"), NOTIFICATION_DURATION_MIN, NOTIFICATION_DURATION_MAX, styleOut.fadeOutDuration)
        || !parseBoundedInt(QStringLiteral("border_radius"), NOTIFICATION_BORDER_RADIUS_MIN, NOTIFICATION_BORDER_RADIUS_MAX, styleOut.borderRadius)
        || !parseBoundedInt(QStringLiteral("padding"), NOTIFICATION_PADDING_MIN, NOTIFICATION_PADDING_MAX, styleOut.padding)
        || !parseBoundedInt(QStringLiteral("x_offset"), NOTIFICATION_OFFSET_MIN, NOTIFICATION_OFFSET_MAX, styleOut.xOffset)
        || !parseBoundedInt(QStringLiteral("y_offset"), NOTIFICATION_OFFSET_MIN, NOTIFICATION_OFFSET_MAX, styleOut.yOffset)) {
        return fail("notification_style integer field is invalid or out of range.");
    }
    if (fields.contains(QStringLiteral("font_italic"))) {
        const auto val = fields.value(QStringLiteral("font_italic"));
        if (!val.isBool()) return fail("notification_style font_italic must be a boolean.");
        styleOut.fontItalic = val.toBool();
    }
    if (fields.contains(QStringLiteral("opacity"))) {
        const auto val = fields.value(QStringLiteral("opacity"));
        if (!val.isDouble()) return fail("notification_style opacity must be a number in 0.00..1.00 with at most 2 decimals.");
        const double d = val.toDouble();
        if (!std::isfinite(d) || d < NOTIFICATION_OPACITY_MIN || d > NOTIFICATION_OPACITY_MAX
            || std::abs(d * 100.0 - std::round(d * 100.0)) > 1e-6) {
            return fail("notification_style opacity must be a finite number in 0.00..1.00 with at most 2 decimal places.");
        }
        double canonical = std::round(d * 100.0) / 100.0;
        if (canonical == 0.0) canonical = 0.0;
        styleOut.opacity = canonical;
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseTrayIconsUpdate(const QJsonObject &arguments, TrayIconsUpdate &trayOut, const char *&errorOut)
{
    const auto fail = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const auto raw = arguments.value(QStringLiteral("tray_icons"));
    const auto fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty())
        return fail("Provide at least one tray_icons state field (idle, monitoring, global, matched).");
    const QSet<QString> allowedFields{
        QStringLiteral("idle"), QStringLiteral("monitoring"),
        QStringLiteral("global"), QStringLiteral("matched")};
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key()))
            return fail("Unknown tray_icons field.");
    }
    const auto parseIconName = [&](const QString &key, std::optional<QString> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        if (!val.isString()) return false;
        const QString s = val.toString();
        if (s.isEmpty() || s.size() > 255 || s.contains(QChar(0))
            || s.contains(QLatin1Char('\r')) || s.contains(QLatin1Char('\n'))) {
            return false;
        }
        target = s;
        return true;
    };
    if (!parseIconName(QStringLiteral("idle"), trayOut.idle)
        || !parseIconName(QStringLiteral("monitoring"), trayOut.monitoring)
        || !parseIconName(QStringLiteral("global"), trayOut.global)
        || !parseIconName(QStringLiteral("matched"), trayOut.matched)) {
        return fail("Each tray icon entry must be a non-empty single-line string of at most 255 characters.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseTabFloatingWindowUpdate(const QJsonObject &arguments, TabFloatingWindowUpdate &out, const char *&errorOut)
{
    const auto fail = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const auto raw = arguments.value(QStringLiteral("floating_window"));
    const auto fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty())
        return fail("Provide at least one floating_window field.");
    const QSet<QString> allowedFields{
        QStringLiteral("background_color"), QStringLiteral("size"), QStringLiteral("radius"),
        QStringLiteral("opacity"), QStringLiteral("reference_point"), QStringLiteral("position_x"),
        QStringLiteral("position_y"), QStringLiteral("mouse_pass_through"),
        QStringLiteral("mouse_pass_through_switch_key")};
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key()))
            return fail("Unknown floating_window field.");
    }
    const auto parseIntRange = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        const int parsed = val.toInt(minVal - 1);
        if (!val.isDouble() || std::floor(val.toDouble()) != val.toDouble()
            || parsed < minVal || parsed > maxVal) {
            return false;
        }
        target = parsed;
        return true;
    };
    if (fields.contains(QStringLiteral("background_color"))) {
        const auto val = fields.value(QStringLiteral("background_color"));
        if (!val.isString())
            return fail("floating_window.background_color must be \"default\" or an 8-digit hex string (#AARRGGBB).");
        const QString s = val.toString();
        static const QRegularExpression re(QStringLiteral("^#[0-9A-Fa-f]{8}$"));
        if (s != QLatin1String("default") && !re.match(s).hasMatch())
            return fail("floating_window.background_color must be \"default\" or an 8-digit hex string (#AARRGGBB).");
        out.backgroundColor = (s == QLatin1String("default")) ? s : s.toLower();
    }
    if (!parseIntRange(QStringLiteral("size"), QKeyMapperConstants::FLOATINGWINDOW_SIZE_MIN, QKeyMapperConstants::FLOATINGWINDOW_SIZE_MAX, out.size)
        || !parseIntRange(QStringLiteral("radius"), QKeyMapperConstants::FLOATINGWINDOW_RADIUS_MIN, QKeyMapperConstants::FLOATINGWINDOW_RADIUS_MAX, out.radius)
        || !parseIntRange(QStringLiteral("reference_point"), QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_MIN, QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_MAX, out.referencePoint)
        || !parseIntRange(QStringLiteral("position_x"), QKeyMapperConstants::FLOATINGWINDOW_POSITION_MIN_X, QKeyMapperConstants::FLOATINGWINDOW_POSITION_MAX_X, out.positionX)
        || !parseIntRange(QStringLiteral("position_y"), QKeyMapperConstants::FLOATINGWINDOW_POSITION_MIN_Y, QKeyMapperConstants::FLOATINGWINDOW_POSITION_MAX_Y, out.positionY)) {
        return fail("A floating_window integer field is invalid or out of range.");
    }
    if (fields.contains(QStringLiteral("opacity"))) {
        const auto val = fields.value(QStringLiteral("opacity"));
        const double rawOpacity = val.toDouble(-1.0);
        if (!val.isDouble() || !qIsFinite(rawOpacity)
            || rawOpacity < QKeyMapperConstants::FLOATINGWINDOW_OPACITY_MIN
            || rawOpacity > QKeyMapperConstants::FLOATINGWINDOW_OPACITY_MAX
            || std::abs(rawOpacity * 100.0 - double(qRound(rawOpacity * 100.0))) > 1e-6) {
            return fail("floating_window.opacity must be between 0.1 and 1.0 with at most 2 decimal places.");
        }
        out.opacity = double(qRound(rawOpacity * 100.0)) / 100.0;
    }
    if (fields.contains(QStringLiteral("mouse_pass_through"))) {
        const auto val = fields.value(QStringLiteral("mouse_pass_through"));
        if (!val.isBool()) return fail("floating_window.mouse_pass_through must be a boolean.");
        out.mousePassThrough = val.toBool();
    }
    if (fields.contains(QStringLiteral("mouse_pass_through_switch_key"))) {
        const auto val = fields.value(QStringLiteral("mouse_pass_through_switch_key"));
        const QString key = val.toString();
        if (!val.isString() || key.isEmpty() || key.size() > 64
            || key.contains(QLatin1Char('\0')) || key.contains(QLatin1Char('\r')) || key.contains(QLatin1Char('\n'))) {
            return fail("floating_window.mouse_pass_through_switch_key must be a non-empty single-line string of at most 64 characters.");
        }
        out.mousePassThroughSwitchKey = key;
    }
    return true;
}

static bool validateInAppImagePathSyntax(const QString &s, const char *&errorOut)
{
    const auto fail = [&](const char *message) {
        errorOut = message;
        return false;
    };
    if (s.isEmpty()) {
        return true;
    }
    if (s.size() > 260
        || s.contains(QLatin1Char('\0')) || s.contains(QLatin1Char('\r')) || s.contains(QLatin1Char('\n'))
        || s.contains(QLatin1Char(':'))) {
        return fail("Image path must be a relative path inside the application directory.");
    }
    if (s.startsWith(QLatin1Char('/')) || s.startsWith(QLatin1Char('\\'))) {
        return fail("Image path must be a relative path without a leading slash.");
    }
    QString norm = s;
    norm.replace(QLatin1Char('\\'), QLatin1Char('/'));
    const QStringList parts = norm.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    for (const QString &part : parts) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..")) {
            return fail("Image path must not contain empty or traversal segments.");
        }
    }
    const QString lower = norm.toLower();
    if (!lower.endsWith(QLatin1String(".ico"))
        && !lower.endsWith(QLatin1String(".png"))
        && !lower.endsWith(QLatin1String(".svg"))) {
        return fail("Image path must end with .ico, .png, or .svg.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseTabCustomImageUpdate(const QJsonObject &arguments, TabCustomImageUpdate &out, const char *&errorOut)
{
    const auto fail = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const auto raw = arguments.value(QStringLiteral("custom_image"));
    const auto fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty())
        return fail("Provide at least one custom_image field.");
    const QSet<QString> allowedFields{
        QStringLiteral("image_path"), QStringLiteral("show_position"), QStringLiteral("padding"),
        QStringLiteral("show_as_tray_icon"), QStringLiteral("show_as_floating_window"),
        QStringLiteral("tray_icon_pixel")};
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key()))
            return fail("Unknown custom_image field.");
    }
    if (fields.contains(QStringLiteral("image_path"))) {
        const auto val = fields.value(QStringLiteral("image_path"));
        if (!val.isString())
            return fail("custom_image.image_path must be a string.");
        const QString s = val.toString();
        if (!validateInAppImagePathSyntax(s, errorOut)) {
            return false;
        }
        out.imagePath = s;
    }
    const auto parseIntRange = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        const int parsed = val.toInt(minVal - 1);
        if (!val.isDouble() || std::floor(val.toDouble()) != val.toDouble()
            || parsed < minVal || parsed > maxVal) {
            return false;
        }
        target = parsed;
        return true;
    };
    if (!parseIntRange(QStringLiteral("show_position"), QKeyMapperConstants::TAB_CUSTOMIMAGE_POSITION_MIN, QKeyMapperConstants::TAB_CUSTOMIMAGE_POSITION_MAX, out.showPosition)
        || !parseIntRange(QStringLiteral("padding"), QKeyMapperConstants::TAB_CUSTOMIMAGE_PADDING_MIN, QKeyMapperConstants::TAB_CUSTOMIMAGE_PADDING_MAX, out.padding)) {
        return fail("A custom_image integer field is invalid or out of range.");
    }
    if (fields.contains(QStringLiteral("show_as_tray_icon"))) {
        const auto val = fields.value(QStringLiteral("show_as_tray_icon"));
        if (!val.isBool()) return fail("custom_image.show_as_tray_icon must be a boolean.");
        out.showAsTrayIcon = val.toBool();
    }
    if (fields.contains(QStringLiteral("show_as_floating_window"))) {
        const auto val = fields.value(QStringLiteral("show_as_floating_window"));
        if (!val.isBool()) return fail("custom_image.show_as_floating_window must be a boolean.");
        out.showAsFloatingWindow = val.toBool();
    }
    if (fields.contains(QStringLiteral("tray_icon_pixel"))) {
        const auto val = fields.value(QStringLiteral("tray_icon_pixel"));
        if (!val.isString())
            return fail("custom_image.tray_icon_pixel must be \"default\" or \"<W>x<H>\".");
        const QString pixel = val.toString();
        static const QRegularExpression re(QStringLiteral("^(default|[1-9][0-9]{0,3}x[1-9][0-9]{0,3})$"));
        if (!re.match(pixel).hasMatch())
            return fail("custom_image.tray_icon_pixel must be \"default\" or \"<W>x<H>\".");
        out.trayIconPixel = pixel;
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseMappingCrosshairUpdate(const QJsonValue &rawValue, MappingCrosshairUpdate &out, const char *&errorOut)
{
    const auto fail = [&](const char *msg) {
        errorOut = msg;
        return false;
    };
    const auto fields = rawValue.toObject();
    if (!rawValue.isObject() || fields.isEmpty()) {
        return fail("Provide a non-empty crosshair object.");
    }
    static const QSet<QString> allowedFields{
        QStringLiteral("center_color"), QStringLiteral("center_size"), QStringLiteral("center_opacity"),
        QStringLiteral("crosshair_color"), QStringLiteral("crosshair_width"), QStringLiteral("crosshair_length"),
        QStringLiteral("crosshair_opacity"), QStringLiteral("show_center"), QStringLiteral("show_top"),
        QStringLiteral("show_bottom"), QStringLiteral("show_left"), QStringLiteral("show_right"),
        QStringLiteral("x_offset"), QStringLiteral("y_offset")};
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key())) {
            return fail("Unknown crosshair field.");
        }
    }
    const auto parseColor = [&](const QString &key, std::optional<QString> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        if (!val.isString()) return false;
        const QString s = val.toString();
        static const QRegularExpression re(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
        if (s != QLatin1String("default") && !re.match(s).hasMatch()) {
            return false;
        }
        target = (s == QLatin1String("default")) ? s : s.toLower();
        return true;
    };
    const auto parseIntRange = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        const int parsed = val.toInt(minVal - 1);
        if (!val.isDouble() || std::floor(val.toDouble()) != val.toDouble()
            || parsed < minVal || parsed > maxVal) {
            return false;
        }
        target = parsed;
        return true;
    };
    const auto parseBoolField = [&](const QString &key, std::optional<bool> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        if (!val.isBool()) return false;
        target = val.toBool();
        return true;
    };
    if (!parseColor(QStringLiteral("center_color"), out.centerColor)
        || !parseColor(QStringLiteral("crosshair_color"), out.crosshairColor)) {
        return fail("crosshair color fields must be \"default\" or a 6-digit hex string (#RRGGBB).");
    }
    if (!parseIntRange(QStringLiteral("center_size"), QKeyMapperConstants::CROSSHAIR_CENTERSIZE_MIN, QKeyMapperConstants::CROSSHAIR_CENTERSIZE_MAX, out.centerSize)
        || !parseIntRange(QStringLiteral("center_opacity"), QKeyMapperConstants::CROSSHAIR_OPACITY_MIN, QKeyMapperConstants::CROSSHAIR_OPACITY_MAX, out.centerOpacity)
        || !parseIntRange(QStringLiteral("crosshair_width"), QKeyMapperConstants::CROSSHAIR_CROSSHAIRWIDTH_MIN, QKeyMapperConstants::CROSSHAIR_CROSSHAIRWIDTH_MAX, out.crosshairWidth)
        || !parseIntRange(QStringLiteral("crosshair_length"), QKeyMapperConstants::CROSSHAIR_CROSSHAIRLENGTH_MIN, QKeyMapperConstants::CROSSHAIR_CROSSHAIRLENGTH_MAX, out.crosshairLength)
        || !parseIntRange(QStringLiteral("crosshair_opacity"), QKeyMapperConstants::CROSSHAIR_OPACITY_MIN, QKeyMapperConstants::CROSSHAIR_OPACITY_MAX, out.crosshairOpacity)
        || !parseIntRange(QStringLiteral("x_offset"), QKeyMapperConstants::CROSSHAIR_X_OFFSET_MIN, QKeyMapperConstants::CROSSHAIR_X_OFFSET_MAX, out.xOffset)
        || !parseIntRange(QStringLiteral("y_offset"), QKeyMapperConstants::CROSSHAIR_Y_OFFSET_MIN, QKeyMapperConstants::CROSSHAIR_Y_OFFSET_MAX, out.yOffset)) {
        return fail("A crosshair integer field is invalid or out of range.");
    }
    if (!parseBoolField(QStringLiteral("show_center"), out.showCenter)
        || !parseBoolField(QStringLiteral("show_top"), out.showTop)
        || !parseBoolField(QStringLiteral("show_bottom"), out.showBottom)
        || !parseBoolField(QStringLiteral("show_left"), out.showLeft)
        || !parseBoolField(QStringLiteral("show_right"), out.showRight)) {
        return fail("crosshair visibility fields must be booleans.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseMappingFloatingButtonUpdate(const QJsonValue &rawValue, MappingFloatingButtonUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto fail = [&](const char *msg) {
        errorOut = msg;
        return false;
    };
    const auto fields = rawValue.toObject();
    if (!rawValue.isObject() || fields.isEmpty()) {
        return fail("Provide a non-empty floating_button object.");
    }
    static const QSet<QString> allowedFields{
        QStringLiteral("style_code"), QStringLiteral("enable"), QStringLiteral("label"),
        QStringLiteral("show_on_mapping_start"), QStringLiteral("show_tool_tip"),
        QStringLiteral("sync_pressed_locked_state"), QStringLiteral("always_on_top"),
        QStringLiteral("mouse_pass_through"), QStringLiteral("drag_to_move"),
        QStringLiteral("sync_group_id"),
        QStringLiteral("button_color"), QStringLiteral("pressed_color"), QStringLiteral("locked_color"),
        QStringLiteral("text_color"), QStringLiteral("border_color"), QStringLiteral("border_width"),
        QStringLiteral("width"), QStringLiteral("height"), QStringLiteral("font_size"),
        QStringLiteral("font_weight"), QStringLiteral("font_family"), QStringLiteral("radius"),
        QStringLiteral("normal_opacity"), QStringLiteral("pressed_opacity"), QStringLiteral("locked_opacity"),
        QStringLiteral("enable_gradient_fill"), QStringLiteral("enable_hover_animation"),
        QStringLiteral("hover_effect_strength"), QStringLiteral("hover_glow_strength"),
        QStringLiteral("hover_contrast_mode"), QStringLiteral("hover_custom_color"),
        QStringLiteral("hover_animation_duration"),
        QStringLiteral("reference_point"), QStringLiteral("x_offset"), QStringLiteral("y_offset")};
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key())) {
            return fail("Unknown floating_button field.");
        }
    }
    const auto parseColor = [&](const QString &key, std::optional<QString> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        if (!val.isString()) return false;
        const QString s = val.toString();
        static const QRegularExpression re6(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
        static const QRegularExpression re8(QStringLiteral("^#[0-9A-Fa-f]{8}$"));
        if (s == QLatin1String("default")) {
            target = s;
            return true;
        }
        if (re6.match(s).hasMatch()) {
            target = QStringLiteral("#ff") + s.mid(1).toLower();
            return true;
        }
        if (re8.match(s).hasMatch()) {
            target = s.toLower();
            return true;
        }
        return false;
    };
    const auto parseIntRange = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        const int parsed = val.toInt(minVal - 1);
        if (!val.isDouble() || std::floor(val.toDouble()) != val.toDouble()
            || parsed < minVal || parsed > maxVal) {
            return false;
        }
        target = parsed;
        return true;
    };
    const auto parseBoolField = [&](const QString &key, std::optional<bool> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        if (!val.isBool()) return false;
        target = val.toBool();
        return true;
    };
    const auto parseOpacity = [&](const QString &key, std::optional<double> &target) -> bool {
        if (!fields.contains(key)) return true;
        const auto val = fields.value(key);
        const double rawOpacity = val.toDouble(-1.0);
        if (!val.isDouble() || !qIsFinite(rawOpacity)
            || rawOpacity < FLOATINGBUTTON_OPACITY_MIN || rawOpacity > FLOATINGBUTTON_OPACITY_MAX
            || std::abs(rawOpacity * 100.0 - double(qRound(rawOpacity * 100.0))) > 1e-6) {
            return false;
        }
        target = double(qRound(rawOpacity * 100.0)) / 100.0;
        return true;
    };

    if (fields.contains(QStringLiteral("style_code"))) {
        const auto val = fields.value(QStringLiteral("style_code"));
        const QString s = val.toString();
        if (!val.isString() || s.trimmed().isEmpty() || s.size() > 4096
            || s.contains(QChar(0)) || s.contains(QLatin1Char('\r')) || s.contains(QLatin1Char('\n'))) {
            return fail("floating_button.style_code must be a non-empty single-line string of at most 4096 UTF-16 code units.");
        }
        out.styleCode = s;
    }
    if (fields.contains(QStringLiteral("label"))) {
        const auto val = fields.value(QStringLiteral("label"));
        const QString s = val.toString();
        if (!val.isString() || s.size() > 255
            || s.contains(QChar(0)) || s.contains(QLatin1Char('\r')) || s.contains(QLatin1Char('\n'))
            || s.contains(QLatin1Char('#')) || s.contains(QLatin1Char('|'))) {
            return fail("floating_button.label must be a single-line string without '#', '|', or newlines (max 255 UTF-16 code units).");
        }
        out.label = s;
    }
    if (fields.contains(QStringLiteral("font_family"))) {
        const auto val = fields.value(QStringLiteral("font_family"));
        const QString s = val.toString();
        if (!val.isString() || s.size() > 255
            || s.contains(QChar(0)) || s.contains(QLatin1Char('\r')) || s.contains(QLatin1Char('\n'))) {
            return fail("floating_button.font_family must be single-line and at most 255 UTF-16 code units.");
        }
        out.fontFamily = s.trimmed();
    }
    if (!parseColor(QStringLiteral("button_color"), out.buttonColor)
        || !parseColor(QStringLiteral("pressed_color"), out.pressedColor)
        || !parseColor(QStringLiteral("locked_color"), out.lockedColor)
        || !parseColor(QStringLiteral("text_color"), out.textColor)
        || !parseColor(QStringLiteral("border_color"), out.borderColor)
        || !parseColor(QStringLiteral("hover_custom_color"), out.hoverCustomColor)) {
        return fail("floating_button color fields must be \"default\", #RRGGBB, or #AARRGGBB.");
    }
    if (!parseOpacity(QStringLiteral("normal_opacity"), out.normalOpacity)
        || !parseOpacity(QStringLiteral("pressed_opacity"), out.pressedOpacity)
        || !parseOpacity(QStringLiteral("locked_opacity"), out.lockedOpacity)) {
        return fail("floating_button opacity fields must be finite numbers in 0.01..1.00 with at most 2 decimal places.");
    }
    if (!parseIntRange(QStringLiteral("sync_group_id"), FLOATINGBUTTON_SYNCGROUPID_MIN, FLOATINGBUTTON_SYNCGROUPID_MAX, out.syncGroupId)
        || !parseIntRange(QStringLiteral("border_width"), FLOATINGBUTTON_BORDER_WIDTH_MIN, FLOATINGBUTTON_BORDER_WIDTH_MAX, out.borderWidth)
        || !parseIntRange(QStringLiteral("width"), FLOATINGBUTTON_WIDTH_MIN, FLOATINGBUTTON_WIDTH_MAX, out.width)
        || !parseIntRange(QStringLiteral("height"), FLOATINGBUTTON_HEIGHT_MIN, FLOATINGBUTTON_HEIGHT_MAX, out.height)
        || !parseIntRange(QStringLiteral("font_size"), FLOATINGBUTTON_FONT_SIZE_MIN, FLOATINGBUTTON_FONT_SIZE_MAX, out.fontSize)
        || !parseIntRange(QStringLiteral("font_weight"), FLOATINGBUTTON_FONT_WEIGHT_MIN, FLOATINGBUTTON_FONT_WEIGHT_MAX, out.fontWeight)
        || !parseIntRange(QStringLiteral("radius"), FLOATINGBUTTON_RADIUS_MIN, FLOATINGBUTTON_RADIUS_MAX, out.radius)
        || !parseIntRange(QStringLiteral("hover_effect_strength"), FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_MIN, FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_MAX, out.hoverEffectStrength)
        || !parseIntRange(QStringLiteral("hover_glow_strength"), FLOATINGBUTTON_HOVER_GLOW_STRENGTH_MIN, FLOATINGBUTTON_HOVER_GLOW_STRENGTH_MAX, out.hoverGlowStrength)
        || !parseIntRange(QStringLiteral("hover_contrast_mode"), FLOATINGBUTTON_HOVER_CONTRASTMODE_MIN, FLOATINGBUTTON_HOVER_CONTRASTMODE_MAX, out.hoverContrastMode)
        || !parseIntRange(QStringLiteral("hover_animation_duration"), FLOATINGBUTTON_HOVER_ANIMATION_DURATION_MIN, FLOATINGBUTTON_HOVER_ANIMATION_DURATION_MAX, out.hoverAnimationDuration)
        || !parseIntRange(QStringLiteral("reference_point"), FLOATINGWINDOW_REFERENCEPOINT_MIN, FLOATINGWINDOW_REFERENCEPOINT_MAX, out.referencePoint)
        || !parseIntRange(QStringLiteral("x_offset"), FLOATINGBUTTON_OFFSET_MIN, FLOATINGBUTTON_OFFSET_MAX, out.xOffset)
        || !parseIntRange(QStringLiteral("y_offset"), FLOATINGBUTTON_OFFSET_MIN, FLOATINGBUTTON_OFFSET_MAX, out.yOffset)) {
        return fail("A floating_button integer field is invalid or out of range.");
    }
    if (!parseBoolField(QStringLiteral("enable"), out.enable)
        || !parseBoolField(QStringLiteral("show_on_mapping_start"), out.showOnMappingStart)
        || !parseBoolField(QStringLiteral("show_tool_tip"), out.showToolTip)
        || !parseBoolField(QStringLiteral("sync_pressed_locked_state"), out.syncPressedLockedState)
        || !parseBoolField(QStringLiteral("always_on_top"), out.alwaysOnTop)
        || !parseBoolField(QStringLiteral("mouse_pass_through"), out.mousePassThrough)
        || !parseBoolField(QStringLiteral("drag_to_move"), out.dragToMove)
        || !parseBoolField(QStringLiteral("enable_gradient_fill"), out.enableGradientFill)
        || !parseBoolField(QStringLiteral("enable_hover_animation"), out.enableHoverAnimation)) {
        return fail("floating_button boolean fields must be booleans.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseMappingKeyCommentsUpdate(const QJsonValue &raw, MappingKeyCommentsUpdate &out, const char *&errorOut)
{
    const auto fail = [&](const char *msg) {
        errorOut = msg;
        return false;
    };
    if (!raw.isObject()) {
        return fail("key_comments must be an object.");
    }
    const QJsonObject fields = raw.toObject();
    if (fields.isEmpty()) {
        return fail("Provide at least one key_comments field.");
    }
    const auto parseList = [&](const QJsonValue &val, std::optional<QStringList> &target) -> bool {
        if (!val.isArray()) {
            return fail("Comment list must be an array of strings.");
        }
        const QJsonArray arr = val.toArray();
        if (arr.size() > 512) {
            return fail("Comment list must contain at most 512 entries.");
        }
        QStringList parsed;
        parsed.reserve(arr.size());
        for (const QJsonValue &item : arr) {
            if (!item.isString()) {
                return fail("Each segment comment must be a string.");
            }
            const QString s = item.toString();
            if (s.size() > 1024 || s.contains(QLatin1Char('\0'))) {
                return fail("Each segment comment must be at most 1024 UTF-16 code units without NUL.");
            }
            parsed.append(s);
        }
        target = std::move(parsed);
        return true;
    };
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (it.key() == QLatin1String("mapping_key_comments")) {
            if (!parseList(it.value(), out.mappingKeyComments)) return false;
        } else if (it.key() == QLatin1String("key_up_mapping_key_comments")) {
            if (!parseList(it.value(), out.keyUpMappingKeyComments)) return false;
        } else {
            return fail("Unknown key_comments field.");
        }
    }
    if (!out.hasAny()) {
        return fail("Provide at least one key_comments field.");
    }
    return true;
}

enum class RowDirectPreviewKind { Crosshair, FloatingButton, KeyComments, MappingCode };

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool validateRowAppearancePreview(RowDirectPreviewKind kind, const QJsonObject &arguments,
    MappingChangeRequest &result, const char *&errorOut)
{
    const auto fail = [&](const char *msg) {
        errorOut = msg;
        return false;
    };
    const auto reference = arguments.value(QStringLiteral("source_ref"));
    const QString refStr = reference.toString();
    const auto parts = refStr.split(QLatin1Char(':'));
    bool tabOk = false, rowOk = false;
    const int tab = parts.size() == 4 ? parts.at(2).toInt(&tabOk) : -1;
    const int row = parts.size() == 4 ? parts.at(3).toInt(&rowOk) : -1;
    if (!reference.isString() || refStr.size() > 128 || parts.size() != 4
        || !isLowerHex(parts.at(0), 64) || parts.at(1) != QStringLiteral("row") || !tabOk || !rowOk
        || tab < 0 || row < 0 || QString::number(tab) != parts.at(2) || QString::number(row) != parts.at(3)) {
        return fail("A canonical current source row is required.");
    }
    result.action = MappingChangeAction::UpdateMapping;
    result.update.sourceReference = refStr;
    result.update.sourceRevision = parts.at(0);
    result.update.sourceTabRef = parts.at(0) + QStringLiteral(":source:") + parts.at(2);
    result.update.sourceRow = row;
    result.update.sendMethod = -1;
    if (kind == RowDirectPreviewKind::Crosshair) {
        MappingCrosshairUpdate parsedCrosshair;
        if (!parseMappingCrosshairUpdate(arguments.value(QStringLiteral("crosshair")), parsedCrosshair, errorOut)) {
            return false;
        }
        result.update.crosshair = parsedCrosshair;
    } else if (kind == RowDirectPreviewKind::FloatingButton) {
        MappingFloatingButtonUpdate parsedFloatingButton;
        if (!parseMappingFloatingButtonUpdate(arguments.value(QStringLiteral("floating_button")), parsedFloatingButton, errorOut)) {
            return false;
        }
        result.update.floatingButton = parsedFloatingButton;
    } else if (kind == RowDirectPreviewKind::KeyComments) {
        MappingKeyCommentsUpdate parsedComments;
        if (!parseMappingKeyCommentsUpdate(arguments.value(QStringLiteral("key_comments")), parsedComments, errorOut)) {
            return false;
        }
        result.update.keyComments = std::move(parsedComments);
    } else {
        const auto rawCode = arguments.value(QStringLiteral("mapping_code"));
        if (!rawCode.isString()) {
            return fail("mapping_code must be a string.");
        }
        const QString code = rawCode.toString();
        if (code.trimmed().isEmpty() || code.size() > 65536 || code.contains(QChar::Null)) {
            return fail("mapping_code must be a non-empty string up to 65536 UTF-16 code units without NUL.");
        }
        result.update.mappingCode = code;
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
bool parseMacroOpsArguments(const QString &action, const QJsonObject &arguments,
    MappingChangeRequest &result, const char *&errorOut)
{
    const auto fail = [&](const char *msg) {
        errorOut = msg;
        return false;
    };
    const auto value = arguments.value(QStringLiteral("macro"));
    if (arguments.size() != 2 || !value.isObject()) {
        return fail("Macro changes require only action and macro.");
    }
    const auto fields = value.toObject();
    auto &macro = result.macro;
    macro.catalogRevision = fields.value(QStringLiteral("catalog_revision")).toString();
    macro.scope = fields.value(QStringLiteral("scope")).toString();
    if (!isLowerHex(macro.catalogRevision, 64)
        || (macro.scope != QLatin1String("configuration") && macro.scope != QLatin1String("universal"))) {
        return fail("Provide the current macro catalog revision and an explicit scope.");
    }
    const auto parseDistinctNames = [&](const QJsonValue &rawNames, QStringList &outNames, const char *countMsg) {
        if (!rawNames.isArray()) return fail(countMsg);
        const auto names = rawNames.toArray();
        if (names.isEmpty() || names.size() > 100) return fail(countMsg);
        QSet<QString> distinct;
        for (const auto &entry : names) {
            if (!entry.isString()) return fail("Macro names must be distinct, non-empty strings.");
            const auto name = entry.toString();
            if (name.isEmpty() || name.size() > 32767 || name.contains(QChar::Null) || distinct.contains(name)) {
                return fail("Macro names must be distinct, non-empty strings.");
            }
            distinct.insert(name);
            outNames.append(name);
        }
        return true;
    };
    if (action == QLatin1String("macro.move")) {
        const QSet<QString> allowed{QStringLiteral("catalog_revision"), QStringLiteral("scope"),
            QStringLiteral("names"), QStringLiteral("position")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowed.contains(it.key())) return fail("Unknown macro argument.");
        }
        if (!parseDistinctNames(fields.value(QStringLiteral("names")), macro.namesToMove,
                "Provide one to 100 macro names to move.")) {
            return false;
        }
        const auto pos = fields.value(QStringLiteral("position"));
        const QString posStr = pos.toString();
        if (!pos.isString() || (posStr != QLatin1String("up") && posStr != QLatin1String("down")
            && posStr != QLatin1String("top") && posStr != QLatin1String("bottom"))) {
            return fail("Macro move position must be up, down, top, or bottom.");
        }
        macro.movePosition = posStr;
        result.action = MappingChangeAction::MoveMacro;
        return true;
    }
    if (action == QLatin1String("macro.duplicate")) {
        const QSet<QString> allowed{QStringLiteral("catalog_revision"), QStringLiteral("scope"),
            QStringLiteral("names"), QStringLiteral("target_scope"), QStringLiteral("copy_to")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowed.contains(it.key())) return fail("Unknown macro argument.");
        }
        if (!parseDistinctNames(fields.value(QStringLiteral("names")), macro.namesToDuplicate,
                "Provide one to 100 macro names to duplicate.")) {
            return false;
        }
        const auto targetScopeVal = fields.value(QStringLiteral("target_scope"));
        if (!targetScopeVal.isUndefined()) {
            const QString ts = targetScopeVal.toString();
            if (!targetScopeVal.isString() || (ts != QLatin1String("configuration") && ts != QLatin1String("universal"))) {
                return fail("Macro target_scope must be configuration or universal.");
            }
            macro.targetScope = ts;
        } else {
            macro.targetScope = macro.scope;
        }
        const auto copyToVal = fields.value(QStringLiteral("copy_to"));
        if (!copyToVal.isObject()) {
            return fail("Macro duplicate requires copy_to with position.");
        }
        const auto copyTo = copyToVal.toObject();
        const auto posVal = copyTo.value(QStringLiteral("position"));
        const QString posStr = posVal.toString();
        const bool relative = (posStr == QLatin1String("above") || posStr == QLatin1String("below"));
        const bool absolute = (posStr == QLatin1String("top") || posStr == QLatin1String("bottom"));
        if (!posVal.isString() || (!relative && !absolute)) {
            return fail("Macro copy_to position must be top, bottom, above, or below.");
        }
        if (relative) {
            const auto anchorVal = copyTo.value(QStringLiteral("anchor_name"));
            const QString anchor = anchorVal.toString();
            if (copyTo.size() != 2 || !anchorVal.isString() || anchor.isEmpty()
                || anchor.size() > 32767 || anchor.contains(QChar::Null)) {
                return fail("Relative macro duplication needs above or below and an exact anchor_name.");
            }
            macro.anchorName = anchor;
        } else if (copyTo.size() != 1) {
            return fail("Top or bottom macro duplication does not accept anchor_name or unknown fields.");
        }
        macro.duplicatePosition = posStr;
        result.action = MappingChangeAction::DuplicateMacro;
        return true;
    }
    if (action == QLatin1String("macro.rename")) {
        const QSet<QString> allowed{QStringLiteral("catalog_revision"), QStringLiteral("scope"),
            QStringLiteral("old_name"), QStringLiteral("new_name")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowed.contains(it.key())) return fail("Unknown macro argument.");
        }
        const auto oldVal = fields.value(QStringLiteral("old_name"));
        const auto newVal = fields.value(QStringLiteral("new_name"));
        const QString oldStr = oldVal.toString();
        const QString newStr = newVal.toString();
        if (!oldVal.isString() || oldStr.isEmpty() || oldStr.size() > 32767 || oldStr.contains(QChar::Null)
            || !newVal.isString() || newStr.isEmpty() || newStr.size() > 32767 || newStr.contains(QChar::Null)) {
            return fail("Macro rename requires non-empty old_name and new_name strings.");
        }
        macro.oldName = oldStr;
        macro.newName = newStr;
        result.action = MappingChangeAction::RenameMacro;
        return true;
    }
    return fail("Unknown macro action.");
}
}

const char *mappingRowMoveAction(MappingRowMove move)
{
    switch (move) {
    case MappingRowMove::Up: return "mapping.move_up";
    case MappingRowMove::Down: return "mapping.move_down";
    case MappingRowMove::Top: return "mapping.move_to_top";
    case MappingRowMove::Bottom: return "mapping.move_to_bottom";
    case MappingRowMove::None: break;
    }
    return "";
}

bool isBasicMappingKey(const QString &text)
{
    return text.size() == 1 && ((text.at(0) >= QLatin1Char('A') && text.at(0) <= QLatin1Char('Z'))
        || (text.at(0) >= QLatin1Char('0') && text.at(0) <= QLatin1Char('9')));
}

bool isValidOriginalKeyInput(const QString &text)
{
    return !text.isEmpty() && text.size() <= 1024
        && !text.contains(QChar::Null)
        && !text.contains(QLatin1Char('\r')) && !text.contains(QLatin1Char('\n'))
        && text == text.trimmed();
}

bool isValidMappingKeyInput(const QString &text)
{
    return !text.isEmpty() && text.size() <= 32767
        && !text.contains(QChar::Null)
        && !text.trimmed().isEmpty();
}

bool isMappingChangeMethod(const QString &method)
{
    return method == QStringLiteral("qkm_preview_changes") || method == QStringLiteral("qkm_apply_changes")
        || method == QStringLiteral("qkm_cancel_changes") || method == QStringLiteral("qkm_get_operation")
        || method == QStringLiteral("qkm_stop_mapping") || method == QStringLiteral("qkm_start_mapping");
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool validateConfigMacroAndIgnorePreview(const QJsonValue &action, const QJsonObject &arguments,
    MappingChangeRequest &result, const char *&errorOut)
{
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    if (action == QLatin1String("configuration.import")) {
        auto &binding = result.configurationImport;
        binding.catalogRevision = arguments.value(QStringLiteral("catalog_revision")).toString();
        const auto groups = arguments.value(QStringLiteral("groups")).toArray();
        const auto conflict = arguments.value(QStringLiteral("on_conflict"));
        if (arguments.size() != 5 || !isLowerHex(binding.catalogRevision, 64)
            || groups.isEmpty() || groups.size() > MaxConfigurationBackupGroups
            || (conflict != QLatin1String("keep") && conflict != QLatin1String("overwrite")))
            return failMsg("Select up to 100 ordinary groups, a current catalog revision, a backup, and a conflict policy.");
        QSet<QString> distinct;
        for (const auto &item : groups) {
            const QString group = item.toString();
            if (group.isEmpty() || group != group.trimmed() || group.size() > 32767 || group.contains(QLatin1Char('\0'))
                || group.contains(QLatin1Char('\r')) || group.contains(QLatin1Char('\n')) || distinct.contains(group))
                return failMsg("Use distinct, nonempty single-line group names.");
            distinct.insert(group);
            binding.groups.append(group);
        }
        binding.document = decodeBackupDocument(arguments.value(QStringLiteral("document_base64")), MaxConfigurationBackupBytes);
        if (binding.document.isEmpty()) return failMsg("Provide a valid bounded base64 configuration backup.");
        binding.overwrite = conflict == QLatin1String("overwrite");
        result.action = MappingChangeAction::ImportConfiguration;
        return true;
    }
    if (action == QLatin1String("configuration.save_import")) {
        auto &binding = result.configurationImport;
        binding.draftId = arguments.value(QStringLiteral("import_draft_id")).toString();
        if (arguments.size() != 2 || !isLowerHex(binding.draftId, 32))
            return failMsg("Provide the exact configuration import draft ID.");
        result.action = MappingChangeAction::SaveConfigurationImport;
        return true;
    }
    if ((action == QLatin1String("configuration.move") || action == QLatin1String("configuration.reset_order")
            || action == QLatin1String("configuration.remove") || action == QLatin1String("configuration.load")
            || action == QLatin1String("configuration.load_empty"))) {
        auto &binding = result.configurationList;
        binding.catalogRevision = arguments.value(QStringLiteral("catalog_revision")).toString();
        const bool move = action == QLatin1String("configuration.move");
        const bool remove = action == QLatin1String("configuration.remove");
        const bool loadEmpty = action == QLatin1String("configuration.load_empty");
        if (move) binding.action = ConfigurationListAction::Move;
        else if (remove) binding.action = ConfigurationListAction::Remove;
        else if (action == QLatin1String("configuration.load")) binding.action = ConfigurationListAction::Load;
        else if (loadEmpty) binding.action = ConfigurationListAction::LoadEmpty;
        const bool needsGroup = !binding.reset() && !loadEmpty;
        const int expectedFields = move ? 4 : needsGroup ? 3 : 2;
        if (!isLowerHex(binding.catalogRevision, 64) || arguments.size() != expectedFields)
            return failMsg("Provide the current configuration catalog revision and the exact groups required by this action.");
        if (needsGroup) {
            const auto validName = [](const QString &name) {
                return !name.isEmpty() && name == name.trimmed() && name.size() <= 32767 && !name.contains(QChar::Null)
                    && !name.contains(QLatin1Char('\r')) && !name.contains(QLatin1Char('\n'));
            };
            binding.group = arguments.value(QStringLiteral("group")).toString();
            if (move) binding.targetGroup = arguments.value(QStringLiteral("target_group")).toString();
            if (!validName(binding.group) || (move && !validName(binding.targetGroup)))
                return failMsg("Provide the exact single-line group names.");
        }
        result.action = MappingChangeAction::ChangeConfigurationList;
        return true;
    }
    if (action == QLatin1String("table.import")) {
        auto &table = result.update;
        table.sourceTabRef = arguments.value(QStringLiteral("source_tab_ref")).toString();
        table.sourceRevision = table.sourceTabRef.left(64);
        const auto source = validateSourceQueryArguments({{QStringLiteral("entity"), QStringLiteral("mappings")},
            {QStringLiteral("source_revision"), table.sourceRevision}, {QStringLiteral("source_tab_ref"), table.sourceTabRef}});
        if (arguments.size() != 3 || !source.ok())
            return failMsg("Provide the attached source Tab reference and a bounded table backup.");
        table.tableImportDocument = decodeBackupDocument(arguments.value(QStringLiteral("document_base64")), MaxTableBackupBytes);
        if (table.tableImportDocument.isEmpty()) return failMsg("Provide a valid bounded base64 document.");
        result.action = MappingChangeAction::UpdateMapping;
        return true;
    }
    if (action == QLatin1String("macro.move")
        || action == QLatin1String("macro.duplicate")
        || action == QLatin1String("macro.rename")) {
        const char *errorMsg = nullptr;
        if (!parseMacroOpsArguments(action.toString(), arguments, result, errorMsg)) {
            return failMsg(errorMsg ? errorMsg : "Invalid macro arguments.");
        }
        return true;
    }
    const bool macroDelete = action == QLatin1String("macro.delete");
    const bool macroImport = action == QLatin1String("macro.import");
    if ((macroDelete || macroImport || action == QLatin1String("macro.upsert"))) {
        const auto value = arguments.value(QStringLiteral("macro"));
        if (arguments.size() != 2 || !value.isObject()) return failMsg("Macro changes require only action and macro.");
        const auto fields = value.toObject();
        const auto allowed = macroDelete
            ? QSet<QString>{QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("names")}
            : macroImport ? QSet<QString>{QStringLiteral("catalog_revision"), QStringLiteral("scope"),
                QStringLiteral("on_conflict"), QStringLiteral("document_base64")}
            : QSet<QString>{QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("name"),
                QStringLiteral("content"), QStringLiteral("category"), QStringLiteral("note"), QStringLiteral("insert_at"),
                QStringLiteral("segment_comments")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowed.contains(it.key())) return failMsg("Unknown macro argument.");
        }
        auto &macro = result.macro;
        macro.catalogRevision = fields.value(QStringLiteral("catalog_revision")).toString();
        macro.scope = fields.value(QStringLiteral("scope")).toString();
        if (!isLowerHex(macro.catalogRevision, 64)
            || (macro.scope != QLatin1String("configuration") && macro.scope != QLatin1String("universal"))) {
            return failMsg("Provide the current macro catalog revision and an explicit scope.");
        }
        if (macroImport) {
            const auto policy = fields.value(QStringLiteral("on_conflict"));
            if (policy != QLatin1String("keep") && policy != QLatin1String("overwrite")) {
                return failMsg("Macro import requires keep or overwrite and a bounded backup document.");
            }
            macro.importDocument = decodeBackupDocument(fields.value(QStringLiteral("document_base64")), MaxMacroBackupBytes);
            if (macro.importDocument.isEmpty()) {
                return failMsg("Provide a valid bounded base64 document.");
            }
            macro.overwriteImportDuplicates = policy == QLatin1String("overwrite");
            result.action = MappingChangeAction::ImportMacro;
            return true;
        }
        if (macroDelete) {
            const auto names = fields.value(QStringLiteral("names")).toArray();
            if (names.isEmpty() || names.size() > 100) return failMsg("Provide one to 100 macro names to delete.");
            QSet<QString> distinct;
            for (const auto &value : names) {
                const auto name = value.toString();
                if (name.isEmpty() || name.size() > 32767 || name.contains(QChar::Null) || distinct.contains(name))
                    return failMsg("Macro names must be distinct, non-empty strings.");
                distinct.insert(name);
                macro.namesToDelete.append(name);
            }
            result.action = MappingChangeAction::DeleteMacro;
            return true;
        }
        macro.name = fields.value(QStringLiteral("name")).toString();
        macro.content = fields.value(QStringLiteral("content")).toString();
        const auto optionalText = [&](const QString &key, std::optional<QString> &output) {
            const auto text = fields.value(key);
            if (text.isUndefined() || text.isNull()) return true;
            if (!text.isString() || text.toString().size() > 32767 || text.toString().contains(QChar::Null)) return false;
            output = text.toString();
            return true;
        };
        if (macro.name.isEmpty() || macro.name.size() > 32767 || macro.name.contains(QChar::Null)
            || macro.content.isEmpty() || macro.content.size() > QKeyMapperConstants::MAPPINGKEY_LINE_EDIT_MAX_LENGTH
            || macro.content.contains(QChar::Null)
            || !optionalText(QStringLiteral("category"), macro.category) || !optionalText(QStringLiteral("note"), macro.note)) {
            return failMsg("Provide the macro catalog revision, scope, name and content. Category and note are optional strings.");
        }
        const auto placement = fields.value(QStringLiteral("insert_at"));
        if (!placement.isUndefined() && !placement.isNull()) {
            const auto object = placement.toObject();
            const auto position = object.value(QStringLiteral("position")).toString();
            macro.anchorName = object.value(QStringLiteral("anchor_name")).toString();
            if (object.size() != 2 || (position != QLatin1String("above") && position != QLatin1String("below"))
                || macro.anchorName.isEmpty() || macro.anchorName.size() > 32767 || macro.anchorName.contains(QChar::Null)) {
                return failMsg("Macro insertion needs above or below and an exact anchor name.");
            }
            macro.insertBelow = position == QLatin1String("below");
        }
        const auto comments = fields.value(QStringLiteral("segment_comments"));
        if (!comments.isUndefined() && !comments.isNull()) {
            const auto array = comments.toArray();
            if (array.isEmpty()) return failMsg("Segment comments require a non-empty array of strings.");
            QStringList parsed;
            parsed.reserve(array.size());
            for (const auto &item : array) {
                const auto text = item.toString();
                if (!item.isString() || text.size() > 32767 || text.contains(QChar::Null))
                    return failMsg("Invalid macro segment comment.");
                parsed.append(text);
            }
            macro.segmentComments = std::move(parsed);
        }
        result.action = MappingChangeAction::UpsertMacro;
        return true;
    }
    if (action == QLatin1String("ignore_rules.upsert")) {
        const auto value = arguments.value(QStringLiteral("ignore_rule"));
        if (arguments.size() != 2 || !value.isObject()) {
            return failMsg("Ignore rule updates require only action and ignore_rule.");
        }
        const auto fields = value.toObject();
        const QSet<QString> allowedKeys{
            QStringLiteral("catalog_revision"), QStringLiteral("rule_name"),
            QStringLiteral("process_name"), QStringLiteral("process_match_mode"),
            QStringLiteral("window_title"), QStringLiteral("window_title_match_mode"),
            QStringLiteral("class_name"), QStringLiteral("class_name_match_mode"),
            QStringLiteral("description"), QStringLiteral("disabled")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowedKeys.contains(it.key())) {
                return failMsg("Unknown ignore_rule argument.");
            }
        }
        auto &rule = result.ignoreRule;
        rule.catalogRevision = fields.value(QStringLiteral("catalog_revision")).toString();
        const auto rawRuleName = fields.value(QStringLiteral("rule_name"));
        const QString ruleNameText = rawRuleName.toString();
        const QString trimmedRuleName = ruleNameText.trimmed();
        if (!isLowerHex(rule.catalogRevision, 64)
            || !rawRuleName.isString()
            || ruleNameText.size() > WindowMatchTextMaxLength
            || ruleNameText.contains(QChar::Null)
            || ruleNameText.contains(QLatin1Char('\r'))
            || ruleNameText.contains(QLatin1Char('\n'))
            || trimmedRuleName.isEmpty()) {
            return failMsg("Ignore rule upsert requires a current catalog_revision and non-empty single-line rule_name of at most 1024 UTF-16 code units.");
        }
        rule.ruleName = trimmedRuleName;
        const auto parseOptionalText = [](const QJsonObject &obj, const QString &key, std::optional<QString> &target) -> bool {
            if (!obj.contains(key)) return true;
            const auto val = obj.value(key);
            const QString text = val.toString();
            if (!val.isString() || text.size() > WindowMatchTextMaxLength || text.contains(QChar::Null)
                || text.contains(QLatin1Char('\r')) || text.contains(QLatin1Char('\n'))) {
                return false;
            }
            target = text;
            return true;
        };
        const auto parseOptionalMode = [](const QJsonObject &obj, const QString &key, std::optional<int> &target) -> bool {
            if (!obj.contains(key)) return true;
            const auto val = obj.value(key);
            const int parsed = val.toInt(WindowMatchModeMin - 1);
            if (!val.isDouble() || val.toDouble() != parsed
                || parsed < WindowMatchModeMin || parsed > WindowMatchModeMax) {
                return false;
            }
            target = parsed;
            return true;
        };
        if (!parseOptionalText(fields, QStringLiteral("process_name"), rule.processName)
            || !parseOptionalText(fields, QStringLiteral("window_title"), rule.windowTitle)
            || !parseOptionalText(fields, QStringLiteral("class_name"), rule.className)
            || !parseOptionalText(fields, QStringLiteral("description"), rule.description)) {
            return failMsg("Ignore rule text fields must be single-line strings of at most 1024 UTF-16 code units.");
        }
        if (!parseOptionalMode(fields, QStringLiteral("process_match_mode"), rule.processMatchMode)
            || !parseOptionalMode(fields, QStringLiteral("window_title_match_mode"), rule.windowTitleMatchMode)
            || !parseOptionalMode(fields, QStringLiteral("class_name_match_mode"), rule.classNameMatchMode)) {
            return failMsg("Ignore rule match mode fields must be integers between 0 and 5.");
        }
        if (fields.contains(QStringLiteral("disabled"))) {
            const auto disabledVal = fields.value(QStringLiteral("disabled"));
            if (!disabledVal.isBool()) {
                return failMsg("Ignore rule disabled field must be a boolean.");
            }
            rule.disabled = disabledVal.toBool();
        }
        result.action = MappingChangeAction::UpsertIgnoreRule;
        return true;
    }
    if (action == QLatin1String("ignore_rules.delete")) {
        const auto value = arguments.value(QStringLiteral("ignore_rule"));
        if (arguments.size() != 2 || !value.isObject()) {
            return failMsg("Ignore rule deletion requires only action and ignore_rule.");
        }
        const auto fields = value.toObject();
        const QSet<QString> allowedKeys{QStringLiteral("catalog_revision"), QStringLiteral("rule_names")};
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            if (!allowedKeys.contains(it.key())) {
                return failMsg("Unknown ignore_rule deletion argument.");
            }
        }
        auto &rule = result.ignoreRule;
        rule.catalogRevision = fields.value(QStringLiteral("catalog_revision")).toString();
        const auto namesVal = fields.value(QStringLiteral("rule_names"));
        const auto names = namesVal.toArray();
        if (!isLowerHex(rule.catalogRevision, 64) || !namesVal.isArray() || names.isEmpty() || names.size() > 100) {
            return failMsg("Provide the current ignore rules catalog_revision and 1 to 100 rule names to delete.");
        }
        QSet<QString> distinct;
        for (const auto &entry : names) {
            const QString name = entry.toString();
            if (!entry.isString() || name.isEmpty() || name.size() > WindowMatchTextMaxLength
                || name.contains(QChar::Null) || name.contains(QLatin1Char('\r')) || name.contains(QLatin1Char('\n'))
                || distinct.contains(name)) {
                return failMsg("Ignore rule names to delete must be distinct, non-empty single-line strings of at most 1024 UTF-16 code units.");
            }
            distinct.insert(name);
            rule.namesToDelete.append(name);
        }
        result.action = MappingChangeAction::DeleteIgnoreRule;
        return true;
    }
    if (action == QLatin1String("ignore_rules.restore_defaults")) {
        const auto value = arguments.value(QStringLiteral("ignore_rule"));
        if (arguments.size() != 2 || !value.isObject()) {
            return failMsg("Restoring default ignore rules requires only action and ignore_rule.");
        }
        const auto fields = value.toObject();
        if (fields.size() != 1 || !fields.value(QStringLiteral("catalog_revision")).isString()) {
            return failMsg("Restoring default ignore rules accepts only catalog_revision inside ignore_rule.");
        }
        auto &rule = result.ignoreRule;
        rule.catalogRevision = fields.value(QStringLiteral("catalog_revision")).toString();
        if (!isLowerHex(rule.catalogRevision, 64)) {
            return failMsg("Provide the current 64-character hex ignore rules catalog_revision.");
        }
        rule.restoreDefaults = true;
        result.action = MappingChangeAction::RestoreDefaultIgnoreRules;
        return true;
    }
    errorOut = nullptr;
    return false;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseFloatingButtonSyncGroupNoteUpdate(const QJsonValue &raw,
    FloatingButtonSyncGroupNoteUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || fields.size() != 2
        || !fields.contains(QStringLiteral("group_id")) || !fields.contains(QStringLiteral("note"))) {
        return failMsg("sync_group_note must be an object with exact group_id and note fields.");
    }
    const auto groupVal = fields.value(QStringLiteral("group_id"));
    const int groupId = groupVal.toInt(0);
    if (!groupVal.isDouble() || groupVal.toDouble() != groupId
        || groupId < 1 || groupId > FLOATINGBUTTON_SYNCGROUPID_MAX) {
        return failMsg("sync_group_note group_id must be an integer between 1 and 999.");
    }
    const auto noteVal = fields.value(QStringLiteral("note"));
    const QString noteText = noteVal.toString();
    if (!noteVal.isString() || noteText.size() > WindowMatchTextMaxLength
        || noteText.contains(QLatin1Char('\0')) || noteText.contains(QLatin1Char('\r'))
        || noteText.contains(QLatin1Char('\n'))) {
        return failMsg("sync_group_note note must be a single-line string of at most 1024 UTF-16 code units.");
    }
    out.groupId = groupId;
    out.note = noteText;
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseFloatingButtonSyncGroupMoveUpdate(const QJsonValue &raw,
    FloatingButtonSyncGroupMoveUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || !fields.contains(QStringLiteral("group_id"))) {
        return failMsg("sync_group_move must be an object containing group_id and delta_x or delta_y.");
    }
    bool hasDeltaX = false;
    bool hasDeltaY = false;
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (it.key() == QStringLiteral("delta_x")) hasDeltaX = true;
        else if (it.key() == QStringLiteral("delta_y")) hasDeltaY = true;
        else if (it.key() != QStringLiteral("group_id")) {
            return failMsg("Unknown field in sync_group_move.");
        }
    }
    if (!hasDeltaX && !hasDeltaY) {
        return failMsg("sync_group_move requires at least one of delta_x or delta_y.");
    }
    const auto groupVal = fields.value(QStringLiteral("group_id"));
    const int groupId = groupVal.toInt(0);
    if (!groupVal.isDouble() || groupVal.toDouble() != groupId
        || groupId < 1 || groupId > FLOATINGBUTTON_SYNCGROUPID_MAX) {
        return failMsg("sync_group_move group_id must be an integer between 1 and 999.");
    }
    const auto parseDelta = [&](const QString &key, bool present, int &target) -> bool {
        if (!present) {
            target = 0;
            return true;
        }
        const auto val = fields.value(key);
        const int parsed = val.toInt(-200000);
        if (!val.isDouble() || val.toDouble() != parsed || parsed < -100000 || parsed > 100000) {
            return false;
        }
        target = parsed;
        return true;
    };
    if (!parseDelta(QStringLiteral("delta_x"), hasDeltaX, out.deltaX)
        || !parseDelta(QStringLiteral("delta_y"), hasDeltaY, out.deltaY)) {
        return failMsg("sync_group_move delta_x and delta_y must be integers between -100000 and 100000.");
    }
    if (out.deltaX == 0 && out.deltaY == 0) {
        return failMsg("sync_group_move requires a non-zero delta_x or delta_y.");
    }
    out.groupId = groupId;
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseGeneralUiPreferencesUpdate(const QJsonValue &raw,
    GeneralUiPreferencesUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty()) {
        return failMsg("general_ui_preferences must be a non-empty object.");
    }
    const auto parseBoundedInt = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
        if (!fields.contains(key)) {
            return true;
        }
        const auto val = fields.value(key);
        const int parsed = val.toInt(minVal - 1);
        if (!val.isDouble() || val.toDouble() != parsed || parsed < minVal || parsed > maxVal) {
            return false;
        }
        target = parsed;
        return true;
    };
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        const QString &k = it.key();
        if (k != QStringLiteral("language")
            && k != QStringLiteral("theme")
            && k != QStringLiteral("notification_position")
            && k != QStringLiteral("show_process_list")
            && k != QStringLiteral("update_site")
            && k != QStringLiteral("startup_minimized")
            && k != QStringLiteral("window_switch_key")) {
            return failMsg("Unknown field in general_ui_preferences.");
        }
    }
    if (!parseBoundedInt(QStringLiteral("language"), LANGUAGE_CHINESE, LANGUAGE_JAPANESE, out.language)) {
        return failMsg("general_ui_preferences.language must be an integer between 0 and 2.");
    }
    if (!parseBoundedInt(QStringLiteral("theme"), UI_PALETTE_SYSTEMDEFAULT, UI_PALETTE_CUSTOMDARK, out.theme)) {
        return failMsg("general_ui_preferences.theme must be an integer between 0 and 2.");
    }
    if (!parseBoundedInt(QStringLiteral("notification_position"), NOTIFICATION_POSITION_NONE, NOTIFICATION_POSITION_BOTTOM_RIGHT, out.notificationPosition)) {
        return failMsg("general_ui_preferences.notification_position must be an integer between 0 and 6.");
    }
    if (!parseBoundedInt(QStringLiteral("update_site"), UPDATE_SITE_GITHUB, UPDATE_SITE_GITEE, out.updateSite)) {
        return failMsg("general_ui_preferences.update_site must be an integer between 0 and 1.");
    }
    if (fields.contains(QStringLiteral("show_process_list"))) {
        const auto v = fields.value(QStringLiteral("show_process_list"));
        if (!v.isBool()) {
            return failMsg("general_ui_preferences.show_process_list must be a boolean.");
        }
        out.showProcessList = v.toBool();
    }
    if (fields.contains(QStringLiteral("startup_minimized"))) {
        const auto v = fields.value(QStringLiteral("startup_minimized"));
        if (!v.isBool()) {
            return failMsg("general_ui_preferences.startup_minimized must be a boolean.");
        }
        out.startupMinimized = v.toBool();
    }
    if (fields.contains(QStringLiteral("window_switch_key"))) {
        const auto v = fields.value(QStringLiteral("window_switch_key"));
        const QString text = v.toString();
        if (!v.isString()
            || text.size() > 256
            || text.trimmed().isEmpty()
            || text.contains(QLatin1Char('\0'))
            || text.contains(QLatin1Char('\r'))
            || text.contains(QLatin1Char('\n'))) {
            return failMsg("general_ui_preferences.window_switch_key must be a non-empty single-line string of at most 256 UTF-16 code units.");
        }
        out.windowSwitchKey = text;
    }
    if (!out.hasAny()) {
        return failMsg("general_ui_preferences requires at least one supported field.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseGeneralBehaviorUpdate(const QJsonValue &raw,
    GeneralBehaviorUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty()) {
        return failMsg("general_behavior must be a non-empty object.");
    }
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        const QString &k = it.key();
        if (k != QStringLiteral("startup_auto_monitoring")
            && k != QStringLiteral("close_to_system_tray")
            && k != QStringLiteral("mapping_start_action_mode")) {
            return failMsg("Unknown field in general_behavior.");
        }
    }
    if (fields.contains(QStringLiteral("startup_auto_monitoring"))) {
        const auto v = fields.value(QStringLiteral("startup_auto_monitoring"));
        if (!v.isBool()) {
            return failMsg("general_behavior.startup_auto_monitoring must be a boolean.");
        }
        out.startupAutoMonitoring = v.toBool();
    }
    if (fields.contains(QStringLiteral("close_to_system_tray"))) {
        const auto v = fields.value(QStringLiteral("close_to_system_tray"));
        if (!v.isBool()) {
            return failMsg("general_behavior.close_to_system_tray must be a boolean.");
        }
        out.closeToSystemTray = v.toBool();
    }
    if (fields.contains(QStringLiteral("mapping_start_action_mode"))) {
        const auto v = fields.value(QStringLiteral("mapping_start_action_mode"));
        const int parsed = v.toInt(-1);
        if (!v.isDouble() || v.toDouble() != parsed || parsed < 0 || parsed > 1) {
            return failMsg("general_behavior.mapping_start_action_mode must be an integer between 0 and 1.");
        }
        out.mappingStartActionMode = parsed;
    }
    if (!out.hasAny()) {
        return failMsg("general_behavior requires at least one supported field.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseMappingHotkeysUpdate(const QJsonValue &raw,
    MappingHotkeysUpdate &out, const char *&errorOut)
{
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty()) {
        return failMsg("mapping_hotkeys must be a non-empty object.");
    }
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (it.key() != QStringLiteral("mapping_start_key")
            && it.key() != QStringLiteral("mapping_stop_key")) {
            return failMsg("Unknown field in mapping_hotkeys.");
        }
    }
    const auto parseHotkey = [&](const QString &key, std::optional<QString> &target, const char *errMsg) -> bool {
        if (!fields.contains(key)) {
            return true;
        }
        const auto v = fields.value(key);
        const QString text = v.toString();
        if (!v.isString()
            || text.size() > 256
            || text.trimmed().isEmpty()
            || text.contains(QLatin1Char('\0'))
            || text.contains(QLatin1Char('\r'))
            || text.contains(QLatin1Char('\n'))) {
            return failMsg(errMsg);
        }
        target = text;
        return true;
    };
    if (!parseHotkey(QStringLiteral("mapping_start_key"), out.mappingStartKey,
            "mapping_hotkeys.mapping_start_key must be a non-empty single-line string of at most 256 UTF-16 code units.")) {
        return false;
    }
    if (!parseHotkey(QStringLiteral("mapping_stop_key"), out.mappingStopKey,
            "mapping_hotkeys.mapping_stop_key must be a non-empty single-line string of at most 256 UTF-16 code units.")) {
        return false;
    }
    if (!out.hasAny()) {
        return failMsg("mapping_hotkeys requires at least one supported field.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseGyro2MouseParamsUpdate(const QJsonValue &raw,
    Gyro2MouseParamsUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty()) {
        return failMsg("Provide at least one gyro2mouse_params field.");
    }
    const QSet<QString> allowedFields{
        QStringLiteral("x_speed"), QStringLiteral("y_speed"),
        QStringLiteral("min_x_sensitivity"), QStringLiteral("max_x_sensitivity"),
        QStringLiteral("min_y_sensitivity"), QStringLiteral("max_y_sensitivity"),
        QStringLiteral("min_threshold"), QStringLiteral("max_threshold"),
    };
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key())) {
            return failMsg("Unknown field in gyro2mouse_params.");
        }
    }
    const auto parseScaledDecimal = [&](const QString &key, double minVal, double maxVal,
                                        double scale, std::optional<double> &target) -> bool {
        if (!fields.contains(key)) {
            return true;
        }
        const auto val = fields.value(key);
        if (!val.isDouble()) {
            return false;
        }
        const double d = val.toDouble();
        if (!std::isfinite(d) || d < minVal || d > maxVal) {
            return false;
        }
        if (std::abs(d * scale - std::round(d * scale)) > 1e-6) {
            return false;
        }
        double canonical = std::round(d * scale) / scale;
        if (canonical == 0.0) {
            canonical = 0.0;
        }
        target = canonical;
        return true;
    };
    if (!parseScaledDecimal(QStringLiteral("x_speed"), GYRO2MOUSE_SPEED_MIN, GYRO2MOUSE_SPEED_MAX, 100.0, out.xSpeed)
        || !parseScaledDecimal(QStringLiteral("y_speed"), GYRO2MOUSE_SPEED_MIN, GYRO2MOUSE_SPEED_MAX, 100.0, out.ySpeed)) {
        return failMsg("gyro2mouse_params x_speed and y_speed must be finite numbers in 0..99.99 with at most 2 decimal places.");
    }
    if (!parseScaledDecimal(QStringLiteral("min_x_sensitivity"), GYRO2MOUSE_GYRO_SENS_MIN, GYRO2MOUSE_GYRO_SENS_MAX, 10.0, out.minXSensitivity)
        || !parseScaledDecimal(QStringLiteral("max_x_sensitivity"), GYRO2MOUSE_GYRO_SENS_MIN, GYRO2MOUSE_GYRO_SENS_MAX, 10.0, out.maxXSensitivity)
        || !parseScaledDecimal(QStringLiteral("min_y_sensitivity"), GYRO2MOUSE_GYRO_SENS_MIN, GYRO2MOUSE_GYRO_SENS_MAX, 10.0, out.minYSensitivity)
        || !parseScaledDecimal(QStringLiteral("max_y_sensitivity"), GYRO2MOUSE_GYRO_SENS_MIN, GYRO2MOUSE_GYRO_SENS_MAX, 10.0, out.maxYSensitivity)) {
        return failMsg("gyro2mouse_params sensitivity fields must be finite numbers in 0..200 with at most 1 decimal place.");
    }
    if (!parseScaledDecimal(QStringLiteral("min_threshold"), GYRO2MOUSE_GYRO_THRESHOLD_MIN, GYRO2MOUSE_GYRO_THRESHOLD_MAX, 10.0, out.minThreshold)
        || !parseScaledDecimal(QStringLiteral("max_threshold"), GYRO2MOUSE_GYRO_THRESHOLD_MIN, GYRO2MOUSE_GYRO_THRESHOLD_MAX, 10.0, out.maxThreshold)) {
        return failMsg("gyro2mouse_params threshold fields must be finite numbers in 0..500 with at most 1 decimal place.");
    }
    if (!out.hasAny()) {
        return failMsg("Provide at least one gyro2mouse_params field.");
    }
    if ((out.minXSensitivity && out.maxXSensitivity && qRound(*out.minXSensitivity * 10.0) > qRound(*out.maxXSensitivity * 10.0))
        || (out.minYSensitivity && out.maxYSensitivity && qRound(*out.minYSensitivity * 10.0) > qRound(*out.maxYSensitivity * 10.0))
        || (out.minThreshold && out.maxThreshold && qRound(*out.minThreshold * 10.0) > qRound(*out.maxThreshold * 10.0))) {
        return failMsg("Each gyro2mouse min/max pair must satisfy min <= max.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseVJoyMouseSettingsUpdate(const QJsonValue &raw,
    VJoyMouseSettingsUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty()) {
        return failMsg("Provide at least one vjoy_mouse_settings field.");
    }
    const QSet<QString> allowedFields{
        QStringLiteral("x_sensitivity"), QStringLiteral("y_sensitivity"),
        QStringLiteral("invert_x"), QStringLiteral("invert_y"),
        QStringLiteral("recenter_timeout_ms"),
        QStringLiteral("lock_cursor"), QStringLiteral("direct_mode"),
    };
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key())) {
            return failMsg("Unknown field in vjoy_mouse_settings.");
        }
    }
    const auto parseIntRange = [&](const QString &key, int minVal, int maxVal, std::optional<int> &target) -> bool {
        if (!fields.contains(key)) {
            return true;
        }
        const auto val = fields.value(key);
        const int parsed = val.toInt(minVal - 1);
        if (!val.isDouble() || std::floor(val.toDouble()) != val.toDouble()
            || parsed < minVal || parsed > maxVal) {
            return false;
        }
        target = parsed;
        return true;
    };
    const auto parseBoolField = [&](const QString &key, std::optional<bool> &target) -> bool {
        if (!fields.contains(key)) {
            return true;
        }
        const auto val = fields.value(key);
        if (!val.isBool()) {
            return false;
        }
        target = val.toBool();
        return true;
    };
    if (!parseIntRange(QStringLiteral("x_sensitivity"), VIRTUAL_JOYSTICK_SENSITIVITY_MIN, VIRTUAL_JOYSTICK_SENSITIVITY_MAX, out.xSensitivity)
        || !parseIntRange(QStringLiteral("y_sensitivity"), VIRTUAL_JOYSTICK_SENSITIVITY_MIN, VIRTUAL_JOYSTICK_SENSITIVITY_MAX, out.ySensitivity)) {
        return failMsg("vjoy_mouse_settings x_sensitivity and y_sensitivity must be integers in 0..50000.");
    }
    if (!parseIntRange(QStringLiteral("recenter_timeout_ms"), MOUSE2VJOY_RECENTER_TIMEOUT_MIN, MOUSE2VJOY_RECENTER_TIMEOUT_MAX, out.recenterTimeoutMs)) {
        return failMsg("vjoy_mouse_settings recenter_timeout_ms must be an integer in 0..1000.");
    }
    if (!parseBoolField(QStringLiteral("invert_x"), out.invertX)
        || !parseBoolField(QStringLiteral("invert_y"), out.invertY)
        || !parseBoolField(QStringLiteral("lock_cursor"), out.lockCursor)
        || !parseBoolField(QStringLiteral("direct_mode"), out.directMode)) {
        return failMsg("vjoy_mouse_settings boolean fields must be booleans.");
    }
    if (!out.hasAny()) {
        return failMsg("Provide at least one vjoy_mouse_settings field.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseForzaSettingsUpdate(const QJsonValue &raw,
    ForzaSettingsUpdate &out, const char *&errorOut)
{
    using namespace QKeyMapperConstants;
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const QJsonObject fields = raw.toObject();
    if (!raw.isObject() || fields.isEmpty()) {
        return failMsg("Provide at least one forza_settings field.");
    }
    const QSet<QString> allowedFields{
        QStringLiteral("brake_threshold"),
        QStringLiteral("accel_threshold"),
        QStringLiteral("data_port"),
    };
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        if (!allowedFields.contains(it.key())) {
            return failMsg("Unknown field in forza_settings.");
        }
    }
    constexpr double ForzaScale = 100000.0;
    const auto parseThreshold = [&](const QString &key, double minVal, double maxVal, std::optional<double> &target) -> bool {
        if (!fields.contains(key)) {
            return true;
        }
        const auto val = fields.value(key);
        if (!val.isDouble()) {
            return false;
        }
        const double d = val.toDouble();
        if (!std::isfinite(d) || d < minVal || d > maxVal) {
            return false;
        }
        const double scaled = d * ForzaScale;
        const double rounded = std::round(scaled);
        if (std::abs(scaled - rounded) > 1e-6) {
            return false;
        }
        target = rounded / ForzaScale;
        return true;
    };
    if (!parseThreshold(QStringLiteral("brake_threshold"), GRIP_THRESHOLD_BRAKE_MIN, GRIP_THRESHOLD_BRAKE_MAX, out.brakeThreshold)
        || !parseThreshold(QStringLiteral("accel_threshold"), GRIP_THRESHOLD_ACCEL_MIN, GRIP_THRESHOLD_ACCEL_MAX, out.accelThreshold)) {
        return failMsg("forza_settings brake_threshold and accel_threshold must be finite numbers in 0.00001..1000.0 with at most 5 decimal places.");
    }
    if (fields.contains(QStringLiteral("data_port"))) {
        const auto val = fields.value(QStringLiteral("data_port"));
        const int parsed = val.toInt(DATA_PORT_MIN - 1);
        if (!val.isDouble() || !std::isfinite(val.toDouble())
            || std::floor(val.toDouble()) != val.toDouble()
            || parsed < DATA_PORT_MIN || parsed > DATA_PORT_MAX) {
            return failMsg("forza_settings data_port must be an integer in 1..65535.");
        }
        out.dataPort = parsed;
    }
    if (!out.hasAny()) {
        return failMsg("Provide at least one forza_settings field.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseSystemFilterKeySettingsUpdate(const QJsonValue &raw, SystemFilterKeySettingsUpdate &out, const char *&errorOut)
{
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    if (!raw.isObject()) {
        return failMsg("system_filter_key_settings must be an object.");
    }
    const QJsonObject fields = raw.toObject();
    if (fields.isEmpty()) {
        return failMsg("Provide at least one system_filter_key_settings field.");
    }
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
        const QString &key = it.key();
        const QJsonValue &val = it.value();
        if (key == QLatin1String("enable_system_filter_key")) {
            if (!val.isBool()) {
                return failMsg("system_filter_key_settings.enable_system_filter_key must be a boolean.");
            }
            out.enableSystemFilterKey = val.toBool();
        } else if (key == QLatin1String("disable_click_sound_on_enable")) {
            if (!val.isBool()) {
                return failMsg("system_filter_key_settings.disable_click_sound_on_enable must be a boolean.");
            }
            out.disableClickSoundOnEnable = val.toBool();
        } else {
            return failMsg("Unsupported system_filter_key_settings field.");
        }
    }
    if (!out.hasAny()) {
        return failMsg("Provide at least one system_filter_key_settings field.");
    }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool parseTabAndSettingsPreviewUpdates(const QJsonValue &action, const QJsonObject &arguments,
    const QJsonValue &reference, const QString &revision, MappingUpdateArguments &update, const char *&errorOut)
{
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const bool insertModePreview = action == QLatin1String("general.set_table_insert_mode");
    const bool editTriggerPreview = action == QLatin1String("general.set_table_edit_trigger");
    const bool displayScalePreview = action == QLatin1String("general.set_display_scale");
    const bool windowDisplayModePreview = action == QLatin1String("configuration.set_window_display_mode");
    const bool saveWindowSizePreview = action == QLatin1String("general.set_save_window_size");
    const bool saveSplitterPositionPreview = action == QLatin1String("general.set_save_splitter_position");
    const bool playSoundEffectPreview = action == QLatin1String("general.set_sound_effect");
    const bool globalSwitchTimeoutPreview = action == QLatin1String("general.set_global_switch_timeout");
    const bool fullscreenGlobalMappingPreview = action == QLatin1String("general.set_fullscreen_global_mapping");
    const bool key2MousePreview = action == QLatin1String("configuration.set_key2mouse_settings");
    const bool gyro2MouseOptionsPreview = action == QLatin1String("configuration.set_gyro2mouse_options");
    const bool gamepadThresholdsPreview = action == QLatin1String("configuration.set_gamepad_thresholds");
    const bool gamepadTouchpadPreview = action == QLatin1String("configuration.set_gamepad_touchpad");
    const bool acceptVirtualGamepadInputPreview = action == QLatin1String("configuration.set_accept_virtual_gamepad_input");
    const bool vbuttonPanelPreview = action == QLatin1String("configuration.set_vbutton_panel_settings");
    const bool generalNotificationStylePreview = action == QLatin1String("general.set_notification_style");
    const bool customNotificationStylePreview = action == QLatin1String("configuration.set_custom_notification_style");
    const bool trayIconsPreview = action == QLatin1String("general.set_tray_icons");
    const bool tabFloatingWindowPreview = action == QLatin1String("tab.set_floating_window");
    const bool tabCustomImagePreview = action == QLatin1String("tab.set_custom_image");
    const bool floatingButtonDragCoordPreview = action == QLatin1String("general.set_floating_button_drag_coordinate");
    const bool floatingButtonSyncGroupNotePreview = action == QLatin1String("configuration.set_floating_button_sync_group_note");
    const bool floatingButtonSyncGroupMovePreview = action == QLatin1String("mapping.move_floating_button_sync_group");
    const bool generalUiPreferencesPreview = action == QLatin1String("general.set_ui_preferences");
    const bool generalBehaviorPreview = action == QLatin1String("general.set_behavior");
    const bool mappingHotkeysPreview = action == QLatin1String("configuration.set_mapping_hotkeys");
    const bool profileDescriptionPreview = action == QLatin1String("configuration.set_description");
    const bool gyro2MouseParamsPreview = action == QLatin1String("configuration.set_gyro2mouse_params");
    const bool vJoyMouseSettingsPreview = action == QLatin1String("configuration.set_vjoy_mouse_settings");
    const bool forzaSettingsPreview = action == QLatin1String("configuration.set_forza_settings");
    const bool systemFilterKeySettingsPreview = action == QLatin1String("configuration.set_system_filter_key_settings");
    const bool multiInputFilterKeysPreview = action == QLatin1String("configuration.set_multi_input_filter_keys");
    const bool profileCustomIconPreview = action == QLatin1String("configuration.set_custom_icon");
    const bool processIconTrayPreview = action == QLatin1String("configuration.set_process_icon_as_tray_icon");
    const bool pointDisplayKeysPreview = action == QLatin1String("configuration.set_point_display_keys");
    const bool customNotificationPreview = action == QLatin1String("configuration.set_custom_notification");
    const bool windowMatchCriteriaPreview = action == QLatin1String("configuration.set_window_match_criteria");
    const bool autoMatchForegroundPreview = action == QLatin1String("configuration.set_auto_match_foreground");
    const bool sendToSameWindowsPreview = action == QLatin1String("configuration.set_send_to_same_windows");
    const bool startupPositionPreview = action == QLatin1String("general.set_startup_position");
    const bool windowGeometryPreview = action == QLatin1String("general.set_window_geometry");
    const bool tabHotkeyPreview = action == QLatin1String("tab.set_hotkey");
    const bool tabNotificationPreview = action == QLatin1String("tab.set_notification_mode");
    const bool mappingDisplayPreview = action == QLatin1String("configuration.set_mapping_display");
    const bool disabledVisibilityPreview = action == QLatin1String("configuration.set_show_disabled_rows");
    const bool categoryFilterPreview = action == QLatin1String("tab.set_category_filter");
    const bool tabNotificationColorsPreview = action == QLatin1String("tab.set_notification_colors");
    const bool addBlankTabPreview = action == QLatin1String("tab.add_blank");
    const bool copyTabPreview = action == QLatin1String("tab.copy");
    const bool deleteTabPreview = action == QLatin1String("tab.delete");
    const bool clearTabPreview = action == QLatin1String("tab.clear");
    const bool restoreProcessPathPreview = action == QLatin1String("configuration.restore_process_path");
    const bool moveTabPreview = action == QLatin1String("tab.move");
    const bool selectTabPreview = action == QLatin1String("tab.select");
    const bool tabCommonPreview = action == QLatin1String("tab.set_common_inheritance");
    const bool tabCollapsePreview = action == QLatin1String("tab.set_common_collapsed");
    const bool commonFeaturePreview = action == QLatin1String("configuration.set_common_enabled");
        if (insertModePreview) {
            const int mode = arguments.value(QStringLiteral("table_insert_mode")).toInt(-1);
            if (mode != QKeyMapperConstants::TABLE_INSERT_MODE_ABOVE
                && mode != QKeyMapperConstants::TABLE_INSERT_MODE_BELOW) {
                return failMsg("Table insert mode must be 0 (above) or 1 (below).");
            }
            update.tableInsertMode = mode;
        }
        if (editTriggerPreview) {
            const int trigger = arguments.value(QStringLiteral("table_edit_trigger")).toInt(-1);
            if (trigger != QKeyMapperConstants::EDITMODE_RIGHT_DOUBLECLICK
                && trigger != QKeyMapperConstants::EDITMODE_LEFT_DOUBLECLICK) {
                return failMsg("Table edit trigger must be 0 (right double-click) or 1 (left double-click).");
            }
            update.tableEditTrigger = trigger;
        }
        if (displayScalePreview) {
            using namespace QKeyMapperConstants;
            const auto value = arguments.value(QStringLiteral("display_scale"));
            const int scaleEnum = value.toInt(-1);
            if (!value.isDouble() || value.toDouble() != scaleEnum
                || scaleEnum < DISPLAY_SCALE_MIN || scaleEnum > DISPLAY_SCALE_MAX) {
                return failMsg("Display scale must be an integer between 0 (default) and 10 (90%).");
            }
            update.displayScale = scaleEnum;
        }
        if (windowDisplayModePreview) {
            const int mode = arguments.value(QStringLiteral("window_display_mode")).toInt(-1);
            if (mode < QKeyMapperConstants::WINDOWINFO_DISPLAYMODE_MATCH_INDEX_MIN
                || mode > QKeyMapperConstants::WINDOWINFO_DISPLAYMODE_MATCH_INDEX_MAX) {
                return failMsg("Window display mode must be 0 (ignore), 1 (fullscreen), or 2 (windowed).");
            }
            update.windowDisplayMode = mode;
        }
        if (saveWindowSizePreview) {
            const auto value = arguments.value(QStringLiteral("save_window_size"));
            if (!value.isBool()) return failMsg("Provide an explicit boolean save_window_size.");
            update.saveWindowSize = value.toBool();
        }
        if (saveSplitterPositionPreview) {
            const auto value = arguments.value(QStringLiteral("save_splitter_position"));
            if (!value.isBool()) return failMsg("Provide an explicit boolean save_splitter_position.");
            update.saveSplitterPosition = value.toBool();
        }
        if (playSoundEffectPreview) {
            const auto value = arguments.value(QStringLiteral("play_sound_effect"));
            if (!value.isBool()) return failMsg("Provide an explicit boolean play_sound_effect.");
            update.playSoundEffect = value.toBool();
        }
        if (floatingButtonDragCoordPreview) {
            const auto value = arguments.value(QStringLiteral("show_drag_coordinate"));
            if (!value.isBool()) return failMsg("Provide an explicit boolean show_drag_coordinate.");
            update.floatingButtonShowDragCoordinate = value.toBool();
        }
        if (floatingButtonSyncGroupNotePreview) {
            FloatingButtonSyncGroupNoteUpdate parsedNote;
            if (!parseFloatingButtonSyncGroupNoteUpdate(arguments.value(QStringLiteral("sync_group_note")), parsedNote, errorOut)) {
                return false;
            }
            update.floatingButtonSyncGroupNote = parsedNote;
        }
        if (floatingButtonSyncGroupMovePreview) {
            FloatingButtonSyncGroupMoveUpdate parsedMove;
            if (!parseFloatingButtonSyncGroupMoveUpdate(arguments.value(QStringLiteral("sync_group_move")), parsedMove, errorOut)) {
                return false;
            }
            update.floatingButtonSyncGroupMove = parsedMove;
        }
        if (generalUiPreferencesPreview) {
            GeneralUiPreferencesUpdate parsedUiPrefs;
            if (!parseGeneralUiPreferencesUpdate(arguments.value(QStringLiteral("general_ui_preferences")), parsedUiPrefs, errorOut)) {
                return false;
            }
            update.generalUiPreferences = parsedUiPrefs;
        }
        if (generalBehaviorPreview) {
            GeneralBehaviorUpdate parsedBehavior;
            if (!parseGeneralBehaviorUpdate(arguments.value(QStringLiteral("general_behavior")), parsedBehavior, errorOut)) {
                return false;
            }
            update.generalBehavior = parsedBehavior;
        }
        if (mappingHotkeysPreview) {
            MappingHotkeysUpdate parsedHotkeys;
            if (!parseMappingHotkeysUpdate(arguments.value(QStringLiteral("mapping_hotkeys")), parsedHotkeys, errorOut)) {
                return false;
            }
            update.mappingHotkeys = parsedHotkeys;
        }
        if (profileDescriptionPreview) {
            const auto value = arguments.value(QStringLiteral("description"));
            const QString desc = value.toString();
            if (!value.isString() || desc.size() > WindowMatchTextMaxLength
                || desc.contains(QLatin1Char('\0')) || desc.contains(QLatin1Char('\r'))
                || desc.contains(QLatin1Char('\n'))) {
                return failMsg("A single-line description string of at most 1024 UTF-16 code units is required.");
            }
            update.profileDescription = desc;
        }
        if (gyro2MouseParamsPreview) {
            Gyro2MouseParamsUpdate parsedGyroParams;
            if (!parseGyro2MouseParamsUpdate(arguments.value(QStringLiteral("gyro2mouse_params")), parsedGyroParams, errorOut)) {
                return false;
            }
            update.gyro2MouseParams = parsedGyroParams;
        }
        if (vJoyMouseSettingsPreview) {
            VJoyMouseSettingsUpdate parsedVJoyMouse;
            if (!parseVJoyMouseSettingsUpdate(arguments.value(QStringLiteral("vjoy_mouse_settings")), parsedVJoyMouse, errorOut)) {
                return false;
            }
            update.vJoyMouseSettings = parsedVJoyMouse;
        }
        if (forzaSettingsPreview) {
            ForzaSettingsUpdate parsedForza;
            if (!parseForzaSettingsUpdate(arguments.value(QStringLiteral("forza_settings")), parsedForza, errorOut)) {
                return false;
            }
            update.forzaSettings = parsedForza;
        }
        if (systemFilterKeySettingsPreview) {
            SystemFilterKeySettingsUpdate parsedSystemFilterKey;
            if (!parseSystemFilterKeySettingsUpdate(arguments.value(QStringLiteral("system_filter_key_settings")), parsedSystemFilterKey, errorOut)) {
                return false;
            }
            update.systemFilterKeySettings = parsedSystemFilterKey;
        }
        if (multiInputFilterKeysPreview) {
            const auto value = arguments.value(QStringLiteral("multi_input_filter_keys"));
            if (!value.isBool()) {
                return failMsg("multi_input_filter_keys must be a boolean.");
            }
            update.multiInputFilterKeys = value.toBool();
        }
        if (profileCustomIconPreview) {
            const auto value = arguments.value(QStringLiteral("custom_icon_path"));
            if (!value.isString()) {
                return failMsg("custom_icon_path must be a string.");
            }
            const QString s = value.toString();
            if (!validateInAppImagePathSyntax(s, errorOut)) {
                return false;
            }
            update.profileCustomIconPath = s;
        }
        if (globalSwitchTimeoutPreview) {
            using namespace QKeyMapperConstants;
            const auto value = arguments.value(QStringLiteral("timeout_ms"));
            const int timeout = value.toInt(-1);
            if (!value.isDouble() || value.toDouble() != timeout
                || timeout < GLOBALSETTING_SWITCH_TIMEOUT_MIN || timeout > GLOBALSETTING_SWITCH_TIMEOUT_MAX)
                return failMsg("Global setting switch timeout must be an integer between 0 and 999999999 milliseconds.");
            update.globalSwitchTimeoutMs = timeout;
        }
        if (fullscreenGlobalMappingPreview) {
            const auto raw = arguments.value(QStringLiteral("fullscreen_global_mapping"));
            const auto fields = raw.toObject();
            if (!raw.isObject() || fields.isEmpty())
                return failMsg("Provide at least one fullscreen global mapping field.");
            for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                if (it.key() != QStringLiteral("disable_in_fullscreen")
                    && it.key() != QStringLiteral("allowed_processes"))
                    return failMsg("Only disable_in_fullscreen and allowed_processes are allowed.");
            }
            if (fields.contains(QStringLiteral("disable_in_fullscreen"))) {
                const auto value = fields.value(QStringLiteral("disable_in_fullscreen"));
                if (!value.isBool())
                    return failMsg("Provide an explicit boolean disable_in_fullscreen.");
                update.disableGlobalMappingInFullscreen = value.toBool();
            }
            if (fields.contains(QStringLiteral("allowed_processes"))) {
                const auto value = fields.value(QStringLiteral("allowed_processes"));
                const QString processes = value.toString();
                if (!value.isString() || processes.size() > 32767 || processes.contains(QLatin1Char('\0'))
                    || processes.contains(QLatin1Char('\r')) || processes.contains(QLatin1Char('\n')))
                    return failMsg("A single-line allowed_processes string of at most 32767 UTF-16 code units is required.");
                if (update.disableGlobalMappingInFullscreen == false)
                    return failMsg("Allowed processes require disabling global mapping in fullscreen.");
                update.fullscreenAllowedProcesses = processes;
            }
        }
        if (key2MousePreview) {
            using namespace QKeyMapperConstants;
            const auto raw = arguments.value(QStringLiteral("key2mouse"));
            const auto fields = raw.toObject();
            if (!raw.isObject() || fields.isEmpty())
                return failMsg("Provide at least one key2mouse setting.");
            for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                if (it.key() != QStringLiteral("x_speed") && it.key() != QStringLiteral("y_speed")
                    && it.key() != QStringLiteral("polling_interval_ms"))
                    return failMsg("Only x_speed, y_speed, and polling_interval_ms are allowed.");
            }
            const auto parseIntInRange = [](const QJsonObject &obj, const QString &key, int minVal, int maxVal,
                                            std::optional<int> &target) -> bool {
                if (!obj.contains(key)) return true;
                const auto val = obj.value(key);
                const int parsed = val.toInt(minVal - 1);
                if (!val.isDouble() || val.toDouble() != parsed || parsed < minVal || parsed > maxVal)
                    return false;
                target = parsed;
                return true;
            };
            if (!parseIntInRange(fields, QStringLiteral("x_speed"), MOUSE_SPEED_MIN, MOUSE_SPEED_MAX, update.mouseXSpeed)
                || !parseIntInRange(fields, QStringLiteral("y_speed"), MOUSE_SPEED_MIN, MOUSE_SPEED_MAX, update.mouseYSpeed))
                return failMsg("key2mouse x_speed and y_speed must be integers between 1 and 99.");
            if (!parseIntInRange(fields, QStringLiteral("polling_interval_ms"), MOUSE_POLLING_INTERNAL_MIN, MOUSE_POLLING_INTERNAL_MAX, update.mousePollingIntervalMs))
                return failMsg("key2mouse polling_interval_ms must be an integer between 1 and 99 milliseconds.");
        }
        if (gyro2MouseOptionsPreview || gamepadThresholdsPreview || gamepadTouchpadPreview
            || acceptVirtualGamepadInputPreview || vbuttonPanelPreview) {
            const char *parseError = nullptr;
            if (!parseGyroGamepadAndPanelUpdates(arguments, gyro2MouseOptionsPreview,
                    gamepadThresholdsPreview, gamepadTouchpadPreview,
                    acceptVirtualGamepadInputPreview, vbuttonPanelPreview,
                    update, parseError)) {
                return failMsg(parseError);
            }
        }
        if (generalNotificationStylePreview || customNotificationStylePreview) {
            const char *parseError = nullptr;
            NotificationStyleUpdate parsedStyle;
            if (!parseNotificationStyleUpdate(arguments, parsedStyle, parseError)) {
                return failMsg(parseError);
            }
            if (generalNotificationStylePreview) {
                update.generalNotificationStyle = parsedStyle;
            } else {
                update.customNotificationStyle = parsedStyle;
            }
        }
        if (trayIconsPreview) {
            const char *parseError = nullptr;
            TrayIconsUpdate parsedTray;
            if (!parseTrayIconsUpdate(arguments, parsedTray, parseError)) {
                return failMsg(parseError);
            }
            update.trayIcons = parsedTray;
        }
        if (tabFloatingWindowPreview) {
            const char *parseError = nullptr;
            TabFloatingWindowUpdate parsedFWin;
            if (!parseTabFloatingWindowUpdate(arguments, parsedFWin, parseError)) {
                return failMsg(parseError);
            }
            update.tabFloatingWindow = parsedFWin;
        }
        if (tabCustomImagePreview) {
            const char *parseError = nullptr;
            TabCustomImageUpdate parsedCustomImage;
            if (!parseTabCustomImageUpdate(arguments, parsedCustomImage, parseError)) {
                return failMsg(parseError);
            }
            update.tabCustomImage = parsedCustomImage;
        }
        if (processIconTrayPreview) {
            const auto value = arguments.value(QStringLiteral("process_icon_as_tray_icon"));
            if (!value.isBool()) return failMsg("Provide an explicit boolean process_icon_as_tray_icon.");
            update.processIconAsTrayIcon = value.toBool();
        }
        if (pointDisplayKeysPreview) {
            const auto raw = arguments.value(QStringLiteral("point_display_keys"));
            const auto fields = raw.toObject();
            if (!raw.isObject() || fields.isEmpty())
                return failMsg("Provide at least one point display key field.");
            for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                if (it.key() != QStringLiteral("window_point_key")
                    && it.key() != QStringLiteral("screen_point_key"))
                    return failMsg("Only window_point_key and screen_point_key are allowed.");
            }
            const auto parseKeyName = [](const QJsonObject &obj, const QString &key, std::optional<QString> &target) -> bool {
                if (!obj.contains(key)) return true;
                const auto val = obj.value(key);
                const QString name = val.toString();
                if (!val.isString() || name.isEmpty() || name.size() > 64 || name.contains(QLatin1Char('\0'))
                    || name.contains(QLatin1Char('\r')) || name.contains(QLatin1Char('\n')))
                    return false;
                target = name;
                return true;
            };
            if (!parseKeyName(fields, QStringLiteral("window_point_key"), update.showWindowPointKey)
                || !parseKeyName(fields, QStringLiteral("screen_point_key"), update.showScreenPointKey))
                return failMsg("Point display keys must be non-empty single-line strings of at most 64 UTF-16 code units.");
        }
        if (customNotificationPreview) {
            const auto raw = arguments.value(QStringLiteral("custom_notification"));
            const auto fields = raw.toObject();
            if (!raw.isObject() || fields.isEmpty())
                return failMsg("Provide at least one custom notification field.");
            for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                if (it.key() != QStringLiteral("enabled") && it.key() != QStringLiteral("position"))
                    return failMsg("Only enabled and position are allowed.");
            }
            if (fields.contains(QStringLiteral("enabled"))) {
                const auto enabled = fields.value(QStringLiteral("enabled"));
                if (!enabled.isBool()) return failMsg("custom_notification enabled must be a boolean.");
                update.customNotificationEnabled = enabled.toBool();
            }
            if (fields.contains(QStringLiteral("position"))) {
                const auto position = fields.value(QStringLiteral("position"));
                const int parsed = position.toInt(CustomNotificationPositionMin - 1);
                if (!position.isDouble() || position.toDouble() != parsed
                    || parsed < CustomNotificationPositionMin || parsed > CustomNotificationPositionMax)
                    return failMsg("custom_notification position must be an integer between 0 and 6.");
                update.customNotificationPosition = parsed;
            }
            if (update.customNotificationEnabled && !*update.customNotificationEnabled
                && update.customNotificationPosition)
                return failMsg("custom_notification position cannot be set while disabling custom notification.");
        }
        if (windowMatchCriteriaPreview) {
            const auto raw = arguments.value(QStringLiteral("window_match_criteria"));
            const auto fields = raw.toObject();
            if (!raw.isObject() || fields.isEmpty())
                return failMsg("Provide at least one window match criteria field.");
            const QSet<QString> allowedKeys{
                QStringLiteral("process_name"), QStringLiteral("process_match_mode"),
                QStringLiteral("window_title"), QStringLiteral("window_title_match_mode"),
                QStringLiteral("class_name"), QStringLiteral("class_name_match_mode")};
            for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                if (!allowedKeys.contains(it.key()))
                    return failMsg("Unknown window_match_criteria field.");
            }
            const auto parseMatchText = [](const QJsonObject &obj, const QString &key, std::optional<QString> &target) -> bool {
                if (!obj.contains(key)) return true;
                const auto val = obj.value(key);
                const QString text = val.toString();
                if (!val.isString() || text.size() > WindowMatchTextMaxLength || text.contains(QLatin1Char('\0'))
                    || text.contains(QLatin1Char('\r')) || text.contains(QLatin1Char('\n')))
                    return false;
                target = text;
                return true;
            };
            const auto parseMatchMode = [](const QJsonObject &obj, const QString &key, std::optional<int> &target) -> bool {
                if (!obj.contains(key)) return true;
                const auto val = obj.value(key);
                const int parsed = val.toInt(WindowMatchModeMin - 1);
                if (!val.isDouble() || val.toDouble() != parsed
                    || parsed < WindowMatchModeMin || parsed > WindowMatchModeMax)
                    return false;
                target = parsed;
                return true;
            };
            if (!parseMatchText(fields, QStringLiteral("process_name"), update.windowProcessName)
                || !parseMatchText(fields, QStringLiteral("window_title"), update.windowTitleText)
                || !parseMatchText(fields, QStringLiteral("class_name"), update.windowClassName))
                return failMsg("Window match text fields must be single-line strings of at most 1024 UTF-16 code units.");
            if (!parseMatchMode(fields, QStringLiteral("process_match_mode"), update.windowProcessMatchMode)
                || !parseMatchMode(fields, QStringLiteral("window_title_match_mode"), update.windowTitleMatchMode)
                || !parseMatchMode(fields, QStringLiteral("class_name_match_mode"), update.windowClassMatchMode))
                return failMsg("Window match mode fields must be integers between 0 and 5.");
        }
        if (autoMatchForegroundPreview) {
            const auto value = arguments.value(QStringLiteral("auto_match_foreground"));
            if (!value.isBool()) return failMsg("Provide an explicit boolean auto_match_foreground.");
            update.autoMatchForeground = value.toBool();
        }
        if (sendToSameWindowsPreview) {
            const auto value = arguments.value(QStringLiteral("send_to_same_windows"));
            if (!value.isBool()) return failMsg("Provide an explicit boolean send_to_same_windows.");
            update.sendToSameWindows = value.toBool();
        }
        if (startupPositionPreview) {
            using namespace QKeyMapperConstants;
            const auto fields = arguments.value(QStringLiteral("startup_position")).toObject();
            const auto mode = fields.value(QStringLiteral("mode"));
            const auto point = fields.value(QStringLiteral("point"));
            if (fields.isEmpty() || fields.size() != int(!mode.isUndefined()) + int(!point.isUndefined()))
                return failMsg("Provide at least one startup position field, mode or point.");
            if (!mode.isUndefined()) {
                const int index = mode.toInt(-1);
                if (index < STARTUP_POSITION_MIN || index > STARTUP_POSITION_MAX)
                    return failMsg("Startup position mode must be 0 (default), 1 (last saved), or 2 (specified).");
                update.startupPositionMode = index;
            }
            if (!point.isUndefined()) {
                const auto coordinates = point.toObject();
                const int x = coordinates.value(QStringLiteral("x")).toInt(STARTUP_SPECIFY_POSITION_MIN_X - 1);
                const int y = coordinates.value(QStringLiteral("y")).toInt(STARTUP_SPECIFY_POSITION_MIN_Y - 1);
                if (coordinates.size() != 2 || x < STARTUP_SPECIFY_POSITION_MIN_X || x > STARTUP_SPECIFY_POSITION_MAX_X
                    || y < STARTUP_SPECIFY_POSITION_MIN_Y || y > STARTUP_SPECIFY_POSITION_MAX_Y)
                    return failMsg("Provide both integer coordinates within -50000 to 50000.");
                if (update.startupPositionMode.value_or(STARTUP_POSITION_SPECIFY) != STARTUP_POSITION_SPECIFY)
                    return failMsg("Coordinates require the specified startup position mode.");
                update.startupPositionPoint = QPoint(x, y);
            }
        }
        if (windowGeometryPreview) {
            using namespace QKeyMapperConstants;
            const auto raw = arguments.value(QStringLiteral("window_geometry"));
            if (!raw.isObject()) return failMsg("window_geometry must be an object.");
            const auto fields = raw.toObject();
            const auto baseSizeVal = fields.value(QStringLiteral("base_size"));
            const auto posVal = fields.value(QStringLiteral("position"));
            const auto splitterVal = fields.value(QStringLiteral("splitter_sizes"));
            const auto resetVal = fields.value(QStringLiteral("reset_splitter"));
            const int fieldCount = int(!baseSizeVal.isUndefined()) + int(!posVal.isUndefined())
                + int(!splitterVal.isUndefined()) + int(!resetVal.isUndefined());
            if (fields.isEmpty() || fields.size() != fieldCount) {
                return failMsg("Provide at least one window_geometry field: base_size, position, splitter_sizes, or reset_splitter.");
            }
            if (!splitterVal.isUndefined() && !resetVal.isUndefined()) {
                return failMsg("splitter_sizes and reset_splitter are mutually exclusive.");
            }
            const auto strictInt = [](const QJsonValue &v, int low, int high, int &out) -> bool {
                if (!v.isDouble() || !qIsFinite(v.toDouble())) return false;
                const double d = v.toDouble();
                if (d < low || d > high) return false;
                const int i = static_cast<int>(d);
                if (double(i) != d) return false;
                out = i;
                return true;
            };
            WindowGeometryUpdate geom;
            if (!baseSizeVal.isUndefined()) {
                if (!baseSizeVal.isObject()) return failMsg("base_size must be an object with width and height.");
                const auto obj = baseSizeVal.toObject();
                int w = 0, h = 0;
                if (obj.size() != 2
                    || !strictInt(obj.value(QStringLiteral("width")), WINDOW_MIN_WIDTH, 8192, w)
                    || !strictInt(obj.value(QStringLiteral("height")), WINDOW_MIN_HEIGHT, 8192, h)) {
                    return failMsg("base_size requires integer width (1130..8192) and height (462..8192).");
                }
                geom.baseSize = QSize(w, h);
            }
            if (!posVal.isUndefined()) {
                if (!posVal.isObject()) return failMsg("position must be an object with x and y.");
                const auto obj = posVal.toObject();
                int x = 0, y = 0;
                if (obj.size() != 2
                    || !strictInt(obj.value(QStringLiteral("x")), STARTUP_SPECIFY_POSITION_MIN_X, STARTUP_SPECIFY_POSITION_MAX_X, x)
                    || !strictInt(obj.value(QStringLiteral("y")), STARTUP_SPECIFY_POSITION_MIN_Y, STARTUP_SPECIFY_POSITION_MAX_Y, y)) {
                    return failMsg("position requires integer x and y within -50000 to 50000.");
                }
                geom.position = QPoint(x, y);
            }
            if (!splitterVal.isUndefined()) {
                if (!splitterVal.isArray()) return failMsg("splitter_sizes must be an array of two positive integers.");
                const auto arr = splitterVal.toArray();
                int s0 = 0, s1 = 0;
                if (arr.size() != 2 || !strictInt(arr.at(0), 1, 8192, s0) || !strictInt(arr.at(1), 1, 8192, s1)) {
                    return failMsg("splitter_sizes requires exactly two integers within 1..8192.");
                }
                geom.splitterSizes = QList<int>{s0, s1};
            }
            if (!resetVal.isUndefined()) {
                if (!resetVal.isBool() || !resetVal.toBool()) {
                    return failMsg("reset_splitter must be true when specified.");
                }
                geom.resetSplitter = true;
            }
            update.windowGeometry = std::move(geom);
        }
        if (tabHotkeyPreview) {
            const auto hotkey = arguments.value(QStringLiteral("tab_hotkey"));
            const QString value = hotkey.toString();
            if (!hotkey.isString() || value.size() > 32767 || value.contains(QLatin1Char('\0'))
                || value.contains(QLatin1Char('\r')) || value.contains(QLatin1Char('\n')))
                return failMsg("A single-line tab_hotkey of at most 32767 UTF-16 code units is required.");
            update.tabHotkey = value;
        }
        if (tabNotificationPreview) {
            const auto value = arguments.value(QStringLiteral("notification_mode"));
            const int mode = value.toInt(-1);
            if (!value.isDouble() || value.toDouble() != mode || mode < Qt::Unchecked || mode > Qt::Checked)
                return failMsg("notification_mode must be 0, 1, or 2.");
            update.tabNotificationMode = static_cast<Qt::CheckState>(mode);
        }
        if (mappingDisplayPreview) {
            const auto change = arguments.value(QStringLiteral("mapping_display")).toObject();
            if (change.isEmpty()) return failMsg("Provide at least one mapping display preference.");
            for (auto it = change.constBegin(); it != change.constEnd(); ++it) {
                if (!it.value().isBool() || (it.key() != QStringLiteral("category_column")
                    && it.key() != QStringLiteral("notes") && it.key() != QStringLiteral("floating_column")))
                    return failMsg("Only category_column, notes and floating_column booleans are allowed.");
            }
            update.mappingDisplay = change;
        }
        if (disabledVisibilityPreview) {
            const auto value = arguments.value(QStringLiteral("show_disabled_rows"));
            if (!value.isBool()) return failMsg("A boolean show_disabled_rows is required.");
            update.showDisabledRows = value.toBool();
        }
        if (categoryFilterPreview) {
            const auto filter = arguments.value(QStringLiteral("category_filter"));
            if (filter != QJsonValue(QStringLiteral("all"))) {
                const auto names = filter.toArray();
                if (!filter.isArray() || names.size() > 100)
                    return failMsg("Use all or a list of up to 100 category names.");
                QSet<QString> selected;
                for (const auto &value : names) {
                    const QString name = value.toString();
                    if (!value.isString() || name.size() > 32767 || name.contains(QLatin1Char('\0'))
                        || name.contains(QLatin1Char('\r')) || name.contains(QLatin1Char('\n')) || selected.contains(name))
                        return failMsg("Category filter names must be distinct single-line strings.");
                    selected.insert(name);
                }
            }
            update.tabCategoryFilter = filter;
        }
        if (tabNotificationColorsPreview) {
            const auto font = arguments.value(QStringLiteral("notification_font_color"));
            const auto background = arguments.value(QStringLiteral("notification_background_color"));
            const auto colorValid = [](const QJsonValue &value, int digits) {
                if (value.isUndefined()) return true;
                if (!value.isString()) return false;
                const QString color = value.toString();
                return color == QStringLiteral("default")
                    || (color.startsWith(QLatin1Char('#')) && isLowerHex(color.mid(1).toLower(), digits));
            };
            if ((font.isUndefined() && background.isUndefined()) || !colorValid(font, 6) || !colorValid(background, 8))
                return failMsg("Provide a #RRGGBB font color, a #AARRGGBB background color, or default for either.");
            update.tabNotificationFontColor = font.toString();
            update.tabNotificationBackgroundColor = background.toString();
        }
        update.addBlankTab = addBlankTabPreview;
        update.copyTab = copyTabPreview;
        update.deleteTab = deleteTabPreview;
        update.clearTab = clearTabPreview;
        update.restoreProcessPath = restoreProcessPathPreview;
        if (moveTabPreview || selectTabPreview) {
            const auto target = arguments.value(QStringLiteral("target_tab_ref"));
            const auto targetQuery = validateSourceQueryArguments({{QStringLiteral("entity"), QStringLiteral("mappings")},
                {QStringLiteral("source_revision"), revision}, {QStringLiteral("source_tab_ref"), target}});
            if (!targetQuery.ok() || (moveTabPreview && target == reference))
                return failMsg("A canonical destination from the same revision is required. Tab moves need a different destination.");
            update.targetTabRef = target.toString();
            update.selectTab = selectTabPreview;
        }
        if (tabCommonPreview) {
            const auto includeCommon = arguments.value(QStringLiteral("include_common"));
            if (!includeCommon.isBool()) return failMsg("A boolean include_common is required.");
            update.tabIncludeCommon = includeCommon.toBool();
        }
        if (tabCollapsePreview) {
            const auto collapsed = arguments.value(QStringLiteral("common_collapsed"));
            if (!collapsed.isBool()) return failMsg("A boolean common_collapsed is required.");
            update.tabCommonCollapsed = collapsed.toBool();
        }
        if (commonFeaturePreview) {
            const auto enabled = arguments.value(QStringLiteral("common_feature_enabled"));
            if (!enabled.isBool()) return failMsg("A boolean common_feature_enabled is required.");
            update.commonFeatureEnabled = enabled.toBool();
        }
    return true;
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
static bool validateRowUpdateMoveOrDuplicate(const QJsonObject &arguments, MappingRowMove rowMove,
    bool updatePreview, bool movePreview, bool duplicatePreview, MappingChangeRequest &result, const char *&errorOut)
{
    const auto failMsg = [&](const char *message) {
        errorOut = message;
        return false;
    };
    const auto sendMethod = [&]() -> int {
        const auto value = arguments.value(QStringLiteral("send_method"));
        if (value.isUndefined()) return updatePreview ? -1 : 0;
        if (!value.isDouble() || value.toDouble() < 0 || value.toDouble() > 3
            || value.toDouble() != value.toInt(-1)) return -1;
        return value.toInt();
    };
    const auto validOrigKey = [](const QJsonValue &value) { return value.isString() && isValidOriginalKeyInput(value.toString()); };
    const auto validMapKey = [](const QJsonValue &value) { return value.isString() && isValidMappingKeyInput(value.toString()); };
        const auto singleReference = arguments.value(QStringLiteral("source_ref"));
        const auto batch = arguments.value(QStringLiteral("source_refs"));
        const auto references = batch.toArray();
        const auto category = arguments.value(QStringLiteral("category"));
        const auto rowModes = arguments.value(QStringLiteral("row_modes"));
        const bool triggerBatch = !batch.isUndefined() && rowModes.toObject().contains(QStringLiteral("original_trigger"));
        if (!batch.isUndefined() && ((!movePreview && !duplicatePreview && category.isUndefined() && !triggerBatch)
            || !singleReference.isUndefined() || references.size() < 2 || references.size() > 100))
            return failMsg("Only moves, duplication, category and trigger updates accept 2 to 100 source_refs instead of source_ref.");
        const auto reference = references.isEmpty() ? singleReference : references.first();
        const auto original = arguments.value(QStringLiteral("original_key"));
        const auto mapping = arguments.value(QStringLiteral("mapping_key"));
        const auto keyUp = arguments.value(QStringLiteral("key_up_mapping_key"));
        const auto disabled = arguments.value(QStringLiteral("disabled"));
        const auto note = arguments.value(QStringLiteral("note"));
        const auto timing = arguments.value(QStringLiteral("send_timing"));
        if (!timing.isUndefined()) {
            const int mode = timing.toInt(-1);
            if (arguments.size() != 3 || !singleReference.isString() || !timing.isDouble() || timing.toDouble() != mode
                || mode < QKeyMapperConstants::SENDTIMING_NORMAL || mode > QKeyMapperConstants::SENDTIMING_NORMAL_AND_KEYUP)
                return failMsg("Provide one source_ref and an integer send_timing from 0 to 4.");
        }
        if (!rowModes.isUndefined()) {
            const auto modes = rowModes.toObject();
            if (modes.isEmpty() || arguments.size() != 3 || (!singleReference.isString() && !triggerBatch))
                return failMsg("Provide row_modes and an eligible source reference, without other changed fields.");
            for (auto it = modes.constBegin(); it != modes.constEnd(); ++it) {
                const QString key = it.key();
                const auto value = it.value();
                if (key == QStringLiteral("burst") || key == QStringLiteral("lock")
                    || key == QStringLiteral("mapping_key_unlock") || key == QStringLiteral("disable_original_key_unlock")
                    || key == QStringLiteral("sequence_hold_down") || key == QStringLiteral("pass_through")
                    || key == QStringLiteral("check_combo_order") || key == QStringLiteral("unbreakable")
                    || key == QStringLiteral("disable_fn_key_switch")) {
                    if (!value.isBool()) return failMsg("Row toggles must be booleans.");
                } else if (key == QStringLiteral("burst_press_ms") || key == QStringLiteral("burst_release_ms")) {
                    const int ms = value.toInt(-1);
                    if (!value.isDouble() || value.toDouble() != ms || ms < QKeyMapperConstants::BURST_TIME_MIN
                        || ms > QKeyMapperConstants::BURST_TIME_MAX)
                        return failMsg("Burst timings must be integer milliseconds within the supported range.");
                } else if (key == QStringLiteral("repeat_mode") || key == QStringLiteral("repeat_times")) {
                    const int number = value.toInt(-1);
                    const bool mode = key == QStringLiteral("repeat_mode");
                    const int minimum = mode ? QKeyMapperConstants::REPEAT_MODE_NONE : QKeyMapperConstants::REPEAT_TIMES_MIN;
                    const int maximum = mode ? QKeyMapperConstants::REPEAT_MODE_BYTIMES : QKeyMapperConstants::REPEAT_TIMES_MAX;
                    if (!value.isDouble() || value.toDouble() != number || number < minimum || number > maximum)
                        return failMsg("Repeat mode and count must be integers within the supported range.");
                } else if (key == QStringLiteral("fixed_vkey_code") || key == QStringLiteral("paste_text_mode")) {
                    const int number = value.toInt(-1);
                    const bool fixed = key == QStringLiteral("fixed_vkey_code");
                    const int minimum = fixed ? QKeyMapperConstants::FIXED_VIRTUAL_KEY_CODE_MIN : QKeyMapperConstants::PASTETEXT_MODE_SHIFTINSERT;
                    const int maximum = fixed ? QKeyMapperConstants::FIXED_VIRTUAL_KEY_CODE_MAX : QKeyMapperConstants::PASTETEXT_MODE_CTRLV;
                    if (!value.isDouble() || value.toDouble() != number || number < minimum || number > maximum)
                        return failMsg("Fixed virtual key code and paste mode must be integers within the supported range.");
                } else if (key == QStringLiteral("key2mouse_x_speed") || key == QStringLiteral("key2mouse_y_speed")) {
                    const int speed = value.toInt(-1);
                    if (!value.isDouble() || value.toDouble() != speed
                        || speed < QKeyMapperConstants::MOUSE_SPEED_INHERIT
                        || speed > QKeyMapperConstants::MOUSE_SPEED_MAX)
                        return failMsg("Mouse move speed overrides must be integers from 0 (follow profile) to 99.");
                } else if (key == QStringLiteral("mouse2vjoy_x_sensitivity") || key == QStringLiteral("mouse2vjoy_y_sensitivity")) {
                    const int sens = value.toInt(QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT - 1);
                    if (!value.isDouble() || value.toDouble() != sens
                        || sens < QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT
                        || sens > QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_MAX)
                        return failMsg("Mouse2vJoy sensitivity overrides must be integers from -1 (follow profile) to 50000.");
                } else if (key == QStringLiteral("original_trigger")) {
                    const auto trigger = value.toObject();
                    const QString type = trigger.value(QStringLiteral("type")).toString();
                    const auto duration = trigger.value(QStringLiteral("duration_ms"));
                    const bool normal = type == QStringLiteral("normal");
                    const int time = duration.toInt(-1);
                    if (modes.size() != 1 || trigger.size() != (duration.isUndefined() ? 1 : 2)
                        || (triggerBatch && !duration.isUndefined())
                        || (!normal && type != QStringLiteral("long_press") && type != QStringLiteral("double_press"))
                        || (!duration.isUndefined() && (normal || !duration.isDouble() || duration.toDouble() != time
                            || time < QKeyMapperConstants::PRESSTIME_MIN || time > QKeyMapperConstants::PRESSTIME_MAX)))
                        return failMsg("Provide only original_trigger with type normal, long_press or double_press and an optional timed duration from 1 to 9999 ms.");
                } else {
                    return failMsg("Unsupported row mode field.");
                }
            }
        }
        if (!note.isUndefined() || !category.isUndefined()) {
            const auto &value = note.isUndefined() ? category : note;
            const QString text = value.toString();
            if (!value.isString() || (!note.isUndefined() && !category.isUndefined())
                || text.size() > 32767 || text.contains(QLatin1Char('\0'))
                || text.contains(QLatin1Char('\r')) || text.contains(QLatin1Char('\n'))
                || !original.isUndefined() || !mapping.isUndefined() || !keyUp.isUndefined() || !disabled.isUndefined()
                || arguments.contains(QStringLiteral("send_method")))
                return failMsg("Provide one single-line note or category of at most 32767 UTF-16 code units without other changed mapping fields.");
        }
        if (!disabled.isUndefined() && (!disabled.isBool() || !original.isUndefined() || !mapping.isUndefined()
            || !keyUp.isUndefined() || arguments.contains(QStringLiteral("send_method"))))
            return failMsg("Disabled must be a boolean updated separately from key and send method fields.");
        if ((!original.isUndefined() && !validOrigKey(original)) || (!mapping.isUndefined() && !validMapKey(mapping))
            || (!keyUp.isUndefined() && !(keyUp.isString() && keyUp.toString().isEmpty()) && !validMapKey(keyUp))
            || (arguments.contains(QStringLiteral("send_method")) && sendMethod() < 0))
            return failMsg("Updates accept valid non-empty key strings, an optional empty key-up key, and send method 0 to 3.");
        if (updatePreview && original.isUndefined() && mapping.isUndefined() && keyUp.isUndefined() && sendMethod() < 0
            && disabled.isUndefined() && note.isUndefined() && category.isUndefined() && rowModes.isUndefined() && timing.isUndefined())
            return failMsg("At least one mapping field must be specified.");
        const auto parts = reference.toString().split(QLatin1Char(':'));
        bool tabOk = false, rowOk = false;
        const int tab = parts.size() == 4 ? parts.at(2).toInt(&tabOk) : -1;
        const int row = parts.size() == 4 ? parts.at(3).toInt(&rowOk) : -1;
        if (!reference.isString() || reference.toString().size() > 128 || parts.size() != 4
            || !isLowerHex(parts.at(0), 64) || parts.at(1) != QStringLiteral("row") || !tabOk || !rowOk
            || tab < 0 || row < 0 || QString::number(tab) != parts.at(2) || QString::number(row) != parts.at(3))
            return failMsg("A canonical current source row is required.");
        const int rowCount = qMax(1, int(references.size()));
        const QString prefix = reference.toString().section(QLatin1Char(':'), 0, 2) + QLatin1Char(':');
        QString copyPosition;
        QString copyAnchorRef;
        QString copyTargetTabRef;
        if (duplicatePreview) {
            const auto destination = arguments.value(QStringLiteral("copy_to")).toObject();
            const QString position = destination.value(QStringLiteral("position")).toString();
            const auto anchor = destination.value(QStringLiteral("anchor_ref"));
            const auto target = destination.value(QStringLiteral("target_tab_ref"));
            const bool relative = position == QLatin1String("above") || position == QLatin1String("below");
            if (destination.size() != (relative ? 2 : 1) + (target.isUndefined() ? 0 : 1)
                || (!relative && position != QLatin1String("top") && position != QLatin1String("bottom"))
                || (!relative && !anchor.isUndefined()))
                return failMsg("Provide copy_to position top, bottom, above or below. Only above and below require anchor_ref.");
            QString anchorPrefix = prefix;
            if (!target.isUndefined()) {
                const auto targetQuery = validateSourceQueryArguments({{QStringLiteral("entity"), QStringLiteral("mappings")},
                    {QStringLiteral("source_revision"), parts.at(0)}, {QStringLiteral("source_tab_ref"), target}});
                if (!targetQuery.ok()) return failMsg("The copy target must be a canonical Tab of the same revision.");
                copyTargetTabRef = target.toString();
                anchorPrefix = parts.at(0) + QStringLiteral(":row:") + copyTargetTabRef.section(QLatin1Char(':'), 2, 2) + QLatin1Char(':');
            }
            if (relative) {
                const QString anchorRef = anchor.toString();
                bool indexOk = false;
                const int index = anchorRef.mid(anchorPrefix.size()).toInt(&indexOk);
                if (!anchor.isString() || !indexOk || index < 0 || anchorRef != anchorPrefix + QString::number(index))
                    return failMsg("The insert anchor must be a canonical row of the target Tab and revision.");
            }
            copyPosition = position;
            copyAnchorRef = anchor.toString();
        }
        QList<int> batchRows;
        if (movePreview) {
            if (row > std::numeric_limits<int>::max() - (rowCount - 1))
                return failMsg("The contiguous source range exceeds the row index limit.");
            for (int i = 1; i < rowCount; ++i) {
                if (references.at(i) != prefix + QString::number(row + i))
                    return failMsg("Batch moves require contiguous, ascending row references of the same source and revision.");
            }
        } else if (!references.isEmpty()) {
            for (const auto &value : references) {
                const QString ref = value.toString();
                bool indexOk = false;
                const int index = ref.mid(prefix.size()).toInt(&indexOk);
                if (!indexOk || index < 0 || ref != prefix + QString::number(index) || batchRows.contains(index))
                    return failMsg("Batch references must be distinct rows of the same source and revision.");
                batchRows.append(index);
            }
            std::sort(batchRows.begin(), batchRows.end());
        }
        const int firstRow = batchRows.isEmpty() ? row : batchRows.constFirst();
        result.action = MappingChangeAction::UpdateMapping;
        result.update.sourceReference = prefix + QString::number(firstRow);
        result.update.sourceRevision = parts.at(0);
        result.update.sourceTabRef = parts.at(0) + QStringLiteral(":source:") + parts.at(2);
        result.update.sourceRow = firstRow;
        result.update.sendMethod = updatePreview ? sendMethod() : -1;
        result.update.move = rowMove;
        if (movePreview) result.update.rowCount = rowCount;
        result.update.batchRows = std::move(batchRows);
        result.update.copyPosition = copyPosition;
        result.update.copyAnchorRef = copyAnchorRef;
        result.update.copyTargetTabRef = copyTargetTabRef;
        if (!original.isUndefined()) result.update.originalKey = original.toString();
        if (!mapping.isUndefined()) result.update.mappingKey = mapping.toString();
        if (!keyUp.isUndefined()) result.update.keyUpMappingKey = keyUp.toString();
        if (!disabled.isUndefined()) result.update.disabled = disabled.toBool();
        if (!note.isUndefined()) result.update.note = note.toString();
        if (!category.isUndefined()) result.update.category = category.toString();
        result.update.rowModes = rowModes.toObject();
        if (!timing.isUndefined()) result.update.sendTiming = timing.toInt();
        return true;
}

MappingChangeRequest validateMappingChangeRequest(const QString &method, const QJsonObject &rawArguments)
{
    MappingChangeRequest result;
    const auto fail = [&](const char *message) {
        result.errorCode = QStringLiteral("invalid_arguments");
        result.message = QString::fromLatin1(message);
        return result;
    };
    if (!isMappingChangeMethod(method)) { return fail("Unsupported mapping change method."); }
    const bool start = method == QLatin1String("qkm_start_mapping");
    if (start || method == QLatin1String("qkm_stop_mapping")) {
        result.method = start ? MappingChangeMethod::Start : MappingChangeMethod::Stop;
        result.id = rawArguments.value(QStringLiteral("request_id")).toString();
        result.instance = rawArguments.value(QStringLiteral("instance")).toString();
        if (!isLowerHex(result.id, 32) || !isLowerHex(result.instance, 32))
            return fail("Provide a lowercase hexadecimal instance and request_id, each 32 characters.");
        if (start) {
            result.startSourceRevision = rawArguments.value(QStringLiteral("source_revision")).toString();
            result.startSourceTabRef = rawArguments.value(QStringLiteral("source_tab_ref")).toString();
            const auto source = validateSourceQueryArguments({{QStringLiteral("entity"), QStringLiteral("mappings")},
                {QStringLiteral("source_revision"), result.startSourceRevision}, {QStringLiteral("source_tab_ref"), result.startSourceTabRef}});
            if (rawArguments.size() != 5 || rawArguments.value(QStringLiteral("save_policy")) != QLatin1String("start_only") || !source.ok())
                return fail("Provide the current source revision and Tab reference with save_policy=start_only.");
        } else if (rawArguments.size() != 2) {
            return fail("Stop accepts only instance and request_id.");
        }
        return result;
    }
    const bool preview = method == QStringLiteral("qkm_preview_changes");
    const bool apply = method == QStringLiteral("qkm_apply_changes");
    const bool query = method == QStringLiteral("qkm_get_operation");
    result.method = preview ? MappingChangeMethod::Preview : apply ? MappingChangeMethod::Apply
        : query ? MappingChangeMethod::Operation : MappingChangeMethod::Cancel;
    QJsonObject strippedArguments;
    const QJsonObject *effectiveArguments = &rawArguments;
    if (preview && rawArguments.contains(QStringLiteral("after_stop_operation_id"))) {
        const auto afterStop = rawArguments.value(QStringLiteral("after_stop_operation_id"));
        if (!afterStop.isString() || !isLowerHex(afterStop.toString(), 32)) {
            return fail("after_stop_operation_id must be a 32-character lowercase hexadecimal operation_id.");
        }
        result.afterStopOperationId = afterStop.toString();
        strippedArguments = rawArguments;
        strippedArguments.remove(QStringLiteral("after_stop_operation_id"));
        effectiveArguments = &strippedArguments;
    }
    const QJsonObject &arguments = *effectiveArguments;
    const auto action = arguments.value(QStringLiteral("action"));
    if (preview) {
        const char *handledError = nullptr;
        if (validateConfigMacroAndIgnorePreview(action, arguments, result, handledError)) {
            return result;
        }
        if (handledError != nullptr) {
            return fail(handledError);
        }
    }
    const bool savePreview = preview && action.isString() && action.toString() == QStringLiteral("configuration.save");
    const bool deletePreview = preview && action.isString() && action.toString() == QStringLiteral("mapping.delete");
    const bool updatePreview = preview && action == QJsonValue(QStringLiteral("mapping.update"));
    const bool crosshairPreview = preview && action == QLatin1String("mapping.set_crosshair");
    const bool floatingButtonPreview = preview && action == QLatin1String("mapping.set_floating_button");
    const bool keyCommentsPreview = preview && action == QLatin1String("mapping.set_key_comments");
    const bool mappingCodePreview = preview && action == QLatin1String("mapping.apply_mapping_code");
    const bool duplicatePreview = preview && action == QLatin1String("mapping.duplicate");
    MappingRowMove rowMove = MappingRowMove::None;
    if (preview) {
        for (const auto move : RowMoves) {
            if (action == QLatin1String(mappingRowMoveAction(move))) {
                rowMove = move;
                break;
            }
        }
    }
    const bool movePreview = rowMove != MappingRowMove::None;
    const bool renamePreview = preview && action == QLatin1String("tab.rename");
    const bool tabHotkeyPreview = preview && action == QLatin1String("tab.set_hotkey");
    const bool tabNotificationPreview = preview && action == QLatin1String("tab.set_notification_mode");
    const bool tabNotificationColorsPreview = preview && action == QLatin1String("tab.set_notification_colors");
    const bool categoryFilterPreview = preview && action == QLatin1String("tab.set_category_filter");
    const bool disabledVisibilityPreview = preview && action == QLatin1String("configuration.set_show_disabled_rows");
    const bool mappingDisplayPreview = preview && action == QLatin1String("configuration.set_mapping_display");
    const bool insertModePreview = preview && action == QLatin1String("general.set_table_insert_mode");
    const bool editTriggerPreview = preview && action == QLatin1String("general.set_table_edit_trigger");
    const bool windowDisplayModePreview = preview && action == QLatin1String("configuration.set_window_display_mode");
    const bool saveWindowSizePreview = preview && action == QLatin1String("general.set_save_window_size");
    const bool saveSplitterPositionPreview = preview && action == QLatin1String("general.set_save_splitter_position");
    const bool playSoundEffectPreview = preview && action == QLatin1String("general.set_sound_effect");
    const bool globalSwitchTimeoutPreview = preview && action == QLatin1String("general.set_global_switch_timeout");
    const bool fullscreenGlobalMappingPreview = preview && action == QLatin1String("general.set_fullscreen_global_mapping");
    const bool key2MousePreview = preview && action == QLatin1String("configuration.set_key2mouse_settings");
    const bool gyro2MouseOptionsPreview = preview && action == QLatin1String("configuration.set_gyro2mouse_options");
    const bool gamepadThresholdsPreview = preview && action == QLatin1String("configuration.set_gamepad_thresholds");
    const bool gamepadTouchpadPreview = preview && action == QLatin1String("configuration.set_gamepad_touchpad");
    const bool acceptVirtualGamepadInputPreview = preview && action == QLatin1String("configuration.set_accept_virtual_gamepad_input");
    const bool vbuttonPanelPreview = preview && action == QLatin1String("configuration.set_vbutton_panel_settings");
    const bool generalNotificationStylePreview = preview && action == QLatin1String("general.set_notification_style");
    const bool customNotificationStylePreview = preview && action == QLatin1String("configuration.set_custom_notification_style");
    const bool trayIconsPreview = preview && action == QLatin1String("general.set_tray_icons");
    const bool tabFloatingWindowPreview = preview && action == QLatin1String("tab.set_floating_window");
    const bool tabCustomImagePreview = preview && action == QLatin1String("tab.set_custom_image");
    const bool floatingButtonDragCoordPreview = preview && action == QLatin1String("general.set_floating_button_drag_coordinate");
    const bool floatingButtonSyncGroupNotePreview = preview && action == QLatin1String("configuration.set_floating_button_sync_group_note");
    const bool floatingButtonSyncGroupMovePreview = preview && action == QLatin1String("mapping.move_floating_button_sync_group");
    const bool generalUiPreferencesPreview = preview && action == QLatin1String("general.set_ui_preferences");
    const bool generalBehaviorPreview = preview && action == QLatin1String("general.set_behavior");
    const bool mappingHotkeysPreview = preview && action == QLatin1String("configuration.set_mapping_hotkeys");
    const bool profileDescriptionPreview = preview && action == QLatin1String("configuration.set_description");
    const bool gyro2MouseParamsPreview = preview && action == QLatin1String("configuration.set_gyro2mouse_params");
    const bool vJoyMouseSettingsPreview = preview && action == QLatin1String("configuration.set_vjoy_mouse_settings");
    const bool forzaSettingsPreview = preview && action == QLatin1String("configuration.set_forza_settings");
    const bool systemFilterKeySettingsPreview = preview && action == QLatin1String("configuration.set_system_filter_key_settings");
    const bool multiInputFilterKeysPreview = preview && action == QLatin1String("configuration.set_multi_input_filter_keys");
    const bool profileCustomIconPreview = preview && action == QLatin1String("configuration.set_custom_icon");
    const bool processIconTrayPreview = preview && action == QLatin1String("configuration.set_process_icon_as_tray_icon");
    const bool pointDisplayKeysPreview = preview && action == QLatin1String("configuration.set_point_display_keys");
    const bool customNotificationPreview = preview && action == QLatin1String("configuration.set_custom_notification");
    const bool windowMatchCriteriaPreview = preview && action == QLatin1String("configuration.set_window_match_criteria");
    const bool autoMatchForegroundPreview = preview && action == QLatin1String("configuration.set_auto_match_foreground");
    const bool sendToSameWindowsPreview = preview && action == QLatin1String("configuration.set_send_to_same_windows");
    const bool restoreProcessPathPreview = preview && action == QLatin1String("configuration.restore_process_path");
    const bool displayScalePreview = preview && action == QLatin1String("general.set_display_scale");
    const bool startupPositionPreview = preview && action == QLatin1String("general.set_startup_position");
    const bool windowGeometryPreview = preview && action == QLatin1String("general.set_window_geometry");
    const bool addBlankTabPreview = preview && action == QLatin1String("tab.add_blank");
    const bool copyTabPreview = preview && action == QLatin1String("tab.copy");
    const bool deleteTabPreview = preview && action == QLatin1String("tab.delete");
    const bool clearTabPreview = preview && action == QLatin1String("tab.clear");
    const bool moveTabPreview = preview && action == QLatin1String("tab.move");
    const bool selectTabPreview = preview && action == QLatin1String("tab.select");
    const bool tabCommonPreview = preview && action == QLatin1String("tab.set_common_inheritance");
    const bool tabCollapsePreview = preview && action == QLatin1String("tab.set_common_collapsed");
    const bool commonFeaturePreview = preview && action == QLatin1String("configuration.set_common_enabled");
    const bool tabActionPreview = addBlankTabPreview || copyTabPreview || deleteTabPreview
        || clearTabPreview || moveTabPreview || tabCommonPreview || tabCollapsePreview || commonFeaturePreview || selectTabPreview
        || tabHotkeyPreview || tabNotificationPreview || tabNotificationColorsPreview || categoryFilterPreview
        || disabledVisibilityPreview || mappingDisplayPreview || insertModePreview || editTriggerPreview
        || windowDisplayModePreview || saveWindowSizePreview || saveSplitterPositionPreview || playSoundEffectPreview
        || globalSwitchTimeoutPreview || fullscreenGlobalMappingPreview || key2MousePreview || gyro2MouseOptionsPreview || gamepadThresholdsPreview || gamepadTouchpadPreview || acceptVirtualGamepadInputPreview || vbuttonPanelPreview
        || generalNotificationStylePreview || customNotificationStylePreview || trayIconsPreview || tabFloatingWindowPreview || tabCustomImagePreview
        || floatingButtonDragCoordPreview || floatingButtonSyncGroupNotePreview || floatingButtonSyncGroupMovePreview || generalUiPreferencesPreview || generalBehaviorPreview || mappingHotkeysPreview || profileDescriptionPreview || gyro2MouseParamsPreview || vJoyMouseSettingsPreview || forzaSettingsPreview || systemFilterKeySettingsPreview || multiInputFilterKeysPreview || profileCustomIconPreview || processIconTrayPreview
        || pointDisplayKeysPreview || customNotificationPreview || windowMatchCriteriaPreview || autoMatchForegroundPreview || sendToSameWindowsPreview || restoreProcessPathPreview || displayScalePreview || startupPositionPreview || windowGeometryPreview;
    const bool preferencesPreview = preview && action == QJsonValue(QStringLiteral("ibinput.preferences.update"));
    if (preview && !action.isUndefined() && (!action.isString()
        || (action.toString() != QStringLiteral("mapping.add") && !savePreview && !deletePreview && !updatePreview && !crosshairPreview && !floatingButtonPreview && !keyCommentsPreview && !mappingCodePreview && !movePreview && !duplicatePreview && !renamePreview && !tabActionPreview && !preferencesPreview))) return fail("Unsupported preview action.");
    const QString idField = query ? QStringLiteral("operation_id") : QStringLiteral("preview_id");
    const char *singleTabField = renamePreview ? "tab_name"
        : tabHotkeyPreview ? "tab_hotkey"
        : tabNotificationPreview ? "notification_mode"
        : mappingDisplayPreview ? "mapping_display"
        : insertModePreview ? "table_insert_mode"
        : editTriggerPreview ? "table_edit_trigger"
        : displayScalePreview ? "display_scale"
        : windowDisplayModePreview ? "window_display_mode"
        : saveWindowSizePreview ? "save_window_size"
        : saveSplitterPositionPreview ? "save_splitter_position"
        : playSoundEffectPreview ? "play_sound_effect"
        : floatingButtonDragCoordPreview ? "show_drag_coordinate"
        : floatingButtonSyncGroupNotePreview ? "sync_group_note"
        : floatingButtonSyncGroupMovePreview ? "sync_group_move"
        : generalUiPreferencesPreview ? "general_ui_preferences"
        : generalBehaviorPreview ? "general_behavior"
        : mappingHotkeysPreview ? "mapping_hotkeys"
        : profileDescriptionPreview ? "description"
        : gyro2MouseParamsPreview ? "gyro2mouse_params"
        : vJoyMouseSettingsPreview ? "vjoy_mouse_settings"
        : forzaSettingsPreview ? "forza_settings"
        : systemFilterKeySettingsPreview ? "system_filter_key_settings"
        : multiInputFilterKeysPreview ? "multi_input_filter_keys"
        : profileCustomIconPreview ? "custom_icon_path"
        : globalSwitchTimeoutPreview ? "timeout_ms"
        : fullscreenGlobalMappingPreview ? "fullscreen_global_mapping"
        : key2MousePreview ? "key2mouse"
        : gyro2MouseOptionsPreview ? "gyro2mouse_options"
        : gamepadThresholdsPreview ? "gamepad_thresholds"
        : gamepadTouchpadPreview ? "gamepad_touchpad"
        : acceptVirtualGamepadInputPreview ? "accept_virtual_gamepad_input"
        : vbuttonPanelPreview ? "vbutton_panel"
        : (generalNotificationStylePreview || customNotificationStylePreview) ? "notification_style"
        : trayIconsPreview ? "tray_icons"
        : tabFloatingWindowPreview ? "floating_window"
        : tabCustomImagePreview ? "custom_image"
        : processIconTrayPreview ? "process_icon_as_tray_icon"
        : pointDisplayKeysPreview ? "point_display_keys"
        : customNotificationPreview ? "custom_notification"
        : windowMatchCriteriaPreview ? "window_match_criteria"
        : autoMatchForegroundPreview ? "auto_match_foreground"
        : sendToSameWindowsPreview ? "send_to_same_windows"
        : startupPositionPreview ? "startup_position"
        : windowGeometryPreview ? "window_geometry"
        : disabledVisibilityPreview ? "show_disabled_rows"
        : categoryFilterPreview ? "category_filter"
        : tabCommonPreview ? "include_common"
        : tabCollapsePreview ? "common_collapsed"
        : commonFeaturePreview ? "common_feature_enabled"
        : nullptr;
    QSet<QString> allowed;
    if (singleTabField != nullptr) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QString::fromLatin1(singleTabField)};
    } else if (savePreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("setting_name")};
    } else if (preferencesPreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("preferences_revision"),
            QStringLiteral("preferred_backend"), QStringLiteral("unavailable_policy")};
    } else if (tabNotificationColorsPreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_tab_ref"),
            QStringLiteral("notification_font_color"), QStringLiteral("notification_background_color")};
    } else if (moveTabPreview || selectTabPreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("target_tab_ref")};
    } else if (tabActionPreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_tab_ref")};
    } else if (crosshairPreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("crosshair")};
    } else if (floatingButtonPreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("floating_button")};
    } else if (keyCommentsPreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("key_comments")};
    } else if (mappingCodePreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("mapping_code")};
    } else if (movePreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("source_refs")};
    } else if (duplicatePreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("source_refs"), QStringLiteral("copy_to")};
    } else if (updatePreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("source_refs"), QStringLiteral("send_method"),
            QStringLiteral("original_key"), QStringLiteral("mapping_key"), QStringLiteral("key_up_mapping_key"),
            QStringLiteral("disabled"), QStringLiteral("note"), QStringLiteral("category"), QStringLiteral("row_modes"), QStringLiteral("send_timing")};
    } else if (deletePreview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_revision"), QStringLiteral("source_tab_ref"), QStringLiteral("source_refs")};
    } else if (preview) {
        allowed = {QStringLiteral("action"), QStringLiteral("source_revision"), QStringLiteral("source_tab_ref"),
            QStringLiteral("original_key"), QStringLiteral("mapping_key"), QStringLiteral("insert_row"), QStringLiteral("send_method")};
    } else if (apply) {
        allowed = {idField, QStringLiteral("confirm_conflicts"), QStringLiteral("confirm_scope"),
            QStringLiteral("confirm_overwrite"), QStringLiteral("confirm_delete")};
    } else {
        allowed = {idField};
    }
    for (auto it = arguments.constBegin(); it != arguments.constEnd(); ++it) {
        if (!allowed.contains(it.key())) return fail("Unknown mapping change argument.");
    }
    const auto sendMethod = [&]() -> int {
        const auto value = arguments.value(QStringLiteral("send_method"));
        if (value.isUndefined()) return updatePreview ? -1 : 0;
        if (!value.isDouble() || value.toDouble() < 0 || value.toDouble() > 3
            || value.toDouble() != value.toInt(-1)) return -1;
        return value.toInt();
    };
    const auto validOrigKey = [](const QJsonValue &value) { return value.isString() && isValidOriginalKeyInput(value.toString()); };
    const auto validMapKey = [](const QJsonValue &value) { return value.isString() && isValidMappingKeyInput(value.toString()); };
    if (preferencesPreview) {
        const auto revision = arguments.value(QStringLiteral("preferences_revision"));
        const auto backend = arguments.value(QStringLiteral("preferred_backend"));
        const auto policy = arguments.value(QStringLiteral("unavailable_policy"));
        if (!revision.isString() || !isLowerHex(revision.toString(), 64)
            || (backend.isUndefined() && policy.isUndefined())) return fail("A current preferences revision and at least one preference are required.");
        if (!backend.isUndefined() && (!backend.isString() || !QStringList{QStringLiteral("auto"), QStringLiteral("logitech_ghub"),
            QStringLiteral("logitech_legacy"), QStringLiteral("razer")}.contains(backend.toString()))) return fail("Unsupported preferred backend.");
        if (!policy.isUndefined() && (!policy.isString() || !QStringList{QStringLiteral("block"),
            QStringLiteral("sendinput_before_start")}.contains(policy.toString()))) return fail("Unsupported unavailable policy.");
        result.action = MappingChangeAction::UpdateIbInputPreferences;
        result.preferences = {revision.toString(), backend.toString(), policy.toString()};
        return result;
    }
    if (renamePreview || tabActionPreview) {
        const auto reference = arguments.value(QStringLiteral("source_tab_ref"));
        const auto name = arguments.value(QStringLiteral("tab_name"));
        const QString text = name.toString();
        if (renamePreview && (!name.isString() || text.size() > 32767 || text.contains(QLatin1Char('\0'))
            || text.contains(QLatin1Char('\r')) || text.contains(QLatin1Char('\n'))))
            return fail("A Tab name must be a single line of at most 32767 UTF-16 code units.");
        const bool optionalSourceTab = windowGeometryPreview && !arguments.contains(QStringLiteral("source_tab_ref"));
        QString revision;
        if (!optionalSourceTab) {
            revision = reference.toString().left(64);
            const auto source = validateSourceQueryArguments({{QStringLiteral("entity"), QStringLiteral("mappings")},
                {QStringLiteral("source_revision"), revision}, {QStringLiteral("source_tab_ref"), reference}});
            if (!source.ok()) return fail("A canonical current source Tab reference is required.");
            result.update.sourceRevision = revision;
            result.update.sourceTabRef = reference.toString();
        }
        result.action = MappingChangeAction::UpdateMapping;
        if (renamePreview) result.update.tabName = text;
        {
            const char *parseError = nullptr;
            if (!parseTabAndSettingsPreviewUpdates(action, arguments, reference, revision, result.update, parseError)) {
                return fail(parseError);
            }
        }
        return result;
    }
    if (crosshairPreview || floatingButtonPreview || keyCommentsPreview || mappingCodePreview) {
        const char *parseError = nullptr;
        const RowDirectPreviewKind kind = crosshairPreview ? RowDirectPreviewKind::Crosshair
            : floatingButtonPreview ? RowDirectPreviewKind::FloatingButton
            : keyCommentsPreview ? RowDirectPreviewKind::KeyComments
            : RowDirectPreviewKind::MappingCode;
        if (!validateRowAppearancePreview(kind, arguments, result, parseError)) {
            return fail(parseError);
        }
        return result;
    }
    if (updatePreview || movePreview || duplicatePreview) {
        const char *updateError = nullptr;
        if (!validateRowUpdateMoveOrDuplicate(arguments, rowMove, updatePreview, movePreview, duplicatePreview, result, updateError)) {
            return fail(updateError);
        }
        return result;
    }
    if (savePreview) {
        const auto name = arguments.value(QStringLiteral("setting_name"));
        if (!name.isString() || name.toString().isEmpty() || name.toString().size() > 32767)
            return fail("An explicit setting name of 1 to 32767 UTF-16 code units is required.");
        result.action = MappingChangeAction::SaveConfiguration;
        result.settingName = name.toString();
        return result;
    }
    if (!preview) {
        const auto id = arguments.value(idField);
        if (!id.isString() || !isLowerHex(id.toString(), 32)) return fail("A canonical 32-character preview or operation identifier is required.");
        result.id = id.toString();
        const auto confirmation = arguments.value(QStringLiteral("confirm_conflicts"));
        if (!confirmation.isUndefined() && !confirmation.isBool()) return fail("Conflict confirmation must be a boolean.");
        result.confirmConflicts = confirmation.toBool();
        const auto scope = arguments.value(QStringLiteral("confirm_scope"));
        const auto overwrite = arguments.value(QStringLiteral("confirm_overwrite"));
        const auto deletion = arguments.value(QStringLiteral("confirm_delete"));
        if ((!scope.isUndefined() && !scope.isBool()) || (!overwrite.isUndefined() && !overwrite.isBool())
            || (!deletion.isUndefined() && !deletion.isBool()))
            return fail("Save and deletion confirmations must be booleans.");
        result.confirmScope = scope.toBool();
        result.confirmOverwrite = overwrite.toBool();
        result.confirmDelete = deletion.toBool();
        return result;
    }
    const QJsonObject sourceQuery{{QStringLiteral("entity"), QStringLiteral("mappings")},
        {QStringLiteral("source_revision"), arguments.value(QStringLiteral("source_revision"))},
        {QStringLiteral("source_tab_ref"), arguments.value(QStringLiteral("source_tab_ref"))}};
    const auto source = validateSourceQueryArguments(sourceQuery);
    if (!source.ok()) { result.errorCode = source.errorCode; result.message = source.message; return result; }
    if (deletePreview) {
        const auto references = arguments.value(QStringLiteral("source_refs"));
        if (!references.isArray() || references.toArray().isEmpty() || references.toArray().size() > 100)
            return fail("Deletion requires 1 to 100 source row references.");
        result.action = MappingChangeAction::DeleteMapping;
        result.removal.sourceRevision = arguments.value(QStringLiteral("source_revision")).toString();
        result.removal.sourceTabRef = arguments.value(QStringLiteral("source_tab_ref")).toString();
        const QString sourceIndex = result.removal.sourceTabRef.section(QLatin1Char(':'), 2, 2);
        const auto rows = references.toArray();
        for (const auto &value : rows) {
            if (!value.isString() || value.toString().size() > 128) return fail("Malformed deletion source reference.");
            const QStringList parts = value.toString().split(QLatin1Char(':'));
            bool valid = false;
            const int row = parts.size() == 4 ? parts.at(3).toInt(&valid) : -1;
            if (parts.size() != 4 || !isLowerHex(parts.at(0), 64) || parts.at(1) != QStringLiteral("row")
                || !valid || row < 0 || QString::number(row) != parts.at(3)) return fail("Malformed deletion source reference.");
            if (parts.at(0) != result.removal.sourceRevision || parts.at(2) != sourceIndex)
                return fail("All deletion references must belong to the same source and revision.");
            if (!result.removal.sourceRows.contains(row)) result.removal.sourceRows.append(row);
        }
        return result;
    }
    if (sendMethod() < 0) return fail("Send method must be an integer from 0 to 3.");
    result.addition.sendMethod = sendMethod();
    if (!validOrigKey(arguments.value(QStringLiteral("original_key"))) || !validMapKey(arguments.value(QStringLiteral("mapping_key")))) {
        return fail("Provide valid non-empty original_key and mapping_key strings.");
    }
    const auto row = arguments.value(QStringLiteral("insert_row"));
    if (!row.isUndefined() && !row.isNull()) {
        if (!row.isDouble() || !(row.toDouble() >= 0 && row.toDouble() <= 2147483647.0)) return fail("Insertion row is out of range.");
        result.addition.insertRow = row.toInt(-1);
        if (row.toDouble() != result.addition.insertRow) return fail("Insertion row must be an integer.");
    }
    result.addition.sourceRevision = arguments.value(QStringLiteral("source_revision")).toString();
    result.addition.sourceTabRef = arguments.value(QStringLiteral("source_tab_ref")).toString();
    result.addition.originalKey = arguments.value(QStringLiteral("original_key")).toString();
    result.addition.mappingKey = arguments.value(QStringLiteral("mapping_key")).toString();
    return result;
}

namespace {

struct CapabilitySchemaContext
{
    QJsonObject revision;
    QJsonObject reference;
    QJsonObject identifierSchema;
    QJsonObject settingsApplySchema;
    QJsonObject macroApplySchema;
    QJsonObject deleteApplySchema;
    QJsonObject saveImportSchema;
    QJsonObject groupName;

    static QJsonObject string(const QString &pattern, int maximum)
    {
        return QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
            {QStringLiteral("pattern"), pattern}, {QStringLiteral("maxLength"), maximum}};
    }

    static QJsonObject schema(const QJsonObject &properties, const QJsonArray &required)
    {
        return QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("additionalProperties"), false}, {QStringLiteral("properties"), properties},
            {QStringLiteral("required"), required}};
    }

    static QJsonObject boundedInteger(int minimum, int maximum)
    {
        return QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), minimum}, {QStringLiteral("maximum"), maximum}};
    }

    static QJsonObject capability(const char *id, const char *method, quint32 scopes, bool readOnly, const QJsonObject &arguments)
    {
        QJsonArray limits{QStringLiteral("memory_only_no_save_or_start"), QStringLiteral("bounded_volatile_results")};
        QJsonObject effectiveArguments = arguments;
        if (QLatin1String(method) == QStringLiteral("qkm_preview_changes")) {
            QJsonObject props = effectiveArguments.value(QStringLiteral("properties")).toObject();
            if (!props.isEmpty() && !props.contains(QStringLiteral("after_stop_operation_id"))) {
                props.insert(QStringLiteral("after_stop_operation_id"),
                    string(QStringLiteral("^[0-9a-f]{32}$"), 32));
                effectiveArguments.insert(QStringLiteral("properties"), props);
            }
        }
        if (QLatin1String(method) == QStringLiteral("qkm_preview_changes") || QLatin1String(method) == QStringLiteral("qkm_apply_changes")) {
            for (const char *limit : {"current_attached_source_only", "extended_key_syntax_run_and_sendon_blocked", "idle_after_cleanup",
                "no_open_mapping_editor_session", "preview_is_not_write_permission"}) { limits.append(QString::fromLatin1(limit)); }
        }
        return QJsonObject{{QStringLiteral("id"), QString::fromLatin1(id)}, {QStringLiteral("method"), QString::fromLatin1(method)},
            {QStringLiteral("required_scopes"), int(scopes)}, {QStringLiteral("read_only"), readOnly},
            {QStringLiteral("arguments_schema"), effectiveArguments}, {QStringLiteral("limitations"), limits}};
    }
};

// Keep each capability builder out-of-line on MSVC so the combined frame never exceeds Windows' 1 MB thread stack.
#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendPreferencesAndIgnoreCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    auto soundEffectPreview = CapabilitySchemaContext::capability("general.set_sound_effect.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_sound_effect")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("play_sound_effect"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("play_sound_effect")}));
    auto soundEffectApply = CapabilitySchemaContext::capability("general.set_sound_effect.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&soundEffectPreview, &soundEffectApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("notification_sound_option"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    auto globalSwitchPreview = CapabilitySchemaContext::capability("general.set_global_switch_timeout.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_global_switch_timeout")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("timeout_ms"), CapabilitySchemaContext::boundedInteger(GLOBALSETTING_SWITCH_TIMEOUT_MIN, GLOBALSETTING_SWITCH_TIMEOUT_MAX)}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("timeout_ms")}));
    auto globalSwitchApply = CapabilitySchemaContext::capability("general.set_global_switch_timeout.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&globalSwitchPreview, &globalSwitchApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("global_setting_switch_timeout_ms"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const QJsonObject fullscreenSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("disable_in_fullscreen"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("allowed_processes"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("maxLength"), 32767},
                {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]*$")}}}}},
        {QStringLiteral("if"), QJsonObject{{QStringLiteral("required"), QJsonArray{
            QStringLiteral("disable_in_fullscreen"), QStringLiteral("allowed_processes")}}}},
        {QStringLiteral("then"), QJsonObject{{QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("disable_in_fullscreen"), QJsonObject{{QStringLiteral("const"), true}}}}}}}};
    auto fullscreenPreview = CapabilitySchemaContext::capability("general.set_fullscreen_global_mapping.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_fullscreen_global_mapping")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("fullscreen_global_mapping"), fullscreenSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("fullscreen_global_mapping")}));
    auto fullscreenApply = CapabilitySchemaContext::capability("general.set_fullscreen_global_mapping.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&fullscreenPreview, &fullscreenApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("fullscreen_global_mapping_policy"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const QJsonObject key2MouseSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("x_speed"), CapabilitySchemaContext::boundedInteger(MOUSE_SPEED_MIN, MOUSE_SPEED_MAX)},
            {QStringLiteral("y_speed"), CapabilitySchemaContext::boundedInteger(MOUSE_SPEED_MIN, MOUSE_SPEED_MAX)},
            {QStringLiteral("polling_interval_ms"), CapabilitySchemaContext::boundedInteger(MOUSE_POLLING_INTERNAL_MIN, MOUSE_POLLING_INTERNAL_MAX)}}}};
    auto key2MousePreview = CapabilitySchemaContext::capability("configuration.set_key2mouse_settings.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_key2mouse_settings")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("key2mouse"), key2MouseSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("key2mouse")}));
    auto key2MouseApply = CapabilitySchemaContext::capability("configuration.set_key2mouse_settings.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&key2MousePreview, &key2MouseApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("key2mouse_speed_and_polling_interval"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    auto processIconTrayPreviewCap = CapabilitySchemaContext::capability("configuration.set_process_icon_as_tray_icon.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_process_icon_as_tray_icon")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("process_icon_as_tray_icon"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("process_icon_as_tray_icon")}));
    auto processIconTrayApply = CapabilitySchemaContext::capability("configuration.set_process_icon_as_tray_icon.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&processIconTrayPreviewCap, &processIconTrayApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("ordinary_or_blank_profile_only"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const QJsonObject pointKeySchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("minLength"), 1},
        {QStringLiteral("maxLength"), 64},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]+$")}};
    const QJsonObject pointDisplayKeysSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("window_point_key"), pointKeySchema},
            {QStringLiteral("screen_point_key"), pointKeySchema}}}};
    auto pointDisplayKeysPreviewCap = CapabilitySchemaContext::capability("configuration.set_point_display_keys.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_point_display_keys")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("point_display_keys"), pointDisplayKeysSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("point_display_keys")}));
    auto pointDisplayKeysApply = CapabilitySchemaContext::capability("configuration.set_point_display_keys.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&pointDisplayKeysPreviewCap, &pointDisplayKeysApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("canonical_none_or_keyboard_key_name"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const QJsonObject customNotificationSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("enabled"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("position"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("minimum"), CustomNotificationPositionMin},
                {QStringLiteral("maximum"), CustomNotificationPositionMax}}}}},
        {QStringLiteral("if"), QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("enabled"), QStringLiteral("position")}}}},
        {QStringLiteral("then"), QJsonObject{{QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("enabled"), QJsonObject{{QStringLiteral("const"), true}}}}}}}};
    auto customNotificationPreviewCap = CapabilitySchemaContext::capability("configuration.set_custom_notification.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_custom_notification")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("custom_notification"), customNotificationSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("custom_notification")}));
    auto customNotificationApply = CapabilitySchemaContext::capability("configuration.set_custom_notification.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&customNotificationPreviewCap, &customNotificationApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("position_requires_enabled_and_0_to_6"), QStringLiteral("first_enable_initializes_from_global_style"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const QJsonObject matchTextSchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("maxLength"), WindowMatchTextMaxLength},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]*$")}};
    const QJsonObject matchModeSchema{
        {QStringLiteral("type"), QStringLiteral("integer")},
        {QStringLiteral("minimum"), WindowMatchModeMin},
        {QStringLiteral("maximum"), WindowMatchModeMax}};
    const QJsonObject windowMatchCriteriaSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("process_name"), matchTextSchema},
            {QStringLiteral("process_match_mode"), matchModeSchema},
            {QStringLiteral("window_title"), matchTextSchema},
            {QStringLiteral("window_title_match_mode"), matchModeSchema},
            {QStringLiteral("class_name"), matchTextSchema},
            {QStringLiteral("class_name_match_mode"), matchModeSchema}}}};
    auto windowMatchCriteriaPreviewCap = CapabilitySchemaContext::capability("configuration.set_window_match_criteria.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_window_match_criteria")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("window_match_criteria"), windowMatchCriteriaSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("window_match_criteria")}));
    auto windowMatchCriteriaApply = CapabilitySchemaContext::capability("configuration.set_window_match_criteria.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&windowMatchCriteriaPreviewCap, &windowMatchCriteriaApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("ordinary_or_blank_profile_only"), QStringLiteral("case_sensitive_and_regex_validated"),
            QStringLiteral("cache_updates_on_save_or_load"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    auto sendToSameWindowsPreviewCap = CapabilitySchemaContext::capability("configuration.set_send_to_same_windows.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_send_to_same_windows")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("send_to_same_windows"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("send_to_same_windows")}));
    auto sendToSameWindowsApply = CapabilitySchemaContext::capability("configuration.set_send_to_same_windows.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&sendToSameWindowsPreviewCap, &sendToSameWindowsApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("requires_auto_match_disabled_and_non_global_profile"), QStringLiteral("preserves_checked_value_when_auto_match_enabled"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const QJsonObject ignoreRuleNameSchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("minLength"), 1},
        {QStringLiteral("maxLength"), WindowMatchTextMaxLength},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]*[^\\u0000\\r\\n\\s][^\\u0000\\r\\n]*$")}};
    const QJsonObject ignoreRuleFieldsSchema = CapabilitySchemaContext::schema({
        {QStringLiteral("catalog_revision"), ctx.revision},
        {QStringLiteral("rule_name"), ignoreRuleNameSchema},
        {QStringLiteral("process_name"), matchTextSchema},
        {QStringLiteral("process_match_mode"), matchModeSchema},
        {QStringLiteral("window_title"), matchTextSchema},
        {QStringLiteral("window_title_match_mode"), matchModeSchema},
        {QStringLiteral("class_name"), matchTextSchema},
        {QStringLiteral("class_name_match_mode"), matchModeSchema},
        {QStringLiteral("description"), matchTextSchema},
        {QStringLiteral("disabled"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
        {QStringLiteral("catalog_revision"), QStringLiteral("rule_name")});
    auto ignoreRuleUpsertPreview = CapabilitySchemaContext::capability("ignore_rules.upsert.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("ignore_rules.upsert")}}},
            {QStringLiteral("ignore_rule"), ignoreRuleFieldsSchema}},
            {QStringLiteral("action"), QStringLiteral("ignore_rule")}));
    auto ignoreRuleUpsertApply = CapabilitySchemaContext::capability("ignore_rules.upsert.apply", "qkm_apply_changes", Read | Configure, false, ctx.macroApplySchema);
    for (auto *item : {&ignoreRuleUpsertPreview, &ignoreRuleUpsertApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_ignore_rules_catalog"),
            QStringLiteral("overwrite_in_place_or_append"), QStringLiteral("confirm_overwrite_for_existing_name"),
            QStringLiteral("case_sensitive_and_gui_diagnostic_parity"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const auto ignoreDeleteFieldsSchema = CapabilitySchemaContext::schema({
        {QStringLiteral("catalog_revision"), ctx.revision},
        {QStringLiteral("rule_names"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
            {QStringLiteral("minItems"), 1}, {QStringLiteral("maxItems"), 100}, {QStringLiteral("uniqueItems"), true},
            {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("minLength"), 1}, {QStringLiteral("maxLength"), WindowMatchTextMaxLength},
                {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]+$")}}}}}},
        {QStringLiteral("catalog_revision"), QStringLiteral("rule_names")});
    auto ignoreRuleDeletePreview = CapabilitySchemaContext::capability("ignore_rules.delete.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("ignore_rules.delete")}}},
            {QStringLiteral("ignore_rule"), ignoreDeleteFieldsSchema}},
            {QStringLiteral("action"), QStringLiteral("ignore_rule")}));
    auto ignoreRuleDeleteApply = CapabilitySchemaContext::capability("ignore_rules.delete.apply", "qkm_apply_changes", Read | Configure, false, ctx.deleteApplySchema);
    for (auto *item : {&ignoreRuleDeletePreview, &ignoreRuleDeleteApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_ignore_rules_catalog"),
            QStringLiteral("exact_distinct_rule_names"), QStringLiteral("explicit_delete_confirmation"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const auto ignoreRestoreDefaultsSchema = CapabilitySchemaContext::schema({
        {QStringLiteral("catalog_revision"), ctx.revision}},
        {QStringLiteral("catalog_revision")});
    auto ignoreRuleRestorePreview = CapabilitySchemaContext::capability("ignore_rules.restore_defaults.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("ignore_rules.restore_defaults")}}},
            {QStringLiteral("ignore_rule"), ignoreRestoreDefaultsSchema}},
            {QStringLiteral("action"), QStringLiteral("ignore_rule")}));
    auto ignoreRuleRestoreApply = CapabilitySchemaContext::capability("ignore_rules.restore_defaults.apply", "qkm_apply_changes", Read | Configure, false, ctx.saveImportSchema);
    for (auto *item : {&ignoreRuleRestorePreview, &ignoreRuleRestoreApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_ignore_rules_catalog"),
            QStringLiteral("replaces_all_ignore_rules_with_builtin_defaults"), QStringLiteral("explicit_scope_confirmation"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendVButtonPanelCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject vbuttonPanelSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("columns"), CapabilitySchemaContext::boundedInteger(1, 20)},
            {QStringLiteral("max_rows"), CapabilitySchemaContext::boundedInteger(2, 999)},
            {QStringLiteral("button_width"), CapabilitySchemaContext::boundedInteger(4, 640)},
            {QStringLiteral("button_height"), CapabilitySchemaContext::boundedInteger(4, 640)},
            {QStringLiteral("opacity"), QJsonObject{{QStringLiteral("type"), QStringLiteral("number")},
                {QStringLiteral("minimum"), 0.10}, {QStringLiteral("maximum"), 1.00}}},
            {QStringLiteral("always_on_top"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("default_show"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("margin"), CapabilitySchemaContext::boundedInteger(0, 50)},
            {QStringLiteral("radius"), CapabilitySchemaContext::boundedInteger(0, 100)},
            {QStringLiteral("drag_enabled"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("reference_point"), CapabilitySchemaContext::boundedInteger(FLOATINGWINDOW_REFERENCEPOINT_MIN, FLOATINGWINDOW_REFERENCEPOINT_MAX)},
            {QStringLiteral("offset_x"), CapabilitySchemaContext::boundedInteger(-50000, 50000)},
            {QStringLiteral("offset_y"), CapabilitySchemaContext::boundedInteger(-50000, 50000)},
            {QStringLiteral("font_size"), CapabilitySchemaContext::boundedInteger(VBTNPANEL_BTNFONTSIZE_MIN, VBTNPANEL_BTNFONTSIZE_MAX)},
            {QStringLiteral("font_weight"), CapabilitySchemaContext::boundedInteger(VBTNPANEL_FONT_WEIGHT_MIN, VBTNPANEL_FONT_WEIGHT_MAX)},
            {QStringLiteral("font_family"), CapabilitySchemaContext::string(QStringLiteral("^[^\\u0000\\r\\n]*$"), 255)},
            {QStringLiteral("bg_color"), CapabilitySchemaContext::string(QStringLiteral("^#[0-9A-Fa-f]{8}$"), 9)},
            {QStringLiteral("button_color"), CapabilitySchemaContext::string(QStringLiteral("^#[0-9A-Fa-f]{6}$"), 7)},
            {QStringLiteral("pressed_color"), CapabilitySchemaContext::string(QStringLiteral("^#[0-9A-Fa-f]{6}$"), 7)},
            {QStringLiteral("locked_color"), CapabilitySchemaContext::string(QStringLiteral("^#[0-9A-Fa-f]{6}$"), 7)},
            {QStringLiteral("text_color"), CapabilitySchemaContext::string(QStringLiteral("^#[0-9A-Fa-f]{6}$"), 7)}}}};
    auto previewCap = CapabilitySchemaContext::capability("configuration.set_vbutton_panel_settings.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_vbutton_panel_settings")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("vbutton_panel"), vbuttonPanelSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("vbutton_panel")}));
    auto applyCap = CapabilitySchemaContext::capability("configuration.set_vbutton_panel_settings.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("applies_panel_worker_and_syncs_setup_dialog"), QStringLiteral("preserves_current_panel_visibility"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendNotificationStyleCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject notificationStyleSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("font_color"), CapabilitySchemaContext::string(QStringLiteral("^#[0-9A-Fa-f]{6}$"), 7)},
            {QStringLiteral("background_color"), CapabilitySchemaContext::string(QStringLiteral("^#[0-9A-Fa-f]{8}$"), 9)},
            {QStringLiteral("font_family"), CapabilitySchemaContext::string(QStringLiteral("^[^\\u0000\\r\\n]*$"), 255)},
            {QStringLiteral("font_size"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_FONT_SIZE_MIN, NOTIFICATION_FONT_SIZE_MAX)},
            {QStringLiteral("font_weight"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_FONT_WEIGHT_MIN, NOTIFICATION_FONT_WEIGHT_MAX)},
            {QStringLiteral("font_italic"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("display_duration"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_DURATION_MIN, NOTIFICATION_DURATION_MAX)},
            {QStringLiteral("fade_in_duration"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_DURATION_MIN, NOTIFICATION_DURATION_MAX)},
            {QStringLiteral("fade_out_duration"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_DURATION_MIN, NOTIFICATION_DURATION_MAX)},
            {QStringLiteral("border_radius"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_BORDER_RADIUS_MIN, NOTIFICATION_BORDER_RADIUS_MAX)},
            {QStringLiteral("padding"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_PADDING_MIN, NOTIFICATION_PADDING_MAX)},
            {QStringLiteral("opacity"), QJsonObject{{QStringLiteral("type"), QStringLiteral("number")},
                {QStringLiteral("minimum"), NOTIFICATION_OPACITY_MIN}, {QStringLiteral("maximum"), NOTIFICATION_OPACITY_MAX}}},
            {QStringLiteral("x_offset"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_OFFSET_MIN, NOTIFICATION_OFFSET_MAX)},
            {QStringLiteral("y_offset"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_OFFSET_MIN, NOTIFICATION_OFFSET_MAX)}}}};
    auto generalPreview = CapabilitySchemaContext::capability("general.set_notification_style.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_notification_style")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("notification_style"), notificationStyleSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("notification_style")}));
    auto generalApply = CapabilitySchemaContext::capability("general.set_notification_style.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&generalPreview, &generalApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("general_settings_scope"),
            QStringLiteral("isolated_from_custom_notification_style"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    auto customPreview = CapabilitySchemaContext::capability("configuration.set_custom_notification_style.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_custom_notification_style")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("notification_style"), notificationStyleSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("notification_style")}));
    auto customApply = CapabilitySchemaContext::capability("configuration.set_custom_notification_style.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&customPreview, &customApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("requires_custom_notification_enabled"), QStringLiteral("initializes_from_general_style_if_uninitialized"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendTrayIconCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    const QJsonObject iconEntrySchema = CapabilitySchemaContext::string(QStringLiteral("^[^\\u0000\\r\\n]+$"), 255);
    const QJsonObject trayIconsSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("idle"), iconEntrySchema},
            {QStringLiteral("monitoring"), iconEntrySchema},
            {QStringLiteral("global"), iconEntrySchema},
            {QStringLiteral("matched"), iconEntrySchema}}}};
    auto trayPreview = CapabilitySchemaContext::capability("general.set_tray_icons.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_tray_icons")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("tray_icons"), trayIconsSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("tray_icons")}));
    auto trayApply = CapabilitySchemaContext::capability("general.set_tray_icons.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&trayPreview, &trayApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("general_settings_scope"),
            QStringLiteral("builtin_or_existing_custom_trayicons_only"), QStringLiteral("no_external_file_import"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendTabFloatingWindowCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    const QJsonObject fwinSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("background_color"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("pattern"), QStringLiteral("^(default|#[0-9A-Fa-f]{8})$")}}},
            {QStringLiteral("size"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("minimum"), QKeyMapperConstants::FLOATINGWINDOW_SIZE_MIN},
                {QStringLiteral("maximum"), QKeyMapperConstants::FLOATINGWINDOW_SIZE_MAX}}},
            {QStringLiteral("radius"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("minimum"), QKeyMapperConstants::FLOATINGWINDOW_RADIUS_MIN},
                {QStringLiteral("maximum"), QKeyMapperConstants::FLOATINGWINDOW_RADIUS_MAX}}},
            {QStringLiteral("opacity"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("number")},
                {QStringLiteral("minimum"), QKeyMapperConstants::FLOATINGWINDOW_OPACITY_MIN},
                {QStringLiteral("maximum"), QKeyMapperConstants::FLOATINGWINDOW_OPACITY_MAX}}},
            {QStringLiteral("reference_point"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("minimum"), QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_MIN},
                {QStringLiteral("maximum"), QKeyMapperConstants::FLOATINGWINDOW_REFERENCEPOINT_MAX}}},
            {QStringLiteral("position_x"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("minimum"), QKeyMapperConstants::FLOATINGWINDOW_POSITION_MIN_X},
                {QStringLiteral("maximum"), QKeyMapperConstants::FLOATINGWINDOW_POSITION_MAX_X}}},
            {QStringLiteral("position_y"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("minimum"), QKeyMapperConstants::FLOATINGWINDOW_POSITION_MIN_Y},
                {QStringLiteral("maximum"), QKeyMapperConstants::FLOATINGWINDOW_POSITION_MAX_Y}}},
            {QStringLiteral("mouse_pass_through"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("mouse_pass_through_switch_key"), CapabilitySchemaContext::string(QStringLiteral("^[^\\u0000\\r\\n]+$"), 64)}}}};
    auto fwinPreview = CapabilitySchemaContext::capability("tab.set_floating_window.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("tab.set_floating_window")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("floating_window"), fwinSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("floating_window")}));
    auto fwinApply = CapabilitySchemaContext::capability("tab.set_floating_window.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&fwinPreview, &fwinApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_attached_normal_source_only"),
            QStringLiteral("two_decimal_opacity_precision"), QStringLiteral("switch_key_none_or_supported_keyboard_key"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendTabCustomImageCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject customImageSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("image_path"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("maxLength"), 260}}},
            {QStringLiteral("show_position"), CapabilitySchemaContext::boundedInteger(TAB_CUSTOMIMAGE_POSITION_MIN, TAB_CUSTOMIMAGE_POSITION_MAX)},
            {QStringLiteral("padding"), CapabilitySchemaContext::boundedInteger(TAB_CUSTOMIMAGE_PADDING_MIN, TAB_CUSTOMIMAGE_PADDING_MAX)},
            {QStringLiteral("show_as_tray_icon"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("show_as_floating_window"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("tray_icon_pixel"), CapabilitySchemaContext::string(
                QStringLiteral("^(default|[1-9][0-9]{0,3}x[1-9][0-9]{0,3})$"), 16)}}}};
    auto imagePreview = CapabilitySchemaContext::capability("tab.set_custom_image.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("tab.set_custom_image")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("custom_image"), customImageSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("custom_image")}));
    auto imageApply = CapabilitySchemaContext::capability("tab.set_custom_image.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&imagePreview, &imageApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_attached_source_only"),
            QStringLiteral("in_app_dir_image_or_clear_only"), QStringLiteral("common_tab_allows_image_path_only"),
            QStringLiteral("tray_icon_pixel_must_match_available_sizes_or_default"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendMappingCrosshairCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject rowRefSchema = CapabilitySchemaContext::string(
        QStringLiteral("^[0-9a-f]{64}:row:(0|[1-9][0-9]{0,9}):(0|[1-9][0-9]{0,9})$"), 128);
    const QJsonObject colorSchema = CapabilitySchemaContext::string(QStringLiteral("^(default|#[0-9A-Fa-f]{6})$"), 7);
    const QJsonObject boolSchema{{QStringLiteral("type"), QStringLiteral("boolean")}};
    const QJsonObject crosshairSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("center_color"), colorSchema},
            {QStringLiteral("center_size"), CapabilitySchemaContext::boundedInteger(CROSSHAIR_CENTERSIZE_MIN, CROSSHAIR_CENTERSIZE_MAX)},
            {QStringLiteral("center_opacity"), CapabilitySchemaContext::boundedInteger(CROSSHAIR_OPACITY_MIN, CROSSHAIR_OPACITY_MAX)},
            {QStringLiteral("crosshair_color"), colorSchema},
            {QStringLiteral("crosshair_width"), CapabilitySchemaContext::boundedInteger(CROSSHAIR_CROSSHAIRWIDTH_MIN, CROSSHAIR_CROSSHAIRWIDTH_MAX)},
            {QStringLiteral("crosshair_length"), CapabilitySchemaContext::boundedInteger(CROSSHAIR_CROSSHAIRLENGTH_MIN, CROSSHAIR_CROSSHAIRLENGTH_MAX)},
            {QStringLiteral("crosshair_opacity"), CapabilitySchemaContext::boundedInteger(CROSSHAIR_OPACITY_MIN, CROSSHAIR_OPACITY_MAX)},
            {QStringLiteral("show_center"), boolSchema},
            {QStringLiteral("show_top"), boolSchema},
            {QStringLiteral("show_bottom"), boolSchema},
            {QStringLiteral("show_left"), boolSchema},
            {QStringLiteral("show_right"), boolSchema},
            {QStringLiteral("x_offset"), CapabilitySchemaContext::boundedInteger(CROSSHAIR_X_OFFSET_MIN, CROSSHAIR_X_OFFSET_MAX)},
            {QStringLiteral("y_offset"), CapabilitySchemaContext::boundedInteger(CROSSHAIR_Y_OFFSET_MIN, CROSSHAIR_Y_OFFSET_MAX)}}}};
    auto crosshairPreviewCap = CapabilitySchemaContext::capability("mapping.set_crosshair.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.set_crosshair")}}},
            {QStringLiteral("source_ref"), rowRefSchema},
            {QStringLiteral("crosshair"), crosshairSchema}},
            {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("crosshair")}));
    auto crosshairApplyCap = CapabilitySchemaContext::capability("mapping.set_crosshair.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&crosshairPreviewCap, &crosshairApplyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_visible_attached_row_only"),
            QStringLiteral("rgb_hex_or_default_colors"), QStringLiteral("supports_normal_and_common_tabs"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendMappingFloatingButtonCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject rowRefSchema = CapabilitySchemaContext::string(
        QStringLiteral("^[0-9a-f]{64}:row:(0|[1-9][0-9]{0,9}):(0|[1-9][0-9]{0,9})$"), 128);
    const QJsonObject colorSchema = CapabilitySchemaContext::string(
        QStringLiteral("^(default|#[0-9A-Fa-f]{6}|#[0-9A-Fa-f]{8})$"), 9);
    const QJsonObject boolSchema{{QStringLiteral("type"), QStringLiteral("boolean")}};
    const QJsonObject opacitySchema{{QStringLiteral("type"), QStringLiteral("number")},
        {QStringLiteral("minimum"), FLOATINGBUTTON_OPACITY_MIN}, {QStringLiteral("maximum"), FLOATINGBUTTON_OPACITY_MAX}};
    const QJsonObject floatingButtonSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("style_code"), CapabilitySchemaContext::string(QStringLiteral("^[^\\u0000\\r\\n]*\\S[^\\u0000\\r\\n]*$"), 4096)},
            {QStringLiteral("enable"), boolSchema},
            {QStringLiteral("label"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 255},
                {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n#|]*$")}}},
            {QStringLiteral("show_on_mapping_start"), boolSchema},
            {QStringLiteral("show_tool_tip"), boolSchema},
            {QStringLiteral("sync_pressed_locked_state"), boolSchema},
            {QStringLiteral("always_on_top"), boolSchema},
            {QStringLiteral("mouse_pass_through"), boolSchema},
            {QStringLiteral("drag_to_move"), boolSchema},
            {QStringLiteral("sync_group_id"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_SYNCGROUPID_MIN, FLOATINGBUTTON_SYNCGROUPID_MAX)},
            {QStringLiteral("button_color"), colorSchema},
            {QStringLiteral("pressed_color"), colorSchema},
            {QStringLiteral("locked_color"), colorSchema},
            {QStringLiteral("text_color"), colorSchema},
            {QStringLiteral("border_color"), colorSchema},
            {QStringLiteral("border_width"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_BORDER_WIDTH_MIN, FLOATINGBUTTON_BORDER_WIDTH_MAX)},
            {QStringLiteral("width"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_WIDTH_MIN, FLOATINGBUTTON_WIDTH_MAX)},
            {QStringLiteral("height"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_HEIGHT_MIN, FLOATINGBUTTON_HEIGHT_MAX)},
            {QStringLiteral("font_size"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_FONT_SIZE_MIN, FLOATINGBUTTON_FONT_SIZE_MAX)},
            {QStringLiteral("font_weight"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_FONT_WEIGHT_MIN, FLOATINGBUTTON_FONT_WEIGHT_MAX)},
            {QStringLiteral("font_family"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 255},
                {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]*$")}}},
            {QStringLiteral("radius"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_RADIUS_MIN, FLOATINGBUTTON_RADIUS_MAX)},
            {QStringLiteral("normal_opacity"), opacitySchema},
            {QStringLiteral("pressed_opacity"), opacitySchema},
            {QStringLiteral("locked_opacity"), opacitySchema},
            {QStringLiteral("enable_gradient_fill"), boolSchema},
            {QStringLiteral("enable_hover_animation"), boolSchema},
            {QStringLiteral("hover_effect_strength"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_MIN, FLOATINGBUTTON_HOVER_EFFECT_STRENGTH_MAX)},
            {QStringLiteral("hover_glow_strength"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_HOVER_GLOW_STRENGTH_MIN, FLOATINGBUTTON_HOVER_GLOW_STRENGTH_MAX)},
            {QStringLiteral("hover_contrast_mode"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_HOVER_CONTRASTMODE_MIN, FLOATINGBUTTON_HOVER_CONTRASTMODE_MAX)},
            {QStringLiteral("hover_custom_color"), colorSchema},
            {QStringLiteral("hover_animation_duration"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_HOVER_ANIMATION_DURATION_MIN, FLOATINGBUTTON_HOVER_ANIMATION_DURATION_MAX)},
            {QStringLiteral("reference_point"), CapabilitySchemaContext::boundedInteger(FLOATINGWINDOW_REFERENCEPOINT_MIN, FLOATINGWINDOW_REFERENCEPOINT_MAX)},
            {QStringLiteral("x_offset"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_OFFSET_MIN, FLOATINGBUTTON_OFFSET_MAX)},
            {QStringLiteral("y_offset"), CapabilitySchemaContext::boundedInteger(FLOATINGBUTTON_OFFSET_MIN, FLOATINGBUTTON_OFFSET_MAX)}}}};
    auto fbPreviewCap = CapabilitySchemaContext::capability("mapping.set_floating_button.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.set_floating_button")}}},
            {QStringLiteral("source_ref"), rowRefSchema},
            {QStringLiteral("floating_button"), floatingButtonSchema}},
            {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("floating_button")}));
    auto fbApplyCap = CapabilitySchemaContext::capability("mapping.set_floating_button.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&fbPreviewCap, &fbApplyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_visible_attached_row_only"),
            QStringLiteral("argb_rgb_hex_or_default_colors"), QStringLiteral("two_decimal_opacity_precision"),
            QStringLiteral("label_excludes_ini_separators_hash_pipe"),
            QStringLiteral("hover_custom_color_requires_custom_mode_unless_style_code"),
            QStringLiteral("supports_normal_and_common_tabs"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendMappingFloatingButtonSyncCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const auto dragCoordSchema = CapabilitySchemaContext::schema({
        {QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_floating_button_drag_coordinate")}}},
        {QStringLiteral("source_tab_ref"), ctx.reference},
        {QStringLiteral("show_drag_coordinate"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
    }, {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("show_drag_coordinate")});
    auto dragPreviewCap = CapabilitySchemaContext::capability("general.set_floating_button_drag_coordinate.preview", "qkm_preview_changes", Read | Configure, true, dragCoordSchema);
    auto dragApplyCap = CapabilitySchemaContext::capability("general.set_floating_button_drag_coordinate.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&dragPreviewCap, &dragApplyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("general_global_preference"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }

    const QJsonObject noteObjSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("required"), QJsonArray{QStringLiteral("group_id"), QStringLiteral("note")}},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("group_id"), CapabilitySchemaContext::boundedInteger(1, FLOATINGBUTTON_SYNCGROUPID_MAX)},
            {QStringLiteral("note"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("maxLength"), WindowMatchTextMaxLength},
                {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]*$")}}},
        }},
    };
    auto notePreviewCap = CapabilitySchemaContext::capability("configuration.set_floating_button_sync_group_note.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_floating_button_sync_group_note")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("sync_group_note"), noteObjSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("sync_group_note")}));
    auto noteApplyCap = CapabilitySchemaContext::capability("configuration.set_floating_button_sync_group_note.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&notePreviewCap, &noteApplyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("empty_note_removes_entry"), QStringLiteral("single_line_max_1024_utf16"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }

    const QJsonObject deltaSchema = CapabilitySchemaContext::boundedInteger(-100000, 100000);
    const QJsonObject moveObjSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("required"), QJsonArray{QStringLiteral("group_id")}},
        {QStringLiteral("anyOf"), QJsonArray{
            QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("delta_x")}}},
            QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("delta_y")}}},
        }},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("group_id"), CapabilitySchemaContext::boundedInteger(1, FLOATINGBUTTON_SYNCGROUPID_MAX)},
            {QStringLiteral("delta_x"), deltaSchema},
            {QStringLiteral("delta_y"), deltaSchema},
        }},
    };
    auto movePreviewCap = CapabilitySchemaContext::capability("mapping.move_floating_button_sync_group.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.move_floating_button_sync_group")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("sync_group_move"), moveObjSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("sync_group_move")}));
    auto moveApplyCap = CapabilitySchemaContext::capability("mapping.move_floating_button_sync_group.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&movePreviewCap, &moveApplyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_attached_source_and_inherited_common_only"),
            QStringLiteral("clamps_offsets_to_minus50000_plus50000"), QStringLiteral("requires_non_zero_delta_and_member"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendGeneralUiPreferencesCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject prefsSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("language"), CapabilitySchemaContext::boundedInteger(LANGUAGE_CHINESE, LANGUAGE_JAPANESE)},
            {QStringLiteral("theme"), CapabilitySchemaContext::boundedInteger(UI_PALETTE_SYSTEMDEFAULT, UI_PALETTE_CUSTOMDARK)},
            {QStringLiteral("notification_position"), CapabilitySchemaContext::boundedInteger(NOTIFICATION_POSITION_NONE, NOTIFICATION_POSITION_BOTTOM_RIGHT)},
            {QStringLiteral("show_process_list"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("update_site"), CapabilitySchemaContext::boundedInteger(UPDATE_SITE_GITHUB, UPDATE_SITE_GITEE)},
            {QStringLiteral("startup_minimized"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("window_switch_key"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("minLength"), 1}, {QStringLiteral("maxLength"), 256},
                {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]+$")}}},
        }},
    };
    auto previewCap = CapabilitySchemaContext::capability("general.set_ui_preferences.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_ui_preferences")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("general_ui_preferences"), prefsSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("general_ui_preferences")}));
    auto applyCap = CapabilitySchemaContext::capability("general.set_ui_preferences.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("general_global_preference"),
            QStringLiteral("window_switch_key_validated_without_direct_hotkey_rebind"),
            QStringLiteral("startup_minimized_takes_effect_on_next_launch"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendGeneralBehaviorCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject behaviorSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("startup_auto_monitoring"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("close_to_system_tray"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("mapping_start_action_mode"), CapabilitySchemaContext::boundedInteger(0, 1)},
        }},
    };
    auto previewCap = CapabilitySchemaContext::capability("general.set_behavior.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_behavior")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("general_behavior"), behaviorSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("general_behavior")}));
    auto applyCap = CapabilitySchemaContext::capability("general.set_behavior.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("general_global_preference"),
            QStringLiteral("startup_auto_monitoring_takes_effect_on_next_launch"),
            QStringLiteral("setting_close_to_system_tray_marks_prompt_decided"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendProfileHotkeysAndDescriptionCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    const QJsonObject hotkeyStrSchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("minLength"), 1},
        {QStringLiteral("maxLength"), 256},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]*\\S[^\\u0000\\r\\n]*$")},
    };
    const QJsonObject hotkeysSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("mapping_start_key"), hotkeyStrSchema},
            {QStringLiteral("mapping_stop_key"), hotkeyStrSchema},
        }},
    };
    auto hotkeysPreviewCap = CapabilitySchemaContext::capability("configuration.set_mapping_hotkeys.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_mapping_hotkeys")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("mapping_hotkeys"), hotkeysSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("mapping_hotkeys")}));
    auto hotkeysApplyCap = CapabilitySchemaContext::capability("configuration.set_mapping_hotkeys.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&hotkeysPreviewCap, &hotkeysApplyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("canonicalizes_combination_hotkey"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }

    const QJsonObject descSchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("maxLength"), WindowMatchTextMaxLength},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n]*$")},
    };
    auto descPreviewCap = CapabilitySchemaContext::capability("configuration.set_description.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_description")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("description"), descSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("description")}));
    auto descApplyCap = CapabilitySchemaContext::capability("configuration.set_description.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&descPreviewCap, &descApplyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("disabled_for_global_configuration"), QStringLiteral("single_line_max_1024_utf16"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendGyro2MouseParamsCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const auto decimalSchema = [](double minVal, double maxVal) {
        return QJsonObject{
            {QStringLiteral("type"), QStringLiteral("number")},
            {QStringLiteral("minimum"), minVal},
            {QStringLiteral("maximum"), maxVal},
        };
    };
    const QJsonObject speedSchema = decimalSchema(GYRO2MOUSE_SPEED_MIN, GYRO2MOUSE_SPEED_MAX);
    const QJsonObject sensSchema = decimalSchema(GYRO2MOUSE_GYRO_SENS_MIN, GYRO2MOUSE_GYRO_SENS_MAX);
    const QJsonObject thresholdSchema = decimalSchema(GYRO2MOUSE_GYRO_THRESHOLD_MIN, GYRO2MOUSE_GYRO_THRESHOLD_MAX);
    const QJsonObject gyroParamsSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("x_speed"), speedSchema},
            {QStringLiteral("y_speed"), speedSchema},
            {QStringLiteral("min_x_sensitivity"), sensSchema},
            {QStringLiteral("max_x_sensitivity"), sensSchema},
            {QStringLiteral("min_y_sensitivity"), sensSchema},
            {QStringLiteral("max_y_sensitivity"), sensSchema},
            {QStringLiteral("min_threshold"), thresholdSchema},
            {QStringLiteral("max_threshold"), thresholdSchema},
        }},
    };
    auto previewCap = CapabilitySchemaContext::capability("configuration.set_gyro2mouse_params.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_gyro2mouse_params")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("gyro2mouse_params"), gyroParamsSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("gyro2mouse_params")}));
    auto applyCap = CapabilitySchemaContext::capability("configuration.set_gyro2mouse_params.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("speed_2_decimals_sens_and_threshold_1_decimal"), QStringLiteral("min_le_max_after_merge"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendVJoyMouseSettingsCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const auto intRangeSchema = [](int minVal, int maxVal) {
        return QJsonObject{
            {QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), minVal},
            {QStringLiteral("maximum"), maxVal},
        };
    };
    const QJsonObject boolSchema{{QStringLiteral("type"), QStringLiteral("boolean")}};
    const QJsonObject sensSchema = intRangeSchema(VIRTUAL_JOYSTICK_SENSITIVITY_MIN, VIRTUAL_JOYSTICK_SENSITIVITY_MAX);
    const QJsonObject recenterSchema = intRangeSchema(MOUSE2VJOY_RECENTER_TIMEOUT_MIN, MOUSE2VJOY_RECENTER_TIMEOUT_MAX);
    const QJsonObject vjoyMouseSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("x_sensitivity"), sensSchema},
            {QStringLiteral("y_sensitivity"), sensSchema},
            {QStringLiteral("invert_x"), boolSchema},
            {QStringLiteral("invert_y"), boolSchema},
            {QStringLiteral("recenter_timeout_ms"), recenterSchema},
            {QStringLiteral("lock_cursor"), boolSchema},
            {QStringLiteral("direct_mode"), boolSchema},
        }},
    };
    auto previewCap = CapabilitySchemaContext::capability("configuration.set_vjoy_mouse_settings.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_vjoy_mouse_settings")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("vjoy_mouse_settings"), vjoyMouseSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("vjoy_mouse_settings")}));
    auto applyCap = CapabilitySchemaContext::capability("configuration.set_vjoy_mouse_settings.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("requires_virtual_gamepad_enabled"), QStringLiteral("no_driver_install_or_target_allocation"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendForzaSettingsCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const auto thresholdSchema = [](double minVal, double maxVal) {
        return QJsonObject{
            {QStringLiteral("type"), QStringLiteral("number")},
            {QStringLiteral("minimum"), minVal},
            {QStringLiteral("maximum"), maxVal},
        };
    };
    const QJsonObject portSchema{
        {QStringLiteral("type"), QStringLiteral("integer")},
        {QStringLiteral("minimum"), DATA_PORT_MIN},
        {QStringLiteral("maximum"), DATA_PORT_MAX},
    };
    const QJsonObject forzaSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("brake_threshold"), thresholdSchema(GRIP_THRESHOLD_BRAKE_MIN, GRIP_THRESHOLD_BRAKE_MAX)},
            {QStringLiteral("accel_threshold"), thresholdSchema(GRIP_THRESHOLD_ACCEL_MIN, GRIP_THRESHOLD_ACCEL_MAX)},
            {QStringLiteral("data_port"), portSchema},
        }},
    };
    auto previewCap = CapabilitySchemaContext::capability("configuration.set_forza_settings.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_forza_settings")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("forza_settings"), forzaSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("forza_settings")}));
    auto applyCap = CapabilitySchemaContext::capability("configuration.set_forza_settings.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("thresholds_max_5_decimals"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendSystemFilterKeySettingsCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    const QJsonObject boolSchema{{QStringLiteral("type"), QStringLiteral("boolean")}};
    const QJsonObject filterKeySchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("enable_system_filter_key"), boolSchema},
            {QStringLiteral("disable_click_sound_on_enable"), boolSchema},
        }},
    };
    auto previewCap = CapabilitySchemaContext::capability("configuration.set_system_filter_key_settings.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_system_filter_key_settings")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("system_filter_key_settings"), filterKeySchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("system_filter_key_settings")}));
    auto applyCap = CapabilitySchemaContext::capability("configuration.set_system_filter_key_settings.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("no_immediate_system_filterkeys_mutation"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendMultiInputFilterKeysCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    auto previewCap = CapabilitySchemaContext::capability("configuration.set_multi_input_filter_keys.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_multi_input_filter_keys")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("multi_input_filter_keys"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("multi_input_filter_keys")}));
    auto applyCap = CapabilitySchemaContext::capability("configuration.set_multi_input_filter_keys.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("requires_enabled_multi_input_filter_keys_control"),
            QStringLiteral("no_driver_install_or_start_stop"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendProfileCustomIconCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    auto previewCap = CapabilitySchemaContext::capability("configuration.set_custom_icon.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_custom_icon")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("custom_icon_path"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 260}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("custom_icon_path")}));
    auto applyCap = CapabilitySchemaContext::capability("configuration.set_custom_icon.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("disabled_for_global_configuration"),
            QStringLiteral("in_app_relative_image_path_or_empty"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendMappingKeyCommentsCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    const QJsonObject commentListSchema{
        {QStringLiteral("type"), QStringLiteral("array")},
        {QStringLiteral("maxItems"), 512},
        {QStringLiteral("items"), QJsonObject{
            {QStringLiteral("type"), QStringLiteral("string")},
            {QStringLiteral("maxLength"), 1024},
            {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000]*$")},
        }},
    };
    const QJsonObject keyCommentsSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("mapping_key_comments"), commentListSchema},
            {QStringLiteral("key_up_mapping_key_comments"), commentListSchema},
        }},
    };
    auto previewCap = CapabilitySchemaContext::capability("mapping.set_key_comments.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.set_key_comments")}}},
            {QStringLiteral("source_ref"), ctx.reference},
            {QStringLiteral("key_comments"), keyCommentsSchema}},
            {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("key_comments")}));
    auto applyCap = CapabilitySchemaContext::capability("mapping.set_key_comments.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_visible_attached_row"),
            QStringLiteral("empty_to_clear_or_match_segment_count"),
            QStringLiteral("key_up_comments_require_send_timing_2_3_or_4"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendMacroOpsCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    const QJsonObject scopeSchema{{QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("enum"), QJsonArray{QStringLiteral("configuration"), QStringLiteral("universal")}}};
    const QJsonObject nameSchema{{QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("minLength"), 1}, {QStringLiteral("maxLength"), 32767}};
    const QJsonObject namesSchema{{QStringLiteral("type"), QStringLiteral("array")},
        {QStringLiteral("minItems"), 1}, {QStringLiteral("maxItems"), 100},
        {QStringLiteral("uniqueItems"), true}, {QStringLiteral("items"), nameSchema}};
    const QJsonObject moveFields = CapabilitySchemaContext::schema({
        {QStringLiteral("catalog_revision"), ctx.revision},
        {QStringLiteral("scope"), scopeSchema},
        {QStringLiteral("names"), namesSchema},
        {QStringLiteral("position"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
            {QStringLiteral("enum"), QJsonArray{QStringLiteral("up"), QStringLiteral("down"),
                QStringLiteral("top"), QStringLiteral("bottom")}}}},
    }, {QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("names"), QStringLiteral("position")});
    auto movePreview = CapabilitySchemaContext::capability("macro.move.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("macro.move")}}},
            {QStringLiteral("macro"), moveFields}}, {QStringLiteral("action"), QStringLiteral("macro")}));
    auto moveApply = CapabilitySchemaContext::capability("macro.move.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&movePreview, &moveApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_macro_catalog"),
            QStringLiteral("one_contiguous_range_within_scope"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }

    const QJsonObject copyPosEnum{{QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("enum"), QJsonArray{QStringLiteral("top"), QStringLiteral("bottom"),
            QStringLiteral("above"), QStringLiteral("below")}}};
    QJsonObject copyToSchema = CapabilitySchemaContext::schema({
        {QStringLiteral("position"), copyPosEnum},
        {QStringLiteral("anchor_name"), nameSchema},
    }, {QStringLiteral("position")});
    copyToSchema.insert(QStringLiteral("if"), QJsonObject{{QStringLiteral("properties"),
        QJsonObject{{QStringLiteral("position"), QJsonObject{{QStringLiteral("enum"),
            QJsonArray{QStringLiteral("above"), QStringLiteral("below")}}}}}}});
    copyToSchema.insert(QStringLiteral("then"), QJsonObject{{QStringLiteral("required"),
        QJsonArray{QStringLiteral("anchor_name")}}});
    copyToSchema.insert(QStringLiteral("else"), QJsonObject{{QStringLiteral("not"),
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("anchor_name")}}}}});
    const QJsonObject duplicateFields = CapabilitySchemaContext::schema({
        {QStringLiteral("catalog_revision"), ctx.revision},
        {QStringLiteral("scope"), scopeSchema},
        {QStringLiteral("target_scope"), scopeSchema},
        {QStringLiteral("names"), namesSchema},
        {QStringLiteral("copy_to"), copyToSchema},
    }, {QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("names"), QStringLiteral("copy_to")});
    auto dupPreview = CapabilitySchemaContext::capability("macro.duplicate.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("macro.duplicate")}}},
            {QStringLiteral("macro"), duplicateFields}}, {QStringLiteral("action"), QStringLiteral("macro")}));
    auto dupApply = CapabilitySchemaContext::capability("macro.duplicate.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&dupPreview, &dupApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_macro_catalog"),
            QStringLiteral("extended_key_syntax_run_blocked"), QStringLiteral("auto_unique_copy_suffix_on_collision"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }

    const QJsonObject renameFields = CapabilitySchemaContext::schema({
        {QStringLiteral("catalog_revision"), ctx.revision},
        {QStringLiteral("scope"), scopeSchema},
        {QStringLiteral("old_name"), nameSchema},
        {QStringLiteral("new_name"), nameSchema},
    }, {QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("old_name"), QStringLiteral("new_name")});
    auto renamePreview = CapabilitySchemaContext::capability("macro.rename.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("macro.rename")}}},
            {QStringLiteral("macro"), renameFields}}, {QStringLiteral("action"), QStringLiteral("macro")}));
    auto renameApply = CapabilitySchemaContext::capability("macro.rename.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&renamePreview, &renameApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_macro_catalog"),
            QStringLiteral("extended_key_syntax_run_blocked"), QStringLiteral("existing_references_preserved"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendMappingCodeCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    const QJsonObject mappingCodeSchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("minLength"), 1},
        {QStringLiteral("maxLength"), 65536},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000]*[^\\u0000\\s][^\\u0000]*$")},
    };
    const QJsonObject rowRefSchema = CapabilitySchemaContext::string(
        QStringLiteral("^[0-9a-f]{64}:row:(0|[1-9][0-9]{0,9}):(0|[1-9][0-9]{0,9})$"), 128);
    auto previewCap = CapabilitySchemaContext::capability("mapping.apply_mapping_code.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.apply_mapping_code")}}},
            {QStringLiteral("source_ref"), rowRefSchema},
            {QStringLiteral("mapping_code"), mappingCodeSchema}},
            {QStringLiteral("action"), QStringLiteral("source_ref"), QStringLiteral("mapping_code")}));
    auto applySchema = ctx.settingsApplySchema;
    auto applyProperties = applySchema.value(QStringLiteral("properties")).toObject();
    applyProperties.insert(QStringLiteral("confirm_conflicts"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}});
    applySchema.insert(QStringLiteral("properties"), applyProperties);
    auto applyCap = CapabilitySchemaContext::capability("mapping.apply_mapping_code.apply", "qkm_apply_changes", Read | Configure, false, applySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_visible_attached_row"),
            QStringLiteral("strict_known_fields_only"),
            QStringLiteral("extended_key_syntax_run_and_sendon_blocked"),
            QStringLiteral("preserves_disabled_state_unless_conflict_auto_disables"),
            QStringLiteral("common_conflict_requires_confirm_conflicts"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendWindowGeometryCapabilities(QJsonArray &capabilities, const CapabilitySchemaContext &ctx)
{
    using namespace QKeyMapperConstants;
    const QJsonObject geomSchema{
        {QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("base_size"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("object")},
                {QStringLiteral("additionalProperties"), false},
                {QStringLiteral("required"), QJsonArray{QStringLiteral("width"), QStringLiteral("height")}},
                {QStringLiteral("properties"), QJsonObject{
                    {QStringLiteral("width"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}, {QStringLiteral("minimum"), WINDOW_MIN_WIDTH}, {QStringLiteral("maximum"), 8192}}},
                    {QStringLiteral("height"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}, {QStringLiteral("minimum"), WINDOW_MIN_HEIGHT}, {QStringLiteral("maximum"), 8192}}}}}}},
            {QStringLiteral("position"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("object")},
                {QStringLiteral("additionalProperties"), false},
                {QStringLiteral("required"), QJsonArray{QStringLiteral("x"), QStringLiteral("y")}},
                {QStringLiteral("properties"), QJsonObject{
                    {QStringLiteral("x"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}, {QStringLiteral("minimum"), STARTUP_SPECIFY_POSITION_MIN_X}, {QStringLiteral("maximum"), STARTUP_SPECIFY_POSITION_MAX_X}}},
                    {QStringLiteral("y"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}, {QStringLiteral("minimum"), STARTUP_SPECIFY_POSITION_MIN_Y}, {QStringLiteral("maximum"), STARTUP_SPECIFY_POSITION_MAX_Y}}}}}}},
            {QStringLiteral("splitter_sizes"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("array")},
                {QStringLiteral("minItems"), 2}, {QStringLiteral("maxItems"), 2},
                {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}, {QStringLiteral("minimum"), 1}, {QStringLiteral("maximum"), 8192}}}}},
            {QStringLiteral("reset_splitter"), QJsonObject{{QStringLiteral("const"), true}}}}}};
    auto previewCap = CapabilitySchemaContext::capability("general.set_window_geometry.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_window_geometry")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("window_geometry"), geomSchema}},
            {QStringLiteral("action"), QStringLiteral("window_geometry")}));
    auto applyCap = CapabilitySchemaContext::capability("general.set_window_geometry.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&previewCap, &applyCap}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("normal_non_maximized_non_minimized_for_size_or_position"),
            QStringLiteral("splitter_requires_visible_process_list"),
            QStringLiteral("does_not_activate_window"),
            QStringLiteral("allowed_while_mapping_running_without_source_tab_ref"),
            QStringLiteral("blocked_while_stopping"),
            QStringLiteral("idle_after_completed_cleanup_when_source_tab_ref_provided"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
}

#ifdef Q_CC_MSVC
__declspec(noinline)
#endif
void appendScaleGyroThresholdAndConfigLoadCapabilities(QJsonArray &capabilities, bool standardMode, const CapabilitySchemaContext &ctx)
{
    auto restoreProcessPathPreviewCap = CapabilitySchemaContext::capability("configuration.restore_process_path.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.restore_process_path")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref")}));
    auto restoreProcessPathApply = CapabilitySchemaContext::capability("configuration.restore_process_path.apply", "qkm_apply_changes", Read | Configure, false, ctx.saveImportSchema);
    for (auto *item : {&restoreProcessPathPreviewCap, &restoreProcessPathApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_configuration"),
            QStringLiteral("requires_stored_process_file_path"), QStringLiteral("explicit_scope_confirmation"),
            QStringLiteral("disabled_for_global_configuration"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    auto displayScalePreviewCap = CapabilitySchemaContext::capability("general.set_display_scale.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_display_scale")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("display_scale"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("minimum"), QKeyMapperConstants::DISPLAY_SCALE_MIN},
                {QStringLiteral("maximum"), QKeyMapperConstants::DISPLAY_SCALE_MAX}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("display_scale")}));
    auto displayScaleApply = CapabilitySchemaContext::capability("general.set_display_scale.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&displayScalePreviewCap, &displayScaleApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("global_application_setting"),
            QStringLiteral("applies_live_scale_compensation"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const auto gyroSourceSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
        {QStringLiteral("minimum"), QKeyMapperConstants::GYRO2MOUSE_MOUSE_INPUT_SOURCE_GYRO_X},
        {QStringLiteral("maximum"), QKeyMapperConstants::GYRO2MOUSE_MOUSE_INPUT_SOURCE_GYRO_Z}};
    const auto gyroOptionsSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("mouse_x_source"), gyroSourceSchema},
            {QStringLiteral("mouse_y_source"), gyroSourceSchema},
            {QStringLiteral("mouse_x_revert"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("mouse_y_revert"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}}}};
    auto gyro2MouseOptionsPreviewCap = CapabilitySchemaContext::capability("configuration.set_gyro2mouse_options.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_gyro2mouse_options")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("gyro2mouse_options"), gyroOptionsSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("gyro2mouse_options")}));
    auto gyro2MouseOptionsApply = CapabilitySchemaContext::capability("configuration.set_gyro2mouse_options.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&gyro2MouseOptionsPreviewCap, &gyro2MouseOptionsApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("gyro2mouse_axis_source_and_revert"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const auto pctSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
        {QStringLiteral("minimum"), QKeyMapperConstants::GAMEPAD_THRESHOLD_PERCENT_MIN},
        {QStringLiteral("maximum"), QKeyMapperConstants::GAMEPAD_THRESHOLD_PERCENT_MAX}};
    const auto triggerThreshSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("press"), pctSchema},
            {QStringLiteral("light_press"), pctSchema},
            {QStringLiteral("release"), pctSchema}}}};
    const auto stickThreshSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("push"), pctSchema},
            {QStringLiteral("light_push"), pctSchema},
            {QStringLiteral("release"), pctSchema}}}};
    const auto gamepadThreshSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("lt"), triggerThreshSchema},
            {QStringLiteral("rt"), triggerThreshSchema},
            {QStringLiteral("ls"), stickThreshSchema},
            {QStringLiteral("rs"), stickThreshSchema}}}};
    auto gamepadThresholdsPreviewCap = CapabilitySchemaContext::capability("configuration.set_gamepad_thresholds.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_gamepad_thresholds")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("gamepad_thresholds"), gamepadThreshSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("gamepad_thresholds")}));
    auto gamepadThresholdsApply = CapabilitySchemaContext::capability("configuration.set_gamepad_thresholds.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&gamepadThresholdsPreviewCap, &gamepadThresholdsApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("triplet_order_release_le_light_le_press"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const auto touchpadSpeedSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("number")},
        {QStringLiteral("minimum"), QKeyMapperConstants::GAMEPAD_TOUCHPAD_SPEED_MIN},
        {QStringLiteral("maximum"), QKeyMapperConstants::GAMEPAD_TOUCHPAD_SPEED_MAX}};
    const auto gamepadTouchpadSchema = QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
        {QStringLiteral("additionalProperties"), false},
        {QStringLiteral("minProperties"), 1},
        {QStringLiteral("properties"), QJsonObject{
            {QStringLiteral("x_speed"), touchpadSpeedSchema},
            {QStringLiteral("y_speed"), touchpadSpeedSchema},
            {QStringLiteral("invert_x"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
            {QStringLiteral("invert_y"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}}}};
    auto gamepadTouchpadPreviewCap = CapabilitySchemaContext::capability("configuration.set_gamepad_touchpad.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_gamepad_touchpad")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("gamepad_touchpad"), gamepadTouchpadSchema}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("gamepad_touchpad")}));
    auto gamepadTouchpadApply = CapabilitySchemaContext::capability("configuration.set_gamepad_touchpad.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&gamepadTouchpadPreviewCap, &gamepadTouchpadApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("two_decimal_speed_precision_0_to_200"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    auto acceptVirtualGamepadInputPreviewCap = CapabilitySchemaContext::capability("configuration.set_accept_virtual_gamepad_input.preview", "qkm_preview_changes", Read | Configure, true,
        CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_accept_virtual_gamepad_input")}}},
            {QStringLiteral("source_tab_ref"), ctx.reference},
            {QStringLiteral("accept_virtual_gamepad_input"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("accept_virtual_gamepad_input")}));
    auto acceptVirtualGamepadInputApply = CapabilitySchemaContext::capability("configuration.set_accept_virtual_gamepad_input.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
    for (auto *item : {&acceptVirtualGamepadInputPreviewCap, &acceptVirtualGamepadInputApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
            QStringLiteral("does_not_install_or_create_virtual_gamepad"), QStringLiteral("accepting_own_virtual_gamepad_may_cause_feedback_loop"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    appendVButtonPanelCapabilities(capabilities, ctx);
    appendNotificationStyleCapabilities(capabilities, ctx);
    appendTrayIconCapabilities(capabilities, ctx);
    appendTabFloatingWindowCapabilities(capabilities, ctx);
    appendTabCustomImageCapabilities(capabilities, ctx);
    appendMappingCrosshairCapabilities(capabilities, ctx);
    appendMappingFloatingButtonCapabilities(capabilities, ctx);
    appendMappingFloatingButtonSyncCapabilities(capabilities, ctx);
    appendGeneralUiPreferencesCapabilities(capabilities, ctx);
    appendGeneralBehaviorCapabilities(capabilities, ctx);
    appendProfileHotkeysAndDescriptionCapabilities(capabilities, ctx);
    appendGyro2MouseParamsCapabilities(capabilities, ctx);
    appendVJoyMouseSettingsCapabilities(capabilities, ctx);
    appendForzaSettingsCapabilities(capabilities, ctx);
    appendSystemFilterKeySettingsCapabilities(capabilities, ctx);
    appendMultiInputFilterKeysCapabilities(capabilities, ctx);
    appendProfileCustomIconCapabilities(capabilities, ctx);
    appendMappingKeyCommentsCapabilities(capabilities, ctx);
    appendMacroOpsCapabilities(capabilities, ctx);
    appendMappingCodeCapabilities(capabilities, ctx);
    appendWindowGeometryCapabilities(capabilities, ctx);
    if (standardMode) {
        auto load = CapabilitySchemaContext::capability("configuration.load.preview", "qkm_preview_changes", Read | Configure, true,
            CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.load")}}},
                {QStringLiteral("catalog_revision"), ctx.revision}, {QStringLiteral("group"), ctx.groupName}},
                {QStringLiteral("action"), QStringLiteral("catalog_revision"), QStringLiteral("group")}));
        auto applyLoad = CapabilitySchemaContext::capability("configuration.load.apply", "qkm_apply_changes", Read | Configure, false, ctx.saveImportSchema);
        const QJsonArray loadLimits{QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("ordinary_or_global_group_only"),
            QStringLiteral("require_clean_loaded_profile"), QStringLiteral("fixed_file_read_only"),
            QStringLiteral("reload_invalidates_source_references")};
        for (auto *item : {&load, &applyLoad}) {
            item->insert(QStringLiteral("limitations"), loadLimits);
            item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
            capabilities.append(*item);
        }
        auto loadEmpty = CapabilitySchemaContext::capability("configuration.load_empty.preview", "qkm_preview_changes", Read | Configure, true,
            CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.load_empty")}}},
                {QStringLiteral("catalog_revision"), ctx.revision}},
                {QStringLiteral("action"), QStringLiteral("catalog_revision")}));
        auto applyLoadEmpty = CapabilitySchemaContext::capability("configuration.load_empty.apply", "qkm_apply_changes", Read | Configure, false, ctx.saveImportSchema);
        const QJsonArray loadEmptyLimits{QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("require_clean_loaded_profile"), QStringLiteral("fixed_file_read_only"),
            QStringLiteral("resets_draft_with_unsaved_changes"), QStringLiteral("reload_invalidates_source_references")};
        for (auto *item : {&loadEmpty, &applyLoadEmpty}) {
            item->insert(QStringLiteral("limitations"), loadEmptyLimits);
            item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
            capabilities.append(*item);
        }
        auto autoMatchForegroundPreviewCap = CapabilitySchemaContext::capability("configuration.set_auto_match_foreground.preview", "qkm_preview_changes", Read | Configure, true,
            CapabilitySchemaContext::schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_auto_match_foreground")}}},
                {QStringLiteral("source_tab_ref"), ctx.reference},
                {QStringLiteral("auto_match_foreground"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
                {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("auto_match_foreground")}));
        auto autoMatchForegroundApply = CapabilitySchemaContext::capability("configuration.set_auto_match_foreground.apply", "qkm_apply_changes", Read | Configure, false, ctx.settingsApplySchema);
        for (auto *item : {&autoMatchForegroundPreviewCap, &autoMatchForegroundApply}) {
            item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("loaded_configuration_profile"),
                QStringLiteral("updates_send_to_same_windows_availability"), QStringLiteral("disk_matcher_reads_saved_value"),
                QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
            item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
            capabilities.append(*item);
        }
    }
}

} // namespace

QJsonArray mappingChangeCapabilities(bool standardMode)
{
    const auto &string = CapabilitySchemaContext::string;
    const QJsonObject revision = string(QStringLiteral("^[0-9a-f]{64}$"), 64);
    const QJsonObject reference = string(QStringLiteral("^[0-9a-f]{64}:source:(0|[1-9][0-9]{0,9})$"), 128);
    const QJsonObject originalKeySchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("minLength"), 1},
        {QStringLiteral("maxLength"), 1024},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000\\r\\n\\s](?:[^\\u0000\\r\\n]*[^\\u0000\\r\\n\\s])?$")},
    };
    const QJsonObject mappingKeySchema{
        {QStringLiteral("type"), QStringLiteral("string")},
        {QStringLiteral("minLength"), 1},
        {QStringLiteral("maxLength"), 32767},
        {QStringLiteral("pattern"), QStringLiteral("^[^\\u0000]*[^\\u0000\\s][^\\u0000]*$")},
    };
    const QJsonObject rowReference = string(QStringLiteral("^[0-9a-f]{64}:row:(0|[1-9][0-9]{0,9}):(0|[1-9][0-9]{0,9})$"), 128);
    const QJsonObject identifierSchema = string(QStringLiteral("^[0-9a-f]{32}$"), 32);
    const auto &schema = CapabilitySchemaContext::schema;
    auto preview = schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.add")}}},
        {QStringLiteral("source_revision"), revision}, {QStringLiteral("source_tab_ref"), reference},
        {QStringLiteral("original_key"), originalKeySchema}, {QStringLiteral("mapping_key"), mappingKeySchema},
        {QStringLiteral("insert_row"), QJsonObject{{QStringLiteral("type"), QJsonArray{QStringLiteral("integer"), QStringLiteral("null")}},
            {QStringLiteral("minimum"), 0}, {QStringLiteral("maximum"), 2147483647}}}},
        {QStringLiteral("source_revision"), QStringLiteral("source_tab_ref"), QStringLiteral("original_key"), QStringLiteral("mapping_key")});
    const QJsonObject sendMethodSchema{{QStringLiteral("type"), QStringLiteral("integer")},
        {QStringLiteral("minimum"), 0}, {QStringLiteral("maximum"), 3}};
    auto addProperties = preview.value(QStringLiteral("properties")).toObject();
    addProperties.insert(QStringLiteral("send_method"), sendMethodSchema);
    preview.insert(QStringLiteral("properties"), addProperties);
    const QJsonObject apply = schema({{QStringLiteral("preview_id"), identifierSchema},
        {QStringLiteral("confirm_conflicts"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}, {QStringLiteral("default"), false}}}},
        {QStringLiteral("preview_id")});
    const auto &capability = CapabilitySchemaContext::capability;
    QJsonObject previewCapability = capability("mapping.add.preview", "qkm_preview_changes", Read | Configure, true, preview);
    previewCapability.insert(QStringLiteral("preview_ttl_ms"), double(MappingChangeStore::PreviewTtlMs));
    previewCapability.insert(QStringLiteral("max_previews"), MappingChangeStore::MaxPreviews);
    previewCapability.insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    const QJsonObject saveSchema = schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.save")}}},
        {QStringLiteral("setting_name"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
            {QStringLiteral("minLength"), 1}, {QStringLiteral("maxLength"), 32767}}}},
        {QStringLiteral("action"), QStringLiteral("setting_name")});
    auto saveCapability = capability("configuration.save.preview", "qkm_preview_changes", Read | Configure, true, saveSchema);
    const QJsonArray saveLimits{QStringLiteral("explicit_full_scope_confirmation"), QStringLiteral("separate_overwrite_confirmation"),
        QStringLiteral("full_loaded_and_shared_save_scope"), QStringLiteral("explicit_setting_name"),
        QStringLiteral("idle_after_cleanup"), QStringLiteral("no_open_editors"), QStringLiteral("no_automatic_stop_or_start"),
        QStringLiteral("bounded_volatile_results")};
    saveCapability.insert(QStringLiteral("limitations"), saveLimits);
    saveCapability.insert(QStringLiteral("preview_ttl_ms"), double(MappingChangeStore::PreviewTtlMs));
    saveCapability.insert(QStringLiteral("max_previews"), MappingChangeStore::MaxPreviews);
    saveCapability.insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    const QJsonObject saveApply = schema({{QStringLiteral("preview_id"), identifierSchema},
        {QStringLiteral("confirm_scope"), QJsonObject{{QStringLiteral("const"), true}}},
        {QStringLiteral("confirm_overwrite"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}, {QStringLiteral("default"), false}}},
        {QStringLiteral("confirm_conflicts"), QJsonObject{{QStringLiteral("const"), false}}}},
        {QStringLiteral("preview_id"), QStringLiteral("confirm_scope")});
    auto saveApplyCapability = capability("configuration.save.apply", "qkm_apply_changes", Read | Configure, false, saveApply);
    saveApplyCapability.insert(QStringLiteral("limitations"), saveLimits);
    saveApplyCapability.insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    const QJsonObject deleteSchema = schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.delete")}}},
        {QStringLiteral("source_revision"), revision}, {QStringLiteral("source_tab_ref"), reference},
        {QStringLiteral("source_refs"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
            {QStringLiteral("minItems"), 1}, {QStringLiteral("maxItems"), 100}, {QStringLiteral("items"), rowReference}}}},
        {QStringLiteral("action"), QStringLiteral("source_revision"), QStringLiteral("source_tab_ref"), QStringLiteral("source_refs")});
    const QJsonArray deleteLimits{QStringLiteral("memory_only_no_save_or_start"), QStringLiteral("current_attached_visible_rows_only"),
        QStringLiteral("single_source_batch"), QStringLiteral("duplicate_references_deduplicated"), QStringLiteral("idle_after_cleanup"),
        QStringLiteral("no_open_mapping_editor_session"), QStringLiteral("explicit_delete_confirmation"), QStringLiteral("bounded_volatile_results")};
    auto deleteCapability = capability("mapping.delete.preview", "qkm_preview_changes", Read | Configure, true, deleteSchema);
    deleteCapability.insert(QStringLiteral("limitations"), deleteLimits);
    deleteCapability.insert(QStringLiteral("preview_ttl_ms"), double(MappingChangeStore::PreviewTtlMs));
    deleteCapability.insert(QStringLiteral("max_previews"), MappingChangeStore::MaxPreviews);
    deleteCapability.insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    const auto deleteApplySchema = schema({{QStringLiteral("preview_id"), identifierSchema}, {QStringLiteral("confirm_delete"), QJsonObject{{QStringLiteral("const"), true}}},
            {QStringLiteral("confirm_conflicts"), QJsonObject{{QStringLiteral("const"), false}}},
            {QStringLiteral("confirm_scope"), QJsonObject{{QStringLiteral("const"), false}}},
            {QStringLiteral("confirm_overwrite"), QJsonObject{{QStringLiteral("const"), false}}}},
        {QStringLiteral("preview_id"), QStringLiteral("confirm_delete")});
    auto deleteApply = capability("mapping.delete.apply", "qkm_apply_changes", Read | Configure, false, deleteApplySchema);
    deleteApply.insert(QStringLiteral("limitations"), deleteLimits);
    deleteApply.insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    deleteApply.insert(QStringLiteral("source_binding_result"), QStringLiteral("commit_snapshot_or_null"));
    auto addApply = capability("mapping.add.apply", "qkm_apply_changes", Read | Configure, false, apply);
    addApply.insert(QStringLiteral("source_binding_result"), QStringLiteral("commit_snapshot_or_null"));
    QJsonObject operation = capability("operation.read", "qkm_get_operation", Read, true,
        schema({{QStringLiteral("operation_id"), identifierSchema}}, {QStringLiteral("operation_id")}));
    operation.insert(QStringLiteral("result_ttl_ms"), double(MappingChangeStore::ResultTtlMs));
    operation.insert(QStringLiteral("max_results"), MappingChangeStore::MaxResults);
    const QJsonObject toggle{{QStringLiteral("type"), QStringLiteral("boolean")}};
    const QJsonObject burstTiming{{QStringLiteral("type"), QStringLiteral("integer")},
        {QStringLiteral("minimum"), QKeyMapperConstants::BURST_TIME_MIN}, {QStringLiteral("maximum"), QKeyMapperConstants::BURST_TIME_MAX}};
    auto triggerSchema = schema({{QStringLiteral("type"), QJsonObject{{QStringLiteral("enum"),
            QJsonArray{QStringLiteral("normal"), QStringLiteral("long_press"), QStringLiteral("double_press")}}}},
        {QStringLiteral("duration_ms"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::PRESSTIME_MIN}, {QStringLiteral("maximum"), QKeyMapperConstants::PRESSTIME_MAX}}}},
        {QStringLiteral("type")});
    triggerSchema.insert(QStringLiteral("if"), QJsonObject{{QStringLiteral("properties"),
        QJsonObject{{QStringLiteral("type"), QJsonObject{{QStringLiteral("const"), QStringLiteral("normal")}}}}}});
    triggerSchema.insert(QStringLiteral("then"), QJsonObject{{QStringLiteral("not"),
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("duration_ms")}}}}});
    auto rowModesSchema = schema({{QStringLiteral("burst"), toggle}, {QStringLiteral("lock"), toggle},
        {QStringLiteral("burst_press_ms"), burstTiming}, {QStringLiteral("burst_release_ms"), burstTiming},
        {QStringLiteral("mapping_key_unlock"), toggle}, {QStringLiteral("disable_original_key_unlock"), toggle},
        {QStringLiteral("sequence_hold_down"), toggle}, {QStringLiteral("pass_through"), toggle},
        {QStringLiteral("check_combo_order"), toggle}, {QStringLiteral("unbreakable"), toggle},
        {QStringLiteral("disable_fn_key_switch"), toggle}, {QStringLiteral("original_trigger"), triggerSchema},
        {QStringLiteral("fixed_vkey_code"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::FIXED_VIRTUAL_KEY_CODE_MIN}, {QStringLiteral("maximum"), QKeyMapperConstants::FIXED_VIRTUAL_KEY_CODE_MAX}}},
        {QStringLiteral("key2mouse_x_speed"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::MOUSE_SPEED_INHERIT}, {QStringLiteral("maximum"), QKeyMapperConstants::MOUSE_SPEED_MAX}}},
        {QStringLiteral("key2mouse_y_speed"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::MOUSE_SPEED_INHERIT}, {QStringLiteral("maximum"), QKeyMapperConstants::MOUSE_SPEED_MAX}}},
        {QStringLiteral("mouse2vjoy_x_sensitivity"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT}, {QStringLiteral("maximum"), QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_MAX}}},
        {QStringLiteral("mouse2vjoy_y_sensitivity"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::MOUSE2VJOY_SENSITIVITY_INHERIT}, {QStringLiteral("maximum"), QKeyMapperConstants::VIRTUAL_JOYSTICK_SENSITIVITY_MAX}}},
        {QStringLiteral("paste_text_mode"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::PASTETEXT_MODE_SHIFTINSERT}, {QStringLiteral("maximum"), QKeyMapperConstants::PASTETEXT_MODE_CTRLV}}},
        {QStringLiteral("repeat_mode"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::REPEAT_MODE_NONE}, {QStringLiteral("maximum"), QKeyMapperConstants::REPEAT_MODE_BYTIMES}}},
        {QStringLiteral("repeat_times"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::REPEAT_TIMES_MIN}, {QStringLiteral("maximum"), QKeyMapperConstants::REPEAT_TIMES_MAX}}}}, {});
    rowModesSchema.insert(QStringLiteral("minProperties"), 1);
    rowModesSchema.insert(QStringLiteral("dependentSchemas"), QJsonObject{
        {QStringLiteral("original_trigger"), QJsonObject{{QStringLiteral("maxProperties"), 1}}}});
    auto updateSchema = schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.update")}}},
        {QStringLiteral("row_modes"), rowModesSchema},
        {QStringLiteral("send_timing"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
            {QStringLiteral("minimum"), QKeyMapperConstants::SENDTIMING_NORMAL},
            {QStringLiteral("maximum"), QKeyMapperConstants::SENDTIMING_NORMAL_AND_KEYUP}}},
        {QStringLiteral("source_ref"), rowReference}, {QStringLiteral("send_method"), sendMethodSchema},
        {QStringLiteral("source_refs"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
            {QStringLiteral("minItems"), 2}, {QStringLiteral("maxItems"), 100}, {QStringLiteral("uniqueItems"), true},
            {QStringLiteral("items"), rowReference}}},
        {QStringLiteral("disabled"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}},
        {QStringLiteral("note"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 32767}}},
        {QStringLiteral("category"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 32767}}},
        {QStringLiteral("original_key"), originalKeySchema}, {QStringLiteral("mapping_key"), mappingKeySchema},
        {QStringLiteral("key_up_mapping_key"), QJsonObject{{QStringLiteral("anyOf"), QJsonArray{mappingKeySchema,
            QJsonObject{{QStringLiteral("const"), QString()}}}}}}}, {QStringLiteral("action")});
    updateSchema.insert(QStringLiteral("oneOf"), QJsonArray{
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("source_ref")}}},
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("source_refs")}}}});
    QJsonArray updateFields;
    for (const auto *name : {"send_method", "original_key", "mapping_key", "key_up_mapping_key"})
        updateFields.append(QJsonObject{{QStringLiteral("required"), QJsonArray{QString::fromLatin1(name)}}});
    const QJsonObject disabledRequired{{QStringLiteral("required"), QJsonArray{QStringLiteral("disabled")}}};
    QJsonArray noteConflicts = updateFields;
    noteConflicts.append(disabledRequired);
    const QJsonObject noteRequired{{QStringLiteral("required"), QJsonArray{QStringLiteral("note")}}};
    const QJsonObject categoryRequired{{QStringLiteral("required"), QJsonArray{QStringLiteral("category")}}};
    QJsonArray categoryConflicts = noteConflicts;
    categoryConflicts.append(noteRequired);
    QJsonArray rowModeConflicts = categoryConflicts;
    rowModeConflicts.append(categoryRequired);
    const QJsonObject rowModesRequired{{QStringLiteral("required"), QJsonArray{QStringLiteral("row_modes")}}};
    const QJsonObject timingRequired{{QStringLiteral("required"), QJsonArray{QStringLiteral("send_timing")}}};
    QJsonArray timingConflicts = rowModeConflicts;
    timingConflicts.append(QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("source_refs")}}});
    timingConflicts.append(rowModesRequired);
    const QJsonObject noDuration{{QStringLiteral("not"),
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("duration_ms")}}}}};
    const QJsonObject batchTriggerMode{{QStringLiteral("required"), QJsonArray{QStringLiteral("original_trigger")}},
        {QStringLiteral("properties"), QJsonObject{{QStringLiteral("original_trigger"), noDuration}}}};
    const QJsonObject batchTriggerSchema{{QStringLiteral("required"), QJsonArray{QStringLiteral("row_modes")}},
        {QStringLiteral("properties"), QJsonObject{{QStringLiteral("row_modes"), batchTriggerMode}}}};
    updateSchema.insert(QStringLiteral("dependentSchemas"), QJsonObject{
        {QStringLiteral("disabled"), QJsonObject{{QStringLiteral("not"), QJsonObject{{QStringLiteral("anyOf"), updateFields}}}}},
        {QStringLiteral("note"), QJsonObject{{QStringLiteral("not"), QJsonObject{{QStringLiteral("anyOf"), noteConflicts}}}}},
        {QStringLiteral("category"), QJsonObject{{QStringLiteral("not"), QJsonObject{{QStringLiteral("anyOf"), categoryConflicts}}}}},
        {QStringLiteral("source_refs"), QJsonObject{{QStringLiteral("oneOf"), QJsonArray{categoryRequired, batchTriggerSchema}}}},
        {QStringLiteral("row_modes"), QJsonObject{{QStringLiteral("not"), QJsonObject{{QStringLiteral("anyOf"), rowModeConflicts}}}}},
        {QStringLiteral("send_timing"), QJsonObject{{QStringLiteral("not"), QJsonObject{{QStringLiteral("anyOf"), timingConflicts}}}}}});
    updateFields.append(disabledRequired);
    updateFields.append(noteRequired);
    updateFields.append(categoryRequired);
    updateFields.append(rowModesRequired);
    updateFields.append(timingRequired);
    updateSchema.insert(QStringLiteral("anyOf"), updateFields);
    auto updatePreview = capability("mapping.update.preview", "qkm_preview_changes", Read | Configure, true, updateSchema);
    updatePreview.insert(QStringLiteral("key_up_send_timings"), QJsonArray{2, 3, 4});
    // Keep the legacy flag for general conflict resolution.
    updatePreview.insert(QStringLiteral("original_key_conflicts_supported"), false);
    QJsonObject preferencesSchema = schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("ibinput.preferences.update")}}},
        {QStringLiteral("preferences_revision"), revision},
        {QStringLiteral("preferred_backend"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
            {QStringLiteral("enum"), QJsonArray{QStringLiteral("auto"), QStringLiteral("logitech_ghub"), QStringLiteral("logitech_legacy"), QStringLiteral("razer")}}}},
        {QStringLiteral("unavailable_policy"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
            {QStringLiteral("enum"), QJsonArray{QStringLiteral("block"), QStringLiteral("sendinput_before_start")}}}}},
        {QStringLiteral("action"), QStringLiteral("preferences_revision")});
    preferencesSchema.insert(QStringLiteral("anyOf"), QJsonArray{
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("preferred_backend")}}},
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("unavailable_policy")}}}});
    auto preferencesPreview = capability("ibinput.preferences.update.preview", "qkm_preview_changes", Read | Configure, true, preferencesSchema);
    const auto settingsApplySchema = schema({{QStringLiteral("preview_id"), identifierSchema},
        {QStringLiteral("confirm_conflicts"), QJsonObject{{QStringLiteral("const"), false}}},
        {QStringLiteral("confirm_scope"), QJsonObject{{QStringLiteral("const"), false}}},
        {QStringLiteral("confirm_overwrite"), QJsonObject{{QStringLiteral("const"), false}}},
        {QStringLiteral("confirm_delete"), QJsonObject{{QStringLiteral("const"), false}}}}, {QStringLiteral("preview_id")});
    auto updateApplySchema = settingsApplySchema;
    auto updateConfirmations = updateApplySchema.value(QStringLiteral("properties")).toObject();
    updateConfirmations.insert(QStringLiteral("confirm_conflicts"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}});
    updateConfirmations.insert(QStringLiteral("confirm_scope"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}});
    updateApplySchema.insert(QStringLiteral("properties"), updateConfirmations);
    auto updateApply = capability("mapping.update.apply", "qkm_apply_changes", Read | Configure, false, updateApplySchema);
    auto preferencesApply = capability("ibinput.preferences.update.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&updatePreview, &updateApply, &preferencesPreview, &preferencesApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("memory_only_no_save_or_start"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("semantic_preferences_revision_bound"),
            QStringLiteral("no_open_editor_or_popup"), QStringLiteral("declared_fields_only")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    for (auto *item : {&updatePreview, &updateApply}) {
        item->insert(QStringLiteral("original_key_conflict_policy"), QStringLiteral("disable_current_row_or_confirm_common_changes"));
        auto limits = item->value(QStringLiteral("limitations")).toArray();
        limits.append(QStringLiteral("extended_key_syntax_run_and_sendon_blocked"));
        limits.append(QStringLiteral("common_update_requires_confirmation_to_disable_normal_rows"));
        limits.append(QStringLiteral("key_up_edit_requires_send_timing_2_3_4"));
        limits.append(QStringLiteral("disabled_updates_are_separate_from_key_and_method_updates"));
        limits.append(QStringLiteral("disabled_enable_conflicts_require_confirmation_common_priority_preserved"));
        limits.append(QStringLiteral("hidden_rows_require_explicit_gui_reveal"));
        item->insert(QStringLiteral("limitations"), limits);
    }
    const QJsonObject copyPositions{{QStringLiteral("enum"), QJsonArray{QStringLiteral("top"), QStringLiteral("bottom"),
        QStringLiteral("above"), QStringLiteral("below")}}};
    const QJsonObject relativePositions{{QStringLiteral("enum"), QJsonArray{QStringLiteral("above"), QStringLiteral("below")}}};
    const QJsonObject anchorRequired{{QStringLiteral("required"), QJsonArray{QStringLiteral("anchor_ref")}}};
    auto copyDestination = schema({{QStringLiteral("position"), copyPositions}, {QStringLiteral("anchor_ref"), rowReference},
        {QStringLiteral("target_tab_ref"), reference}}, {QStringLiteral("position")});
    copyDestination.insert(QStringLiteral("if"), QJsonObject{{QStringLiteral("properties"),
        QJsonObject{{QStringLiteral("position"), relativePositions}}}});
    copyDestination.insert(QStringLiteral("then"), anchorRequired);
    copyDestination.insert(QStringLiteral("else"), QJsonObject{{QStringLiteral("not"), anchorRequired}});
    auto duplicateSchema = schema({
        {QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("mapping.duplicate")}}},
        {QStringLiteral("source_ref"), rowReference}, {QStringLiteral("copy_to"), copyDestination},
        {QStringLiteral("source_refs"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
            {QStringLiteral("minItems"), 2}, {QStringLiteral("maxItems"), 100}, {QStringLiteral("uniqueItems"), true},
            {QStringLiteral("items"), rowReference}}}}, {QStringLiteral("action"), QStringLiteral("copy_to")});
    duplicateSchema.insert(QStringLiteral("oneOf"), QJsonArray{
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("source_ref")}}},
        QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("source_refs")}}}});
    auto duplicatePreview = capability("mapping.duplicate.preview", "qkm_preview_changes", Read | Configure, true, duplicateSchema);
    auto duplicateApplySchema = settingsApplySchema;
    auto duplicateConfirmations = duplicateApplySchema.value(QStringLiteral("properties")).toObject();
    duplicateConfirmations.insert(QStringLiteral("confirm_conflicts"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}});
    duplicateApplySchema.insert(QStringLiteral("properties"), duplicateConfirmations);
    auto duplicateApply = capability("mapping.duplicate.apply", "qkm_apply_changes", Read | Configure, false, duplicateApplySchema);
    for (auto *item : {&duplicatePreview, &duplicateApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_attached_target_tab"),
            QStringLiteral("run_and_sendon_rows_blocked"),
            QStringLiteral("common_target_requires_confirmation_to_disable_normal_rows"),
            QStringLiteral("one_visible_row_or_one_contiguous_visible_selection_and_same_revision_anchor"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
    }
    duplicateApply.insert(QStringLiteral("source_binding_result"), QStringLiteral("commit_snapshot_or_null"));
    QJsonArray capabilities{previewCapability, saveCapability, addApply,
        saveApplyCapability, deleteCapability, deleteApply, updatePreview, updateApply, preferencesPreview, preferencesApply,
        capability("mapping.preview.cancel", "qkm_cancel_changes", Read | Configure, false,
            schema({{QStringLiteral("preview_id"), identifierSchema}}, {QStringLiteral("preview_id")}))};
    if (standardMode) {
        auto stop = capability("mapping.stop", "qkm_stop_mapping", Read | RunMapping, false,
            schema({{QStringLiteral("instance"), identifierSchema}, {QStringLiteral("request_id"), identifierSchema}},
                {QStringLiteral("instance"), QStringLiteral("request_id")}));
        stop.insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("monitoring_with_stable_sources_or_verified_mcp_started_match"),
            QStringLiteral("no_configured_stop_actions"), QStringLiteral("existing_cleanup_is_observable"),
            QStringLiteral("result_is_bounded_and_instance_local")});
        capabilities.append(stop);
        auto start = capability("mapping.start", "qkm_start_mapping", Read | RunMapping, false,
            schema({{QStringLiteral("instance"), identifierSchema}, {QStringLiteral("request_id"), identifierSchema},
                {QStringLiteral("source_revision"), revision}, {QStringLiteral("source_tab_ref"), reference},
                {QStringLiteral("save_policy"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("enum"), QJsonArray{QStringLiteral("start_only")}}}}},
                {QStringLiteral("instance"), QStringLiteral("request_id"), QStringLiteral("source_revision"),
                    QStringLiteral("source_tab_ref"), QStringLiteral("save_policy")}));
        start.insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_normal_source"),
            QStringLiteral("extended_rows_run_sendon_and_fakerinput_blocked"), QStringLiteral("automatic_profile_switching_disabled"),
            QStringLiteral("monitoring_acceptance_not_mapping_active")});
        capabilities.append(start);
    }
    for (const auto move : RowMoves) {
        const QByteArray action = mappingRowMoveAction(move);
        auto moveSchema = schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QString::fromLatin1(action)}}},
            {QStringLiteral("source_ref"), rowReference},
            {QStringLiteral("source_refs"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
                {QStringLiteral("minItems"), 2}, {QStringLiteral("maxItems"), 100}, {QStringLiteral("items"), rowReference}}}},
            {QStringLiteral("action")});
        moveSchema.insert(QStringLiteral("oneOf"), QJsonArray{
            QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("source_ref")}}},
            QJsonObject{{QStringLiteral("required"), QJsonArray{QStringLiteral("source_refs")}}}});
        auto movePreview = capability((action + ".preview").constData(), "qkm_preview_changes", Read | Configure, true, moveSchema);
        auto moveApply = capability((action + ".apply").constData(), "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
        const auto allowedMove = move == MappingRowMove::Up ? QStringLiteral("one_or_contiguous_rows_one_position_up")
            : move == MappingRowMove::Down ? QStringLiteral("one_or_contiguous_rows_one_position_down")
            : QStringLiteral("one_or_contiguous_rows_to_table_edge");
        for (auto *item : {&movePreview, &moveApply}) {
            item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("memory_only_no_save_or_start"),
                allowedMove, QStringLiteral("all_displaced_rows_in_preview"),
                QStringLiteral("current_unfiltered_normal_source_only"), QStringLiteral("idle_after_completed_cleanup"),
                QStringLiteral("no_open_editor_or_popup")});
            item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        }
        movePreview.insert(QStringLiteral("preview_ttl_ms"), double(MappingChangeStore::PreviewTtlMs));
        moveApply.insert(QStringLiteral("source_binding_result"), QStringLiteral("commit_snapshot_or_null"));
        capabilities.append(movePreview);
        capabilities.append(moveApply);
    }
    const auto renameSchema = schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("tab.rename")}}},
        {QStringLiteral("source_tab_ref"), reference},
        {QStringLiteral("tab_name"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 32767}}}},
        {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("tab_name")});
    auto renamePreview = capability("tab.rename.preview", "qkm_preview_changes", Read | Configure, true, renameSchema);
    auto renameApply = capability("tab.rename.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&renamePreview, &renameApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_attached_normal_source_only"),
            QStringLiteral("memory_only_no_save_or_start"), QStringLiteral("no_open_editor_or_popup"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("gui_tab_name_rules")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    renamePreview.insert(QStringLiteral("preview_ttl_ms"), double(MappingChangeStore::PreviewTtlMs));
    renameApply.insert(QStringLiteral("source_binding_result"), QStringLiteral("commit_snapshot_or_null"));
    capabilities.append(renamePreview);
    capabilities.append(renameApply);
    for (const char *action : {"tab.add_blank", "tab.copy", "tab.delete", "tab.clear", "tab.move",
        "tab.set_common_inheritance", "tab.set_common_collapsed", "configuration.set_common_enabled", "tab.select", "tab.set_hotkey", "tab.set_notification_mode", "tab.set_notification_colors",
        "tab.set_category_filter", "configuration.set_show_disabled_rows", "configuration.set_mapping_display"}) {
        const QByteArray actionId(action);
        const bool deleting = actionId == "tab.delete";
        const bool clearing = actionId == "tab.clear";
        const bool removesData = deleting || clearing;
        const bool moving = actionId == "tab.move";
        const bool selecting = actionId == "tab.select";
        const bool settingHotkey = actionId == "tab.set_hotkey";
        const bool settingNotification = actionId == "tab.set_notification_mode";
        const bool settingNotificationColors = actionId == "tab.set_notification_colors";
        const bool categoryFilter = actionId == "tab.set_category_filter";
        const bool disabledVisibility = actionId == "configuration.set_show_disabled_rows";
        const bool mappingDisplay = actionId == "configuration.set_mapping_display";
        const bool includingCommon = actionId == "tab.set_common_inheritance";
        const bool collapsingCommon = actionId == "tab.set_common_collapsed";
        const bool commonFeature = actionId == "configuration.set_common_enabled";
        QJsonObject tabProperties{{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QString::fromLatin1(action)}}},
            {QStringLiteral("source_tab_ref"), reference}};
        QJsonArray tabRequired{QStringLiteral("action"), QStringLiteral("source_tab_ref")};
        if (moving || selecting) {
            tabProperties.insert(QStringLiteral("target_tab_ref"), reference);
            tabRequired.append(QStringLiteral("target_tab_ref"));
        }
        if (includingCommon || collapsingCommon || commonFeature) {
            const auto key = includingCommon ? QStringLiteral("include_common")
                : collapsingCommon ? QStringLiteral("common_collapsed") : QStringLiteral("common_feature_enabled");
            tabProperties.insert(key, QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}});
            tabRequired.append(key);
        }
        if (settingHotkey) {
            tabProperties.insert(QStringLiteral("tab_hotkey"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("maxLength"), 32767}});
            tabRequired.append(QStringLiteral("tab_hotkey"));
        }
        if (settingNotification) {
            tabProperties.insert(QStringLiteral("notification_mode"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("enum"), QJsonArray{0, 1, 2}}});
            tabRequired.append(QStringLiteral("notification_mode"));
        }
        if (mappingDisplay) {
            const auto field = QStringLiteral("mapping_display");
            const QJsonObject toggle{{QStringLiteral("type"), QStringLiteral("boolean")}};
            auto displaySchema = schema({{QStringLiteral("category_column"), toggle}, {QStringLiteral("notes"), toggle},
                {QStringLiteral("floating_column"), toggle}}, {});
            displaySchema.insert(QStringLiteral("minProperties"), 1);
            tabProperties.insert(field, displaySchema);
            tabRequired.append(field);
        }
        if (disabledVisibility) {
            const auto field = QStringLiteral("show_disabled_rows");
            tabProperties.insert(field, QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}});
            tabRequired.append(field);
        }
        if (categoryFilter) {
            const auto field = QStringLiteral("category_filter");
            tabProperties.insert(field, QJsonObject{{QStringLiteral("oneOf"), QJsonArray{
                QJsonObject{{QStringLiteral("const"), QStringLiteral("all")}},
                QJsonObject{{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("maxItems"), 100},
                    {QStringLiteral("uniqueItems"), true}, {QStringLiteral("items"), QJsonObject{
                        {QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 32767}}}}}}});
            tabRequired.append(field);
        }
        const QString fontField = QStringLiteral("notification_font_color");
        const QString backgroundField = QStringLiteral("notification_background_color");
        if (settingNotificationColors) {
            tabProperties.insert(fontField, QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("pattern"), QStringLiteral("^(default|#[0-9a-fA-F]{6})$")}});
            tabProperties.insert(backgroundField, QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("pattern"), QStringLiteral("^(default|#[0-9a-fA-F]{8})$")}});
        }
        auto tabSchema = schema(tabProperties, tabRequired);
        if (settingNotificationColors) {
            tabSchema.insert(QStringLiteral("anyOf"), QJsonArray{
                QJsonObject{{QStringLiteral("required"), QJsonArray{fontField}}},
                QJsonObject{{QStringLiteral("required"), QJsonArray{backgroundField}}}});
        }
        auto tabPreview = capability((actionId + ".preview").constData(), "qkm_preview_changes", Read | Configure, true, tabSchema);
        auto tabApply = capability((actionId + ".apply").constData(), "qkm_apply_changes", Read | Configure, false,
            removesData ? deleteApplySchema : commonFeature ? updateApplySchema : settingsApplySchema);
        const auto behavior = removesData ? QStringLiteral("explicit_delete_confirmation")
            : moving ? QStringLiteral("same_revision_normal_destination")
            : selecting ? QStringLiteral("same_revision_attached_destination_selection_only")
            : settingHotkey ? QStringLiteral("gui_hotkey_validation_and_shared_targets")
            : settingNotification ? QStringLiteral("tab_start_and_switch_notifications")
            : mappingDisplay || disabledVisibility ? QStringLiteral("all_mapping_tables_view_preference")
            : categoryFilter ? QStringLiteral("visible_category_column_view_only")
            : settingNotificationColors ? QStringLiteral("notification_colors_with_inherited_defaults")
            : includingCommon ? QStringLiteral("common_feature_must_be_enabled")
            : collapsingCommon ? QStringLiteral("inherited_common_separator_required")
            : commonFeature ? QStringLiteral("explicit_conflict_confirmation_if_needed")
            : actionId == "tab.copy" ? QStringLiteral("gui_copy_preserves_current_tab") : QStringLiteral("gui_default_name_and_activation");
        for (auto *item : {&tabPreview, &tabApply}) {
            QJsonArray limits{clearing || commonFeature || selecting || categoryFilter || disabledVisibility || mappingDisplay
                    ? QStringLiteral("current_attached_source_only") : QStringLiteral("current_attached_normal_source_only"),
                QStringLiteral("memory_only_no_save_or_start"), behavior,
                QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("no_open_editor_or_popup")};
            if (deleting) limits.append(QStringLiteral("last_normal_tab_protected"));
            if (clearing) limits.append(QStringLiteral("all_local_rows_including_hidden"));
            item->insert(QStringLiteral("limitations"), limits);
            item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        }
        tabPreview.insert(QStringLiteral("preview_ttl_ms"), double(MappingChangeStore::PreviewTtlMs));
        tabApply.insert(QStringLiteral("source_binding_result"), QStringLiteral("commit_snapshot_or_null"));
        capabilities.append(tabPreview);
        capabilities.append(tabApply);
    }
    capabilities.append(duplicatePreview);
    capabilities.append(duplicateApply);
    const QJsonObject macroText{{QStringLiteral("type"), QJsonArray{QStringLiteral("string"), QStringLiteral("null")}},
        {QStringLiteral("maxLength"), 32767}};
    const auto macroPlacement = schema({{QStringLiteral("position"), QJsonObject{{QStringLiteral("enum"),
        QJsonArray{QStringLiteral("above"), QStringLiteral("below")}}}},
        {QStringLiteral("anchor_name"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
            {QStringLiteral("minLength"), 1}, {QStringLiteral("maxLength"), 32767}}}},
        {QStringLiteral("position"), QStringLiteral("anchor_name")});
    const auto macroFields = schema({{QStringLiteral("catalog_revision"), revision},
        {QStringLiteral("scope"), QJsonObject{{QStringLiteral("enum"), QJsonArray{QStringLiteral("configuration"), QStringLiteral("universal")}}}},
        {QStringLiteral("name"), string(QStringLiteral("^[\\s\\S]+$"), 32767)},
        {QStringLiteral("content"), string(QStringLiteral("^[\\s\\S]+$"), QKeyMapperConstants::MAPPINGKEY_LINE_EDIT_MAX_LENGTH)},
        {QStringLiteral("category"), macroText}, {QStringLiteral("note"), macroText},
        {QStringLiteral("insert_at"), QJsonObject{{QStringLiteral("anyOf"), QJsonArray{macroPlacement,
            QJsonObject{{QStringLiteral("type"), QStringLiteral("null")}}}}}},
        {QStringLiteral("segment_comments"), QJsonObject{{QStringLiteral("type"), QJsonArray{QStringLiteral("array"), QStringLiteral("null")}},
            {QStringLiteral("minItems"), 1}, {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("maxLength"), 32767}}}}}},
        {QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("name"), QStringLiteral("content")});
    auto macroPreview = capability("macro.upsert.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("macro.upsert")}}},
            {QStringLiteral("macro"), macroFields}}, {QStringLiteral("action"), QStringLiteral("macro")}));
    auto macroApplySchema = settingsApplySchema;
    auto macroConfirmation = macroApplySchema.value(QStringLiteral("properties")).toObject();
    macroConfirmation.insert(QStringLiteral("confirm_overwrite"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}});
    macroApplySchema.insert(QStringLiteral("properties"), macroConfirmation);
    auto macroApply = capability("macro.upsert.apply", "qkm_apply_changes", Read | Configure, false, macroApplySchema);
    for (auto *item : {&macroPreview, &macroApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_macro_catalog"),
            QStringLiteral("insert_at_named_anchor_or_append_replace_in_place"), QStringLiteral("confirm_overwrite_for_existing_name"),
            QStringLiteral("extended_key_syntax_run_blocked"), QStringLiteral("one_explicit_comment_per_key_step"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(macroPreview);
    capabilities.append(macroApply);
    const auto deleteMacroFields = schema({{QStringLiteral("catalog_revision"), revision},
        {QStringLiteral("scope"), macroFields.value(QStringLiteral("properties")).toObject().value(QStringLiteral("scope"))},
        {QStringLiteral("names"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
            {QStringLiteral("minItems"), 1}, {QStringLiteral("maxItems"), 100}, {QStringLiteral("uniqueItems"), true},
            {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                {QStringLiteral("minLength"), 1}, {QStringLiteral("maxLength"), 32767}}}}}},
        {QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("names")});
    auto macroDeletePreview = capability("macro.delete.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("macro.delete")}}},
            {QStringLiteral("macro"), deleteMacroFields}}, {QStringLiteral("action"), QStringLiteral("macro")}));
    auto macroDeleteApply = capability("macro.delete.apply", "qkm_apply_changes", Read | Configure, false, deleteApplySchema);
    for (auto *item : {&macroDeletePreview, &macroDeleteApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_macro_catalog"),
            QStringLiteral("one_scope_exact_distinct_names"), QStringLiteral("existing_references_preserved"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(macroDeletePreview);
    capabilities.append(macroDeleteApply);
    const auto importMacroFields = schema({{QStringLiteral("catalog_revision"), revision},
        {QStringLiteral("scope"), macroFields.value(QStringLiteral("properties")).toObject().value(QStringLiteral("scope"))},
        {QStringLiteral("file_name"), string(QStringLiteral("^[^<>:\"/\\\\|?*]+\\.[iI][nN][iI]$"), 255)},
        {QStringLiteral("on_conflict"), QJsonObject{{QStringLiteral("enum"),
            QJsonArray{QStringLiteral("keep"), QStringLiteral("overwrite")}}}}},
        {QStringLiteral("catalog_revision"), QStringLiteral("scope"), QStringLiteral("file_name"), QStringLiteral("on_conflict")});
    auto macroImportPreview = capability("macro.import.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("macro.import")}}},
            {QStringLiteral("macro"), importMacroFields}}, {QStringLiteral("action"), QStringLiteral("macro")}));
    auto macroImportApply = capability("macro.import.apply", "qkm_apply_changes", Read | Configure, false, macroApplySchema);
    for (auto *item : {&macroImportPreview, &macroImportApply}) {
        item->insert(QStringLiteral("max_macros"), MaxMacroBackupEntries);
        item->insert(QStringLiteral("max_document_bytes"), MaxMacroBackupBytes);
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("sidecar_local_backup_directory"),
            QStringLiteral("current_loaded_macro_catalog"), QStringLiteral("one_scope_per_import"),
            QStringLiteral("extended_key_syntax_run_blocked"), QStringLiteral("confirm_overwrite_for_existing_name"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(macroImportPreview);
    capabilities.append(macroImportApply);
    auto insertModePreview = capability("general.set_table_insert_mode.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_table_insert_mode")}}},
            {QStringLiteral("source_tab_ref"), reference},
            {QStringLiteral("table_insert_mode"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("enum"), QJsonArray{0, 1}}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("table_insert_mode")}));
    auto insertModeApply = capability("general.set_table_insert_mode.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&insertModePreview, &insertModeApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("current_source_guard"), QStringLiteral("gui_insertion_default"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(insertModePreview);
    capabilities.append(insertModeApply);
    auto editTriggerPreview = capability("general.set_table_edit_trigger.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_table_edit_trigger")}}},
            {QStringLiteral("source_tab_ref"), reference},
            {QStringLiteral("table_edit_trigger"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("enum"), QJsonArray{0, 1}}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("table_edit_trigger")}));
    auto editTriggerApply = capability("general.set_table_edit_trigger.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&editTriggerPreview, &editTriggerApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("current_source_guard"), QStringLiteral("gui_inline_edit_trigger"),
            QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(editTriggerPreview);
    capabilities.append(editTriggerApply);
    auto windowDisplayModePreview = capability("configuration.set_window_display_mode.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.set_window_display_mode")}}},
            {QStringLiteral("source_tab_ref"), reference},
            {QStringLiteral("window_display_mode"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                {QStringLiteral("enum"), QJsonArray{0, 1, 2}}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("window_display_mode")}));
    auto windowDisplayModeApply = capability("configuration.set_window_display_mode.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&windowDisplayModePreview, &windowDisplayModeApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("current_loaded_configuration"),
            QStringLiteral("requires_editable_display_condition"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(windowDisplayModePreview);
    capabilities.append(windowDisplayModeApply);
    auto tableImportPreview = capability("table.import.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("table.import")}}},
            {QStringLiteral("source_tab_ref"), reference},
            {QStringLiteral("file_name"), string(QStringLiteral("^[^<>:\"/\\\\|?*]+\\.[iI][nN][iI]$"), 255)}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("file_name")}));
    auto tableImportApply = capability("table.import.apply", "qkm_apply_changes", Read | Configure, false, updateApplySchema);
    for (auto *item : {&tableImportPreview, &tableImportApply}) {
        item->insert(QStringLiteral("max_rows"), MaxTableBackupRows);
        item->insert(QStringLiteral("max_document_bytes"), MaxTableBackupBytes);
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("sidecar_local_backup_directory"),
            QStringLiteral("attached_source_tab"), QStringLiteral("append_at_end"),
            QStringLiteral("confirm_disabling_existing_rows"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(tableImportPreview);
    capabilities.append(tableImportApply);
    auto windowSizePreview = capability("general.set_save_window_size.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_save_window_size")}}},
            {QStringLiteral("source_tab_ref"), reference},
            {QStringLiteral("save_window_size"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("save_window_size")}));
    auto windowSizeApply = capability("general.set_save_window_size.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&windowSizePreview, &windowSizeApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("startup_window_size_restore_option"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(windowSizePreview);
    capabilities.append(windowSizeApply);
    auto splitterPreview = capability("general.set_save_splitter_position.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_save_splitter_position")}}},
            {QStringLiteral("source_tab_ref"), reference},
            {QStringLiteral("save_splitter_position"), QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")}}}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("save_splitter_position")}));
    auto splitterApply = capability("general.set_save_splitter_position.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&splitterPreview, &splitterApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("startup_splitter_position_restore_option"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_start")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(splitterPreview);
    capabilities.append(splitterApply);
    const auto &boundedInteger = CapabilitySchemaContext::boundedInteger;
    using namespace QKeyMapperConstants;
    const auto point = schema({{QStringLiteral("x"), boundedInteger(STARTUP_SPECIFY_POSITION_MIN_X, STARTUP_SPECIFY_POSITION_MAX_X)},
        {QStringLiteral("y"), boundedInteger(STARTUP_SPECIFY_POSITION_MIN_Y, STARTUP_SPECIFY_POSITION_MAX_Y)}},
        {QStringLiteral("x"), QStringLiteral("y")});
    auto startupPosition = schema({{QStringLiteral("mode"), boundedInteger(STARTUP_POSITION_MIN, STARTUP_POSITION_MAX)},
        {QStringLiteral("point"), point}}, {});
    startupPosition.insert(QStringLiteral("minProperties"), 1);
    startupPosition.insert(QStringLiteral("if"), QJsonObject{{QStringLiteral("required"),
        QJsonArray{QStringLiteral("mode"), QStringLiteral("point")}}});
    startupPosition.insert(QStringLiteral("then"), QJsonObject{{QStringLiteral("properties"),
        QJsonObject{{QStringLiteral("mode"), QJsonObject{{QStringLiteral("const"), STARTUP_POSITION_SPECIFY}}}}}});
    auto startupPreview = capability("general.set_startup_position.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("general.set_startup_position")}}},
            {QStringLiteral("source_tab_ref"), reference}, {QStringLiteral("startup_position"), startupPosition}},
            {QStringLiteral("action"), QStringLiteral("source_tab_ref"), QStringLiteral("startup_position")}));
    auto startupApply = capability("general.set_startup_position.apply", "qkm_apply_changes", Read | Configure, false, settingsApplySchema);
    for (auto *item : {&startupPreview, &startupApply}) {
        item->insert(QStringLiteral("limitations"), QJsonArray{QStringLiteral("application_preferences"),
            QStringLiteral("point_editable_in_specified_mode"), QStringLiteral("idle_after_completed_cleanup"),
            QStringLiteral("memory_only_no_save_or_move")});
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
    }
    capabilities.append(startupPreview);
    capabilities.append(startupApply);
    auto stage = capability("configuration.import.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.import")}}},
            {QStringLiteral("catalog_revision"), revision},
            {QStringLiteral("groups"), QJsonObject{{QStringLiteral("type"), QStringLiteral("array")},
                {QStringLiteral("minItems"), 1}, {QStringLiteral("maxItems"), MaxConfigurationBackupGroups},
                {QStringLiteral("uniqueItems"), true},
                {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("minLength"), 1}, {QStringLiteral("maxLength"), 32767}}}}},
            {QStringLiteral("file_name"), string(QStringLiteral("^[^<>:\"/\\\\|?*]+\\.[iI][nN][iI]$"), 255)},
            {QStringLiteral("on_conflict"), QJsonObject{{QStringLiteral("enum"),
                QJsonArray{QStringLiteral("keep"), QStringLiteral("overwrite")}}}}},
            {QStringLiteral("action"), QStringLiteral("catalog_revision"), QStringLiteral("groups"),
                QStringLiteral("file_name"), QStringLiteral("on_conflict")}));
    stage.insert(QStringLiteral("max_document_bytes"), MaxConfigurationBackupBytes);
    stage.insert(QStringLiteral("max_groups"), MaxConfigurationBackupGroups);
    const QJsonArray importLimits{QStringLiteral("ordinary_and_global_groups_in_app_assets_run_and_sendon_blocked"),
        QStringLiteral("idle_after_completed_cleanup"),
        QStringLiteral("reload_loaded_group_when_overwritten_clean"), QStringLiteral("same_name_merge_only_supplied_fields"),
        QStringLiteral("require_explicit_save_of_owned_draft")};
    auto stageApply = capability("configuration.import.apply", "qkm_apply_changes", Read | Configure, false, macroApplySchema);
    auto importSave = capability("configuration.save_import.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.save_import")}}},
            {QStringLiteral("import_draft_id"), identifierSchema}}, {QStringLiteral("action"), QStringLiteral("import_draft_id")}));
    auto saveImportSchema = settingsApplySchema;
    auto saveImportProperties = saveImportSchema.value(QStringLiteral("properties")).toObject();
    saveImportProperties.insert(QStringLiteral("confirm_scope"), QJsonObject{{QStringLiteral("const"), true}});
    saveImportSchema.insert(QStringLiteral("properties"), saveImportProperties);
    saveImportSchema.insert(QStringLiteral("required"), QJsonArray{QStringLiteral("preview_id"), QStringLiteral("confirm_scope")});
    auto importSaveApply = capability("configuration.save_import.apply", "qkm_apply_changes", Read | Configure, false, saveImportSchema);
    for (auto *item : {&stage, &stageApply, &importSave, &importSaveApply}) {
        item->insert(QStringLiteral("limitations"), importLimits);
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const auto groupName = string(QStringLiteral("^[^\\r\\n]+$"), 32767);
    auto moveOrder = capability("configuration.move.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.move")}}},
            {QStringLiteral("catalog_revision"), revision}, {QStringLiteral("group"), groupName},
            {QStringLiteral("target_group"), groupName}},
            {QStringLiteral("action"), QStringLiteral("catalog_revision"), QStringLiteral("group"), QStringLiteral("target_group")}));
    auto resetOrder = capability("configuration.reset_order.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.reset_order")}}},
            {QStringLiteral("catalog_revision"), revision}}, {QStringLiteral("action"), QStringLiteral("catalog_revision")}));
    auto moveOrderApply = capability("configuration.move.apply", "qkm_apply_changes", Read | Configure, false, saveImportSchema);
    auto resetOrderApply = capability("configuration.reset_order.apply", "qkm_apply_changes", Read | Configure, false, saveImportSchema);
    const QJsonArray orderLimits{QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("ordinary_groups_only"),
        QStringLiteral("write_only_configuration_order"), QStringLiteral("preserve_selected_configuration_and_drafts")};
    for (auto *item : {&moveOrder, &moveOrderApply, &resetOrder, &resetOrderApply}) {
        item->insert(QStringLiteral("limitations"), orderLimits);
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    auto removeConfiguration = capability("configuration.remove.preview", "qkm_preview_changes", Read | Configure, true,
        schema({{QStringLiteral("action"), QJsonObject{{QStringLiteral("const"), QStringLiteral("configuration.remove")}}},
            {QStringLiteral("catalog_revision"), revision}, {QStringLiteral("group"), groupName}},
            {QStringLiteral("action"), QStringLiteral("catalog_revision"), QStringLiteral("group")}));
    auto removeConfigurationApply = capability("configuration.remove.apply", "qkm_apply_changes", Read | Configure, false, deleteApplySchema);
    const QJsonArray removeLimits{QStringLiteral("idle_after_completed_cleanup"), QStringLiteral("ordinary_groups_clean_current_reloads_next"),
        QStringLiteral("preserve_selected_configuration_and_drafts")};
    for (auto *item : {&removeConfiguration, &removeConfigurationApply}) {
        item->insert(QStringLiteral("limitations"), removeLimits);
        item->insert(QStringLiteral("validation_budget_ms"), MappingChangeBudgetMs);
        capabilities.append(*item);
    }
    const CapabilitySchemaContext capabilityContext{revision, reference, identifierSchema,
        settingsApplySchema, macroApplySchema, deleteApplySchema, saveImportSchema, groupName};
    appendPreferencesAndIgnoreCapabilities(capabilities, capabilityContext);
    appendScaleGyroThresholdAndConfigLoadCapabilities(capabilities, standardMode, capabilityContext);
    capabilities.append(operation);
    return capabilities;
}

qint64 MappingChangeStore::now()
{
    if (!m_clock.isValid()) m_clock.start();
    return m_clock.elapsed();
}

bool MappingChangeStore::remember(const MappingChangePreview &preview, const QString &status,
    const QString &errorCode, const QString &message)
{
    QJsonObject value{{QStringLiteral("status"), status}, {QStringLiteral("persistence"), QStringLiteral("memory_only")}};
    if (preview.save) value.insert(QStringLiteral("target"), saveOperationTarget(preview));
    if (preview.removal) value.insert(QStringLiteral("target"), removalOperationTarget(preview));
    if (preview.update || preview.preferences || preview.macro || preview.ignoreRule || preview.configurationImport || preview.configurationList)
        value.insert(QStringLiteral("target"), preview.description.value(QStringLiteral("target")));
    if (!errorCode.isEmpty()) value.insert(QStringLiteral("error"), QJsonObject{
        {QStringLiteral("code"), errorCode}, {QStringLiteral("message"), message}});
    return remember(preview.owner, preview.id, std::move(value), preview.description.value(QStringLiteral("action")).toString());
}

bool MappingChangeStore::remember(const MappingChangeOwner &owner, const QString &id, QJsonObject value, const QString &action)
{
    if (!m_results.contains(id) && m_results.size() >= MaxResults) {
        auto oldest = m_results.end();
        for (auto it = m_results.begin(); it != m_results.end(); ++it) {
            if (!operationPending(it->value) && (oldest == m_results.end() || it->created < oldest->created))
                oldest = it;
        }
        if (oldest == m_results.end()) return false;
        m_results.erase(oldest);
    }
    const QString resolvedAction = !action.isEmpty() ? action : value.value(QStringLiteral("action")).toString();
    value.insert(QStringLiteral("operation_id"), id);
    value.insert(QStringLiteral("sampled_at_utc"), sampleTime());
    value.insert(QStringLiteral("result_known"), true);
    m_results.insert(id, {owner, std::move(value), now(), resolvedAction});
    return true;
}

MappingChangeStore::RunReservation MappingChangeStore::reserveStart(const MappingChangeOwner &owner,
    const QString &id, const QJsonObject &target)
{
    return reserveRun(owner, id, {{QStringLiteral("action"), QStringLiteral("mapping.start")},
        {QStringLiteral("status"), QStringLiteral("applying")}, {QStringLiteral("target"), target},
        {QStringLiteral("persistence"), QStringLiteral("memory_only")}});
}

MappingChangeStore::RunReservation MappingChangeStore::reserveStop(const MappingChangeOwner &owner,
    const QString &id, bool idle, bool initiated, bool cleanupObserved)
{
    QJsonObject value{{QStringLiteral("action"), QStringLiteral("mapping.stop")},
        {QStringLiteral("status"), idle ? QStringLiteral("already_idle") : QStringLiteral("waiting_cleanup")},
        {QStringLiteral("target"), QJsonObject{{QStringLiteral("instance_id"), owner.instance}}},
        {QStringLiteral("stop_initiated"), initiated},
        {QStringLiteral("stop_completion"), cleanupObserved ? QStringLiteral("observed") : QStringLiteral("unobserved")},
        {QStringLiteral("cleanup_timed_out"), false}, {QStringLiteral("persistence"), QStringLiteral("memory_only")}};
    if (!idle) value.insert(QStringLiteral("pending_steps"), QJsonArray{QStringLiteral("stop_cleanup")});
    return reserveRun(owner, id, std::move(value));
}

MappingChangeStore::RunReservation MappingChangeStore::reserveRun(const MappingChangeOwner &owner,
    const QString &id, QJsonObject value)
{
    prune();
    if (m_previews.contains(id) || m_results.contains(id)) return RunReservation::Conflict;
    return remember(owner, id, std::move(value)) ? RunReservation::Reserved : RunReservation::Full;
}

void MappingChangeStore::bindStop(const QString &id, quint64 generation, bool timedOut)
{
    const auto it = m_results.find(id);
    if (it == m_results.end() || it->value.value(QStringLiteral("status")) != QLatin1String("waiting_cleanup")) return;
    it->stopGeneration = generation;
    if (timedOut) updateStop(it.value(), false, true);
}

QList<MappingChangeStore::StopObservation> MappingChangeStore::observeStop(quint64 generation, bool completed, bool timedOut,
    quint64 completedRuntimeRevision, quint64 completedRunEpoch)
{
    QList<StopObservation> observed;
    if (generation == 0) return observed;
    for (auto it = m_results.begin(); it != m_results.end(); ++it) {
        if (it->stopGeneration == generation && it->value.value(QStringLiteral("status")) == QLatin1String("waiting_cleanup")) {
            updateStop(it.value(), completed, timedOut, completedRuntimeRevision, completedRunEpoch);
            observed.append({it.key(), it->owner, completed,
                it->value.value(QStringLiteral("cleanup_timed_out")).toBool(), generation});
        }
    }
    return observed;
}

bool MappingChangeStore::verifyCompletedStop(const MappingChangeOwner &owner, const QString &stopOperationId,
    bool currentIdle, quint64 currentCleanupGeneration, quint64 currentRuntimeRevision,
    quint64 currentRunEpoch, QString &errorOut)
{
    prune();
    const auto it = m_results.constFind(stopOperationId);
    if (it == m_results.constEnd() || !(it->owner == owner)
        || it->value.value(QStringLiteral("action")) != QLatin1String("mapping.stop")) {
        errorOut = QStringLiteral("The referenced after_stop_operation_id is unavailable, expired, or not a mapping.stop operation from this session.");
        return false;
    }
    const QString status = it->value.value(QStringLiteral("status")).toString();
    const QString completion = it->value.value(QStringLiteral("stop_completion")).toString();
    const bool timedOut = it->value.value(QStringLiteral("cleanup_timed_out")).toBool();
    if (status == QLatin1String("waiting_cleanup")) {
        errorOut = QStringLiteral("The referenced stop operation is still waiting for cleanup to complete.");
        return false;
    }
    if (timedOut) {
        errorOut = QStringLiteral("The referenced stop operation timed out during cleanup; late completion cannot authorize an abandoned edit. Obtain fresh user confirmation and re-query the current source.");
        return false;
    }
    if (status == QLatin1String("already_idle")) {
        errorOut = QStringLiteral("The referenced stop operation returned already_idle without observing a completed stop cleanup; after_stop_operation_id requires a completed, non-timed-out stop operation.");
        return false;
    }
    if (status != QLatin1String("completed") || completion != QLatin1String("observed") || it->stopGeneration == 0) {
        errorOut = QStringLiteral("The referenced stop operation did not observe a completed cleanup.");
        return false;
    }
    if (!currentIdle) {
        errorOut = QStringLiteral("Mapping is no longer idle after the referenced stop operation; wait for cleanup or obtain fresh confirmation.");
        return false;
    }
    if (it->stopGeneration != currentCleanupGeneration || it->completedRuntimeRevision != currentRuntimeRevision
        || it->completedRunEpoch != currentRunEpoch) {
        errorOut = QStringLiteral("Mapping activity occurred after the referenced stop operation; re-query the current source and obtain fresh confirmation.");
        return false;
    }
    return true;
}

void MappingChangeStore::updateStop(Operation &operation, bool completed, bool timedOut,
    quint64 completedRuntimeRevision, quint64 completedRunEpoch)
{
    auto &value = operation.value;
    value.insert(QStringLiteral("sampled_at_utc"), sampleTime());
    value.insert(QStringLiteral("cleanup_timed_out"), timedOut || value.value(QStringLiteral("cleanup_timed_out")).toBool());
    if (completed) {
        value.insert(QStringLiteral("status"), QStringLiteral("completed"));
        value.insert(QStringLiteral("stop_completion"), QStringLiteral("observed"));
        value.remove(QStringLiteral("error"));
        value.remove(QStringLiteral("pending_steps"));
        operation.completedRuntimeRevision = completedRuntimeRevision;
        operation.completedRunEpoch = completedRunEpoch;
        operation.created = now();
    } else if (timedOut) {
        value.insert(QStringLiteral("error"), QJsonObject{{QStringLiteral("code"), QStringLiteral("stop_timeout")},
            {QStringLiteral("message"), QStringLiteral("Stop cleanup is still pending.")}});
    }
}

void MappingChangeStore::prune()
{
    const qint64 tick = now();
    for (auto it = m_results.begin(); it != m_results.end();) {
        if (!operationPending(it->value) && tick - it->created >= ResultTtlMs)
            it = m_results.erase(it);
        else ++it;
    }
    for (auto it = m_previews.begin(); it != m_previews.end();) {
        if (tick - it->created >= PreviewTtlMs || (it->save && it->save->expiresAt.hasExpired())) {
            remember(it.value(), QStringLiteral("cancelled"), QStringLiteral("preview_expired"),
                QStringLiteral("Preview expired without applying any changes."));
            it = m_previews.erase(it);
        } else ++it;
    }
}

std::optional<MappingChangePreview> MappingChangeStore::create(const MappingChangeOwner &owner,
    const MappingAdditionArguments &arguments, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    prune();
    for (auto it = m_previews.begin(); it != m_previews.end();) {
        if (it->owner.instance == owner.instance && it->owner.pairId == owner.pairId) {
            remember(it.value(), QStringLiteral("cancelled"), QStringLiteral("preview_superseded"),
                QStringLiteral("A new preview replaced this client's earlier preview without applying it."));
            it = m_previews.erase(it);
        } else ++it;
    }
    if (m_previews.size() >= MaxPreviews) return std::nullopt;
    QString id;
    do { id = QUuid::createUuid().toString(QUuid::Id128); } while (m_previews.contains(id) || m_results.contains(id));
    MappingChangePreview preview{owner, arguments, description, id, now()};
    preview.preferencesRevision = preferencesRevision;
    preview.afterStopOperationId = afterStopOperationId;
    m_previews.insert(id, preview);
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createSave(const MappingChangeOwner &owner,
    const ConfigurationSaveBinding &binding, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    if (binding.settingName.isEmpty() || !isLowerHex(binding.revision, 64) || binding.context.isEmpty() || binding.scope.isEmpty()
        || binding.expiresAt.isForever() || binding.expiresAt.hasExpired() || binding.expiresAt.remainingTime() > PreviewTtlMs)
        return std::nullopt;
    auto preview = create(owner, MappingAdditionArguments(), description, preferencesRevision, afterStopOperationId);
    if (preview) {
        preview->save = binding;
        m_previews[preview->id] = *preview;
    }
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createRemoval(const MappingChangeOwner &owner,
    const MappingRemovalArguments &arguments, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    auto preview = create(owner, MappingAdditionArguments(), description, preferencesRevision, afterStopOperationId);
    if (preview) {
        preview->removal = arguments;
        m_previews[preview->id] = *preview;
    }
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createUpdate(const MappingChangeOwner &owner,
    const MappingUpdateArguments &arguments, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    auto preview = create(owner, MappingAdditionArguments(), description, preferencesRevision, afterStopOperationId);
    if (preview) { preview->update = arguments; m_previews[preview->id] = *preview; }
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createPreferences(const MappingChangeOwner &owner,
    const IbInputPreferencesArguments &arguments, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    auto preview = create(owner, MappingAdditionArguments(), description, preferencesRevision, afterStopOperationId);
    if (preview) { preview->preferences = arguments; m_previews[preview->id] = *preview; }
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createMacro(const MappingChangeOwner &owner,
    const MacroChangeArguments &arguments, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    auto preview = create(owner, MappingAdditionArguments(), description, preferencesRevision, afterStopOperationId);
    if (preview) { preview->macro = arguments; m_previews[preview->id] = *preview; }
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createIgnoreRule(const MappingChangeOwner &owner,
    const IgnoreRuleChangeArguments &arguments, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    auto preview = create(owner, MappingAdditionArguments(), description, preferencesRevision, afterStopOperationId);
    if (preview) { preview->ignoreRule = arguments; m_previews[preview->id] = *preview; }
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createConfigurationImport(const MappingChangeOwner &owner,
    const ConfigurationImportBinding &binding, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    if (!isLowerHex(binding.contextRevision, 64)) return std::nullopt;
    if (binding.draftId.isEmpty()) {
        if (!isLowerHex(binding.catalogRevision, 64) || binding.groups.isEmpty() || binding.groups.size() > MaxConfigurationBackupGroups
            || binding.document.isEmpty() || binding.document.size() > MaxConfigurationBackupBytes) return std::nullopt;
    } else {
        if (!isLowerHex(binding.draftId, 32) || !binding.catalogRevision.isEmpty() || !binding.groups.isEmpty()
            || !binding.document.isEmpty() || binding.overwrite) return std::nullopt;
        const auto draft = configurationImportDraft(owner, binding.draftId);
        if (!draft || draft->contextRevision != binding.contextRevision) return std::nullopt;
    }
    auto preview = create(owner, MappingAdditionArguments{}, description, preferencesRevision, afterStopOperationId);
    if (preview) {
        preview->configurationImport = binding;
        m_previews[preview->id] = *preview;
    }
    return preview;
}

std::optional<MappingChangePreview> MappingChangeStore::createConfigurationList(const MappingChangeOwner &owner,
    const ConfigurationListBinding &binding, const QJsonObject &description, const QString &preferencesRevision,
    const QString &afterStopOperationId)
{
    const bool targetMatches = binding.action == ConfigurationListAction::Move
        ? !binding.targetGroup.isEmpty() : binding.targetGroup.isEmpty();
    const bool needsGroup = !binding.reset() && !binding.loadsEmpty();
    if (!isLowerHex(binding.catalogRevision, 64) || !isLowerHex(binding.contextRevision, 64)
        || needsGroup == binding.group.isEmpty() || !targetMatches) return std::nullopt;
    auto preview = create(owner, MappingAdditionArguments{}, description, preferencesRevision, afterStopOperationId);
    if (preview) {
        preview->configurationList = binding;
        m_previews[preview->id] = *preview;
    }
    return preview;
}

bool MappingChangeStore::stageConfigurationImport(const MappingChangePreview &preview, QJsonObject result)
{
    if (!preview.configurationImport || !preview.configurationImport->draftId.isEmpty() || expired(preview)) return false;
    const auto operation = m_results.find(preview.id);
    if (operation == m_results.end() || !(operation->owner == preview.owner)
        || operation->value.value(QStringLiteral("status")) != QLatin1String("applying")) return false;
    operation->configurationImportDraft = preview.configurationImport;
    result.insert(QStringLiteral("draft_id"), preview.id);
    result.insert(QStringLiteral("draft_state"), QStringLiteral("pending"));
    finish(preview.owner, preview.id, QStringLiteral("applied"), result);
    return true;
}

std::optional<ConfigurationImportBinding> MappingChangeStore::configurationImportDraft(const MappingChangeOwner &owner, const QString &id)
{
    prune();
    const auto operation = m_results.constFind(id);
    if (operation == m_results.cend() || !(operation->owner == owner)) return std::nullopt;
    return operation->configurationImportDraft;
}

bool MappingChangeStore::releaseConfigurationImportDraft(const MappingChangeOwner &owner, const QString &id, const QString &state)
{
    const auto operation = m_results.find(id);
    if (operation == m_results.end() || !(operation->owner == owner)) return false;
    auto result = operation->value.value(QStringLiteral("result")).toObject();
    if (!operation->configurationImportDraft) return result.value(QStringLiteral("draft_state")) == state;
    operation->configurationImportDraft.reset();
    result.insert(QStringLiteral("draft_state"), state);
    operation->value.insert(QStringLiteral("result"), result);
    operation->value.insert(QStringLiteral("sampled_at_utc"), sampleTime());
    return true;
}

void MappingChangeStore::completeConfigurationImportSave(const MappingChangeOwner &owner, const QString &id)
{
    releaseConfigurationImportDraft(owner, id, QStringLiteral("saved"));
}

std::optional<MappingChangePreview> MappingChangeStore::begin(const MappingChangeOwner &owner, const QString &id)
{
    prune();
    const auto it = m_previews.find(id);
    if (it == m_previews.end() || !(it->owner == owner)) return std::nullopt;
    const auto preview = it.value();
    // Never accept work without retaining its result slot, or evict an in-flight operation.
    if (!remember(preview, QStringLiteral("applying"))) return std::nullopt;
    m_previews.erase(it);
    return preview;
}

void MappingChangeStore::finish(const MappingChangeOwner &owner, const QString &id, const QString &status,
    const QJsonObject &result, const QString &errorCode, const QString &message)
{
    const auto it = m_results.find(id);
    if (it == m_results.end() || !(it->owner == owner) || it->value.value(QStringLiteral("status")) != QStringLiteral("applying")) return;
    it->value.insert(QStringLiteral("status"), status);
    it->value.insert(QStringLiteral("result"), result);
    it->value.insert(QStringLiteral("sampled_at_utc"), sampleTime());
    if (!errorCode.isEmpty()) it->value.insert(QStringLiteral("error"), QJsonObject{
        {QStringLiteral("code"), errorCode}, {QStringLiteral("message"), message}});
    it->created = now();
    if (m_finishCallback) {
        const QString action = !it->action.isEmpty()
            ? it->action
            : result.value(QStringLiteral("action")).toString();
        m_finishCallback(owner, id, action, status, result, errorCode);
    }
}

bool MappingChangeStore::cancel(const MappingChangeOwner &owner, const QString &id)
{
    prune();
    const auto it = m_previews.find(id);
    if (it == m_previews.end()) return releaseConfigurationImportDraft(owner, id, QStringLiteral("cancelled"));
    if (!(it->owner == owner)) return false;
    remember(it.value(), QStringLiteral("cancelled"));
    m_previews.erase(it);
    return true;
}

QJsonObject MappingChangeStore::operation(const MappingChangeOwner &owner, const QString &id)
{
    prune();
    const auto result = m_results.constFind(id);
    if (result != m_results.constEnd() && result->owner == owner) {
        QJsonObject value = result->value;
        value.insert(QStringLiteral("query_sampled_at_utc"), sampleTime());
        value.insert(QStringLiteral("historical_result"), true);
        return value;
    }
    const auto preview = m_previews.constFind(id);
    if (preview != m_previews.constEnd() && preview->owner == owner) {
        qint64 remaining = PreviewTtlMs - (now() - preview->created);
        if (preview->save) remaining = qMin(remaining, preview->save->expiresAt.remainingTime());
        QJsonObject value{{QStringLiteral("operation_id"), id}, {QStringLiteral("status"), QStringLiteral("previewed")},
            {QStringLiteral("result_known"), true}, {QStringLiteral("sampled_at_utc"), sampleTime()},
            {QStringLiteral("remaining_ms"), double(qMax(qint64(0), remaining))}};
        if (preview->save) value.insert(QStringLiteral("target"), saveOperationTarget(*preview));
        if (preview->removal) value.insert(QStringLiteral("target"), removalOperationTarget(*preview));
        if (preview->macro || preview->ignoreRule || preview->configurationImport || preview->configurationList)
            value.insert(QStringLiteral("target"), preview->description.value(QStringLiteral("target")));
        return value;
    }
    return {{QStringLiteral("operation_id"), id}, {QStringLiteral("status"), QStringLiteral("unknown")},
        {QStringLiteral("result_known"), false}, {QStringLiteral("sampled_at_utc"), sampleTime()},
        {QStringLiteral("recovery"), QStringLiteral("Query current state and source; do not blindly repeat a write. Results are bounded and do not survive interface reset or process exit.")}};
}

static void recordTruncatedField(QJsonObject &truncatedFields, const QString &field, const BoundedAutomationText &bounded)
{
    if (!bounded.truncated) {
        return;
    }
    truncatedFields.insert(field, QJsonObject{
        {QStringLiteral("full_code_units"), bounded.fullCodeUnits},
        {QStringLiteral("returned_code_units"), int(bounded.value.size())},
        {QStringLiteral("full_sha256"), bounded.fullSha256}});
}

BoundedAutomationText boundAutomationText(const QString &text, int maxCodeUnits)
{
    if (maxCodeUnits <= 0 || text.size() <= maxCodeUnits) {
        return {text, false, int(text.size()), {}};
    }
    int limit = maxCodeUnits;
    if (limit > 0 && text.at(limit - 1).isHighSurrogate()) {
        --limit;
    }
    return {text.left(limit), true, int(text.size()),
        QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex())};
}

QJsonObject buildWindowMatchCriteriaFields(const QString &processName, int processMode,
    const QString &windowTitle, int titleMode, const QString &className, int classMode, int maxCodeUnits)
{
    const BoundedAutomationText boundedProcess = boundAutomationText(processName, maxCodeUnits);
    const BoundedAutomationText boundedTitle = boundAutomationText(windowTitle, maxCodeUnits);
    const BoundedAutomationText boundedClass = boundAutomationText(className, maxCodeUnits);
    QJsonObject truncatedFields;
    recordTruncatedField(truncatedFields, QStringLiteral("process_name"), boundedProcess);
    recordTruncatedField(truncatedFields, QStringLiteral("window_title"), boundedTitle);
    recordTruncatedField(truncatedFields, QStringLiteral("class_name"), boundedClass);
    return {{QStringLiteral("process_name"), boundedProcess.value},
        {QStringLiteral("process_match_mode"), processMode},
        {QStringLiteral("window_title"), boundedTitle.value},
        {QStringLiteral("window_title_match_mode"), titleMode},
        {QStringLiteral("class_name"), boundedClass.value},
        {QStringLiteral("class_name_match_mode"), classMode},
        {QStringLiteral("text_max_code_units"), maxCodeUnits},
        {QStringLiteral("text_truncated"), !truncatedFields.isEmpty()},
        {QStringLiteral("truncated_fields"), truncatedFields}};
}

QJsonObject buildWindowMatchCriteriaState(bool editable, const QString &processName, int processMode,
    const QString &windowTitle, int titleMode, const QString &className, int classMode,
    const QString &cachedProcess, const QString &cachedTitle, const QString &cachedClass, int maxCodeUnits)
{
    QJsonObject result = buildWindowMatchCriteriaFields(
        processName, processMode, windowTitle, titleMode, className, classMode, maxCodeUnits);
    const BoundedAutomationText boundedCachedProcess = boundAutomationText(cachedProcess, maxCodeUnits);
    const BoundedAutomationText boundedCachedTitle = boundAutomationText(cachedTitle, maxCodeUnits);
    const BoundedAutomationText boundedCachedClass = boundAutomationText(cachedClass, maxCodeUnits);
    QJsonObject truncatedFields = result.value(QStringLiteral("truncated_fields")).toObject();
    recordTruncatedField(truncatedFields, QStringLiteral("cached.file_name"), boundedCachedProcess);
    recordTruncatedField(truncatedFields, QStringLiteral("cached.window_title"), boundedCachedTitle);
    recordTruncatedField(truncatedFields, QStringLiteral("cached.class_name"), boundedCachedClass);
    result.insert(QStringLiteral("editable"), editable);
    result.insert(QStringLiteral("text_truncated"), !truncatedFields.isEmpty());
    result.insert(QStringLiteral("truncated_fields"), truncatedFields);
    result.insert(QStringLiteral("cached"), QJsonObject{
        {QStringLiteral("file_name"), boundedCachedProcess.value},
        {QStringLiteral("window_title"), boundedCachedTitle.value},
        {QStringLiteral("class_name"), boundedCachedClass.value}});
    return result;
}

void MappingChangeStore::clear() { m_previews.clear(); m_results.clear(); }

} // namespace QkmAutomation
