#include "qkm_mapping_help.h"
#include "qkm_demo_mode.h"
#include "qkm_device_observation.h"
#include "qkm_diagnostic_events.h"
#include "qkm_ipc_frame.h"
#include "qkm_local_listener.h"
#include "qkm_pair_store.h"
#include "qkm_target_display.h"
#include "qkm_target_prompt_frame.h"
#include "qkm_window_access.h"
#include "../qkeymapper_constants.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace QkmAutomation {
namespace {

QJsonArray topics()
{
    return {
        QStringLiteral("topics_index"),
        QStringLiteral("basic_mapping"),
        QStringLiteral("extended_syntax"),
        QStringLiteral("workflows_and_targets"),
        QStringLiteral("diagnostics_and_ibinput"),
        QStringLiteral("original_keys"),
        QStringLiteral("mapping_keys"),
    };
}

QJsonArray limitations()
{
    return {QStringLiteral("syntax_reference_not_full_mapping_validation"),
        QStringLiteral("key_names_do_not_prove_device_availability"), QStringLiteral("help_does_not_authorize_operations")};
}

QString currentExecutionMode()
{
    return configurationOnlyDemo() ? QStringLiteral("demo_configuration_only") : QStringLiteral("standard");
}

QJsonObject topicsIndexHelp()
{
    const QJsonArray catalog{
        QJsonObject{{QStringLiteral("id"), QStringLiteral("topics_index")},
            {QStringLiteral("summary"), QStringLiteral("Overview of all qkm_get_help topics, prerequisites and recommended MCP flow.")},
            {QStringLiteral("paginated"), false}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("basic_mapping")},
            {QStringLiteral("summary"), QStringLiteral("Basic A->B mapping syntax, wait/burst/repeat ranges and default values.")},
            {QStringLiteral("paginated"), false}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("extended_syntax")},
            {QStringLiteral("summary"), QStringLiteral("Extended key/sequence/macro/text/tab/overlay/gamepad syntax, send methods and MCP safety gates.")},
            {QStringLiteral("paginated"), true}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("workflows_and_targets")},
            {QStringLiteral("summary"), QStringLiteral("Multi-target discovery/import/binding, scopes, separate draft vs save transactions, run/stop chaining, safe window roles and demo differences.")},
            {QStringLiteral("paginated"), true}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("diagnostics_and_ibinput")},
            {QStringLiteral("summary"), QStringLiteral("On-demand diagnostic_events, external diagnostics snapshot, read-only device/backend observation and restricted qkm_probe_ibinput rules.")},
            {QStringLiteral("paginated"), true}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("original_keys")},
            {QStringLiteral("summary"), QStringLiteral("Paginated parser-valid original key names (case-sensitive).")},
            {QStringLiteral("paginated"), true}},
        QJsonObject{{QStringLiteral("id"), QStringLiteral("mapping_keys")},
            {QStringLiteral("summary"), QStringLiteral("Paginated parser-valid mapping key names (case-sensitive).")},
            {QStringLiteral("paginated"), true}},
    };
    return {
        {QStringLiteral("id"), QStringLiteral("topics_index")},
        {QStringLiteral("current_mode"), currentExecutionMode()},
        {QStringLiteral("prerequisites"), QJsonArray{
            QStringLiteral("connected"),
            QStringLiteral("bound_target_in_multi_target_mode"),
            QStringLiteral("read_scope")}},
        {QStringLiteral("topics"), catalog},
        {QStringLiteral("recommended_flow"), QJsonArray{
            QStringLiteral("1. Discover targets with qkm_list_targets (zero-arg multi-target) or register an explicit instance.json with qkm_import_target(discovery_file)."),
            QStringLiteral("2. Connect or pair with qkm_connect / qkm_request_pairing; in multi-target mode visually confirm via qkm_show_target_window and qkm_confirm_target_binding."),
            QStringLiteral("3. Inspect runtime surface with qkm_get_capabilities and qkm_get_state, then query fresh revisions/refs via qkm_query."),
            QStringLiteral("4. Run draft edits through qkm_preview_changes -> qkm_apply_changes (memory draft only, sets dirty=true)."),
            QStringLiteral("5. Persist separately with qkm_preview_changes(action=configuration.save, setting_name=...) -> qkm_apply_changes(preview_id=..., confirm_scope=true[, confirm_overwrite=true]).")}},
        {QStringLiteral("operation_discovery"), QStringLiteral("qkm_get_capabilities")},
    };
}

QJsonObject basicMappingHelp()
{
    using namespace QKeyMapperConstants;
    return {{QStringLiteral("id"), QStringLiteral("basic_mapping")},
        {QStringLiteral("example_syntax"), QJsonObject{{QStringLiteral("original_key"), QStringLiteral("A")},
            {QStringLiteral("mapping_key"), QStringLiteral("B")}}},
        {QStringLiteral("key_names"), QJsonObject{{QStringLiteral("original"), QStringLiteral("original_keys")},
            {QStringLiteral("mapping"), QStringLiteral("mapping_keys")}, {QStringLiteral("case_sensitive"), true}}},
        {QStringLiteral("combination_separator"), QStringLiteral("+")},
        {QStringLiteral("sequence_separator"), QString::fromUtf8(SEPARATOR_NEXTARROW)},
        {QStringLiteral("sequence_max_items_exclusive"), KEY_SEQUENCE_MAX},
        {QStringLiteral("wait"), QJsonObject{{QStringLiteral("unit"), QStringLiteral("ms")},
            {QStringLiteral("minimum"), MAPPING_WAITTIME_MIN}, {QStringLiteral("maximum"), MAPPING_WAITTIME_MAX},
            {QStringLiteral("suffix"), QString::fromUtf8(SEPARATOR_WAITTIME)}, {QStringLiteral("zero_omits_suffix"), true},
            {QStringLiteral("literal_suffix_minimum"), 1}}},
        {QStringLiteral("burst"), QJsonObject{{QStringLiteral("unit"), QStringLiteral("ms")},
            {QStringLiteral("minimum"), BURST_TIME_MIN}, {QStringLiteral("maximum"), BURST_TIME_MAX},
            {QStringLiteral("press_default"), BURST_PRESS_TIME_DEFAULT},
            {QStringLiteral("release_default"), BURST_RELEASE_TIME_DEFAULT},
            {QStringLiteral("requires"), QStringLiteral("burst_enabled")}}},
        {QStringLiteral("repeat"), QJsonObject{{QStringLiteral("modes"), QJsonObject{
            {QStringLiteral("none"), REPEAT_MODE_NONE}, {QStringLiteral("while_pressed"), REPEAT_MODE_BYKEY},
            {QStringLiteral("count"), REPEAT_MODE_BYTIMES}}},
            {QStringLiteral("count_minimum"), REPEAT_TIMES_MIN}, {QStringLiteral("count_maximum"), REPEAT_TIMES_MAX},
            {QStringLiteral("count_default"), REPEAT_TIMES_DEFAULT},
            {QStringLiteral("zero_count_meaning"), QStringLiteral("unlimited_in_count_mode")}}},
        {QStringLiteral("mcp_edit_requires"), QJsonArray{QStringLiteral("idle"), QStringLiteral("no_pending_input_cleanup"),
            QStringLiteral("current_target_validation"), QStringLiteral("configure_permission")}},
        {QStringLiteral("operation_discovery"), QStringLiteral("qkm_get_capabilities")}};
}

QJsonArray extendedSyntaxHelp()
{
    using namespace QKeyMapperConstants;
    const QString seqSep = QString::fromUtf8(SEPARATOR_NEXTARROW);
    const QString waitSuffix = QString::fromUtf8(SEPARATOR_WAITTIME);
    const QString mouseMovePrefix = QString::fromLatin1(MOUSE_MOVE_PREFIX);
    const QString mouseL = QString::fromLatin1(MOUSE_L_STR);
    const QString mouseR = QString::fromLatin1(MOUSE_R_STR);
    return {
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("sequences_and_repeat")},
            {QStringLiteral("sequence_separator"), seqSep},
            {QStringLiteral("sequence_max_items_exclusive"), KEY_SEQUENCE_MAX},
            {QStringLiteral("exclusive_upper_bound"), true},
            {QStringLiteral("wait_suffix"), waitSuffix},
            {QStringLiteral("wait_literal_range_ms"), QJsonArray{1, MAPPING_WAITTIME_MAX}},
            {QStringLiteral("pure_wait_example"), QString::fromLatin1(KEY_NONE_STR) + waitSuffix + QStringLiteral("200")},
            {QStringLiteral("repeat_block_syntax"), QString::fromLatin1(REPEAT_STR) + QStringLiteral("{A") + seqSep + QStringLiteral("B}x3")},
            {QStringLiteral("repeat_block_count_range"), QJsonArray{REPEAT_COUNT_MIN, REPEAT_COUNT_MAX}},
            {QStringLiteral("only_once_syntax"), QString::fromLatin1(ONLYONCE_STR) + QStringLiteral("{A}[xN]")},
            {QStringLiteral("wrapper_nesting_level_max"), WRAPPER_NESTING_LEVEL_MAX},
            {QStringLiteral("sequence_control_commands"), QJsonArray{
                QString::fromLatin1(KEYSEQUENCEBREAK_STR),
                QString::fromLatin1(KEYSEQUENCETOGGLE_STR),
                QString::fromLatin1(KEYSEQUENCEPAUSE_STR),
                QString::fromLatin1(KEYSEQUENCECONTINUE_STR)}},
            {QStringLiteral("targeted_sequence_control_example"), QString::fromLatin1(KEYSEQUENCEBREAK_STR) + QStringLiteral("(F3)")},
            {QStringLiteral("unlock_syntax"), QString::fromLatin1(UNLOCK_STR) + QStringLiteral("(Key)")},
            {QStringLiteral("note"), QStringLiteral("Expanded sequence item count must stay strictly below sequence_max_items_exclusive.")}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("macros_and_text")},
            {QStringLiteral("macro_syntax"), QString::fromLatin1(MACRO_STR) + QStringLiteral("(Name)[xN]")},
            {QStringLiteral("universal_macro_syntax"), QString::fromLatin1(UNIVERSAL_MACRO_STR) + QStringLiteral("(Name)[xN]")},
            {QStringLiteral("send_text_syntax"), QString::fromLatin1(SENDTEXT_STR) + QStringLiteral("(text)")},
            {QStringLiteral("paste_text_syntax"), QString::fromLatin1(PASTETEXT_STR) + QStringLiteral("(text)")},
            {QStringLiteral("paste_text_modes"), QJsonObject{
                {QStringLiteral("shift_insert"), PASTETEXT_MODE_SHIFTINSERT},
                {QStringLiteral("ctrl_v"), PASTETEXT_MODE_CTRLV}}},
            {QStringLiteral("note"), QStringLiteral("Valid syntax does not prove the referenced macro exists; verify with qkm_query(entity=macros).")}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("tabs_and_overlays")},
            {QStringLiteral("switch_tab_syntax"), QString::fromLatin1(SWITCHTAB_STR) + QStringLiteral("(TabName)")},
            {QStringLiteral("switch_tab_remember_syntax"), QString::fromUtf8(SWITCHTAB_SAVE_STR) + QStringLiteral("(TabName)")},
            {QStringLiteral("floating_button_commands"), QJsonArray{
                QString::fromLatin1(SHOWFBUTTON_STR) + QStringLiteral("(Key)"),
                QString::fromLatin1(HIDEFBUTTON_STR) + QStringLiteral("(Key)"),
                QString::fromLatin1(SHOWALLFBUTTONS_STR),
                QString::fromLatin1(HIDEALLFBUTTONS_STR)}},
            {QStringLiteral("vbutton_original_syntax"), QString::fromLatin1(VBUTTON_ORIKEY_STR) + QStringLiteral("{Name}")},
            {QStringLiteral("vbutton_panel_commands"), QJsonArray{
                QString::fromLatin1(SHOWVBUTTONPANEL_STR),
                QString::fromLatin1(HIDEVBUTTONPANEL_STR)}},
            {QStringLiteral("crosshair_prefix"), QString::fromLatin1(CROSSHAIR_PREFIX)},
            {QStringLiteral("crosshair_keys"), QJsonArray{
                QString::fromLatin1(CROSSHAIR_NORMAL_STR),
                QString::fromLatin1(CROSSHAIR_TYPEA_STR)}}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("mouse_and_gamepad")},
            {QStringLiteral("mouse_button_keys"), QJsonArray{
                mouseL, mouseR, QString::fromLatin1(MOUSE_M_STR),
                QString::fromLatin1(MOUSE_X1_STR), QString::fromLatin1(MOUSE_X2_STR)}},
            {QStringLiteral("mouse_wheel_keys"), QJsonArray{
                QString::fromLatin1(MOUSE_WHEEL_UP_STR), QString::fromLatin1(MOUSE_WHEEL_DOWN_STR),
                QString::fromLatin1(MOUSE_WHEEL_LEFT_STR), QString::fromLatin1(MOUSE_WHEEL_RIGHT_STR)}},
            {QStringLiteral("mouse_point_click"), QJsonObject{
                {QStringLiteral("button_prefixes"), QJsonArray{
                    mouseL, mouseR, QString::fromLatin1(MOUSE_M_STR),
                    QString::fromLatin1(MOUSE_X1_STR), QString::fromLatin1(MOUSE_X2_STR)}},
                {QStringLiteral("templates"), QJsonArray{
                    mouseL + QStringLiteral("(x,y)"),
                    mouseL + QStringLiteral(":W(x,y)"),
                    mouseL + QStringLiteral(":BG(x,y)")}},
                {QStringLiteral("examples"), QJsonArray{
                    mouseL + QStringLiteral("(100,200)"),
                    mouseR + QStringLiteral(":W(50,80)")}}}},
            {QStringLiteral("mouse_move"), QJsonObject{
                {QStringLiteral("prefix"), mouseMovePrefix},
                {QStringLiteral("templates"), QJsonArray{
                    mouseMovePrefix + QStringLiteral("(x,y)"),
                    mouseMovePrefix + QStringLiteral(":W(x,y)"),
                    mouseMovePrefix + QStringLiteral(":BG(x,y)"),
                    mouseMovePrefix + QStringLiteral(":R(dx,dy)")}},
                {QStringLiteral("examples"), QJsonArray{
                    mouseMovePrefix + QStringLiteral("(100,200)"),
                    mouseMovePrefix + QStringLiteral(":R(10,-5)")}}}},
            {QStringLiteral("mouse_position_keys"), QJsonArray{
                QString::fromLatin1(MOUSE_POS_SAVE_STR),
                QString::fromLatin1(MOUSE_POS_RESTORE_STR)}},
            {QStringLiteral("key2mouse_prefix"), QString::fromLatin1(KEY2MOUSE_PREFIX)},
            {QStringLiteral("key2mouse_keys"), QJsonArray{
                QString::fromLatin1(KEY2MOUSE_UP_STR), QString::fromLatin1(KEY2MOUSE_DOWN_STR),
                QString::fromLatin1(KEY2MOUSE_LEFT_STR), QString::fromLatin1(KEY2MOUSE_RIGHT_STR)}},
            {QStringLiteral("key2mouse_speed_override"), QJsonObject{
                {QStringLiteral("key"), QString::fromLatin1(KEY2MOUSE_SPEED_STR)},
                {QStringLiteral("range"), QJsonArray{MOUSE_SPEED_MIN, MOUSE_SPEED_MAX}},
                {QStringLiteral("templates"), QJsonArray{
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[speed]"),
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[x,y]"),
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[X=x,Y=y]"),
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[X=x]"),
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[Y=y]")}},
                {QStringLiteral("examples"), QJsonArray{
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[5]"),
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[8,4]"),
                    QString::fromLatin1(KEY2MOUSE_SPEED_STR) + QStringLiteral("[X=1]")}}}},
            {QStringLiteral("gyro2mouse_prefix"), QString::fromLatin1(GYRO2MOUSE_PREFIX)},
            {QStringLiteral("gyro2mouse_keys"), QJsonArray{
                QString::fromLatin1(GYRO2MOUSE_HOLD_KEY_STR), QString::fromLatin1(GYRO2MOUSE_MOVE_KEY_STR)}},
            {QStringLiteral("physical_gamepad_prefix"), QString::fromLatin1(JOY_KEY_PREFIX)},
            {QStringLiteral("player_suffix_range"), QStringLiteral("@0..@9")},
            {QStringLiteral("virtual_gamepad_prefix"), QString::fromLatin1(VJOY_KEY_PREFIX)},
            {QStringLiteral("mouse_to_vjoy_keys"), QJsonArray{
                QString::fromLatin1(VJOY_MOUSE2LS_STR),
                QString::fromLatin1(VJOY_MOUSE2RS_STR),
                QString::fromLatin1(MOUSE2VJOY_HOLD_KEY_STR),
                QString::fromLatin1(MOUSE2VJOY_SPEED_STR)}},
            {QStringLiteral("mouse2vjoy_speed_override"), QJsonObject{
                {QStringLiteral("key"), QString::fromLatin1(MOUSE2VJOY_SPEED_STR)},
                {QStringLiteral("range"), QJsonArray{VIRTUAL_JOYSTICK_SENSITIVITY_MIN, VIRTUAL_JOYSTICK_SENSITIVITY_MAX}},
                {QStringLiteral("templates"), QJsonArray{
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[sens]"),
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[x,y]"),
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[X=x,Y=y]"),
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[X=x]"),
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[Y=y]")}},
                {QStringLiteral("examples"), QJsonArray{
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[300]"),
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[400,200]"),
                    QString::fromLatin1(MOUSE2VJOY_SPEED_STR) + QStringLiteral("[Y=0]")}}}},
            {QStringLiteral("forza_auto_trigger_examples"), QJsonArray{
                QString::fromLatin1(VJOY_LT_BRAKE_STR) + QStringLiteral("[INIT=150,THR=1]"),
                QString::fromLatin1(VJOY_RT_ACCEL_STR) + QStringLiteral("[INIT=100,THR=7]")}},
            {QStringLiteral("manual_prerequisites"), QJsonArray{
                QStringLiteral("install_vigembus_driver_manually"),
                QStringLiteral("enable_virtual_gamepad_in_gui_manually")}}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("send_methods_and_triggers")},
            {QStringLiteral("send_methods"), QJsonObject{
                {QStringLiteral("send_input"), SENDMAPPINGKEY_METHOD_SENDINPUT},
                {QStringLiteral("send_message"), SENDMAPPINGKEY_METHOD_SENDMESSAGE},
                {QStringLiteral("faker_input"), SENDMAPPINGKEY_METHOD_FAKERINPUT},
                {QStringLiteral("ibinput"), SENDMAPPINGKEY_METHOD_IBINPUT}}},
            {QStringLiteral("send_timings"), QJsonObject{
                {QStringLiteral("normal"), SENDTIMING_NORMAL},
                {QStringLiteral("key_down"), SENDTIMING_KEYDOWN},
                {QStringLiteral("key_up"), SENDTIMING_KEYUP},
                {QStringLiteral("key_down_and_up"), SENDTIMING_KEYDOWN_AND_KEYUP},
                {QStringLiteral("normal_and_key_up"), SENDTIMING_NORMAL_AND_KEYUP}}},
            {QStringLiteral("original_triggers"), QJsonArray{
                QStringLiteral("normal"), QStringLiteral("long_press"), QStringLiteral("double_press")}},
            {QStringLiteral("trigger_duration_ms_range"), QJsonArray{PRESSTIME_MIN, PRESSTIME_MAX}},
            {QStringLiteral("trigger_duration_default_ms"), PRESSTIME_DEFAULT},
            {QStringLiteral("row_mode_flags"), QJsonArray{
                QStringLiteral("burst"), QStringLiteral("lock"), QStringLiteral("pass_through"),
                QStringLiteral("check_combo_order"), QStringLiteral("unbreakable"), QStringLiteral("sequence_hold_down")}}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("mcp_safety_gates")},
            {QStringLiteral("blocked_in_mcp_edit_and_import"), QJsonArray{
                QStringLiteral("Run(...) (direct or transitive via macro)"),
                QString::fromLatin1(SENDON_MAPPINGSTART_STR),
                QString::fromLatin1(SENDON_MAPPINGSTOP_STR),
                QString::fromLatin1(SENDON_SWITCHTAB_STR)}},
            {QStringLiteral("blocked_in_qkm_start_mapping"), QJsonArray{
                QStringLiteral("Run(...) (direct or transitive via macro)"),
                QString::fromLatin1(SENDON_MAPPINGSTART_STR),
                QString::fromLatin1(SENDON_MAPPINGSTOP_STR),
                QString::fromLatin1(SENDON_SWITCHTAB_STR),
                QStringLiteral("FakerInput"),
                QStringLiteral("auto_match_foreground"),
                QStringLiteral("system_filter_keys_changes")}},
            {QStringLiteral("override_flags_supported"), false},
            {QStringLiteral("strict_mapping_code"), QJsonObject{
                {QStringLiteral("action"), QStringLiteral("mapping.apply_mapping_code")},
                {QStringLiteral("preserves_disabled_unless_conflict"), true},
                {QStringLiteral("rejects_run_and_sendon"), true}}},
            {QStringLiteral("apply_confirmation_flags"), QJsonArray{
                QStringLiteral("confirm_conflicts"),
                QStringLiteral("confirm_scope"),
                QStringLiteral("confirm_overwrite"),
                QStringLiteral("confirm_delete")}}},
    };
}

QJsonArray workflowsAndTargetsHelp()
{
    return {
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("multi_target_and_binding")},
            {QStringLiteral("zero_arg_discovery"), QJsonObject{
                {QStringLiteral("tool"), QStringLiteral("qkm_list_targets")},
                {QStringLiteral("requires_path"), false}}},
            {QStringLiteral("explicit_import"), QJsonObject{
                {QStringLiteral("tool"), QStringLiteral("qkm_import_target")},
                {QStringLiteral("required_argument"), QStringLiteral("discovery_file")}}},
            {QStringLiteral("display_and_confirm_tools"), QJsonArray{
                QStringLiteral("qkm_show_target_window"),
                QStringLiteral("qkm_observe_target_window"),
                QStringLiteral("qkm_confirm_target_binding")}},
            {QStringLiteral("required_scopes"), int(Read | ShowWindows)},
            {QStringLiteral("display_ttl_ms"), TargetDisplayController::DefaultTtlMs},
            {QStringLiteral("prompt_frame"), QJsonObject{
                {QStringLiteral("color"), QString::fromLatin1(TargetPromptFrame::BorderColorHex)},
                {QStringLiteral("border_width_logical_px"), TargetPromptFrame::BorderWidthLogicalPx},
                {QStringLiteral("blink_interval_ms"), TargetPromptFrame::BlinkIntervalMs},
                {QStringLiteral("click_through"), true}}},
            {QStringLiteral("confirm_actions"), QJsonArray{
                QStringLiteral("confirm"), QStringLiteral("deny"), QStringLiteral("cancel")}},
            {QStringLiteral("show_window_purposes"), QJsonArray{
                QStringLiteral("confirm_binding"), QStringLiteral("show_only")}},
            {QStringLiteral("show_only_note"), QStringLiteral("show_only is restricted to already-bound targets, skips the 5-minute prompt frame, and requires explicit target_id when a pending target switch is also active.")},
            {QStringLiteral("cancel_display_note"), QStringLiteral("Cancelling an active prompt frame on a bound target requires explicit target_id and display_id when no pending switch is active, and preserves the existing binding.")},
            {QStringLiteral("switch_invalidates_stale_previews"), true}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("permissions_and_pairing")},
            {QStringLiteral("scopes"), QJsonObject{
                {QStringLiteral("read"), int(Read)},
                {QStringLiteral("configure"), int(Configure)},
                {QStringLiteral("run_mapping"), int(RunMapping)},
                {QStringLiteral("show_windows"), int(ShowWindows)},
                {QStringLiteral("capture_windows"), int(CaptureWindows)}}},
            {QStringLiteral("pairing_approval_timeout_ms"), PairingApprovalTimeoutMs},
            {QStringLiteral("window_permission_upgrade"), QStringLiteral("increments_permission_epoch_and_disconnects_reconnect_required")},
            {QStringLiteral("revocation"), QStringLiteral("invalidates_credentials_immediately")}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("edit_and_save_lifecycle")},
            {QStringLiteral("separate_transactions_required"), true},
            {QStringLiteral("draft_edit_transaction"), QJsonObject{
                {QStringLiteral("steps"), QJsonArray{
                    QStringLiteral("qkm_query for fresh catalog_revision, source_revision, source_tab_ref or source_ref"),
                    QStringLiteral("qkm_preview_changes -> edit preview_id (optional after_stop_operation_id when chaining after a verified stop)"),
                    QStringLiteral("qkm_apply_changes(preview_id, required confirmation flags)")}},
                {QStringLiteral("persistence"), QStringLiteral("memory_draft_only_sets_dirty")}}},
            {QStringLiteral("save_transaction"), QJsonObject{
                {QStringLiteral("steps"), QJsonArray{
                    QStringLiteral("qkm_preview_changes(action=configuration.save, setting_name=...) -> separate save preview_id"),
                    QStringLiteral("review full save scope and overwrite status"),
                    QStringLiteral("qkm_apply_changes(preview_id=save_preview_id, confirm_scope=true[, confirm_overwrite=true])")}},
                {QStringLiteral("required_apply_arguments"), QJsonArray{
                    QStringLiteral("preview_id"), QStringLiteral("confirm_scope=true")}},
                {QStringLiteral("persistence"), QStringLiteral("writes_keymapdata_ini_and_reloads")}}},
            {QStringLiteral("recovery_and_cancel"), QJsonObject{
                {QStringLiteral("after_disconnect"), QStringLiteral("qkm_get_operation")},
                {QStringLiteral("discard_unapplied_preview"), QStringLiteral("qkm_cancel_changes")}}},
            {QStringLiteral("gui_only_interactive_helpers"), QJsonObject{
                {QStringLiteral("scope"), QStringLiteral("INPUT-001")},
                {QStringLiteral("dialogs"), QJsonArray{
                    QStringLiteral("QKeyRecord"),
                    QStringLiteral("QMappingSequenceEdit"),
                    QStringLiteral("QPointPickerDialog")}},
                {QStringLiteral("mcp_boundary"), QStringLiteral("declarative_mapping_and_macro_apis_cover_supported_persistent_outputs_without_simulating_interactive_capture")}}}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("run_and_stop_lifecycle")},
            {QStringLiteral("start_tool"), QJsonObject{
                {QStringLiteral("tool"), QStringLiteral("qkm_start_mapping")},
                {QStringLiteral("save_policy"), QStringLiteral("start_only")},
                {QStringLiteral("required_scopes"), int(Read | RunMapping)}}},
            {QStringLiteral("wait_tool"), QJsonObject{
                {QStringLiteral("tool"), QStringLiteral("qkm_wait_state")},
                {QStringLiteral("conditions"), QJsonArray{
                    QStringLiteral("monitoring_enabled"),
                    QStringLiteral("mapping_active"),
                    QStringLiteral("stopped_and_quiescent")}},
                {QStringLiteral("timeout_ms_range"), QJsonArray{100, 5000}}}},
            {QStringLiteral("stop_tool"), QJsonObject{
                {QStringLiteral("tool"), QStringLiteral("qkm_stop_mapping")},
                {QStringLiteral("required_arguments"), QJsonArray{
                    QStringLiteral("instance"), QStringLiteral("request_id")}},
                {QStringLiteral("required_scopes"), int(Read | RunMapping)},
                {QStringLiteral("returns_operation_id_from"), QStringLiteral("request_id")},
                {QStringLiteral("eligible_states"), QJsonArray{
                    QStringLiteral("stable_unmatched_monitoring"),
                    QStringLiteral("mcp_started_matched_mapping")}},
                {QStringLiteral("manual_stop_note"), QStringLiteral("Manually stopping user-started or auto-started global or matched mapping into idle allows MCP to preview, apply, and save QKeyMapperGlobalSetting.")}}},
            {QStringLiteral("post_stop_preview_chaining"), QJsonObject{
                {QStringLiteral("consumer_tool"), QStringLiteral("qkm_preview_changes")},
                {QStringLiteral("argument"), QStringLiteral("after_stop_operation_id")},
                {QStringLiteral("value_source"), QStringLiteral("operation_id_from_qkm_stop_mapping")},
                {QStringLiteral("requirements"), QJsonArray{
                    QStringLiteral("same_session_owner_instance_pair_permission_epoch"),
                    QStringLiteral("retained_mapping_stop_operation"),
                    QStringLiteral("status_completed_and_stop_completion_observed_not_already_idle"),
                    QStringLiteral("cleanup_timed_out_false"),
                    QStringLiteral("product_still_idle_and_no_subsequent_mapping_activity")}}}},
            {QStringLiteral("runtime_window_geometry_note"), QStringLiteral("general.set_window_geometry omits source_tab_ref while monitoring or active.")}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("window_observation_and_capture")},
            {QStringLiteral("default_query_roles"), QJsonArray{
                QStringLiteral("main"), QStringLiteral("item_setup")}},
            {QStringLiteral("explicit_settings_window_roles"), supportedSettingsWindowRoles()},
            {QStringLiteral("excluded_window_roles"), QJsonArray{
                QStringLiteral("mcp_control"), QStringLiteral("native_file_or_color_dialogs")}},
            {QStringLiteral("tools"), QJsonArray{
                QStringLiteral("qkm_query(entity=windows)"),
                QStringLiteral("qkm_open_mapping_editor"),
                QStringLiteral("qkm_close_mapping_editor"),
                QStringLiteral("qkm_open_mapping_settings"),
                QStringLiteral("qkm_close_mapping_settings"),
                QStringLiteral("qkm_capture_window")}},
            {QStringLiteral("capture_required_scopes"), int(Read | CaptureWindows)}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("demo_mode_differences")},
            {QStringLiteral("current_mode"), currentExecutionMode()},
            {QStringLiteral("demo_allowed_scopes"), int(Read | Configure | ShowWindows | CaptureWindows)},
            {QStringLiteral("demo_policy"), configurationOnlyPolicy()},
            {QStringLiteral("configuration_save_in_demo"), QStringLiteral("allowed_with_configure_scope_writes_isolated_demo_instance_ini")},
            {QStringLiteral("unavailable_in_demo"), QJsonArray{
                QStringLiteral("qkm_start_mapping"),
                QStringLiteral("qkm_stop_mapping"),
                QStringLiteral("qkm_probe_ibinput")}}},
    };
}

QJsonArray diagnosticsAndIbInputHelp()
{
    return {
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("diagnostic_events")},
            {QStringLiteral("tool"), QStringLiteral("qkm_query")},
            {QStringLiteral("entity"), QStringLiteral("diagnostic_events")},
            {QStringLiteral("required_scopes"), int(Read)},
            {QStringLiteral("ring_buffer_capacity"), DiagnosticEventLog::DefaultCapacity},
            {QStringLiteral("limit_range"), QJsonArray{1, DiagnosticEventLog::MaxLimit}},
            {QStringLiteral("categories"), QJsonArray{
                QStringLiteral("mapping_run"), QStringLiteral("mapping_change"),
                QStringLiteral("diagnostics"), QStringLiteral("ibinput"), QStringLiteral("mcp_session")}},
            {QStringLiteral("pagination"), QStringLiteral("use since_seq and next_since_seq; offset is disallowed")},
            {QStringLiteral("privacy_and_isolation"), QJsonArray{
                QStringLiteral("no_host_absolute_paths"),
                QStringLiteral("operation_id_scoped_to_instance_pair_and_permission_epoch")}}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("external_diagnostics")},
            {QStringLiteral("tool"), QStringLiteral("qkm_query")},
            {QStringLiteral("entity"), QStringLiteral("diagnostics")},
            {QStringLiteral("required_scopes"), int(Read)},
            {QStringLiteral("default_limit"), DiagnosticArtifactScanResult::DefaultLimit},
            {QStringLiteral("limit_range"), QJsonArray{1, DiagnosticArtifactScanResult::MaxLimit}},
            {QStringLiteral("offset_disallowed"), true},
            {QStringLiteral("includes"), QJsonArray{
                QStringLiteral("lock_free_heartbeats(ui,hook,worker,interception)"),
                QStringLiteral("crash_reporter_liveness"),
                QStringLiteral("handle_bound_QKM_Diag_v1_artifact_scan"),
                QStringLiteral("passive_ibinput_driver_observation")}},
            {QStringLiteral("no_host_absolute_paths"), true}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("ibinput_probe")},
            {QStringLiteral("tool"), QStringLiteral("qkm_probe_ibinput")},
            {QStringLiteral("required_scopes"), int(Read | RunMapping)},
            {QStringLiteral("standard_mode_only"), true},
            {QStringLiteral("current_mode"), currentExecutionMode()},
            {QStringLiteral("prerequisites"), QJsonArray{
                QStringLiteral("product_idle_KEYMAP_IDLE"),
                QStringLiteral("stop_cleanup_completed"),
                QStringLiteral("no_other_active_ibinput_probe_or_connection_check"),
                QStringLiteral("no_incomplete_ibinput_release")}},
            {QStringLiteral("modes"), QJsonObject{
                {QStringLiteral("connection_check"), QStringLiteral("default; temporary connect and disconnect with zero input sent")},
                {QStringLiteral("probe_send"), QStringLiteral("requires payload=mouse_move_zero and confirm_probe_send=true; rejects logitech_legacy; submits a real fixed (0,0) relative mouse report to the active driver; always cleans up via IbSendDestroy; reception_verified=false")}}},
            {QStringLiteral("submits_real_driver_report_on_probe_send"), true},
            {QStringLiteral("mutates_preferences_or_dirty"), false},
            {QStringLiteral("timeouts_ms"), QJsonObject{
                {QStringLiteral("product_deadline"), 10000},
                {QStringLiteral("bridge_transport"), 15000}}}},
        QJsonObject{
            {QStringLiteral("id"), QStringLiteral("device_and_backend_observation")},
            {QStringLiteral("tool"), QStringLiteral("qkm_query")},
            {QStringLiteral("entity"), QStringLiteral("devices")},
            {QStringLiteral("required_scopes"), int(Read)},
            {QStringLiteral("extra_arguments_disallowed"), true},
            {QStringLiteral("max_snapshot_bytes"), MaxDevicesSnapshotBytes},
            {QStringLiteral("max_gamepads"), MaxObservedGamepads},
            {QStringLiteral("sections"), QJsonArray{
                QStringLiteral("gamepads"),
                QStringLiteral("virtual_backends"),
                QStringLiteral("interception")}},
            {QStringLiteral("standard_mode_probes"), QJsonArray{
                QStringLiteral("read_only_setupdi_driver_install_checks_for_vigem_and_fakerinput"),
                QStringLiteral("read_only_keyboard_sys_file_version_check_for_interception"),
                QStringLiteral("already_initialized_qjoysticks_and_cached_interception_device_lists_only")}},
            {QStringLiteral("demo_mode_behavior"), QStringLiteral("skips_all_hardware_sdl_setupdi_and_file_version_probes_returns_memory_config_only")},
            {QStringLiteral("privacy"), QJsonArray{
                QStringLiteral("gamepad_serial_and_raw_name_redacted_to_has_serial_and_has_name"),
                QStringLiteral("interception_raw_os_and_usb_labels_omitted_static_usb_ids_catalog_only"),
                QStringLiteral("interception_hardware_model_id_whitelist_only_no_cross_session_hash"),
                QStringLiteral("gamepad_counts_report_known_vigem_blacklist_vs_non_blacklisted_only")}},
            {QStringLiteral("gui_only_actions"), QJsonArray{
                QStringLiteral("auto_startup_schtasks"),
                QStringLiteral("online_update_check"),
                QStringLiteral("driver_install_or_uninstall"),
                QStringLiteral("vigem_virtual_gamepad_hotplug"),
                QStringLiteral("interception_enable_or_device_disable"),
                QStringLiteral("fakerinput_mapping_start")}}},
    };
}

} // namespace

QJsonObject mappingHelpCapability()
{
    return {{QStringLiteral("id"), QStringLiteral("help.read")},
        {QStringLiteral("method"), QStringLiteral("qkm_get_help")},
        {QStringLiteral("required_scopes"), int(Read)}, {QStringLiteral("read_only"), true},
        {QStringLiteral("arguments_schema"), QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
            {QStringLiteral("additionalProperties"), false}, {QStringLiteral("required"), QJsonArray{QStringLiteral("topic")}},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("topic"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                    {QStringLiteral("enum"), topics()}}},
                {QStringLiteral("offset"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                    {QStringLiteral("minimum"), 0}, {QStringLiteral("maximum"), 2147483647}}},
                {QStringLiteral("limit"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                    {QStringLiteral("minimum"), 1}, {QStringLiteral("maximum"), 100}}}}}}},
        {QStringLiteral("limitations"), limitations()}};
}

MappingHelpResult queryMappingHelp(const QJsonObject &arguments,
    const QStringList &originalKeys, const QStringList &mappingKeys)
{
    const auto fail = [](const char *code, const char *message) {
        return MappingHelpResult{{}, QString::fromLatin1(code), QString::fromLatin1(message)};
    };
    const QSet<QString> allowed{QStringLiteral("topic"), QStringLiteral("offset"), QStringLiteral("limit")};
    for (auto it = arguments.constBegin(); it != arguments.constEnd(); ++it) {
        if (!allowed.contains(it.key())) return fail("invalid_arguments", "Unknown help argument.");
    }
    const auto integer = [&](const QString &name, int fallback, int minimum, int maximum, int &out) {
        const QJsonValue value = arguments.value(name);
        if (value.isUndefined()) { out = fallback; return true; }
        if (!value.isDouble()) return false;
        const double number = value.toDouble();
        if (!(number >= minimum && number <= maximum)) return false;
        out = static_cast<int>(number);
        return number == out;
    };
    const auto topicValue = arguments.value(QStringLiteral("topic"));
    int offset = 0, limit = 50;
    if (!topicValue.isString() || !integer(QStringLiteral("offset"), 0, 0, 2147483647, offset)
        || !integer(QStringLiteral("limit"), 50, 1, 100, limit))
        return fail("invalid_arguments", "Invalid help topic, offset or limit type/range.");
    if (!topics().contains(topicValue)) return fail("unsupported_query", "Unsupported help topic.");
    const QString topic = topicValue.toString();
    QJsonArray items;
    int total = 1;
    const auto sliceArray = [&](const QJsonArray &source) {
        total = int(source.size());
        for (int i = offset; i < total && i - offset < limit; ++i) items.append(source.at(i));
    };
    if (topic == QStringLiteral("topics_index")) {
        if (offset == 0) items.append(topicsIndexHelp());
    } else if (topic == QStringLiteral("basic_mapping")) {
        if (offset == 0) items.append(basicMappingHelp());
    } else if (topic == QStringLiteral("extended_syntax")) {
        sliceArray(extendedSyntaxHelp());
    } else if (topic == QStringLiteral("workflows_and_targets")) {
        sliceArray(workflowsAndTargetsHelp());
    } else if (topic == QStringLiteral("diagnostics_and_ibinput")) {
        sliceArray(diagnosticsAndIbInputHelp());
    } else {
        QStringList keys = topic == QStringLiteral("original_keys") ? originalKeys : mappingKeys;
        keys.removeAll(QString());
        keys.removeDuplicates();
        keys.sort(Qt::CaseSensitive);
        if (keys.isEmpty()) return fail("context_busy", "Parser key names are not initialized.");
        total = int(keys.size());
        for (int i = offset; i < total && i - offset < limit; ++i) items.append(keys.at(i));
    }
    if (offset > total) return fail("invalid_arguments", "Help offset exceeds the topic size.");
    const int next = offset + int(items.size());
    QJsonObject page{{QStringLiteral("schema_version"), 1}, {QStringLiteral("topic"), topic},
        {QStringLiteral("reference_scope"), QStringLiteral("parser_help_only")}, {QStringLiteral("total"), total},
        {QStringLiteral("offset"), offset}, {QStringLiteral("items"), items},
        {QStringLiteral("next_offset"), next < total ? QJsonValue(next) : QJsonValue(QJsonValue::Null)},
        {QStringLiteral("limitations"), limitations()}};
    if (QJsonDocument(page).toJson(QJsonDocument::Compact).size() > MaxFramePayload - 256)
        return fail("result_too_large", "Help page exceeds the response limit; request fewer items.");
    return {page, {}, {}};
}

} // namespace QkmAutomation
