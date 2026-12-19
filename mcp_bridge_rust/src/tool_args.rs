use qkeymapper_mcp_rust::native::valid_macro_backup_name;
use qkeymapper_mcp_rust::state_wait::StateWait;
use qkeymapper_mcp_rust::wire::{InvalidMessage, Object, decimal, hex_bytes};
use serde::{Deserialize, Serialize, de::DeserializeOwned};
use serde_json::Value;

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum Topic {
    TopicsIndex,
    BasicMapping,
    ExtendedSyntax,
    WorkflowsAndTargets,
    DiagnosticsAndIbinput,
    OriginalKeys,
    MappingKeys,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum Entity {
    Configurations,
    Tabs,
    MappingSources,
    Mappings,
    Windows,
    DemoContext,
    Macros,
    IgnoreRules,
    DiagnosticEvents,
    Diagnostics,
    Devices,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum DiagnosticCategory {
    MappingRun,
    MappingChange,
    Diagnostics,
    Ibinput,
    McpSession,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum IbInputProbeMode {
    ConnectionCheck,
    ProbeSend,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum IbInputProbeBackend {
    Preferred,
    LogitechGhub,
    LogitechLegacy,
    Razer,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum ConfirmBindingAction {
    Confirm,
    Deny,
    Cancel,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum ShowTargetPurpose {
    ConfirmBinding,
    ShowOnly,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct OptionalTargetId {
    #[serde(skip_serializing_if = "Option::is_none")]
    target_id: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ShowTargetWindowArgs {
    #[serde(skip_serializing_if = "Option::is_none")]
    target_id: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    purpose: Option<ShowTargetPurpose>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ImportTargetArgs {
    discovery_file: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    executable: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ObserveTargetWindowArgs {
    #[serde(skip_serializing_if = "Option::is_none")]
    target_id: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    display_id: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ConfirmTargetBindingArgs {
    action: ConfirmBindingAction,
    #[serde(skip_serializing_if = "Option::is_none")]
    target_id: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    display_id: Option<String>,
}

fn single_line_path(value: &str) -> bool {
    !value.is_empty()
        && value.chars().count() <= 32_768
        && !value.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
}

#[derive(Default, Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum SettingsRole {
    #[default]
    MappingAdvanced,
    IbinputSettings,
    GeneralAdvanced,
    MacroList,
    IgnoreRules,
    TableSetup,
    TrayIconSelect,
    NotificationSetup,
    #[serde(rename = "vbutton_panel_setup")]
    VbuttonPanelSetup,
    #[serde(rename = "gyro2mouse_options")]
    Gyro2mouseOptions,
    MappingSequenceEdit,
    FloatingWindowSetup,
}

impl SettingsRole {
    fn is_default(&self) -> bool {
        matches!(self, Self::MappingAdvanced)
    }
}

#[derive(Deserialize, Serialize, Clone, Copy, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
enum MainSettingTab {
    #[serde(rename = "windowinfo")]
    Windowinfo,
    General,
    Mapping,
    VirtualGamepad,
    #[serde(rename = "gyro2mouse")]
    Gyro2mouse,
    MultiInput,
    Forza,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum CaptureRole {
    Main,
    ItemSetup,
    MappingAdvanced,
    IbinputSettings,
    GeneralAdvanced,
    MacroList,
    IgnoreRules,
    TableSetup,
    TrayIconSelect,
    NotificationSetup,
    #[serde(rename = "vbutton_panel_setup")]
    VbuttonPanelSetup,
    #[serde(rename = "gyro2mouse_options")]
    Gyro2mouseOptions,
    MappingSequenceEdit,
    FloatingWindowSetup,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum Presentation {
    PrivateBackground,
}

fn default_limit() -> u8 {
    50
}

fn page(offset: u32, limit: u8) -> bool {
    offset <= i32::MAX as u32 && (1..=100).contains(&limit)
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Help {
    topic: Topic,
    #[serde(default)]
    offset: u32,
    #[serde(default = "default_limit")]
    limit: u8,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Query {
    entity: Entity,
    #[serde(skip_serializing_if = "Option::is_none")]
    catalog_revision: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    source_revision: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    source_tab_ref: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    window_role: Option<SettingsRole>,
    #[serde(skip_serializing_if = "Option::is_none")]
    since_seq: Option<u64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    category: Option<DiagnosticCategory>,
    #[serde(skip_serializing_if = "Option::is_none")]
    offset: Option<u32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    limit: Option<u8>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ProbeIbInput {
    #[serde(skip_serializing_if = "Option::is_none")]
    mode: Option<IbInputProbeMode>,
    #[serde(skip_serializing_if = "Option::is_none")]
    backend: Option<IbInputProbeBackend>,
    #[serde(skip_serializing_if = "Option::is_none")]
    confirm_probe_send: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    payload: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Operation {
    operation_id: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Stop {
    instance: String,
    request_id: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Start {
    instance: String,
    request_id: String,
    source_revision: String,
    source_tab_ref: String,
    save_policy: String,
}

#[derive(Default, Deserialize, Serialize)]
enum Action {
    #[default]
    #[serde(rename = "mapping.add")]
    Add,
    #[serde(rename = "mapping.update")]
    Update,
    #[serde(rename = "mapping.delete")]
    Delete,
    #[serde(rename = "mapping.move_up")]
    MoveUp,
    #[serde(rename = "mapping.move_down")]
    MoveDown,
    #[serde(rename = "mapping.move_to_top")]
    MoveToTop,
    #[serde(rename = "mapping.move_to_bottom")]
    MoveToBottom,
    #[serde(rename = "mapping.duplicate")]
    DuplicateMapping,
    #[serde(rename = "tab.rename")]
    RenameTab,
    #[serde(rename = "tab.set_hotkey")]
    SetTabHotkey,
    #[serde(rename = "tab.set_notification_mode")]
    SetTabNotificationMode,
    #[serde(rename = "tab.set_category_filter")]
    SetCategoryFilter,
    #[serde(rename = "configuration.set_show_disabled_rows")]
    SetShowDisabledRows,
    #[serde(rename = "configuration.set_mapping_display")]
    SetMappingDisplay,
    #[serde(rename = "tab.set_notification_colors")]
    SetTabNotificationColors,
    #[serde(rename = "tab.add_blank")]
    AddBlankTab,
    #[serde(rename = "tab.copy")]
    CopyTab,
    #[serde(rename = "tab.delete")]
    DeleteTab,
    #[serde(rename = "tab.clear")]
    ClearTab,
    #[serde(rename = "configuration.restore_process_path")]
    RestoreProcessPath,
    #[serde(rename = "tab.move")]
    MoveTab,
    #[serde(rename = "tab.select")]
    SelectTab,
    #[serde(rename = "tab.set_common_inheritance")]
    SetCommonInheritance,
    #[serde(rename = "tab.set_common_collapsed")]
    SetCommonCollapsed,
    #[serde(rename = "configuration.set_common_enabled")]
    SetCommonFeature,
    #[serde(rename = "configuration.save")]
    Save,
    #[serde(rename = "ibinput.preferences.update")]
    Preferences,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum Backend {
    Auto,
    LogitechGhub,
    LogitechLegacy,
    Razer,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum UnavailablePolicy {
    Block,
    SendinputBeforeStart,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum MacroScope {
    Configuration,
    Universal,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroExport {
    catalog_revision: String,
    scope: MacroScope,
    #[serde(skip_serializing_if = "Option::is_none")]
    names: Option<Vec<String>>,
    file_name: String,
    #[serde(default)]
    overwrite: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TableExport {
    source_tab_ref: String,
    file_name: String,
    #[serde(default)]
    overwrite: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ConfigurationExport {
    catalog_revision: String,
    groups: Vec<String>,
    file_name: String,
    #[serde(default)]
    overwrite: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TableImport {
    action: String,
    source_tab_ref: String,
    file_name: String,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum ConfigurationImportConflict {
    Keep,
    Overwrite,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ConfigurationImport {
    action: String,
    catalog_revision: String,
    groups: Vec<String>,
    file_name: String,
    on_conflict: ConfigurationImportConflict,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct SaveConfigurationImport {
    action: String,
    import_draft_id: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ConfigurationMove {
    action: String,
    catalog_revision: String,
    group: String,
    target_group: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ConfigurationResetOrder {
    action: String,
    catalog_revision: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ConfigurationGroup {
    action: String,
    catalog_revision: String,
    group: String,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum MacroInsertPosition {
    Above,
    Below,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroInsertAt {
    position: MacroInsertPosition,
    anchor_name: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroUpsert {
    catalog_revision: String,
    scope: MacroScope,
    name: String,
    content: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    category: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    note: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    insert_at: Option<MacroInsertAt>,
    #[serde(skip_serializing_if = "Option::is_none")]
    segment_comments: Option<Vec<String>>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroDelete {
    catalog_revision: String,
    scope: MacroScope,
    names: Vec<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum MacroConflictPolicy {
    Keep,
    Overwrite,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroImport {
    catalog_revision: String,
    scope: MacroScope,
    file_name: String,
    on_conflict: MacroConflictPolicy,
}

#[derive(Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum MacroMovePosition {
    Up,
    Down,
    Top,
    Bottom,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroMove {
    catalog_revision: String,
    scope: MacroScope,
    names: Vec<String>,
    position: MacroMovePosition,
}

#[derive(Deserialize, Serialize, Clone, Copy, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
enum MacroCopyPosition {
    Top,
    Bottom,
    Above,
    Below,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroDuplicateCopyTo {
    position: MacroCopyPosition,
    #[serde(skip_serializing_if = "Option::is_none")]
    anchor_name: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroDuplicate {
    catalog_revision: String,
    scope: MacroScope,
    names: Vec<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    target_scope: Option<MacroScope>,
    copy_to: MacroDuplicateCopyTo,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroRename {
    catalog_revision: String,
    scope: MacroScope,
    old_name: String,
    new_name: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MacroPreview<T> {
    action: String,
    #[serde(rename = "macro")]
    data: T,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct IgnoreRuleUpsert {
    catalog_revision: String,
    rule_name: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    process_name: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    process_match_mode: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    window_title: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    window_title_match_mode: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    class_name: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    class_name_match_mode: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    description: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    disabled: Option<bool>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct IgnoreRuleDelete {
    catalog_revision: String,
    rule_names: Vec<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct IgnoreRuleRestoreDefaults {
    catalog_revision: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct IgnoreRulePreview<T> {
    action: String,
    #[serde(rename = "ignore_rule")]
    data: T,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TableInsertMode {
    action: String,
    source_tab_ref: String,
    table_insert_mode: u8,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TableEditTrigger {
    action: String,
    source_tab_ref: String,
    table_edit_trigger: u8,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct DisplayScale {
    action: String,
    source_tab_ref: String,
    display_scale: u8,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct WindowDisplayMode {
    action: String,
    source_tab_ref: String,
    window_display_mode: u8,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct SaveWindowSize {
    action: String,
    source_tab_ref: String,
    save_window_size: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct SaveSplitterPosition {
    action: String,
    source_tab_ref: String,
    save_splitter_position: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct PlaySoundEffect {
    action: String,
    source_tab_ref: String,
    play_sound_effect: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GlobalSwitchTimeout {
    action: String,
    source_tab_ref: String,
    timeout_ms: u32,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FullscreenGlobalMappingFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    disable_in_fullscreen: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    allowed_processes: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FullscreenGlobalMapping {
    action: String,
    source_tab_ref: String,
    fullscreen_global_mapping: FullscreenGlobalMappingFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Key2MouseFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    x_speed: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    y_speed: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    polling_interval_ms: Option<u8>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Key2MouseSettings {
    action: String,
    source_tab_ref: String,
    key2mouse: Key2MouseFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Gyro2MouseOptionFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    mouse_x_source: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mouse_y_source: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mouse_x_revert: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mouse_y_revert: Option<bool>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Gyro2MouseOptionsSettings {
    action: String,
    source_tab_ref: String,
    gyro2mouse_options: Gyro2MouseOptionFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TriggerThresholdFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    press: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    light_press: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    release: Option<u8>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct StickThresholdFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    push: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    light_push: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    release: Option<u8>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GamepadThresholdGroups {
    #[serde(skip_serializing_if = "Option::is_none")]
    lt: Option<TriggerThresholdFields>,
    #[serde(skip_serializing_if = "Option::is_none")]
    rt: Option<TriggerThresholdFields>,
    #[serde(skip_serializing_if = "Option::is_none")]
    ls: Option<StickThresholdFields>,
    #[serde(skip_serializing_if = "Option::is_none")]
    rs: Option<StickThresholdFields>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GamepadThresholdsSettings {
    action: String,
    source_tab_ref: String,
    gamepad_thresholds: GamepadThresholdGroups,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GamepadTouchpadFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    x_speed: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    y_speed: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    invert_x: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    invert_y: Option<bool>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GamepadTouchpadSettings {
    action: String,
    source_tab_ref: String,
    gamepad_touchpad: GamepadTouchpadFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct AcceptVirtualGamepadInput {
    action: String,
    source_tab_ref: String,
    accept_virtual_gamepad_input: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct VButtonPanelFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    columns: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    max_rows: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    button_width: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    button_height: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    opacity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    always_on_top: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    default_show: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    margin: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    radius: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    drag_enabled: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    reference_point: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    offset_x: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    offset_y: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_size: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_weight: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_family: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    bg_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    button_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pressed_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    locked_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    text_color: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct VButtonPanelSettings {
    action: String,
    source_tab_ref: String,
    vbutton_panel: VButtonPanelFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct NotificationStyleFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    font_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    background_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_family: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_size: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_weight: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_italic: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    display_duration: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    fade_in_duration: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    fade_out_duration: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    border_radius: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    padding: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    opacity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    x_offset: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    y_offset: Option<i64>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct NotificationStyleSettings {
    action: String,
    source_tab_ref: String,
    notification_style: NotificationStyleFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TrayIconsFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    idle: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    monitoring: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    global: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    matched: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TrayIconsSettings {
    action: String,
    source_tab_ref: String,
    tray_icons: TrayIconsFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FloatingWindowFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    background_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    size: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    radius: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    opacity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    reference_point: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    position_x: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    position_y: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mouse_pass_through: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mouse_pass_through_switch_key: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TabFloatingWindowSettings {
    action: String,
    source_tab_ref: String,
    floating_window: FloatingWindowFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TabCustomImageFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    image_path: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_position: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    padding: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_as_tray_icon: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_as_floating_window: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    tray_icon_pixel: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct TabCustomImageSettings {
    action: String,
    source_tab_ref: String,
    custom_image: TabCustomImageFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingCrosshairFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    center_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    center_size: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    center_opacity: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    crosshair_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    crosshair_width: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    crosshair_length: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    crosshair_opacity: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_center: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_top: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_bottom: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_left: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_right: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    x_offset: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    y_offset: Option<i64>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingCrosshairSettings {
    action: String,
    source_ref: String,
    crosshair: MappingCrosshairFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingFloatingButtonFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    style_code: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    enable: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    label: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_on_mapping_start: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_tool_tip: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    sync_pressed_locked_state: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    always_on_top: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mouse_pass_through: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    drag_to_move: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    sync_group_id: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    button_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pressed_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    locked_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    text_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    border_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    border_width: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    width: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    height: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_size: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_weight: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    font_family: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    radius: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    normal_opacity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pressed_opacity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    locked_opacity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    enable_gradient_fill: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    enable_hover_animation: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    hover_effect_strength: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    hover_glow_strength: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    hover_contrast_mode: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    hover_custom_color: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    hover_animation_duration: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    reference_point: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    x_offset: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    y_offset: Option<i64>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingFloatingButtonSettings {
    action: String,
    source_ref: String,
    floating_button: MappingFloatingButtonFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FloatingButtonShowDragCoordinate {
    action: String,
    source_tab_ref: String,
    show_drag_coordinate: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FloatingButtonSyncGroupNoteFields {
    group_id: i64,
    note: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FloatingButtonSyncGroupNote {
    action: String,
    source_tab_ref: String,
    sync_group_note: FloatingButtonSyncGroupNoteFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FloatingButtonSyncGroupMoveFields {
    group_id: i64,
    #[serde(skip_serializing_if = "Option::is_none")]
    delta_x: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    delta_y: Option<i64>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct FloatingButtonSyncGroupMove {
    action: String,
    source_tab_ref: String,
    sync_group_move: FloatingButtonSyncGroupMoveFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GeneralUiPreferencesFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    language: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    theme: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    notification_position: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    show_process_list: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    update_site: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    startup_minimized: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    window_switch_key: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GeneralUiPreferences {
    action: String,
    source_tab_ref: String,
    general_ui_preferences: GeneralUiPreferencesFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GeneralBehaviorFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    startup_auto_monitoring: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    close_to_system_tray: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mapping_start_action_mode: Option<i64>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct GeneralBehavior {
    action: String,
    source_tab_ref: String,
    general_behavior: GeneralBehaviorFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingHotkeysFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    mapping_start_key: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    mapping_stop_key: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingHotkeys {
    action: String,
    source_tab_ref: String,
    mapping_hotkeys: MappingHotkeysFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ProfileDescription {
    action: String,
    source_tab_ref: String,
    description: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Gyro2MouseParamsFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    x_speed: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    y_speed: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    min_x_sensitivity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    max_x_sensitivity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    min_y_sensitivity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    max_y_sensitivity: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    min_threshold: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    max_threshold: Option<f64>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Gyro2MouseParamsSettings {
    action: String,
    source_tab_ref: String,
    gyro2mouse_params: Gyro2MouseParamsFields,
}

fn deserialize_opt_json_int<'de, D>(deserializer: D) -> Result<Option<i64>, D::Error>
where
    D: serde::Deserializer<'de>,
{
    let raw = Value::deserialize(deserializer)?;
    let Value::Number(num) = raw else {
        return Err(serde::de::Error::custom("expected integer"));
    };
    if let Some(i) = num.as_i64() {
        return Ok(Some(i));
    }
    if let Some(u) = num.as_u64() {
        return i64::try_from(u)
            .map(Some)
            .map_err(|_| serde::de::Error::custom("integer out of range"));
    }
    if let Some(f) = num.as_f64()
        && f.is_finite()
        && f.fract() == 0.0
        && (-9_007_199_254_740_992.0..=9_007_199_254_740_992.0).contains(&f)
    {
        return Ok(Some(f as i64));
    }
    Err(serde::de::Error::custom("expected integral JSON number"))
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct VJoyMouseSettingsFields {
    #[serde(
        default,
        deserialize_with = "deserialize_opt_json_int",
        skip_serializing_if = "Option::is_none"
    )]
    x_sensitivity: Option<i64>,
    #[serde(
        default,
        deserialize_with = "deserialize_opt_json_int",
        skip_serializing_if = "Option::is_none"
    )]
    y_sensitivity: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    invert_x: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    invert_y: Option<bool>,
    #[serde(
        default,
        deserialize_with = "deserialize_opt_json_int",
        skip_serializing_if = "Option::is_none"
    )]
    recenter_timeout_ms: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    lock_cursor: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    direct_mode: Option<bool>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct VJoyMouseSettingsUpdate {
    action: String,
    source_tab_ref: String,
    vjoy_mouse_settings: VJoyMouseSettingsFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ForzaSettingsFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    brake_threshold: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    accel_threshold: Option<f64>,
    #[serde(
        default,
        deserialize_with = "deserialize_opt_json_int",
        skip_serializing_if = "Option::is_none"
    )]
    data_port: Option<i64>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ForzaSettingsUpdate {
    action: String,
    source_tab_ref: String,
    forza_settings: ForzaSettingsFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct SystemFilterKeySettingsFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    enable_system_filter_key: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    disable_click_sound_on_enable: Option<bool>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct SystemFilterKeySettingsUpdate {
    action: String,
    source_tab_ref: String,
    system_filter_key_settings: SystemFilterKeySettingsFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MultiInputFilterKeysUpdate {
    action: String,
    source_tab_ref: String,
    multi_input_filter_keys: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ProfileCustomIconUpdate {
    action: String,
    source_tab_ref: String,
    custom_icon_path: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingKeyCommentsFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    mapping_key_comments: Option<Vec<String>>,
    #[serde(skip_serializing_if = "Option::is_none")]
    key_up_mapping_key_comments: Option<Vec<String>>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingKeyCommentsUpdate {
    action: String,
    source_ref: String,
    key_comments: MappingKeyCommentsFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct MappingApplyMappingCode {
    action: String,
    source_ref: String,
    mapping_code: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct ProcessIconAsTrayIcon {
    action: String,
    source_tab_ref: String,
    process_icon_as_tray_icon: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct AutoMatchForeground {
    action: String,
    source_tab_ref: String,
    auto_match_foreground: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct SendToSameWindows {
    action: String,
    source_tab_ref: String,
    send_to_same_windows: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct PointDisplayKeysFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    window_point_key: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    screen_point_key: Option<String>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct PointDisplayKeys {
    action: String,
    source_tab_ref: String,
    point_display_keys: PointDisplayKeysFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct CustomNotificationFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    enabled: Option<bool>,
    #[serde(skip_serializing_if = "Option::is_none")]
    position: Option<u8>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct CustomNotification {
    action: String,
    source_tab_ref: String,
    custom_notification: CustomNotificationFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct WindowMatchCriteriaFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    process_name: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    process_match_mode: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    window_title: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    window_title_match_mode: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    class_name: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    class_name_match_mode: Option<u8>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct WindowMatchCriteria {
    action: String,
    source_tab_ref: String,
    window_match_criteria: WindowMatchCriteriaFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct StartupPoint {
    x: i32,
    y: i32,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct StartupPositionFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    mode: Option<u8>,
    #[serde(skip_serializing_if = "Option::is_none")]
    point: Option<StartupPoint>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct StartupPosition {
    action: String,
    source_tab_ref: String,
    startup_position: StartupPositionFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct WindowBaseSize {
    width: i32,
    height: i32,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct WindowGeometryFields {
    #[serde(skip_serializing_if = "Option::is_none")]
    base_size: Option<WindowBaseSize>,
    #[serde(skip_serializing_if = "Option::is_none")]
    position: Option<StartupPoint>,
    #[serde(skip_serializing_if = "Option::is_none")]
    splitter_sizes: Option<Vec<i32>>,
    #[serde(skip_serializing_if = "Option::is_none")]
    reset_splitter: Option<bool>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct WindowGeometry {
    action: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    source_tab_ref: Option<String>,
    window_geometry: WindowGeometryFields,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Preview {
    #[serde(default)]
    action: Action,
    source_revision: Option<String>,
    source_tab_ref: Option<String>,
    original_key: Option<String>,
    mapping_key: Option<String>,
    insert_row: Option<u32>,
    setting_name: Option<String>,
    source_refs: Option<Vec<String>>,
    send_method: Option<u8>,
    source_ref: Option<String>,
    preferences_revision: Option<String>,
    preferred_backend: Option<Backend>,
    unavailable_policy: Option<UnavailablePolicy>,
    key_up_mapping_key: Option<String>,
    disabled: Option<bool>,
    note: Option<String>,
    category: Option<String>,
    category_filter: Option<Value>,
    show_disabled_rows: Option<bool>,
    mapping_display: Option<Object>,
    row_modes: Option<Object>,
    send_timing: Option<u8>,
    copy_to: Option<Object>,
    tab_name: Option<String>,
    tab_hotkey: Option<String>,
    notification_mode: Option<u8>,
    notification_font_color: Option<String>,
    notification_background_color: Option<String>,
    target_tab_ref: Option<String>,
    include_common: Option<bool>,
    common_collapsed: Option<bool>,
    common_feature_enabled: Option<bool>,
}

fn macro_text(value: &str, max: usize) -> bool {
    !value.contains('\0') && value.encode_utf16().count() <= max
}

fn single_line(value: &str) -> bool {
    value.encode_utf16().count() <= 32767 && !value.contains(['\0', '\r', '\n'])
}

fn configuration_group_name(value: &str) -> bool {
    !value.is_empty() && value.trim() == value && single_line(value)
}

fn notification_color(value: &str, digits: usize) -> bool {
    value == "default"
        || value
            .strip_prefix('#')
            .is_some_and(|hex| hex.len() == digits && hex.bytes().all(|c| c.is_ascii_hexdigit()))
}

fn same_source_batch(rows: &[Value]) -> bool {
    let Some(first) = rows
        .first()
        .and_then(Value::as_str)
        .and_then(|row| row.rsplit_once(':'))
    else {
        return false;
    };
    (2..=100).contains(&rows.len())
        && rows.iter().enumerate().all(|(index, value)| {
            value.as_str().is_some_and(|row| {
                row_ref(row)
                    && row
                        .rsplit_once(':')
                        .is_some_and(|(prefix, _)| prefix == first.0)
            }) && !rows[..index].contains(value)
        })
}

fn original_trigger(value: &Value) -> bool {
    let Some(trigger) = value.as_object() else {
        return false;
    };
    let kind = trigger.get("type").and_then(Value::as_str);
    let duration = trigger.get("duration_ms");
    match kind {
        Some("normal") => trigger.len() == 1,
        Some("long_press" | "double_press") => {
            trigger.len() == if duration.is_some() { 2 } else { 1 }
                && duration
                    .is_none_or(|time| time.as_u64().is_some_and(|ms| (1..=9999).contains(&ms)))
        }
        _ => false,
    }
}

impl Preview {
    fn valid(&self) -> bool {
        self.source_revision.as_deref().is_none_or(revision)
            && self.source_tab_ref.as_deref().is_none_or(tab_ref)
            && self.target_tab_ref.as_deref().is_none_or(tab_ref)
            && self.original_key.as_deref().is_none_or(valid_original_key)
            && self.mapping_key.as_deref().is_none_or(valid_mapping_key)
            && self.insert_row.is_none_or(|row| row <= i32::MAX as u32)
            && self
                .setting_name
                .as_deref()
                .is_none_or(|name| (1..=32767).contains(&name.chars().count()))
            && self.source_refs.as_ref().is_none_or(|refs| {
                (1..=100).contains(&refs.len()) && refs.iter().all(|s| row_ref(s))
            })
            && self.send_method.is_none_or(|method| method <= 3)
            && self.source_ref.as_deref().is_none_or(row_ref)
            && self.preferences_revision.as_deref().is_none_or(revision)
            && self
                .key_up_mapping_key
                .as_deref()
                .is_none_or(|key| key.is_empty() || valid_mapping_key(key))
            && self.tab_name.as_deref().is_none_or(single_line)
            && self.tab_hotkey.as_deref().is_none_or(single_line)
            && self.note.as_deref().is_none_or(single_line)
            && self.category.as_deref().is_none_or(single_line)
            && self.category_filter.as_ref().is_none_or(|filter| {
                filter.as_str() == Some("all")
                    || filter.as_array().is_some_and(|names| {
                        names.len() <= 100
                            && names.iter().enumerate().all(|(index, value)| {
                                value.as_str().is_some_and(single_line)
                                    && !names[..index].contains(value)
                            })
                    })
            })
            && self.mapping_display.as_ref().is_none_or(|display| {
                !display.is_empty()
                    && display.iter().all(|(name, value)| {
                        matches!(
                            name.as_str(),
                            "category_column" | "notes" | "floating_column"
                        ) && value.is_boolean()
                    })
            })
            && self.row_modes.as_ref().is_none_or(|modes| {
                !modes.is_empty()
                    && modes.iter().all(|(key, value)| match key.as_str() {
                        "burst"
                        | "lock"
                        | "mapping_key_unlock"
                        | "disable_original_key_unlock"
                        | "sequence_hold_down"
                        | "pass_through"
                        | "check_combo_order"
                        | "unbreakable"
                        | "disable_fn_key_switch" => value.is_boolean(),
                        "fixed_vkey_code" => value.as_u64().is_some_and(|vk| vk <= 255),
                        "key2mouse_x_speed" | "key2mouse_y_speed" => {
                            value.as_u64().is_some_and(|speed| speed <= 99)
                        }
                        "mouse2vjoy_x_sensitivity" | "mouse2vjoy_y_sensitivity" => {
                            value.as_i64().is_some_and(|sens| (-1..=50_000).contains(&sens))
                        }
                        "paste_text_mode" => value.as_u64().is_some_and(|mode| mode <= 1),
                        "burst_press_ms" | "burst_release_ms" => {
                            value.as_u64().is_some_and(|ms| (1..=99_999).contains(&ms))
                        }
                        "repeat_mode" => value.as_u64().is_some_and(|mode| mode <= 2),
                        "repeat_times" => value.as_u64().is_some_and(|count| count <= 99_999_999),
                        "original_trigger" => modes.len() == 1 && original_trigger(value),
                        _ => false,
                    })
            })
            && self.send_timing.is_none_or(|timing| timing <= 4)
            && self.notification_mode.is_none_or(|mode| mode <= 2)
            && self
                .notification_font_color
                .as_deref()
                .is_none_or(|value| notification_color(value, 6))
            && self
                .notification_background_color
                .as_deref()
                .is_none_or(|value| notification_color(value, 8))
    }
}

#[derive(Default, Deserialize, Serialize)]
#[serde(default, deny_unknown_fields)]
struct Apply {
    preview_id: String,
    confirm_conflicts: bool,
    confirm_scope: bool,
    confirm_overwrite: bool,
    confirm_delete: bool,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Cancel {
    preview_id: String,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct OpenEditor {
    source_ref: String,
    presentation: Presentation,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct CloseEditor {
    source_ref: String,
    window_ref: String,
    presentation: Presentation,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct OpenSettings {
    source_tab_ref: String,
    presentation: Presentation,
    #[serde(default, skip_serializing_if = "SettingsRole::is_default")]
    window_role: SettingsRole,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct CloseSettings {
    source_tab_ref: String,
    window_ref: String,
    presentation: Presentation,
    #[serde(default, skip_serializing_if = "SettingsRole::is_default")]
    window_role: SettingsRole,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Capture {
    role: CaptureRole,
    window_ref: String,
    source_revision: String,
    source_tab_ref: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    main_setting_tab: Option<MainSettingTab>,
}

#[derive(Default, Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum DemoView {
    Main,
    #[default]
    ItemSetup,
    MappingAdvanced,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct DemoMapping {
    original_key: String,
    mapping_key: String,
    #[serde(default)]
    view: DemoView,
}

fn revision(s: &str) -> bool {
    hex_bytes::<32>(s).is_ok()
}

fn id(s: &str) -> bool {
    hex_bytes::<16>(s).is_ok()
}

fn index(s: &str) -> bool {
    s.len() <= 10 && decimal(s, true).is_ok()
}

fn tab_ref(text: &str) -> bool {
    text.split_once(":source:")
        .is_some_and(|(value, tab)| revision(value) && index(tab))
}

fn row_ref(text: &str) -> bool {
    text.split_once(":row:").is_some_and(|(value, position)| {
        revision(value)
            && position
                .split_once(':')
                .is_some_and(|(tab, row)| index(tab) && index(row))
    })
}

fn basic_key(s: &str) -> bool {
    matches!(s.as_bytes(), [b'A'..=b'Z' | b'0'..=b'9'])
}

fn valid_original_key(s: &str) -> bool {
    !s.is_empty()
        && s.encode_utf16().count() <= 1024
        && !s.contains('\0')
        && !s.contains('\r')
        && !s.contains('\n')
        && s == s.trim()
}

fn valid_mapping_key(s: &str) -> bool {
    !s.is_empty() && s.encode_utf16().count() <= 32767 && !s.contains('\0') && !s.trim().is_empty()
}

fn typed<T: DeserializeOwned + Serialize>(
    arguments: Object,
    valid: impl FnOnce(&T) -> bool,
) -> Result<Object, InvalidMessage> {
    let value: T = serde_json::from_value(Value::Object(arguments)).map_err(|_| InvalidMessage)?;
    if !valid(&value) {
        return Err(InvalidMessage);
    }
    match serde_json::to_value(value).map_err(|_| InvalidMessage)? {
        Value::Object(value) => Ok(value),
        _ => Err(InvalidMessage),
    }
}

pub fn parse(tool: &str, arguments: Object) -> Result<Object, InvalidMessage> {
    match tool {
        "qkm_get_help" => typed(arguments, |v: &Help| page(v.offset, v.limit)),
        "qkm_query" => {
            if arguments.get("offset").is_some_and(Value::is_null)
                || arguments.get("limit").is_some_and(Value::is_null)
            {
                return Err(InvalidMessage);
            }
            let has_key = |name: &str| arguments.contains_key(name);
            let has_legacy_only = has_key("catalog_revision")
                || has_key("source_revision")
                || has_key("source_tab_ref")
                || has_key("window_role")
                || has_key("offset");
            let has_diag_event_only = has_key("since_seq") || has_key("category");
            let has_extra_keys = arguments.len() != 1;
            let value: Query =
                serde_json::from_value(Value::Object(arguments)).map_err(|_| InvalidMessage)?;
            let mut out = Object::new();
            out.insert(
                "entity".into(),
                serde_json::to_value(&value.entity).map_err(|_| InvalidMessage)?,
            );
            match value.entity {
                Entity::DiagnosticEvents => {
                    if has_legacy_only
                        || value.since_seq.is_some_and(|s| s > 9_007_199_254_740_991)
                        || value.limit.is_some_and(|l| !(1..=100).contains(&l))
                    {
                        return Err(InvalidMessage);
                    }
                    if let Some(seq) = value.since_seq {
                        out.insert("since_seq".into(), seq.into());
                    }
                    if let Some(limit) = value.limit {
                        out.insert("limit".into(), limit.into());
                    }
                    if let Some(category) = value.category {
                        out.insert(
                            "category".into(),
                            serde_json::to_value(category).map_err(|_| InvalidMessage)?,
                        );
                    }
                    Ok(out)
                }
                Entity::Diagnostics => {
                    if has_legacy_only
                        || has_diag_event_only
                        || value.limit.is_some_and(|l| !(1..=20).contains(&l))
                    {
                        return Err(InvalidMessage);
                    }
                    if let Some(limit) = value.limit {
                        out.insert("limit".into(), limit.into());
                    }
                    Ok(out)
                }
                Entity::Devices => {
                    if has_extra_keys {
                        return Err(InvalidMessage);
                    }
                    Ok(out)
                }
                _ => {
                    let offset = value.offset.unwrap_or(0);
                    let limit = value.limit.unwrap_or(default_limit());
                    if has_diag_event_only
                        || !page(offset, limit)
                        || !value.catalog_revision.as_deref().is_none_or(revision)
                        || !value.source_revision.as_deref().is_none_or(revision)
                        || !value.source_tab_ref.as_deref().is_none_or(tab_ref)
                    {
                        return Err(InvalidMessage);
                    }
                    if let Some(rev) = value.catalog_revision {
                        out.insert("catalog_revision".into(), rev.into());
                    }
                    if let Some(rev) = value.source_revision {
                        out.insert("source_revision".into(), rev.into());
                    }
                    if let Some(tab) = value.source_tab_ref {
                        out.insert("source_tab_ref".into(), tab.into());
                    }
                    if let Some(role) = value.window_role {
                        out.insert(
                            "window_role".into(),
                            serde_json::to_value(role).map_err(|_| InvalidMessage)?,
                        );
                    }
                    out.insert("offset".into(), offset.into());
                    out.insert("limit".into(), limit.into());
                    Ok(out)
                }
            }
        }
        "qkm_probe_ibinput" => {
            if arguments.values().any(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &ProbeIbInput| match v.mode {
                None | Some(IbInputProbeMode::ConnectionCheck) => {
                    v.confirm_probe_send.is_none() && v.payload.is_none()
                }
                Some(IbInputProbeMode::ProbeSend) => {
                    v.payload.as_deref() == Some("mouse_move_zero")
                }
            })
        }
        "qkm_export_macros" => {
            if arguments.get("names").is_some_and(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &MacroExport| {
                let mut seen = std::collections::HashSet::new();
                revision(&v.catalog_revision)
                    && valid_macro_backup_name(&v.file_name)
                    && v.names.as_ref().is_none_or(|names| {
                        (1..=100).contains(&names.len())
                            && names.iter().all(|name| {
                                !name.is_empty() && macro_text(name, 32767) && seen.insert(name)
                            })
                    })
            })
        }
        "qkm_export_mapping_table" => typed(arguments, |v: &TableExport| {
            tab_ref(&v.source_tab_ref) && valid_macro_backup_name(&v.file_name)
        }),
        "qkm_export_configurations" => typed(arguments, |v: &ConfigurationExport| {
            let mut seen = std::collections::HashSet::new();
            revision(&v.catalog_revision)
                && (1..=100).contains(&v.groups.len())
                && v.groups
                    .iter()
                    .all(|name| !name.is_empty() && single_line(name) && seen.insert(name))
                && valid_macro_backup_name(&v.file_name)
        }),
        "qkm_get_operation" => typed(arguments, |v: &Operation| id(&v.operation_id)),
        "qkm_stop_mapping" => typed(arguments, |v: &Stop| id(&v.instance) && id(&v.request_id)),
        "qkm_start_mapping" => typed(arguments, |v: &Start| {
            id(&v.instance)
                && id(&v.request_id)
                && revision(&v.source_revision)
                && tab_ref(&v.source_tab_ref)
                && v.source_tab_ref.starts_with(&v.source_revision)
                && v.save_policy == "start_only"
        }),
        "qkm_wait_state" => typed(arguments, StateWait::valid),
        "qkm_preview_changes" => {
            let mut arguments = arguments;
            let after_stop = match arguments.remove("after_stop_operation_id") {
                Some(Value::String(s)) if id(&s) => Some(s),
                Some(_) => return Err(InvalidMessage),
                None => None,
            };
            let parse_preview = |arguments: Object| -> Result<Object, InvalidMessage> {
            match arguments.get("action").and_then(Value::as_str) {
                Some("general.set_table_insert_mode") => {
                    return typed(arguments, |v: &TableInsertMode| {
                        tab_ref(&v.source_tab_ref) && v.table_insert_mode <= 1
                    });
                }
                Some("general.set_table_edit_trigger") => {
                    return typed(arguments, |v: &TableEditTrigger| {
                        tab_ref(&v.source_tab_ref) && v.table_edit_trigger <= 1
                    });
                }
                Some("configuration.set_window_display_mode") => {
                    return typed(arguments, |v: &WindowDisplayMode| {
                        tab_ref(&v.source_tab_ref) && v.window_display_mode <= 2
                    });
                }
                Some("general.set_save_window_size") => {
                    return typed(arguments, |v: &SaveWindowSize| tab_ref(&v.source_tab_ref));
                }
                Some("general.set_save_splitter_position") => {
                    return typed(arguments, |v: &SaveSplitterPosition| {
                        tab_ref(&v.source_tab_ref)
                    });
                }
                Some("general.set_sound_effect") => {
                    return typed(arguments, |v: &PlaySoundEffect| tab_ref(&v.source_tab_ref));
                }
                Some("general.set_global_switch_timeout") => {
                    return typed(arguments, |v: &GlobalSwitchTimeout| {
                        tab_ref(&v.source_tab_ref) && v.timeout_ms <= 999_999_999
                    });
                }
                Some("general.set_fullscreen_global_mapping") => {
                    if arguments
                        .get("fullscreen_global_mapping")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &FullscreenGlobalMapping| {
                        let fields = &v.fullscreen_global_mapping;
                        tab_ref(&v.source_tab_ref)
                            && (fields.disable_in_fullscreen.is_some()
                                || fields.allowed_processes.is_some())
                            && !(fields.disable_in_fullscreen == Some(false)
                                && fields.allowed_processes.is_some())
                            && fields.allowed_processes.as_ref().is_none_or(|processes| {
                                processes.encode_utf16().count() <= 32_767
                                    && !processes.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
                            })
                    });
                }
                Some("configuration.set_key2mouse_settings") => {
                    if arguments
                        .get("key2mouse")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &Key2MouseSettings| {
                        let fields = &v.key2mouse;
                        tab_ref(&v.source_tab_ref)
                            && (fields.x_speed.is_some()
                                || fields.y_speed.is_some()
                                || fields.polling_interval_ms.is_some())
                            && fields.x_speed.is_none_or(|x| (1..=99).contains(&x))
                            && fields.y_speed.is_none_or(|y| (1..=99).contains(&y))
                            && fields.polling_interval_ms.is_none_or(|ms| (1..=99).contains(&ms))
                    });
                }
                Some("configuration.set_gyro2mouse_options") => {
                    if arguments
                        .get("gyro2mouse_options")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &Gyro2MouseOptionsSettings| {
                        let fields = &v.gyro2mouse_options;
                        tab_ref(&v.source_tab_ref)
                            && (fields.mouse_x_source.is_some()
                                || fields.mouse_y_source.is_some()
                                || fields.mouse_x_revert.is_some()
                                || fields.mouse_y_revert.is_some())
                            && fields.mouse_x_source.is_none_or(|src| src <= 2)
                            && fields.mouse_y_source.is_none_or(|src| src <= 2)
                    });
                }
                Some("configuration.set_gamepad_thresholds") => {
                    if arguments
                        .get("gamepad_thresholds")
                        .and_then(Value::as_object)
                        .is_some_and(|groups| {
                            groups.values().any(|group| {
                                group.is_null()
                                    || group
                                        .as_object()
                                        .is_some_and(|fields| fields.values().any(Value::is_null))
                            })
                        })
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &GamepadThresholdsSettings| {
                        let valid_trigger = |t: &TriggerThresholdFields| {
                            (t.press.is_some() || t.light_press.is_some() || t.release.is_some())
                                && t.press.is_none_or(|p| p <= 100)
                                && t.light_press.is_none_or(|l| l <= 100)
                                && t.release.is_none_or(|r| r <= 100)
                                && t.release.zip(t.light_press).is_none_or(|(r, l)| r <= l)
                                && t.light_press.zip(t.press).is_none_or(|(l, p)| l <= p)
                                && t.release.zip(t.press).is_none_or(|(r, p)| r <= p)
                        };
                        let valid_stick = |s: &StickThresholdFields| {
                            (s.push.is_some() || s.light_push.is_some() || s.release.is_some())
                                && s.push.is_none_or(|p| p <= 100)
                                && s.light_push.is_none_or(|l| l <= 100)
                                && s.release.is_none_or(|r| r <= 100)
                                && s.release.zip(s.light_push).is_none_or(|(r, l)| r <= l)
                                && s.light_push.zip(s.push).is_none_or(|(l, p)| l <= p)
                                && s.release.zip(s.push).is_none_or(|(r, p)| r <= p)
                        };
                        let g = &v.gamepad_thresholds;
                        tab_ref(&v.source_tab_ref)
                            && (g.lt.is_some() || g.rt.is_some() || g.ls.is_some() || g.rs.is_some())
                            && g.lt.as_ref().is_none_or(valid_trigger)
                            && g.rt.as_ref().is_none_or(valid_trigger)
                            && g.ls.as_ref().is_none_or(valid_stick)
                            && g.rs.as_ref().is_none_or(valid_stick)
                    });
                }
                Some("configuration.set_gamepad_touchpad") => {
                    if arguments
                        .get("gamepad_touchpad")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &GamepadTouchpadSettings| {
                        let valid_speed = |raw: f64| {
                            let speed = if raw == 0.0 { 0.0 } else { raw };
                            speed.is_finite()
                                && (0.0..=200.0).contains(&speed)
                                && ((speed * 100.0) - (speed * 100.0).round()).abs() <= 1e-6
                        };
                        let f = &v.gamepad_touchpad;
                        tab_ref(&v.source_tab_ref)
                            && (f.x_speed.is_some()
                                || f.y_speed.is_some()
                                || f.invert_x.is_some()
                                || f.invert_y.is_some())
                            && f.x_speed.is_none_or(valid_speed)
                            && f.y_speed.is_none_or(valid_speed)
                    });
                }
                Some("configuration.set_process_icon_as_tray_icon") => {
                    return typed(arguments, |v: &ProcessIconAsTrayIcon| {
                        tab_ref(&v.source_tab_ref)
                    });
                }
                Some("configuration.set_accept_virtual_gamepad_input") => {
                    return typed(arguments, |v: &AcceptVirtualGamepadInput| {
                        tab_ref(&v.source_tab_ref)
                    });
                }
                Some("configuration.set_vbutton_panel_settings") => {
                    if arguments
                        .get("vbutton_panel")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &VButtonPanelSettings| {
                        let f = &v.vbutton_panel;
                        let any_set = f.columns.is_some()
                            || f.max_rows.is_some()
                            || f.button_width.is_some()
                            || f.button_height.is_some()
                            || f.opacity.is_some()
                            || f.always_on_top.is_some()
                            || f.default_show.is_some()
                            || f.margin.is_some()
                            || f.radius.is_some()
                            || f.drag_enabled.is_some()
                            || f.reference_point.is_some()
                            || f.offset_x.is_some()
                            || f.offset_y.is_some()
                            || f.font_size.is_some()
                            || f.font_weight.is_some()
                            || f.font_family.is_some()
                            || f.bg_color.is_some()
                            || f.button_color.is_some()
                            || f.pressed_color.is_some()
                            || f.locked_color.is_some()
                            || f.text_color.is_some();
                        let valid_opacity = |raw: f64| {
                            raw.is_finite()
                                && (0.10..=1.00).contains(&raw)
                                && ((raw * 100.0) - (raw * 100.0).round()).abs() <= 1e-6
                        };
                        let valid_font_family = |s: &str| {
                            s.encode_utf16().count() <= 255
                                && !s.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
                        };
                        let valid_hex = |s: &str, digits: usize| {
                            s.starts_with('#')
                                && s.len() == 1 + digits
                                && s[1..].bytes().all(|b| b.is_ascii_hexdigit())
                        };
                        tab_ref(&v.source_tab_ref)
                            && any_set
                            && f.columns.is_none_or(|n| (1..=20).contains(&n))
                            && f.max_rows.is_none_or(|n| (2..=999).contains(&n))
                            && f.button_width.is_none_or(|n| (4..=640).contains(&n))
                            && f.button_height.is_none_or(|n| (4..=640).contains(&n))
                            && f.opacity.is_none_or(valid_opacity)
                            && f.margin.is_none_or(|n| (0..=50).contains(&n))
                            && f.radius.is_none_or(|n| (0..=100).contains(&n))
                            && f.reference_point.is_none_or(|n| (0..=11).contains(&n))
                            && f.offset_x.is_none_or(|n| (-50000..=50000).contains(&n))
                            && f.offset_y.is_none_or(|n| (-50000..=50000).contains(&n))
                            && f.font_size.is_none_or(|n| (1..=72).contains(&n))
                            && f.font_weight.is_none_or(|n| (0..=2).contains(&n))
                            && f.font_family.as_deref().is_none_or(valid_font_family)
                            && f.bg_color.as_deref().is_none_or(|s| valid_hex(s, 8))
                            && f.button_color.as_deref().is_none_or(|s| valid_hex(s, 6))
                            && f.pressed_color.as_deref().is_none_or(|s| valid_hex(s, 6))
                            && f.locked_color.as_deref().is_none_or(|s| valid_hex(s, 6))
                            && f.text_color.as_deref().is_none_or(|s| valid_hex(s, 6))
                    });
                }
                Some("general.set_notification_style")
                | Some("configuration.set_custom_notification_style") => {
                    if arguments
                        .get("notification_style")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &NotificationStyleSettings| {
                        let f = &v.notification_style;
                        let any_set = f.font_color.is_some()
                            || f.background_color.is_some()
                            || f.font_family.is_some()
                            || f.font_size.is_some()
                            || f.font_weight.is_some()
                            || f.font_italic.is_some()
                            || f.display_duration.is_some()
                            || f.fade_in_duration.is_some()
                            || f.fade_out_duration.is_some()
                            || f.border_radius.is_some()
                            || f.padding.is_some()
                            || f.opacity.is_some()
                            || f.x_offset.is_some()
                            || f.y_offset.is_some();
                        let valid_opacity = |raw: f64| {
                            raw.is_finite()
                                && (0.0..=1.0).contains(&raw)
                                && ((raw * 100.0) - (raw * 100.0).round()).abs() <= 1e-6
                        };
                        let valid_font_family = |s: &str| {
                            s.encode_utf16().count() <= 255
                                && !s.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
                        };
                        let valid_hex = |s: &str, digits: usize| {
                            s.starts_with('#')
                                && s.len() == 1 + digits
                                && s[1..].bytes().all(|b| b.is_ascii_hexdigit())
                        };
                        tab_ref(&v.source_tab_ref)
                            && any_set
                            && f.font_color.as_deref().is_none_or(|s| valid_hex(s, 6))
                            && f.background_color
                                .as_deref()
                                .is_none_or(|s| valid_hex(s, 8))
                            && f.font_family.as_deref().is_none_or(valid_font_family)
                            && f.font_size.is_none_or(|n| (1..=72).contains(&n))
                            && f.font_weight.is_none_or(|n| (0..=2).contains(&n))
                            && f.display_duration.is_none_or(|n| (0..=99999).contains(&n))
                            && f.fade_in_duration.is_none_or(|n| (0..=99999).contains(&n))
                            && f.fade_out_duration.is_none_or(|n| (0..=99999).contains(&n))
                            && f.border_radius.is_none_or(|n| (0..=1000).contains(&n))
                            && f.padding.is_none_or(|n| (0..=1000).contains(&n))
                            && f.opacity.is_none_or(valid_opacity)
                            && f.x_offset.is_none_or(|n| (-5000..=5000).contains(&n))
                            && f.y_offset.is_none_or(|n| (-5000..=5000).contains(&n))
                    });
                }
                Some("general.set_tray_icons") => {
                    if arguments
                        .get("tray_icons")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &TrayIconsSettings| {
                        let f = &v.tray_icons;
                        let any_set = f.idle.is_some()
                            || f.monitoring.is_some()
                            || f.global.is_some()
                            || f.matched.is_some();
                        let valid_icon = |s: &str| {
                            !s.is_empty()
                                && s.encode_utf16().count() <= 255
                                && !s.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
                        };
                        tab_ref(&v.source_tab_ref)
                            && any_set
                            && f.idle.as_deref().is_none_or(valid_icon)
                            && f.monitoring.as_deref().is_none_or(valid_icon)
                            && f.global.as_deref().is_none_or(valid_icon)
                            && f.matched.as_deref().is_none_or(valid_icon)
                    });
                }
                Some("tab.set_floating_window") => {
                    if arguments
                        .get("floating_window")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &TabFloatingWindowSettings| {
                        let f = &v.floating_window;
                        let any_set = f.background_color.is_some()
                            || f.size.is_some()
                            || f.radius.is_some()
                            || f.opacity.is_some()
                            || f.reference_point.is_some()
                            || f.position_x.is_some()
                            || f.position_y.is_some()
                            || f.mouse_pass_through.is_some()
                            || f.mouse_pass_through_switch_key.is_some();
                        let valid_opacity = |raw: f64| {
                            raw.is_finite()
                                && (0.1..=1.0).contains(&raw)
                                && ((raw * 100.0) - (raw * 100.0).round()).abs() <= 1e-6
                        };
                        let valid_switch_key = |s: &str| {
                            !s.is_empty()
                                && s.encode_utf16().count() <= 64
                                && !s.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
                        };
                        let valid_bg = |s: &str| {
                            s == "default"
                                || (s.starts_with('#')
                                    && s.len() == 9
                                    && s[1..].bytes().all(|b| b.is_ascii_hexdigit()))
                        };
                        tab_ref(&v.source_tab_ref)
                            && any_set
                            && f.background_color.as_deref().is_none_or(valid_bg)
                            && f.size.is_none_or(|n| (16..=640).contains(&n))
                            && f.radius.is_none_or(|n| (0..=320).contains(&n))
                            && f.opacity.is_none_or(valid_opacity)
                            && f.reference_point.is_none_or(|n| (0..=11).contains(&n))
                            && f.position_x.is_none_or(|n| (-50000..=50000).contains(&n))
                            && f.position_y.is_none_or(|n| (-50000..=50000).contains(&n))
                            && f.mouse_pass_through_switch_key
                                .as_deref()
                                .is_none_or(valid_switch_key)
                    });
                }
                Some("tab.set_custom_image") => {
                    if arguments
                        .get("custom_image")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    let valid_image_path = |s: &str| {
                        if s.is_empty() {
                            return true;
                        }
                        if s.encode_utf16().count() > 260
                            || s.chars().any(|c| matches!(c, '\0' | '\r' | '\n' | ':'))
                            || s.starts_with('/')
                            || s.starts_with('\\')
                        {
                            return false;
                        }
                        let norm = s.replace('\\', "/");
                        if norm.split('/').any(|part| part.is_empty() || part == "." || part == "..") {
                            return false;
                        }
                        let lower = norm.to_ascii_lowercase();
                        lower.ends_with(".ico") || lower.ends_with(".png") || lower.ends_with(".svg")
                    };
                    let valid_pixel = |s: &str| {
                        if s == "default" {
                            return true;
                        }
                        let Some((w, h)) = s.split_once('x') else {
                            return false;
                        };
                        let valid_dim = |d: &str| {
                            !d.is_empty()
                                && d.len() <= 4
                                && !d.starts_with('0')
                                && d.bytes().all(|b| b.is_ascii_digit())
                        };
                        valid_dim(w) && valid_dim(h)
                    };
                    return typed(arguments, |v: &TabCustomImageSettings| {
                        let f = &v.custom_image;
                        let any_set = f.image_path.is_some()
                            || f.show_position.is_some()
                            || f.padding.is_some()
                            || f.show_as_tray_icon.is_some()
                            || f.show_as_floating_window.is_some()
                            || f.tray_icon_pixel.is_some();
                        tab_ref(&v.source_tab_ref)
                            && any_set
                            && f.image_path.as_deref().is_none_or(valid_image_path)
                            && f.show_position.is_none_or(|n| (0..=2).contains(&n))
                            && f.padding.is_none_or(|n| (0..=1000).contains(&n))
                            && f.tray_icon_pixel.as_deref().is_none_or(valid_pixel)
                    });
                }
                Some("mapping.set_crosshair") => {
                    if arguments
                        .get("crosshair")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &MappingCrosshairSettings| {
                        let f = &v.crosshair;
                        let any_set = f.center_color.is_some()
                            || f.center_size.is_some()
                            || f.center_opacity.is_some()
                            || f.crosshair_color.is_some()
                            || f.crosshair_width.is_some()
                            || f.crosshair_length.is_some()
                            || f.crosshair_opacity.is_some()
                            || f.show_center.is_some()
                            || f.show_top.is_some()
                            || f.show_bottom.is_some()
                            || f.show_left.is_some()
                            || f.show_right.is_some()
                            || f.x_offset.is_some()
                            || f.y_offset.is_some();
                        row_ref(&v.source_ref)
                            && any_set
                            && f.center_color
                                .as_deref()
                                .is_none_or(|c| notification_color(c, 6))
                            && f.center_size.is_none_or(|n| (1..=500).contains(&n))
                            && f.center_opacity.is_none_or(|n| (0..=255).contains(&n))
                            && f.crosshair_color
                                .as_deref()
                                .is_none_or(|c| notification_color(c, 6))
                            && f.crosshair_width.is_none_or(|n| (1..=500).contains(&n))
                            && f.crosshair_length.is_none_or(|n| (1..=900).contains(&n))
                            && f.crosshair_opacity.is_none_or(|n| (0..=255).contains(&n))
                            && f.x_offset.is_none_or(|n| (-5000..=5000).contains(&n))
                            && f.y_offset.is_none_or(|n| (-5000..=5000).contains(&n))
                    });
                }
                Some("mapping.set_floating_button") => {
                    if arguments
                        .get("floating_button")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    let valid_opacity = |v: f64| {
                        v.is_finite()
                            && (0.01..=1.00).contains(&v)
                            && ((v * 100.0).round() - v * 100.0).abs() <= 1e-6
                    };
                    let valid_fb_color = |c: &str| {
                        notification_color(c, 6) || notification_color(c, 8)
                    };
                    let valid_style_code = |s: &str| {
                        !s.trim().is_empty()
                            && s.encode_utf16().count() <= 4096
                            && single_line(s)
                    };
                    let valid_label = |s: &str| {
                        s.encode_utf16().count() <= 255
                            && single_line(s)
                            && !s.contains(['#', '|'])
                    };
                    let valid_font_family = |s: &str| {
                        s.encode_utf16().count() <= 255 && single_line(s)
                    };
                    return typed(arguments, |v: &MappingFloatingButtonSettings| {
                        let f = &v.floating_button;
                        let any_set = f.style_code.is_some()
                            || f.enable.is_some()
                            || f.label.is_some()
                            || f.show_on_mapping_start.is_some()
                            || f.show_tool_tip.is_some()
                            || f.sync_pressed_locked_state.is_some()
                            || f.always_on_top.is_some()
                            || f.mouse_pass_through.is_some()
                            || f.drag_to_move.is_some()
                            || f.sync_group_id.is_some()
                            || f.button_color.is_some()
                            || f.pressed_color.is_some()
                            || f.locked_color.is_some()
                            || f.text_color.is_some()
                            || f.border_color.is_some()
                            || f.border_width.is_some()
                            || f.width.is_some()
                            || f.height.is_some()
                            || f.font_size.is_some()
                            || f.font_weight.is_some()
                            || f.font_family.is_some()
                            || f.radius.is_some()
                            || f.normal_opacity.is_some()
                            || f.pressed_opacity.is_some()
                            || f.locked_opacity.is_some()
                            || f.enable_gradient_fill.is_some()
                            || f.enable_hover_animation.is_some()
                            || f.hover_effect_strength.is_some()
                            || f.hover_glow_strength.is_some()
                            || f.hover_contrast_mode.is_some()
                            || f.hover_custom_color.is_some()
                            || f.hover_animation_duration.is_some()
                            || f.reference_point.is_some()
                            || f.x_offset.is_some()
                            || f.y_offset.is_some();
                        row_ref(&v.source_ref)
                            && any_set
                            && f.style_code.as_deref().is_none_or(valid_style_code)
                            && f.label.as_deref().is_none_or(valid_label)
                            && f.sync_group_id.is_none_or(|n| (0..=999).contains(&n))
                            && f.button_color.as_deref().is_none_or(valid_fb_color)
                            && f.pressed_color.as_deref().is_none_or(valid_fb_color)
                            && f.locked_color.as_deref().is_none_or(valid_fb_color)
                            && f.text_color.as_deref().is_none_or(valid_fb_color)
                            && f.border_color.as_deref().is_none_or(valid_fb_color)
                            && f.border_width.is_none_or(|n| (0..=50).contains(&n))
                            && f.width.is_none_or(|n| (4..=640).contains(&n))
                            && f.height.is_none_or(|n| (4..=640).contains(&n))
                            && f.font_size.is_none_or(|n| (1..=72).contains(&n))
                            && f.font_weight.is_none_or(|n| (0..=2).contains(&n))
                            && f.font_family.as_deref().is_none_or(valid_font_family)
                            && f.radius.is_none_or(|n| (0..=1000).contains(&n))
                            && f.normal_opacity.is_none_or(valid_opacity)
                            && f.pressed_opacity.is_none_or(valid_opacity)
                            && f.locked_opacity.is_none_or(valid_opacity)
                            && f.hover_effect_strength.is_none_or(|n| (0..=200).contains(&n))
                            && f.hover_glow_strength.is_none_or(|n| (0..=200).contains(&n))
                            && f.hover_contrast_mode.is_none_or(|n| (0..=3).contains(&n))
                            && f.hover_custom_color.as_deref().is_none_or(valid_fb_color)
                            && f.hover_animation_duration.is_none_or(|n| (80..=500).contains(&n))
                            && f.reference_point.is_none_or(|n| (0..=11).contains(&n))
                            && f.x_offset.is_none_or(|n| (-50000..=50000).contains(&n))
                            && f.y_offset.is_none_or(|n| (-50000..=50000).contains(&n))
                    });
                }
                Some("general.set_floating_button_drag_coordinate") => {
                    return typed(arguments, |v: &FloatingButtonShowDragCoordinate| {
                        tab_ref(&v.source_tab_ref)
                    });
                }
                Some("configuration.set_floating_button_sync_group_note") => {
                    return typed(arguments, |v: &FloatingButtonSyncGroupNote| {
                        let f = &v.sync_group_note;
                        tab_ref(&v.source_tab_ref)
                            && (1..=999).contains(&f.group_id)
                            && f.note.encode_utf16().count() <= 1024
                            && single_line(&f.note)
                    });
                }
                Some("mapping.move_floating_button_sync_group") => {
                    if arguments
                        .get("sync_group_move")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &FloatingButtonSyncGroupMove| {
                        let f = &v.sync_group_move;
                        let dx = f.delta_x.unwrap_or(0);
                        let dy = f.delta_y.unwrap_or(0);
                        tab_ref(&v.source_tab_ref)
                            && (1..=999).contains(&f.group_id)
                            && (f.delta_x.is_some() || f.delta_y.is_some())
                            && f.delta_x.is_none_or(|n| (-100000..=100000).contains(&n))
                            && f.delta_y.is_none_or(|n| (-100000..=100000).contains(&n))
                            && (dx != 0 || dy != 0)
                    });
                }
                Some("general.set_ui_preferences") => {
                    if arguments
                        .get("general_ui_preferences")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &GeneralUiPreferences| {
                        let f = &v.general_ui_preferences;
                        let has_any = f.language.is_some()
                            || f.theme.is_some()
                            || f.notification_position.is_some()
                            || f.show_process_list.is_some()
                            || f.update_site.is_some()
                            || f.startup_minimized.is_some()
                            || f.window_switch_key.is_some();
                        tab_ref(&v.source_tab_ref)
                            && has_any
                            && f.language.is_none_or(|n| (0..=2).contains(&n))
                            && f.theme.is_none_or(|n| (0..=2).contains(&n))
                            && f.notification_position.is_none_or(|n| (0..=6).contains(&n))
                            && f.update_site.is_none_or(|n| (0..=1).contains(&n))
                            && f.window_switch_key.as_ref().is_none_or(|key| {
                                !key.trim().is_empty()
                                    && key.encode_utf16().count() <= 256
                                    && single_line(key)
                            })
                    });
                }
                Some("general.set_behavior") => {
                    if arguments
                        .get("general_behavior")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &GeneralBehavior| {
                        let f = &v.general_behavior;
                        let has_any = f.startup_auto_monitoring.is_some()
                            || f.close_to_system_tray.is_some()
                            || f.mapping_start_action_mode.is_some();
                        tab_ref(&v.source_tab_ref)
                            && has_any
                            && f.mapping_start_action_mode.is_none_or(|n| (0..=1).contains(&n))
                    });
                }
                Some("configuration.set_mapping_hotkeys") => {
                    if arguments
                        .get("mapping_hotkeys")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    let valid_hotkey = |key: &str| {
                        !key.trim().is_empty()
                            && key.encode_utf16().count() <= 256
                            && single_line(key)
                    };
                    return typed(arguments, |v: &MappingHotkeys| {
                        let f = &v.mapping_hotkeys;
                        let has_any = f.mapping_start_key.is_some() || f.mapping_stop_key.is_some();
                        tab_ref(&v.source_tab_ref)
                            && has_any
                            && f.mapping_start_key.as_deref().is_none_or(valid_hotkey)
                            && f.mapping_stop_key.as_deref().is_none_or(valid_hotkey)
                    });
                }
                Some("configuration.set_description") => {
                    return typed(arguments, |v: &ProfileDescription| {
                        tab_ref(&v.source_tab_ref)
                            && v.description.encode_utf16().count() <= 1024
                            && single_line(&v.description)
                    });
                }
                Some("configuration.set_gyro2mouse_params") => {
                    if arguments
                        .get("gyro2mouse_params")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &Gyro2MouseParamsSettings| {
                        let valid_scaled = |raw: f64, max_val: f64, scale: f64| {
                            let val = if raw == 0.0 { 0.0 } else { raw };
                            val.is_finite()
                                && (0.0..=max_val).contains(&val)
                                && ((val * scale) - (val * scale).round()).abs() <= 1e-6
                        };
                        let pair_ok = |min_opt: Option<f64>, max_opt: Option<f64>| {
                            min_opt
                                .zip(max_opt)
                                .is_none_or(|(mn, mx)| (mn * 10.0).round() as i64 <= (mx * 10.0).round() as i64)
                        };
                        let f = &v.gyro2mouse_params;
                        let has_any = f.x_speed.is_some()
                            || f.y_speed.is_some()
                            || f.min_x_sensitivity.is_some()
                            || f.max_x_sensitivity.is_some()
                            || f.min_y_sensitivity.is_some()
                            || f.max_y_sensitivity.is_some()
                            || f.min_threshold.is_some()
                            || f.max_threshold.is_some();
                        tab_ref(&v.source_tab_ref)
                            && has_any
                            && f.x_speed.is_none_or(|n| valid_scaled(n, 99.99, 100.0))
                            && f.y_speed.is_none_or(|n| valid_scaled(n, 99.99, 100.0))
                            && f.min_x_sensitivity.is_none_or(|n| valid_scaled(n, 200.0, 10.0))
                            && f.max_x_sensitivity.is_none_or(|n| valid_scaled(n, 200.0, 10.0))
                            && f.min_y_sensitivity.is_none_or(|n| valid_scaled(n, 200.0, 10.0))
                            && f.max_y_sensitivity.is_none_or(|n| valid_scaled(n, 200.0, 10.0))
                            && f.min_threshold.is_none_or(|n| valid_scaled(n, 500.0, 10.0))
                            && f.max_threshold.is_none_or(|n| valid_scaled(n, 500.0, 10.0))
                            && pair_ok(f.min_x_sensitivity, f.max_x_sensitivity)
                            && pair_ok(f.min_y_sensitivity, f.max_y_sensitivity)
                            && pair_ok(f.min_threshold, f.max_threshold)
                    });
                }
                Some("configuration.set_vjoy_mouse_settings") => {
                    if arguments
                        .get("vjoy_mouse_settings")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &VJoyMouseSettingsUpdate| {
                        let f = &v.vjoy_mouse_settings;
                        let has_any = f.x_sensitivity.is_some()
                            || f.y_sensitivity.is_some()
                            || f.invert_x.is_some()
                            || f.invert_y.is_some()
                            || f.recenter_timeout_ms.is_some()
                            || f.lock_cursor.is_some()
                            || f.direct_mode.is_some();
                        tab_ref(&v.source_tab_ref)
                            && has_any
                            && f.x_sensitivity.is_none_or(|n| (0..=50000).contains(&n))
                            && f.y_sensitivity.is_none_or(|n| (0..=50000).contains(&n))
                            && f.recenter_timeout_ms.is_none_or(|n| (0..=1000).contains(&n))
                    });
                }
                Some("configuration.set_forza_settings") => {
                    if arguments
                        .get("forza_settings")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &ForzaSettingsUpdate| {
                        let valid_threshold = |val: f64| {
                            val.is_finite()
                                && (0.00001..=1000.0).contains(&val)
                                && ((val * 100000.0) - (val * 100000.0).round()).abs() <= 1e-6
                        };
                        let f = &v.forza_settings;
                        let has_any = f.brake_threshold.is_some()
                            || f.accel_threshold.is_some()
                            || f.data_port.is_some();
                        tab_ref(&v.source_tab_ref)
                            && has_any
                            && f.brake_threshold.is_none_or(valid_threshold)
                            && f.accel_threshold.is_none_or(valid_threshold)
                            && f.data_port.is_none_or(|n| (1..=65535).contains(&n))
                    });
                }
                Some("configuration.set_system_filter_key_settings") => {
                    if arguments
                        .get("system_filter_key_settings")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &SystemFilterKeySettingsUpdate| {
                        let f = &v.system_filter_key_settings;
                        let has_any = f.enable_system_filter_key.is_some()
                            || f.disable_click_sound_on_enable.is_some();
                        tab_ref(&v.source_tab_ref) && has_any
                    });
                }
                Some("configuration.set_multi_input_filter_keys") => {
                    return typed(arguments, |v: &MultiInputFilterKeysUpdate| {
                        tab_ref(&v.source_tab_ref)
                    });
                }
                Some("configuration.set_custom_icon") => {
                    let valid_image_path = |s: &str| {
                        if s.is_empty() {
                            return true;
                        }
                        if s.encode_utf16().count() > 260
                            || s.chars().any(|c| matches!(c, '\0' | '\r' | '\n' | ':'))
                            || s.starts_with('/')
                            || s.starts_with('\\')
                        {
                            return false;
                        }
                        let norm = s.replace('\\', "/");
                        if norm
                            .split('/')
                            .any(|part| part.is_empty() || part == "." || part == "..")
                        {
                            return false;
                        }
                        let lower = norm.to_ascii_lowercase();
                        lower.ends_with(".ico")
                            || lower.ends_with(".png")
                            || lower.ends_with(".svg")
                    };
                    return typed(arguments, |v: &ProfileCustomIconUpdate| {
                        tab_ref(&v.source_tab_ref) && valid_image_path(&v.custom_icon_path)
                    });
                }
                Some("mapping.set_key_comments") => {
                    if arguments
                        .get("key_comments")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    let valid_list = |list: &Vec<String>| {
                        list.len() <= 512
                            && list
                                .iter()
                                .all(|s| s.encode_utf16().count() <= 1024 && !s.contains('\0'))
                    };
                    return typed(arguments, |v: &MappingKeyCommentsUpdate| {
                        let f = &v.key_comments;
                        let has_any = f.mapping_key_comments.is_some()
                            || f.key_up_mapping_key_comments.is_some();
                        row_ref(&v.source_ref)
                            && has_any
                            && f.mapping_key_comments.as_ref().is_none_or(valid_list)
                            && f.key_up_mapping_key_comments
                                .as_ref()
                                .is_none_or(valid_list)
                    });
                }
                Some("mapping.apply_mapping_code") => {
                    return typed(arguments, |v: &MappingApplyMappingCode| {
                        row_ref(&v.source_ref)
                            && !v.mapping_code.trim().is_empty()
                            && v.mapping_code.encode_utf16().count() <= 65536
                            && !v.mapping_code.contains('\0')
                    });
                }
                Some("configuration.set_auto_match_foreground") => {
                    return typed(arguments, |v: &AutoMatchForeground| {
                        tab_ref(&v.source_tab_ref)
                    });
                }
                Some("configuration.set_send_to_same_windows") => {
                    return typed(arguments, |v: &SendToSameWindows| {
                        tab_ref(&v.source_tab_ref)
                    });
                }
                Some("configuration.set_point_display_keys") => {
                    if arguments
                        .get("point_display_keys")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    let valid_key = |key: &str| {
                        !key.is_empty()
                            && key.encode_utf16().count() <= 64
                            && !key.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
                    };
                    return typed(arguments, |v: &PointDisplayKeys| {
                        let fields = &v.point_display_keys;
                        tab_ref(&v.source_tab_ref)
                            && (fields.window_point_key.is_some()
                                || fields.screen_point_key.is_some())
                            && fields.window_point_key.as_deref().is_none_or(valid_key)
                            && fields.screen_point_key.as_deref().is_none_or(valid_key)
                    });
                }
                Some("configuration.set_custom_notification") => {
                    if arguments
                        .get("custom_notification")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &CustomNotification| {
                        let fields = &v.custom_notification;
                        tab_ref(&v.source_tab_ref)
                            && (fields.enabled.is_some() || fields.position.is_some())
                            && fields.position.is_none_or(|position| position <= 6)
                            && !(fields.enabled == Some(false) && fields.position.is_some())
                    });
                }
                Some("configuration.set_window_match_criteria") => {
                    if arguments
                        .get("window_match_criteria")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    let valid_text = |text: &str| {
                        text.encode_utf16().count() <= 1024
                            && !text.chars().any(|c| matches!(c, '\0' | '\r' | '\n'))
                    };
                    return typed(arguments, |v: &WindowMatchCriteria| {
                        let fields = &v.window_match_criteria;
                        tab_ref(&v.source_tab_ref)
                            && (fields.process_name.is_some()
                                || fields.process_match_mode.is_some()
                                || fields.window_title.is_some()
                                || fields.window_title_match_mode.is_some()
                                || fields.class_name.is_some()
                                || fields.class_name_match_mode.is_some())
                            && fields.process_name.as_deref().is_none_or(valid_text)
                            && fields.window_title.as_deref().is_none_or(valid_text)
                            && fields.class_name.as_deref().is_none_or(valid_text)
                            && fields.process_match_mode.is_none_or(|mode| mode <= 5)
                            && fields.window_title_match_mode.is_none_or(|mode| mode <= 5)
                            && fields.class_name_match_mode.is_none_or(|mode| mode <= 5)
                    });
                }
                Some("general.set_display_scale") => {
                    return typed(arguments, |v: &DisplayScale| {
                        tab_ref(&v.source_tab_ref) && v.display_scale <= 10
                    });
                }
                Some("general.set_startup_position") => {
                    if arguments
                        .get("startup_position")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &StartupPosition| {
                        let fields = &v.startup_position;
                        tab_ref(&v.source_tab_ref)
                            && (fields.mode.is_some() || fields.point.is_some())
                            && fields.mode.is_none_or(|mode| mode <= 2)
                            && fields.point.as_ref().is_none_or(|point| {
                                fields.mode.unwrap_or(2) == 2
                                    && (-50000..=50000).contains(&point.x)
                                    && (-50000..=50000).contains(&point.y)
                            })
                    });
                }
                Some("general.set_window_geometry") => {
                    if arguments.get("source_tab_ref").is_some_and(Value::is_null)
                        || arguments
                            .get("window_geometry")
                            .and_then(Value::as_object)
                            .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &WindowGeometry| {
                        let fields = &v.window_geometry;
                        v.source_tab_ref.as_deref().is_none_or(tab_ref)
                            && (fields.base_size.is_some()
                                || fields.position.is_some()
                                || fields.splitter_sizes.is_some()
                                || fields.reset_splitter.is_some())
                            && !(fields.splitter_sizes.is_some() && fields.reset_splitter.is_some())
                            && fields.base_size.as_ref().is_none_or(|s| {
                                (1130..=8192).contains(&s.width) && (462..=8192).contains(&s.height)
                            })
                            && fields.position.as_ref().is_none_or(|p| {
                                (-50000..=50000).contains(&p.x) && (-50000..=50000).contains(&p.y)
                            })
                            && fields.splitter_sizes.as_ref().is_none_or(|sizes| {
                                sizes.len() == 2 && sizes.iter().all(|s| (1..=8192).contains(s))
                            })
                            && fields.reset_splitter.is_none_or(|r| r)
                    });
                }
                Some("table.import") => {
                    return typed(arguments, |v: &TableImport| {
                        tab_ref(&v.source_tab_ref) && valid_macro_backup_name(&v.file_name)
                    });
                }
                Some("configuration.import") => {
                    return typed(arguments, |v: &ConfigurationImport| {
                        let mut seen = std::collections::HashSet::new();
                        revision(&v.catalog_revision)
                            && (1..=100).contains(&v.groups.len())
                            && v.groups
                                .iter()
                                .all(|name| configuration_group_name(name) && seen.insert(name))
                            && valid_macro_backup_name(&v.file_name)
                    });
                }
                Some("configuration.save_import") => {
                    return typed(arguments, |v: &SaveConfigurationImport| {
                        id(&v.import_draft_id)
                    });
                }
                Some("configuration.move") => {
                    return typed(arguments, |v: &ConfigurationMove| {
                        revision(&v.catalog_revision)
                            && configuration_group_name(&v.group)
                            && configuration_group_name(&v.target_group)
                    });
                }
                Some("configuration.reset_order" | "configuration.load_empty") => {
                    return typed(arguments, |v: &ConfigurationResetOrder| {
                        revision(&v.catalog_revision)
                    });
                }
                Some("configuration.remove" | "configuration.load") => {
                    return typed(arguments, |v: &ConfigurationGroup| {
                        revision(&v.catalog_revision) && configuration_group_name(&v.group)
                    });
                }
                Some("macro.upsert") => {
                    return typed(arguments, |v: &MacroPreview<MacroUpsert>| {
                        revision(&v.data.catalog_revision)
                            && !v.data.name.is_empty()
                            && macro_text(&v.data.name, 32767)
                            && !v.data.content.is_empty()
                            && macro_text(&v.data.content, 1_000_000)
                            && v.data
                                .category
                                .as_deref()
                                .is_none_or(|value| macro_text(value, 32767))
                            && v.data
                                .note
                                .as_deref()
                                .is_none_or(|value| macro_text(value, 32767))
                            && v.data.insert_at.as_ref().is_none_or(|at| {
                                !at.anchor_name.is_empty() && macro_text(&at.anchor_name, 32767)
                            })
                            && v.data.segment_comments.as_ref().is_none_or(|comments| {
                                !comments.is_empty()
                                    && comments.iter().all(|text| macro_text(text, 32767))
                            })
                    });
                }
                Some("macro.delete") => {
                    return typed(arguments, |v: &MacroPreview<MacroDelete>| {
                        let mut seen = std::collections::HashSet::new();
                        revision(&v.data.catalog_revision)
                            && (1..=100).contains(&v.data.names.len())
                            && v.data.names.iter().all(|name| {
                                !name.is_empty() && macro_text(name, 32767) && seen.insert(name)
                            })
                    });
                }
                Some("macro.import") => {
                    return typed(arguments, |v: &MacroPreview<MacroImport>| {
                        revision(&v.data.catalog_revision)
                            && valid_macro_backup_name(&v.data.file_name)
                    });
                }
                Some("macro.move") => {
                    return typed(arguments, |v: &MacroPreview<MacroMove>| {
                        let mut seen = std::collections::HashSet::new();
                        revision(&v.data.catalog_revision)
                            && (1..=100).contains(&v.data.names.len())
                            && v.data.names.iter().all(|name| {
                                !name.is_empty() && macro_text(name, 32767) && seen.insert(name)
                            })
                    });
                }
                Some("macro.duplicate") => {
                    return typed(arguments, |v: &MacroPreview<MacroDuplicate>| {
                        let mut seen = std::collections::HashSet::new();
                        let relative = matches!(
                            v.data.copy_to.position,
                            MacroCopyPosition::Above | MacroCopyPosition::Below
                        );
                        let copy_to_ok = match &v.data.copy_to.anchor_name {
                            Some(anchor) => {
                                relative && !anchor.is_empty() && macro_text(anchor, 32767)
                            }
                            None => !relative,
                        };
                        revision(&v.data.catalog_revision)
                            && (1..=100).contains(&v.data.names.len())
                            && v.data.names.iter().all(|name| {
                                !name.is_empty() && macro_text(name, 32767) && seen.insert(name)
                            })
                            && copy_to_ok
                    });
                }
                Some("macro.rename") => {
                    return typed(arguments, |v: &MacroPreview<MacroRename>| {
                        revision(&v.data.catalog_revision)
                            && !v.data.old_name.is_empty()
                            && macro_text(&v.data.old_name, 32767)
                            && !v.data.new_name.is_empty()
                            && macro_text(&v.data.new_name, 32767)
                    });
                }
                Some("ignore_rules.upsert") => {
                    if arguments
                        .get("ignore_rule")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    let single_bounded = |text: &str| {
                        text.encode_utf16().count() <= 1024 && !text.contains(['\0', '\r', '\n'])
                    };
                    return typed(arguments, |v: &IgnoreRulePreview<IgnoreRuleUpsert>| {
                        let d = &v.data;
                        revision(&d.catalog_revision)
                            && !d.rule_name.trim().is_empty()
                            && single_bounded(&d.rule_name)
                            && d.process_name.as_deref().is_none_or(single_bounded)
                            && d.window_title.as_deref().is_none_or(single_bounded)
                            && d.class_name.as_deref().is_none_or(single_bounded)
                            && d.description.as_deref().is_none_or(single_bounded)
                            && d.process_match_mode.is_none_or(|m| m <= 5)
                            && d.window_title_match_mode.is_none_or(|m| m <= 5)
                            && d.class_name_match_mode.is_none_or(|m| m <= 5)
                    });
                }
                Some("ignore_rules.delete") => {
                    if arguments
                        .get("ignore_rule")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &IgnoreRulePreview<IgnoreRuleDelete>| {
                        let mut seen = std::collections::HashSet::new();
                        revision(&v.data.catalog_revision)
                            && (1..=100).contains(&v.data.rule_names.len())
                            && v.data.rule_names.iter().all(|name| {
                                !name.is_empty()
                                    && name.encode_utf16().count() <= 1024
                                    && !name.contains(['\0', '\r', '\n'])
                                    && seen.insert(name)
                            })
                    });
                }
                Some("ignore_rules.restore_defaults") => {
                    if arguments
                        .get("ignore_rule")
                        .and_then(Value::as_object)
                        .is_some_and(|fields| fields.values().any(Value::is_null))
                    {
                        return Err(InvalidMessage);
                    }
                    return typed(arguments, |v: &IgnoreRulePreview<IgnoreRuleRestoreDefaults>| {
                        revision(&v.data.catalog_revision)
                    });
                }
                _ => {}
            }
            let duplicate =
                arguments.get("action").and_then(Value::as_str) == Some("mapping.duplicate");
            if duplicate || arguments.contains_key("copy_to") {
                let single = arguments.get("source_ref").and_then(Value::as_str);
                let batch = arguments.get("source_refs").and_then(Value::as_array);
                let single_valid = single.is_some_and(row_ref);
                let batch_valid = batch.is_some_and(|rows| same_source_batch(rows));
                let source =
                    single.or_else(|| batch.and_then(|rows| rows.first()).and_then(Value::as_str));
                let Some(destination) = arguments.get("copy_to").and_then(Value::as_object) else {
                    return Err(InvalidMessage);
                };
                let source_tab = source
                    .and_then(|row| row.rsplit_once(':'))
                    .and_then(|(prefix, _)| prefix.split_once(":row:"));
                let explicit_target = destination.get("target_tab_ref");
                let target_tab = match explicit_target {
                    Some(value) => {
                        let Some(target) = value.as_str().filter(|target| tab_ref(target)) else {
                            return Err(InvalidMessage);
                        };
                        let target_tab = target.split_once(":source:");
                        if target_tab.map(|(revision, _)| revision)
                            != source_tab.map(|(revision, _)| revision)
                        {
                            return Err(InvalidMessage);
                        }
                        target_tab
                    }
                    None => source_tab,
                };
                let target_fields = usize::from(explicit_target.is_some());
                let position = destination.get("position").and_then(Value::as_str);
                let placement_valid = match position {
                    Some("top" | "bottom") => destination.len() == 1 + target_fields,
                    Some("above" | "below") => {
                        let anchor = destination.get("anchor_ref").and_then(Value::as_str);
                        destination.len() == 2 + target_fields
                            && anchor.is_some_and(row_ref)
                            && anchor
                                .and_then(|row| row.rsplit_once(':'))
                                .and_then(|(prefix, _)| prefix.split_once(":row:"))
                                == target_tab
                    }
                    _ => false,
                };
                if !duplicate
                    || arguments.len() != 3
                    || single_valid == batch_valid
                    || !placement_valid
                {
                    return Err(InvalidMessage);
                }
            }
            if let Some(timing) = arguments.get("send_timing")
                && (!timing.is_u64()
                    || arguments.len() != 3
                    || !arguments.contains_key("source_ref")
                    || arguments.get("action").and_then(Value::as_str) != Some("mapping.update"))
            {
                return Err(InvalidMessage);
            }
            let modes = arguments.get("row_modes");
            let category = arguments.get("category");
            if modes.is_some() || category.is_some() {
                let single = arguments.get("source_ref").is_some_and(Value::is_string);
                let batch = arguments.get("source_refs").and_then(Value::as_array);
                let valid_batch = batch.is_some_and(|rows| same_source_batch(rows));
                if modes.is_some_and(|value| !value.is_object())
                    || category.is_some_and(|value| !value.is_string())
                    || arguments.get("action").and_then(Value::as_str) != Some("mapping.update")
                    || arguments.len() != 3
                    || single == valid_batch
                    || (valid_batch
                        && category.is_none()
                        && !modes
                            .and_then(|value| value.get("original_trigger"))
                            .is_some_and(|trigger| trigger.get("duration_ms").is_none()))
                {
                    return Err(InvalidMessage);
                }
            }
            let mut values = typed(arguments, Preview::valid)?;
            values.retain(|_, value| !value.is_null());
            let valid_move = match values.get("action").and_then(Value::as_str) {
                Some(
                    "mapping.move_up"
                    | "mapping.move_down"
                    | "mapping.move_to_top"
                    | "mapping.move_to_bottom",
                ) => {
                    values.len() == 2
                        && (values.contains_key("source_ref")
                            || values
                                .get("source_refs")
                                .and_then(Value::as_array)
                                .is_some_and(|rows| rows.len() >= 2))
                }
                _ => true,
            };
            let action = values.get("action").and_then(Value::as_str);
            if (values.contains_key("note")
                && (action != Some("mapping.update")
                    || values.len() != 3
                    || !values.contains_key("source_ref")))
                || (action == Some("mapping.update")
                    && values.contains_key("source_refs")
                    && !values.contains_key("category")
                    && !values.contains_key("row_modes"))
            {
                return Err(InvalidMessage);
            }
            let rename = action == Some("tab.rename");
            let set_hotkey = action == Some("tab.set_hotkey");
            let set_notification = action == Some("tab.set_notification_mode");
            let category_filter = action == Some("tab.set_category_filter");
            let show_disabled = action == Some("configuration.set_show_disabled_rows");
            let mapping_display = action == Some("configuration.set_mapping_display");
            let color_count = ["notification_font_color", "notification_background_color"]
                .into_iter()
                .filter(|field| values.contains_key(*field))
                .count();
            let common_inheritance = action == Some("tab.set_common_inheritance");
            let common_collapsed = action == Some("tab.set_common_collapsed");
            let common_feature = action == Some("configuration.set_common_enabled");
            let destination = values.get("target_tab_ref").and_then(Value::as_str);
            let valid_tab_change = match action {
                Some(
                    "tab.rename"
                    | "tab.set_hotkey"
                    | "tab.set_notification_mode"
                    | "tab.set_common_inheritance"
                    | "tab.set_common_collapsed"
                    | "configuration.set_common_enabled",
                ) => values.len() == 3 && values.contains_key("source_tab_ref"),
                Some("tab.move" | "tab.select") => {
                    values.len() == 3
                        && values
                            .get("source_tab_ref")
                            .and_then(Value::as_str)
                            .zip(destination)
                            .is_some_and(|(source, target)| {
                                (action == Some("tab.select") || source != target)
                                    && source.split(':').next() == target.split(':').next()
                            })
                }
                Some(
                    "tab.set_category_filter"
                    | "configuration.set_show_disabled_rows"
                    | "configuration.set_mapping_display",
                ) => values.len() == 3 && values.contains_key("source_tab_ref"),
                Some("tab.set_notification_colors") => {
                    color_count > 0
                        && values.len() == 2 + color_count
                        && values.contains_key("source_tab_ref")
                }
                Some("tab.add_blank" | "tab.copy" | "tab.delete" | "tab.clear" | "configuration.restore_process_path") => {
                    values.len() == 2 && values.contains_key("source_tab_ref")
                }
                _ => true,
            };
            if !valid_move
                || !valid_tab_change
                || rename != values.contains_key("tab_name")
                || set_hotkey != values.contains_key("tab_hotkey")
                || set_notification != values.contains_key("notification_mode")
                || category_filter != values.contains_key("category_filter")
                || show_disabled != values.contains_key("show_disabled_rows")
                || mapping_display != values.contains_key("mapping_display")
                || (color_count > 0 && action != Some("tab.set_notification_colors"))
                || common_inheritance != values.contains_key("include_common")
                || common_collapsed != values.contains_key("common_collapsed")
                || common_feature != values.contains_key("common_feature_enabled")
                || (destination.is_some() && !matches!(action, Some("tab.move" | "tab.select")))
            {
                return Err(InvalidMessage);
            }
            // Keep the IPC defaults. Qt validates each action's field set.
            if values.get("action").and_then(Value::as_str) == Some("mapping.add") {
                values.remove("action");
                values.entry("insert_row".to_owned()).or_insert(Value::Null);
            }
            Ok(values)
            };
            let mut validated = parse_preview(arguments)?;
            if let Some(op_id) = after_stop {
                validated.insert("after_stop_operation_id".to_owned(), Value::String(op_id));
            }
            Ok(validated)
        }
        "qkm_apply_changes" => {
            let mut values = typed(arguments, |v: &Apply| id(&v.preview_id))?;
            values
                .retain(|key, value| key == "confirm_conflicts" || value.as_bool() != Some(false));
            Ok(values)
        }
        "qkm_cancel_changes" => typed(arguments, |v: &Cancel| id(&v.preview_id)),
        "qkm_open_mapping_editor" => typed(arguments, |v: &OpenEditor| row_ref(&v.source_ref)),
        "qkm_close_mapping_editor" => typed(arguments, |v: &CloseEditor| {
            row_ref(&v.source_ref) && revision(&v.window_ref)
        }),
        "qkm_open_mapping_settings" => {
            typed(arguments, |v: &OpenSettings| tab_ref(&v.source_tab_ref))
        }
        "qkm_close_mapping_settings" => typed(arguments, |v: &CloseSettings| {
            tab_ref(&v.source_tab_ref) && revision(&v.window_ref)
        }),
        "qkm_capture_window" => {
            if arguments.values().any(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &Capture| {
                revision(&v.window_ref)
                    && revision(&v.source_revision)
                    && tab_ref(&v.source_tab_ref)
                    && (v.main_setting_tab.is_none() || matches!(v.role, CaptureRole::Main))
            })
        }
        "qkm_connect" | "qkm_request_pairing" => {
            if arguments.values().any(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &OptionalTargetId| {
                v.target_id.as_deref().is_none_or(id)
            })
        }
        "qkm_show_target_window" => {
            if arguments.values().any(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &ShowTargetWindowArgs| {
                v.target_id.as_deref().is_none_or(id)
            })
        }
        "qkm_import_target" => {
            if arguments.values().any(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &ImportTargetArgs| {
                single_line_path(&v.discovery_file)
                    && v.executable.as_deref().is_none_or(single_line_path)
            })
        }
        "qkm_observe_target_window" => {
            if arguments.values().any(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &ObserveTargetWindowArgs| {
                v.target_id.as_deref().is_none_or(id) && v.display_id.as_deref().is_none_or(id)
            })
        }
        "qkm_confirm_target_binding" => {
            if arguments.values().any(Value::is_null) {
                return Err(InvalidMessage);
            }
            typed(arguments, |v: &ConfirmTargetBindingArgs| match v.action {
                ConfirmBindingAction::Confirm => {
                    v.target_id.as_deref().is_some_and(id)
                        && v.display_id.as_deref().is_some_and(id)
                }
                ConfirmBindingAction::Deny | ConfirmBindingAction::Cancel => {
                    v.target_id.as_deref().is_none_or(id)
                        && v.display_id.as_deref().is_none_or(id)
                }
            })
        }
        "qkm_demo_mapping" => typed(arguments, |v: &DemoMapping| {
            basic_key(&v.original_key) && basic_key(&v.mapping_key)
        }),
        _ if arguments.is_empty() => Ok(arguments),
        _ => Err(InvalidMessage),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn settings_window_omits_the_default_role_and_keeps_an_explicit_popup() {
        let mut arguments = json!({"source_tab_ref":format!("{}:source:0", "a".repeat(64)),
            "presentation":"private_background"});
        let default = arguments.as_object().unwrap().clone();
        arguments["window_role"] = "mapping_advanced".into();
        assert_eq!(
            parse(
                "qkm_open_mapping_settings",
                arguments.as_object().unwrap().clone()
            )
            .unwrap(),
            default
        );
        arguments["window_role"] = "ibinput_settings".into();
        assert_eq!(
            parse(
                "qkm_open_mapping_settings",
                arguments.as_object().unwrap().clone()
            )
            .unwrap(),
            *arguments.as_object().unwrap()
        );
        for role in [
            "general_advanced",
            "macro_list",
            "ignore_rules",
            "table_setup",
            "tray_icon_select",
            "notification_setup",
            "vbutton_panel_setup",
            "gyro2mouse_options",
            "mapping_sequence_edit",
            "floating_window_setup",
        ] {
            arguments["window_role"] = role.into();
            assert_eq!(
                parse(
                    "qkm_open_mapping_settings",
                    arguments.as_object().unwrap().clone()
                )
                .unwrap(),
                *arguments.as_object().unwrap()
            );
            let q = json!({"entity": "windows", "window_role": role});
            assert_eq!(
                parse("qkm_query", q.as_object().unwrap().clone()).unwrap()["window_role"],
                role
            );
            let cap = json!({
                "role": role,
                "window_ref": "b".repeat(64),
                "source_revision": "a".repeat(64),
                "source_tab_ref": format!("{}:source:0", "a".repeat(64)),
            });
            assert_eq!(
                parse("qkm_capture_window", cap.as_object().unwrap().clone()).unwrap()["role"],
                role
            );
            let mut non_main_tab = cap.clone();
            non_main_tab["main_setting_tab"] = "general".into();
            assert!(
                parse("qkm_capture_window", non_main_tab.as_object().unwrap().clone()).is_err(),
                "{role}"
            );
        }
        let main_cap_base = json!({
            "role": "main",
            "window_ref": "b".repeat(64),
            "source_revision": "a".repeat(64),
            "source_tab_ref": format!("{}:source:0", "a".repeat(64)),
        });
        let main_without_tab =
            parse("qkm_capture_window", main_cap_base.as_object().unwrap().clone()).unwrap();
        assert!(!main_without_tab.contains_key("main_setting_tab"));
        for tab in [
            "windowinfo",
            "general",
            "mapping",
            "virtual_gamepad",
            "gyro2mouse",
            "multi_input",
            "forza",
        ] {
            let mut with_tab = main_cap_base.clone();
            with_tab["main_setting_tab"] = tab.into();
            let parsed =
                parse("qkm_capture_window", with_tab.as_object().unwrap().clone()).unwrap();
            assert_eq!(parsed["main_setting_tab"], tab);
        }
        for bad_tab in [json!(null), json!("unknown"), json!("Forza"), json!(1)] {
            let mut with_bad_tab = main_cap_base.clone();
            with_bad_tab["main_setting_tab"] = bad_tab;
            assert!(parse("qkm_capture_window", with_bad_tab.as_object().unwrap().clone()).is_err());
        }
        for excluded in [
            "mcp_control",
            "input_device_list",
            "point_picker",
            "key_record",
            "setting_transfer",
        ] {
            arguments["window_role"] = excluded.into();
            assert!(
                parse(
                    "qkm_open_mapping_settings",
                    arguments.as_object().unwrap().clone()
                )
                .is_err()
            );
        }
    }

    #[test]
    fn configuration_arguments_keep_original_wire_shapes() {
        let id = "b".repeat(32);
        let revision = "a".repeat(64);
        let row = format!("{revision}:row:1:99");
        let cases = [
            (
                "qkm_preview_changes",
                json!({"action":"mapping.add", "original_key":"A", "mapping_key":"B", "send_method":null}),
                json!({"original_key":"A", "mapping_key":"B", "insert_row":null}),
            ),
            (
                "qkm_preview_changes",
                json!({"action":"mapping.delete", "source_refs":[row], "setting_name":null}),
                json!({"action":"mapping.delete", "source_refs":[row]}),
            ),
            (
                "qkm_preview_changes",
                json!({"action":"mapping.update", "source_ref":row, "send_method":3, "key_up_mapping_key":""}),
                json!({"action":"mapping.update", "source_ref":row, "send_method":3, "key_up_mapping_key":""}),
            ),
            (
                "qkm_preview_changes",
                json!({"action":"ibinput.preferences.update", "preferences_revision":revision,
                    "preferred_backend":"logitech_ghub", "unavailable_policy":"sendinput_before_start"}),
                json!({"action":"ibinput.preferences.update", "preferences_revision":revision,
                    "preferred_backend":"logitech_ghub", "unavailable_policy":"sendinput_before_start"}),
            ),
            (
                "qkm_preview_changes",
                json!({"action":"configuration.save", "setting_name":"合成 设置", "insert_row":null}),
                json!({"action":"configuration.save", "setting_name":"合成 设置"}),
            ),
            (
                "qkm_apply_changes",
                json!({"preview_id":id, "confirm_scope":true, "confirm_overwrite":false}),
                json!({"preview_id":id, "confirm_conflicts":false, "confirm_scope":true}),
            ),
            (
                "qkm_cancel_changes",
                json!({"preview_id":id}),
                json!({"preview_id":id}),
            ),
        ];
        for (tool, input, output) in cases {
            assert_eq!(
                parse(tool, input.as_object().unwrap().clone()).unwrap(),
                *output.as_object().unwrap()
            );
        }
    }

    #[test]
    fn configuration_list_requires_current_catalog_and_exact_fields() {
        let revision = "a".repeat(64);
        let move_group = json!({"action":"configuration.move", "catalog_revision":revision,
            "group":"配置甲", "target_group":"Second"});
        let reset = json!({"action":"configuration.reset_order", "catalog_revision":revision});
        let remove =
            json!({"action":"configuration.remove", "catalog_revision":revision, "group":"Other"});
        let load =
            json!({"action":"configuration.load", "catalog_revision":revision, "group":"Other"});
        let load_empty =
            json!({"action":"configuration.load_empty", "catalog_revision":revision});
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for valid in [&move_group, &reset, &remove, &load, &load_empty] {
            assert_eq!(preview(valid).unwrap(), *valid.as_object().unwrap());
        }
        for field in ["group", "target_group", "catalog_revision"] {
            let mut absent = move_group.clone();
            absent.as_object_mut().unwrap().remove(field);
            assert!(preview(&absent).is_err());
        }
        let mut padded = move_group.clone();
        padded["target_group"] = " Second".into();
        assert!(preview(&padded).is_err());
        let mut multiline = move_group;
        multiline["group"] = "bad\nname".into();
        assert!(preview(&multiline).is_err());
        let mut extra = reset;
        extra["group"] = "配置甲".into();
        assert!(preview(&extra).is_err());
        let mut extra = remove;
        extra["target_group"] = "Other".into();
        assert!(preview(&extra).is_err());
        let mut load_global = load.clone();
        load_global["group"] = "QKeyMapperGlobalSetting".into();
        assert_eq!(preview(&load_global).unwrap(), *load_global.as_object().unwrap());
        let mut load_blank_name = load.clone();
        load_blank_name["group"] = "".into();
        assert!(preview(&load_blank_name).is_err());
        let mut load_with_path = load;
        load_with_path["file_name"] = "other.ini".into();
        assert!(preview(&load_with_path).is_err());
        let mut load_empty_with_group = load_empty;
        load_empty_with_group["group"] = "Other".into();
        assert!(preview(&load_empty_with_group).is_err());
    }

    #[test]
    fn general_sound_effect_requires_tab_and_boolean() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for flag in [true, false] {
            let valid = json!({"action":"general.set_sound_effect", "source_tab_ref":tab, "play_sound_effect":flag});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        assert!(preview(&json!({"action":"general.set_sound_effect", "source_tab_ref":tab, "play_sound_effect":1})).is_err());
        assert!(preview(&json!({"action":"general.set_sound_effect", "source_tab_ref":tab, "play_sound_effect":true, "extra":1})).is_err());
    }

    #[test]
    fn general_global_switch_timeout_checks_integer_bounds() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for timeout in [0_u64, 2000, 999_999_999] {
            let valid = json!({"action":"general.set_global_switch_timeout", "source_tab_ref":tab, "timeout_ms":timeout});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!(-1),
            json!(1_000_000_000),
            json!(1.5),
            json!("2000"),
            json!(true),
        ] {
            assert!(preview(&json!({"action":"general.set_global_switch_timeout", "source_tab_ref":tab, "timeout_ms":bad})).is_err());
        }
        assert!(preview(&json!({"action":"general.set_global_switch_timeout", "source_tab_ref":tab, "timeout_ms":0, "extra":1})).is_err());
    }

    #[test]
    fn general_fullscreen_global_mapping_checks_constraints() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for fields in [
            json!({"disable_in_fullscreen": true}),
            json!({"disable_in_fullscreen": false}),
            json!({"allowed_processes": ""}),
            json!({"allowed_processes": "demo.exe;notepad.exe"}),
            json!({"disable_in_fullscreen": true, "allowed_processes": "demo.exe"}),
            json!({"allowed_processes": "a".repeat(32_767)}),
        ] {
            let valid = json!({"action":"general.set_fullscreen_global_mapping", "source_tab_ref":tab, "fullscreen_global_mapping":fields});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"disable_in_fullscreen": false, "allowed_processes": "demo.exe"}),
            json!({"disable_in_fullscreen": 1}),
            json!({"disable_in_fullscreen": null}),
            json!({"allowed_processes": null}),
            json!({"allowed_processes": 123}),
            json!({"allowed_processes": "a\nb"}),
            json!({"allowed_processes": "a\rb"}),
            json!({"allowed_processes": "a\u{0000}b"}),
            json!({"allowed_processes": "a".repeat(32_768)}),
            json!({"disable_in_fullscreen": true, "extra": 1}),
        ] {
            assert!(preview(&json!({"action":"general.set_fullscreen_global_mapping", "source_tab_ref":tab, "fullscreen_global_mapping":bad})).is_err());
        }
        assert!(preview(&json!({"action":"general.set_fullscreen_global_mapping", "source_tab_ref":tab, "fullscreen_global_mapping":{"disable_in_fullscreen":true}, "extra":1})).is_err());
    }

    #[test]
    fn configuration_key2mouse_settings_checks_integer_bounds() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for fields in [
            json!({"x_speed": 1}),
            json!({"y_speed": 99}),
            json!({"polling_interval_ms": 1}),
            json!({"x_speed": 12, "y_speed": 24, "polling_interval_ms": 5}),
        ] {
            let valid = json!({"action":"configuration.set_key2mouse_settings", "source_tab_ref":tab, "key2mouse":fields});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"x_speed": 0}),
            json!({"x_speed": 100}),
            json!({"y_speed": 0}),
            json!({"y_speed": 100}),
            json!({"polling_interval_ms": 0}),
            json!({"polling_interval_ms": 100}),
            json!({"x_speed": 1.5}),
            json!({"y_speed": true}),
            json!({"polling_interval_ms": null}),
            json!({"x_speed": 3, "extra": 1}),
        ] {
            assert!(preview(&json!({"action":"configuration.set_key2mouse_settings", "source_tab_ref":tab, "key2mouse":bad})).is_err());
        }
        assert!(preview(&json!({"action":"configuration.set_key2mouse_settings", "source_tab_ref":tab, "key2mouse":{"x_speed":3}, "extra":1})).is_err());
    }

    #[test]
    fn configuration_process_icon_as_tray_icon_requires_tab_and_boolean() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for flag in [true, false] {
            let valid = json!({"action":"configuration.set_process_icon_as_tray_icon", "source_tab_ref":tab, "process_icon_as_tray_icon":flag});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        assert!(preview(&json!({"action":"configuration.set_process_icon_as_tray_icon", "source_tab_ref":tab, "process_icon_as_tray_icon":1})).is_err());
        assert!(preview(&json!({"action":"configuration.set_process_icon_as_tray_icon", "source_tab_ref":tab, "process_icon_as_tray_icon":null})).is_err());
        assert!(preview(&json!({"action":"configuration.set_process_icon_as_tray_icon", "source_tab_ref":tab, "process_icon_as_tray_icon":true, "extra":1})).is_err());
    }

    #[test]
    fn configuration_auto_match_foreground_requires_tab_and_boolean() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for flag in [true, false] {
            let valid = json!({"action":"configuration.set_auto_match_foreground", "source_tab_ref":tab, "auto_match_foreground":flag});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        assert!(preview(&json!({"action":"configuration.set_auto_match_foreground", "source_tab_ref":tab, "auto_match_foreground":1})).is_err());
        assert!(preview(&json!({"action":"configuration.set_auto_match_foreground", "source_tab_ref":tab, "auto_match_foreground":null})).is_err());
        assert!(preview(&json!({"action":"configuration.set_auto_match_foreground", "source_tab_ref":tab, "auto_match_foreground":true, "extra":1})).is_err());
    }

    #[test]
    fn configuration_send_to_same_windows_requires_tab_and_boolean() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for flag in [true, false] {
            let valid = json!({"action":"configuration.set_send_to_same_windows", "source_tab_ref":tab, "send_to_same_windows":flag});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        assert!(preview(&json!({"action":"configuration.set_send_to_same_windows", "source_tab_ref":tab, "send_to_same_windows":1})).is_err());
        assert!(preview(&json!({"action":"configuration.set_send_to_same_windows", "source_tab_ref":tab, "send_to_same_windows":null})).is_err());
        assert!(preview(&json!({"action":"configuration.set_send_to_same_windows", "source_tab_ref":tab, "send_to_same_windows":true, "extra":1})).is_err());
    }

    #[test]
    fn configuration_point_display_keys_checks_constraints() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for fields in [
            json!({"window_point_key": "None"}),
            json!({"screen_point_key": "F10"}),
            json!({"window_point_key": "None", "screen_point_key": "F10"}),
            json!({"window_point_key": "A".repeat(64)}),
        ] {
            let valid = json!({"action":"configuration.set_point_display_keys", "source_tab_ref":tab, "point_display_keys":fields});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"window_point_key": ""}),
            json!({"screen_point_key": "A".repeat(65)}),
            json!({"window_point_key": "F8\nF9"}),
            json!({"window_point_key": "F8\rF9"}),
            json!({"window_point_key": "F8\u{0000}F9"}),
            json!({"window_point_key": null}),
            json!({"screen_point_key": 123}),
            json!({"window_point_key": "F8", "extra": "F9"}),
        ] {
            assert!(preview(&json!({"action":"configuration.set_point_display_keys", "source_tab_ref":tab, "point_display_keys":bad})).is_err());
        }
        assert!(preview(&json!({"action":"configuration.set_point_display_keys", "source_tab_ref":tab, "point_display_keys":{"window_point_key":"F8"}, "extra":1})).is_err());
    }

    #[test]
    fn configuration_custom_notification_checks_constraints() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for fields in [
            json!({"enabled": true}),
            json!({"enabled": false}),
            json!({"position": 0}),
            json!({"position": 6}),
            json!({"enabled": true, "position": 5}),
        ] {
            let valid = json!({"action":"configuration.set_custom_notification", "source_tab_ref":tab, "custom_notification":fields});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"enabled": 1}),
            json!({"position": true}),
            json!({"position": -1}),
            json!({"position": 7}),
            json!({"position": 3.5}),
            json!({"position": null}),
            json!({"enabled": false, "position": 3}),
            json!({"enabled": true, "extra": 1}),
        ] {
            assert!(preview(&json!({"action":"configuration.set_custom_notification", "source_tab_ref":tab, "custom_notification":bad})).is_err());
        }
        assert!(preview(&json!({"action":"configuration.set_custom_notification", "source_tab_ref":tab, "custom_notification":{"enabled":true}, "extra":1})).is_err());
    }

    #[test]
    fn configuration_window_match_criteria_checks_constraints() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for fields in [
            json!({"process_name": "DemoApp.exe"}),
            json!({"process_name": "", "process_match_mode": 0}),
            json!({"window_title": "^MyWindow-[0-9]+$", "window_title_match_mode": 5}),
            json!({"class_name": "A".repeat(1024), "class_name_match_mode": 3}),
            json!({
                "process_name": "DemoApp.exe",
                "process_match_mode": 1,
                "window_title": "Title",
                "window_title_match_mode": 2,
                "class_name": "Class",
                "class_name_match_mode": 4
            }),
        ] {
            let valid = json!({"action":"configuration.set_window_match_criteria", "source_tab_ref":tab, "window_match_criteria":fields});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"process_name": "A".repeat(1025)}),
            json!({"window_title": "line1\nline2"}),
            json!({"class_name": "line1\rline2"}),
            json!({"process_name": "a\u{0000}b"}),
            json!({"process_name": 123}),
            json!({"process_name": null}),
            json!({"process_match_mode": true}),
            json!({"window_title_match_mode": 1.5}),
            json!({"class_name_match_mode": -1}),
            json!({"process_match_mode": 6}),
            json!({"process_name": "a.exe", "extra": 1}),
        ] {
            assert!(preview(&json!({"action":"configuration.set_window_match_criteria", "source_tab_ref":tab, "window_match_criteria":bad})).is_err());
        }
        assert!(preview(&json!({"action":"configuration.set_window_match_criteria", "source_tab_ref":tab, "window_match_criteria":{"process_name":"a.exe"}, "extra":1})).is_err());
    }

    #[test]
    fn ignore_rules_upsert_checks_constraints() {
        let revision = "a".repeat(64);
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let valid_cases = [
            json!({"catalog_revision": revision, "rule_name": "  CustomRule  "}),
            json!({
                "catalog_revision": revision,
                "rule_name": "A".repeat(1024),
                "process_name": "",
                "process_match_mode": 0,
                "window_title": "^Window-[0-9]+$",
                "window_title_match_mode": 5,
                "class_name": "Qt6QWindow",
                "class_name_match_mode": 3,
                "description": "Custom note",
                "disabled": true
            }),
        ];
        for fields in valid_cases {
            let req = json!({"action": "ignore_rules.upsert", "ignore_rule": fields});
            assert_eq!(preview(&req).unwrap(), *req.as_object().unwrap());
        }
        let invalid_cases = [
            json!({"catalog_revision": "bad", "rule_name": "Rule"}),
            json!({"catalog_revision": revision}),
            json!({"catalog_revision": revision, "rule_name": ""}),
            json!({"catalog_revision": revision, "rule_name": "   \t  "}),
            json!({"catalog_revision": revision, "rule_name": "A".repeat(1025)}),
            json!({"catalog_revision": revision, "rule_name": "Rule\n2"}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "process_name": "A".repeat(1025)}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "window_title": "line1\rline2"}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "class_name": "a\u{0000}b"}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "description": null}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "process_match_mode": -1}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "window_title_match_mode": 6}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "class_name_match_mode": true}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "disabled": 1}),
            json!({"catalog_revision": revision, "rule_name": "Rule", "extra": 1}),
        ];
        for bad in invalid_cases {
            assert!(preview(&json!({"action": "ignore_rules.upsert", "ignore_rule": bad})).is_err());
        }
        assert!(preview(&json!({"action": "ignore_rules.upsert", "ignore_rule": {"catalog_revision": revision, "rule_name": "Rule"}, "extra": 1})).is_err());
    }

    #[test]
    fn ignore_rules_delete_checks_constraints() {
        let revision = "a".repeat(64);
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for names in [
            json!(["RuleA"]),
            json!(["RuleA", "RuleB"]),
            json!(["A".repeat(1024)]),
        ] {
            let req = json!({"action": "ignore_rules.delete", "ignore_rule": {"catalog_revision": revision, "rule_names": names}});
            assert_eq!(preview(&req).unwrap(), *req.as_object().unwrap());
        }
        let too_many: Vec<String> = (0..101).map(|i| format!("R{i}")).collect();
        for bad in [
            json!({"catalog_revision": "bad", "rule_names": ["A"]}),
            json!({"catalog_revision": revision}),
            json!({"catalog_revision": revision, "rule_names": []}),
            json!({"catalog_revision": revision, "rule_names": ["A", "A"]}),
            json!({"catalog_revision": revision, "rule_names": too_many}),
            json!({"catalog_revision": revision, "rule_names": [""]}),
            json!({"catalog_revision": revision, "rule_names": ["Bad\nRule"]}),
            json!({"catalog_revision": revision, "rule_names": ["A\u{0000}B"]}),
            json!({"catalog_revision": revision, "rule_names": ["A".repeat(1025)]}),
            json!({"catalog_revision": revision, "rule_names": null}),
            json!({"catalog_revision": revision, "rule_names": ["A"], "rule_name": "A"}),
        ] {
            assert!(preview(&json!({"action": "ignore_rules.delete", "ignore_rule": bad})).is_err());
        }
        assert!(preview(&json!({"action": "ignore_rules.delete", "ignore_rule": {"catalog_revision": revision, "rule_names": ["A"]}, "extra": 1})).is_err());
    }

    #[test]
    fn ignore_rules_restore_defaults_checks_constraints() {
        let revision = "a".repeat(64);
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let valid = json!({"action": "ignore_rules.restore_defaults", "ignore_rule": {"catalog_revision": revision}});
        assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        for bad in [
            json!({}),
            json!({"catalog_revision": "bad"}),
            json!({"catalog_revision": null}),
            json!({"catalog_revision": revision, "rule_name": "A"}),
            json!({"catalog_revision": revision, "rule_names": ["A"]}),
        ] {
            assert!(preview(&json!({"action": "ignore_rules.restore_defaults", "ignore_rule": bad})).is_err());
        }
        assert!(preview(&json!({"action": "ignore_rules.restore_defaults", "ignore_rule": {"catalog_revision": revision}, "extra": 1})).is_err());
    }

    #[test]
    fn configuration_restore_process_path_checks_constraints() {
        let revision = "a".repeat(64);
        let tab = format!("{revision}:source:0");
        let row = format!("{revision}:row:0:0");
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let valid = json!({"action": "configuration.restore_process_path", "source_tab_ref": tab});
        assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        for bad in [
            json!({"action": "configuration.restore_process_path"}),
            json!({"action": "configuration.restore_process_path", "source_tab_ref": row}),
            json!({"action": "configuration.restore_process_path", "source_tab_ref": tab, "extra": true}),
        ] {
            assert!(preview(&bad).is_err());
        }
    }

    #[test]
    fn general_display_scale_checks_bounds() {
        let revision = "a".repeat(64);
        let tab = format!("{revision}:source:0");
        let row = format!("{revision}:row:0:0");
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for scale in [0, 1, 2, 5, 6, 10] {
            let valid = json!({"action": "general.set_display_scale", "source_tab_ref": tab, "display_scale": scale});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({"action": "general.set_display_scale", "source_tab_ref": tab}),
            json!({"action": "general.set_display_scale", "display_scale": 2}),
            json!({"action": "general.set_display_scale", "source_tab_ref": row, "display_scale": 2}),
            json!({"action": "general.set_display_scale", "source_tab_ref": tab, "display_scale": -1}),
            json!({"action": "general.set_display_scale", "source_tab_ref": tab, "display_scale": 11}),
            json!({"action": "general.set_display_scale", "source_tab_ref": tab, "display_scale": 1.5}),
            json!({"action": "general.set_display_scale", "source_tab_ref": tab, "display_scale": true}),
            json!({"action": "general.set_display_scale", "source_tab_ref": tab, "display_scale": null}),
            json!({"action": "general.set_display_scale", "source_tab_ref": tab, "display_scale": 2, "extra": 1}),
        ] {
            assert!(preview(&bad).is_err());
        }
    }

    #[test]
    fn configuration_gyro2mouse_options_checks_bounds() {
        let revision = "a".repeat(64);
        let tab = format!("{revision}:source:0");
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for fields in [
            json!({"mouse_x_source": 0}),
            json!({"mouse_y_source": 2}),
            json!({"mouse_x_revert": true}),
            json!({"mouse_y_revert": false}),
            json!({"mouse_x_source": 0, "mouse_y_source": 2, "mouse_x_revert": true, "mouse_y_revert": false}),
        ] {
            let valid = json!({"action": "configuration.set_gyro2mouse_options", "source_tab_ref": tab, "gyro2mouse_options": fields});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"mouse_x_source": -1}),
            json!({"mouse_x_source": 3}),
            json!({"mouse_y_source": -1}),
            json!({"mouse_y_source": 3}),
            json!({"mouse_x_source": 1.5}),
            json!({"mouse_y_source": true}),
            json!({"mouse_x_source": null}),
            json!({"mouse_x_revert": 1}),
            json!({"mouse_y_revert": "true"}),
            json!({"mouse_y_revert": null}),
            json!({"mouse_x_source": 1, "extra": 1}),
        ] {
            assert!(preview(&json!({"action": "configuration.set_gyro2mouse_options", "source_tab_ref": tab, "gyro2mouse_options": bad})).is_err());
        }
        assert!(preview(&json!({"action": "configuration.set_gyro2mouse_options", "source_tab_ref": tab, "gyro2mouse_options": {"mouse_x_source": 1}, "extra": 1})).is_err());
    }

    #[test]
    fn configuration_gamepad_thresholds_checks_bounds() {
        let revision = "a".repeat(64);
        let tab = format!("{revision}:source:0");
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for groups in [
            json!({"lt": {"press": 80, "light_press": 50, "release": 20}}),
            json!({"rt": {"press": 100, "light_press": 100, "release": 100}}),
            json!({"ls": {"push": 0, "light_push": 0, "release": 0}}),
            json!({"rs": {"push": 85, "light_push": 45}}),
            json!({"lt": {"press": 70}, "rs": {"release": 10}}),
        ] {
            let valid = json!({"action": "configuration.set_gamepad_thresholds", "source_tab_ref": tab, "gamepad_thresholds": groups});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"lt": {}}),
            json!({"unknown": {"press": 50}}),
            json!({"lt": {"push": 50}}),
            json!({"ls": {"press": 50}}),
            json!({"lt": {"press": -1}}),
            json!({"rt": {"press": 101}}),
            json!({"ls": {"push": 1.5}}),
            json!({"rs": {"push": true}}),
            json!({"lt": {"press": null}}),
            json!({"lt": null}),
            json!({"lt": {"light_press": 60, "release": 65}}),
            json!({"rt": {"press": 40, "light_press": 45}}),
            json!({"ls": {"push": 30, "release": 35}}),
        ] {
            assert!(preview(&json!({"action": "configuration.set_gamepad_thresholds", "source_tab_ref": tab, "gamepad_thresholds": bad})).is_err());
        }
        assert!(preview(&json!({"action": "configuration.set_gamepad_thresholds", "source_tab_ref": tab, "gamepad_thresholds": {"lt": {"press": 50}}, "extra": 1})).is_err());
    }

    #[test]
    fn configuration_gamepad_touchpad_checks_bounds_and_precision() {
        let revision = "a".repeat(64);
        let tab = format!("{revision}:source:0");
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for (input, expected) in [
            (json!({"x_speed": 0}), json!({"x_speed": 0.0})),
            (json!({"y_speed": 200}), json!({"y_speed": 200.0})),
            (
                json!({"x_speed": 12.34, "y_speed": 0.5, "invert_x": true, "invert_y": false}),
                json!({"x_speed": 12.34, "y_speed": 0.5, "invert_x": true, "invert_y": false}),
            ),
            (json!({"invert_x": false}), json!({"invert_x": false})),
            (json!({"invert_y": true}), json!({"invert_y": true})),
        ] {
            let valid = json!({"action": "configuration.set_gamepad_touchpad", "source_tab_ref": tab, "gamepad_touchpad": input});
            let expected_wire = json!({"action": "configuration.set_gamepad_touchpad", "source_tab_ref": tab, "gamepad_touchpad": expected});
            assert_eq!(preview(&valid).unwrap(), *expected_wire.as_object().unwrap());
        }
        for bad in [
            json!({}),
            json!({"x_speed": -0.01}),
            json!({"y_speed": 200.01}),
            json!({"x_speed": 1.234}),
            json!({"y_speed": 0.005}),
            json!({"x_speed": "0.5"}),
            json!({"x_speed": true}),
            json!({"x_speed": null}),
            json!({"invert_x": 1}),
            json!({"invert_y": null}),
            json!({"invert_x": true, "extra": false}),
        ] {
            assert!(preview(&json!({"action": "configuration.set_gamepad_touchpad", "source_tab_ref": tab, "gamepad_touchpad": bad})).is_err());
        }
        assert!(preview(&json!({"action": "configuration.set_gamepad_touchpad", "source_tab_ref": tab, "gamepad_touchpad": {"x_speed": 0.5}, "extra": 1})).is_err());
    }

    #[test]
    fn configuration_accept_virtual_gamepad_input_requires_tab_and_boolean() {
        let revision = "a".repeat(64);
        let tab = format!("{revision}:source:0");
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        for enabled in [true, false] {
            let valid = json!({"action": "configuration.set_accept_virtual_gamepad_input", "source_tab_ref": tab, "accept_virtual_gamepad_input": enabled});
            assert_eq!(preview(&valid).unwrap(), *valid.as_object().unwrap());
        }
        for bad in [
            json!({"action": "configuration.set_accept_virtual_gamepad_input", "source_tab_ref": tab}),
            json!({"action": "configuration.set_accept_virtual_gamepad_input", "source_tab_ref": tab, "accept_virtual_gamepad_input": 1}),
            json!({"action": "configuration.set_accept_virtual_gamepad_input", "source_tab_ref": tab, "accept_virtual_gamepad_input": "true"}),
            json!({"action": "configuration.set_accept_virtual_gamepad_input", "source_tab_ref": tab, "accept_virtual_gamepad_input": null}),
            json!({"action": "configuration.set_accept_virtual_gamepad_input", "source_tab_ref": tab, "accept_virtual_gamepad_input": true, "extra": 1}),
        ] {
            assert!(preview(&bad).is_err());
        }
    }

    #[test]
    fn configuration_vbutton_panel_checks_all_constraints() {
        let revision = "a".repeat(64);
        let tab = format!("{revision}:source:0");
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let valid_full = json!({
            "columns": 1, "max_rows": 999, "button_width": 4, "button_height": 640,
            "opacity": 0.75, "always_on_top": false, "default_show": true,
            "margin": 0, "radius": 100, "drag_enabled": false,
            "reference_point": 11, "offset_x": -50000, "offset_y": 50000,
            "font_size": 72, "font_weight": 2, "font_family": "Consolas",
            "bg_color": "#AA112233", "button_color": "#224466",
            "pressed_color": "#112233", "locked_color": "#445566", "text_color": "#DDEEFF"
        });
        let wire = json!({"action": "configuration.set_vbutton_panel_settings", "source_tab_ref": tab, "vbutton_panel": valid_full});
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());
        let subset = json!({"action": "configuration.set_vbutton_panel_settings", "source_tab_ref": tab, "vbutton_panel": {"columns": 4, "font_family": ""}});
        assert_eq!(preview(&subset).unwrap(), *subset.as_object().unwrap());
        for bad in [
            json!({}),
            json!({"columns": 0}),
            json!({"columns": 21}),
            json!({"max_rows": 1}),
            json!({"max_rows": 1000}),
            json!({"button_width": 3}),
            json!({"button_height": 641}),
            json!({"opacity": 0.09}),
            json!({"opacity": 1.01}),
            json!({"opacity": 0.555}),
            json!({"margin": -1}),
            json!({"radius": 101}),
            json!({"reference_point": -1}),
            json!({"reference_point": 12}),
            json!({"offset_x": -50001}),
            json!({"offset_y": 50001}),
            json!({"font_size": 0}),
            json!({"font_size": 73}),
            json!({"font_weight": 3}),
            json!({"font_family": "Consolas\n"}),
            json!({"font_family": "A".repeat(256)}),
            json!({"bg_color": "#112233"}),
            json!({"button_color": "#ff112233"}),
            json!({"columns": null}),
            json!({"columns": 3, "extra": 1}),
        ] {
            assert!(preview(&json!({"action": "configuration.set_vbutton_panel_settings", "source_tab_ref": tab, "vbutton_panel": bad})).is_err());
        }
    }

    #[test]
    fn notification_style_checks_all_constraints() {
        let tab = format!("{}:source:0", "a".repeat(64));
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let valid_full = json!({
            "font_color": "#AB1234",
            "background_color": "#88112233",
            "font_family": "Consolas",
            "font_size": 72,
            "font_weight": 0,
            "font_italic": true,
            "display_duration": 0,
            "fade_in_duration": 99999,
            "fade_out_duration": 500,
            "border_radius": 1000,
            "padding": 0,
            "opacity": 0.0,
            "x_offset": -5000,
            "y_offset": 5000
        });
        for action in [
            "general.set_notification_style",
            "configuration.set_custom_notification_style",
        ] {
            let wire = json!({"action": action, "source_tab_ref": tab, "notification_style": valid_full});
            assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());
            let subset = json!({"action": action, "source_tab_ref": tab, "notification_style": {"font_family": "", "opacity": 0.65}});
            assert_eq!(preview(&subset).unwrap(), *subset.as_object().unwrap());
            for bad in [
                json!({}),
                json!({"font_color": "#88112233"}),
                json!({"background_color": "#112233"}),
                json!({"font_size": 0}),
                json!({"font_size": 73}),
                json!({"font_weight": 3}),
                json!({"font_italic": 1}),
                json!({"display_duration": -1}),
                json!({"fade_in_duration": 100000}),
                json!({"border_radius": 1001}),
                json!({"padding": -1}),
                json!({"opacity": -0.01}),
                json!({"opacity": 1.01}),
                json!({"opacity": 0.123}),
                json!({"x_offset": -5001}),
                json!({"y_offset": 5001}),
                json!({"font_family": "Consolas\n"}),
                json!({"font_family": "A".repeat(256)}),
                json!({"font_size": null}),
                json!({"font_size": 16, "extra": 1}),
            ] {
                assert!(preview(&json!({"action": action, "source_tab_ref": tab, "notification_style": bad})).is_err());
            }
        }
    }

    #[test]
    fn general_tray_icons_checks_constraints() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let full = json!({
            "action": "general.set_tray_icons",
            "source_tab_ref": tab,
            "tray_icons": {
                "idle": ":/Black.ico",
                "monitoring": "default",
                "global": "custom_trayicons/custom.ico",
                "matched": ":/Yellow.ico",
            }
        });
        assert_eq!(preview(&full).unwrap(), *full.as_object().unwrap());

        for field in ["idle", "monitoring", "global", "matched"] {
            let subset = json!({
                "action": "general.set_tray_icons",
                "source_tab_ref": tab,
                "tray_icons": {field: ":/Blue1.ico"}
            });
            assert_eq!(preview(&subset).unwrap(), *subset.as_object().unwrap());
        }

        for bad in [
            json!({}),
            json!({"idle": ""}),
            json!({"monitoring": null}),
            json!({"global": ":/Black.ico\n"}),
            json!({"matched": ":/Black.ico\r"}),
            json!({"idle": ":/Black.ico\0"}),
            json!({"idle": "A".repeat(256)}),
            json!({"idle": 123}),
            json!({"idle": ":/Black.ico", "extra": 1}),
        ] {
            assert!(preview(&json!({"action": "general.set_tray_icons", "source_tab_ref": tab, "tray_icons": bad})).is_err());
        }
    }

    #[test]
    fn tab_floating_window_checks_constraints() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let valid_full = json!({
            "background_color": "#AA112233",
            "size": 128,
            "radius": 24,
            "opacity": 0.65,
            "reference_point": 11,
            "position_x": -120,
            "position_y": 240,
            "mouse_pass_through": true,
            "mouse_pass_through_switch_key": "None"
        });
        let wire = json!({
            "action": "tab.set_floating_window",
            "source_tab_ref": tab,
            "floating_window": valid_full
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());

        let subset = json!({
            "action": "tab.set_floating_window",
            "source_tab_ref": tab,
            "floating_window": {"background_color": "default", "size": 16, "opacity": 0.1}
        });
        assert_eq!(preview(&subset).unwrap(), *subset.as_object().unwrap());

        for bad in [
            json!({}),
            json!({"background_color": "#112233"}),
            json!({"size": 15}),
            json!({"size": 641}),
            json!({"radius": -1}),
            json!({"radius": 321}),
            json!({"opacity": 0.09}),
            json!({"opacity": 1.01}),
            json!({"opacity": 0.555}),
            json!({"reference_point": -1}),
            json!({"reference_point": 12}),
            json!({"position_x": -50001}),
            json!({"position_y": 50001}),
            json!({"mouse_pass_through": 1}),
            json!({"mouse_pass_through_switch_key": ""}),
            json!({"mouse_pass_through_switch_key": "F3\n"}),
            json!({"mouse_pass_through_switch_key": "A".repeat(65)}),
            json!({"size": null}),
            json!({"size": 64, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "tab.set_floating_window",
                "source_tab_ref": tab,
                "floating_window": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn mapping_crosshair_validation() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let row = format!("{}:row:0:0", "a".repeat(64));
        let tab = format!("{}:source:0", "a".repeat(64));
        let valid_full = json!({
            "center_color": "#AABBCC",
            "center_size": 500,
            "center_opacity": 255,
            "crosshair_color": "default",
            "crosshair_width": 1,
            "crosshair_length": 900,
            "crosshair_opacity": 0,
            "show_center": false,
            "show_top": true,
            "show_bottom": false,
            "show_left": true,
            "show_right": false,
            "x_offset": -5000,
            "y_offset": 5000
        });
        let wire = json!({
            "action": "mapping.set_crosshair",
            "source_ref": row,
            "crosshair": valid_full
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());

        let subset = json!({
            "action": "mapping.set_crosshair",
            "source_ref": row,
            "crosshair": {"center_color": "default", "x_offset": 0}
        });
        assert_eq!(preview(&subset).unwrap(), *subset.as_object().unwrap());

        assert!(preview(&json!({
            "action": "mapping.set_crosshair",
            "source_ref": tab,
            "crosshair": {"center_size": 5}
        }))
        .is_err());

        for bad in [
            json!({}),
            json!({"center_color": "#11223344"}),
            json!({"crosshair_color": "70a1ff"}),
            json!({"center_size": 0}),
            json!({"center_size": 501}),
            json!({"center_opacity": -1}),
            json!({"center_opacity": 256}),
            json!({"crosshair_width": 0}),
            json!({"crosshair_width": 501}),
            json!({"crosshair_length": 0}),
            json!({"crosshair_length": 901}),
            json!({"crosshair_opacity": 256}),
            json!({"show_center": 1}),
            json!({"x_offset": -5001}),
            json!({"y_offset": 5001}),
            json!({"x_offset": 1.5}),
            json!({"center_size": null}),
            json!({"center_size": 2, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "mapping.set_crosshair",
                "source_ref": row,
                "crosshair": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn mapping_floating_button_checks_constraints() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let row = format!("{}:row:0:0", "a".repeat(64));
        let tab = format!("{}:source:0", "a".repeat(64));
        let valid_full = json!({
            "enable": true,
            "label": "Attack-01",
            "show_on_mapping_start": false,
            "show_tool_tip": true,
            "sync_pressed_locked_state": false,
            "always_on_top": false,
            "mouse_pass_through": true,
            "drag_to_move": false,
            "sync_group_id": 999,
            "button_color": "#80AABBCC",
            "pressed_color": "#112233",
            "locked_color": "default",
            "text_color": "#FFEEDD",
            "border_color": "#40010203",
            "border_width": 50,
            "width": 640,
            "height": 4,
            "font_size": 72,
            "font_weight": 2,
            "font_family": "Consolas",
            "radius": 1000,
            "normal_opacity": 0.01,
            "pressed_opacity": 0.55,
            "locked_opacity": 1.0,
            "enable_gradient_fill": false,
            "enable_hover_animation": true,
            "hover_effect_strength": 200,
            "hover_glow_strength": 0,
            "hover_contrast_mode": 3,
            "hover_custom_color": "#CC556677",
            "hover_animation_duration": 500,
            "reference_point": 11,
            "x_offset": -50000,
            "y_offset": 50000
        });
        let wire = json!({
            "action": "mapping.set_floating_button",
            "source_ref": row,
            "floating_button": valid_full
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());

        let style_wire = json!({
            "action": "mapping.set_floating_button",
            "source_ref": row,
            "floating_button": {"style_code": "FBS1;w=120;h=40", "enable": true}
        });
        assert_eq!(preview(&style_wire).unwrap(), *style_wire.as_object().unwrap());

        let long_style_wire = json!({
            "action": "mapping.set_floating_button",
            "source_ref": row,
            "floating_button": {"style_code": format!("FBS1;w=120;ff={}", "%E4%B8%AD".repeat(255))}
        });
        assert_eq!(preview(&long_style_wire).unwrap(), *long_style_wire.as_object().unwrap());

        assert!(preview(&json!({
            "action": "mapping.set_floating_button",
            "source_tab_ref": tab,
            "floating_button": {"enable": true}
        }))
        .is_err());

        for bad in [
            json!({}),
            json!({"style_code": "   "}),
            json!({"style_code": "FBS1;w=1\n2"}),
            json!({"style_code": "A".repeat(4097)}),
            json!({"label": "bad#label"}),
            json!({"label": "bad|label"}),
            json!({"label": "bad\nlabel"}),
            json!({"label": "A".repeat(256)}),
            json!({"font_family": "Consolas\n"}),
            json!({"font_family": "A".repeat(256)}),
            json!({"sync_group_id": -1}),
            json!({"sync_group_id": 1000}),
            json!({"button_color": "#12345"}),
            json!({"border_width": 51}),
            json!({"width": 3}),
            json!({"width": 641}),
            json!({"height": 3}),
            json!({"font_size": 0}),
            json!({"font_size": 73}),
            json!({"font_weight": 3}),
            json!({"radius": 1001}),
            json!({"normal_opacity": 0.0}),
            json!({"pressed_opacity": 1.01}),
            json!({"locked_opacity": 0.123}),
            json!({"hover_effect_strength": 201}),
            json!({"hover_glow_strength": -1}),
            json!({"hover_contrast_mode": 4}),
            json!({"hover_animation_duration": 79}),
            json!({"hover_animation_duration": 501}),
            json!({"reference_point": 12}),
            json!({"x_offset": -50001}),
            json!({"y_offset": 50001}),
            json!({"x_offset": 1.5}),
            json!({"enable": 1}),
            json!({"enable": null}),
            json!({"enable": true, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "mapping.set_floating_button",
                "source_ref": row,
                "floating_button": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn floating_button_sync_checks_constraints() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let drag = json!({
            "action": "general.set_floating_button_drag_coordinate",
            "source_tab_ref": tab,
            "show_drag_coordinate": false
        });
        assert_eq!(preview(&drag).unwrap(), *drag.as_object().unwrap());
        for bad in [
            json!({"action": "general.set_floating_button_drag_coordinate", "source_tab_ref": tab}),
            json!({"action": "general.set_floating_button_drag_coordinate", "source_tab_ref": tab, "show_drag_coordinate": 1}),
            json!({"action": "general.set_floating_button_drag_coordinate", "source_tab_ref": tab, "show_drag_coordinate": true, "extra": 1}),
        ] {
            assert!(preview(&bad).is_err());
        }

        let note = json!({
            "action": "configuration.set_floating_button_sync_group_note",
            "source_tab_ref": tab,
            "sync_group_note": {"group_id": 12, "note": "同步组😀"}
        });
        assert_eq!(preview(&note).unwrap(), *note.as_object().unwrap());
        let clear_note = json!({
            "action": "configuration.set_floating_button_sync_group_note",
            "source_tab_ref": tab,
            "sync_group_note": {"group_id": 999, "note": ""}
        });
        assert_eq!(preview(&clear_note).unwrap(), *clear_note.as_object().unwrap());
        for bad in [
            json!({"group_id": 0, "note": "ok"}),
            json!({"group_id": 1000, "note": "ok"}),
            json!({"group_id": 1.5, "note": "ok"}),
            json!({"group_id": 1, "note": "a\nb"}),
            json!({"group_id": 1, "note": "A".repeat(1025)}),
            json!({"group_id": 1}),
            json!({"group_id": 1, "note": "ok", "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "configuration.set_floating_button_sync_group_note",
                "source_tab_ref": tab,
                "sync_group_note": bad
            }))
            .is_err());
        }

        let move_both = json!({
            "action": "mapping.move_floating_button_sync_group",
            "source_tab_ref": tab,
            "sync_group_move": {"group_id": 1, "delta_x": -100000, "delta_y": 100000}
        });
        assert_eq!(preview(&move_both).unwrap(), *move_both.as_object().unwrap());
        let move_x = json!({
            "action": "mapping.move_floating_button_sync_group",
            "source_tab_ref": tab,
            "sync_group_move": {"group_id": 999, "delta_x": 15}
        });
        assert_eq!(preview(&move_x).unwrap(), *move_x.as_object().unwrap());
        for bad in [
            json!({"group_id": 0, "delta_x": 1}),
            json!({"group_id": 1000, "delta_y": 1}),
            json!({"group_id": 1}),
            json!({"group_id": 1, "delta_x": 0}),
            json!({"group_id": 1, "delta_x": 0, "delta_y": 0}),
            json!({"group_id": 1, "delta_x": 100001}),
            json!({"group_id": 1, "delta_y": -100001}),
            json!({"group_id": 1, "delta_x": 1.5}),
            json!({"group_id": 1, "delta_x": null}),
            json!({"group_id": 1, "delta_x": 1, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "mapping.move_floating_button_sync_group",
                "source_tab_ref": tab,
                "sync_group_move": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn general_ui_preferences_validation() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let wire = json!({
            "action": "general.set_ui_preferences",
            "source_tab_ref": tab,
            "general_ui_preferences": {
                "language": 1,
                "theme": 2,
                "notification_position": 5,
                "show_process_list": false,
                "update_site": 1,
                "startup_minimized": true,
                "window_switch_key": "L-Ctrl+F7"
            }
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());
        for bad in [
            json!({}),
            json!({"language": -1}),
            json!({"language": 3}),
            json!({"language": null}),
            json!({"theme": -1}),
            json!({"theme": 3}),
            json!({"notification_position": -1}),
            json!({"notification_position": 7}),
            json!({"show_process_list": "true"}),
            json!({"update_site": -1}),
            json!({"update_site": 2}),
            json!({"startup_minimized": 1}),
            json!({"window_switch_key": ""}),
            json!({"window_switch_key": "   "}),
            json!({"window_switch_key": "L-Ctrl+A\nB"}),
            json!({"window_switch_key": "A".repeat(257)}),
            json!({"language": 0, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "general.set_ui_preferences",
                "source_tab_ref": tab,
                "general_ui_preferences": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn general_behavior_validation() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let wire = json!({
            "action": "general.set_behavior",
            "source_tab_ref": tab,
            "general_behavior": {
                "startup_auto_monitoring": true,
                "close_to_system_tray": false,
                "mapping_start_action_mode": 1
            }
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());
        let partial = json!({
            "action": "general.set_behavior",
            "source_tab_ref": tab,
            "general_behavior": {
                "close_to_system_tray": true
            }
        });
        assert_eq!(preview(&partial).unwrap(), *partial.as_object().unwrap());
        for bad in [
            json!({}),
            json!({"startup_auto_monitoring": 1}),
            json!({"startup_auto_monitoring": null}),
            json!({"close_to_system_tray": "false"}),
            json!({"mapping_start_action_mode": -1}),
            json!({"mapping_start_action_mode": 2}),
            json!({"mapping_start_action_mode": null}),
            json!({"startup_auto_monitoring": true, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "general.set_behavior",
                "source_tab_ref": tab,
                "general_behavior": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn profile_hotkeys_and_description_validation() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let wire_hotkeys = json!({
            "action": "configuration.set_mapping_hotkeys",
            "source_tab_ref": tab,
            "mapping_hotkeys": {
                "mapping_start_key": "L-Ctrl+F8",
                "mapping_stop_key": "L-Shift+F9"
            }
        });
        assert_eq!(preview(&wire_hotkeys).unwrap(), *wire_hotkeys.as_object().unwrap());
        let wire_desc = json!({
            "action": "configuration.set_description",
            "source_tab_ref": tab,
            "description": "测试说明🎮"
        });
        assert_eq!(preview(&wire_desc).unwrap(), *wire_desc.as_object().unwrap());
        let clear_desc = json!({
            "action": "configuration.set_description",
            "source_tab_ref": tab,
            "description": ""
        });
        assert_eq!(preview(&clear_desc).unwrap(), *clear_desc.as_object().unwrap());
        for bad in [
            json!({}),
            json!({"mapping_start_key": ""}),
            json!({"mapping_stop_key": "   "}),
            json!({"mapping_start_key": null}),
            json!({"mapping_stop_key": 123}),
            json!({"mapping_start_key": "L-Ctrl+A\nB"}),
            json!({"mapping_stop_key": "A".repeat(257)}),
            json!({"mapping_start_key": "F8", "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "configuration.set_mapping_hotkeys",
                "source_tab_ref": tab,
                "mapping_hotkeys": bad
            }))
            .is_err());
        }
        for bad_desc in [
            json!(null),
            json!(123),
            json!("Line1\nLine2"),
            json!("Line1\rLine2"),
            json!("A".repeat(1025)),
        ] {
            assert!(preview(&json!({
                "action": "configuration.set_description",
                "source_tab_ref": tab,
                "description": bad_desc
            }))
            .is_err());
        }
    }

    #[test]
    fn configuration_gyro2mouse_params_checks_bounds_precision_and_pairs() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let wire = json!({
            "action": "configuration.set_gyro2mouse_params",
            "source_tab_ref": tab,
            "gyro2mouse_params": {
                "x_speed": 12.35,
                "y_speed": 99.99,
                "min_x_sensitivity": 0.0,
                "max_x_sensitivity": 200.0,
                "min_y_sensitivity": 7.5,
                "max_y_sensitivity": 7.5,
                "min_threshold": 1.5,
                "max_threshold": 500.0
            }
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());

        let neg_zero = json!({
            "action": "configuration.set_gyro2mouse_params",
            "source_tab_ref": tab,
            "gyro2mouse_params": {"y_speed": -0.0}
        });
        assert!(preview(&neg_zero).is_ok());

        for bad in [
            json!({}),
            json!({"x_speed": -0.01}),
            json!({"y_speed": 100.0}),
            json!({"x_speed": 1.234}),
            json!({"min_x_sensitivity": -0.1}),
            json!({"max_x_sensitivity": 200.1}),
            json!({"min_y_sensitivity": 7.25}),
            json!({"max_y_sensitivity": 15.12}),
            json!({"min_threshold": -0.1}),
            json!({"max_threshold": 500.1}),
            json!({"min_threshold": 1.55}),
            json!({"min_x_sensitivity": 20.1, "max_x_sensitivity": 20.0}),
            json!({"min_y_sensitivity": 30.0, "max_y_sensitivity": 15.0}),
            json!({"min_threshold": 50.1, "max_threshold": 50.0}),
            json!({"x_speed": null}),
            json!({"x_speed": "3.0"}),
            json!({"x_speed": 3.0, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "configuration.set_gyro2mouse_params",
                "source_tab_ref": tab,
                "gyro2mouse_params": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn configuration_vjoy_mouse_settings_checks_bounds_and_types() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let wire = json!({
            "action": "configuration.set_vjoy_mouse_settings",
            "source_tab_ref": tab,
            "vjoy_mouse_settings": {
                "x_sensitivity": 0,
                "y_sensitivity": 50000,
                "invert_x": true,
                "invert_y": false,
                "recenter_timeout_ms": 1000,
                "lock_cursor": true,
                "direct_mode": true
            }
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());

        let partial = json!({
            "action": "configuration.set_vjoy_mouse_settings",
            "source_tab_ref": tab,
            "vjoy_mouse_settings": {"recenter_timeout_ms": 0}
        });
        assert!(preview(&partial).is_ok());

        let integral_float = json!({
            "action": "configuration.set_vjoy_mouse_settings",
            "source_tab_ref": tab,
            "vjoy_mouse_settings": {
                "x_sensitivity": 4000.0,
                "y_sensitivity": 50000.0,
                "recenter_timeout_ms": -0.0
            }
        });
        let expected_canonical = json!({
            "action": "configuration.set_vjoy_mouse_settings",
            "source_tab_ref": tab,
            "vjoy_mouse_settings": {
                "x_sensitivity": 4000,
                "y_sensitivity": 50000,
                "recenter_timeout_ms": 0
            }
        });
        assert_eq!(
            preview(&integral_float).unwrap(),
            *expected_canonical.as_object().unwrap()
        );

        for bad in [
            json!({}),
            json!({"x_sensitivity": -1}),
            json!({"x_sensitivity": -1.0}),
            json!({"x_sensitivity": 50001}),
            json!({"x_sensitivity": 50001.0}),
            json!({"x_sensitivity": 4000.5}),
            json!({"y_sensitivity": 12.5}),
            json!({"x_sensitivity": true}),
            json!({"x_sensitivity": null}),
            json!({"recenter_timeout_ms": -1}),
            json!({"recenter_timeout_ms": -1.0}),
            json!({"recenter_timeout_ms": 1001}),
            json!({"recenter_timeout_ms": 1001.0}),
            json!({"recenter_timeout_ms": 50.5}),
            json!({"invert_x": 1}),
            json!({"invert_y": "true"}),
            json!({"lock_cursor": null}),
            json!({"direct_mode": 0}),
            json!({"x_sensitivity": 4000, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "configuration.set_vjoy_mouse_settings",
                "source_tab_ref": tab,
                "vjoy_mouse_settings": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn configuration_forza_settings_checks_bounds_precision_and_types() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let wire = json!({
            "action": "configuration.set_forza_settings",
            "source_tab_ref": tab,
            "forza_settings": {
                "brake_threshold": 0.00001,
                "accel_threshold": 1000.0,
                "data_port": 65535
            }
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());

        let integral_float = json!({
            "action": "configuration.set_forza_settings",
            "source_tab_ref": tab,
            "forza_settings": {
                "brake_threshold": 12.34567,
                "data_port": 5300.0
            }
        });
        let expected_canonical = json!({
            "action": "configuration.set_forza_settings",
            "source_tab_ref": tab,
            "forza_settings": {
                "brake_threshold": 12.34567,
                "data_port": 5300
            }
        });
        assert_eq!(
            preview(&integral_float).unwrap(),
            *expected_canonical.as_object().unwrap()
        );

        for bad in [
            json!({}),
            json!({"brake_threshold": 0.0}),
            json!({"brake_threshold": -0.00001}),
            json!({"brake_threshold": 0.000009}),
            json!({"brake_threshold": 1000.00001}),
            json!({"brake_threshold": 1.234567}),
            json!({"brake_threshold": null}),
            json!({"accel_threshold": 0.0}),
            json!({"accel_threshold": 1000.00001}),
            json!({"accel_threshold": 7.000001}),
            json!({"accel_threshold": "7.0"}),
            json!({"data_port": 0}),
            json!({"data_port": 0.0}),
            json!({"data_port": 65536}),
            json!({"data_port": 65536.0}),
            json!({"data_port": 5300.5}),
            json!({"data_port": true}),
            json!({"data_port": null}),
            json!({"data_port": 5300, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "configuration.set_forza_settings",
                "source_tab_ref": tab,
                "forza_settings": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn configuration_system_filter_key_settings_checks_fields_and_types() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        for good in [
            json!({"enable_system_filter_key": true}),
            json!({"enable_system_filter_key": false}),
            json!({"disable_click_sound_on_enable": false}),
            json!({"enable_system_filter_key": true, "disable_click_sound_on_enable": false}),
            json!({"enable_system_filter_key": false, "disable_click_sound_on_enable": true}),
        ] {
            let parsed = preview(&json!({
                "action": "configuration.set_system_filter_key_settings",
                "source_tab_ref": tab,
                "system_filter_key_settings": good
            }))
            .unwrap();
            assert_eq!(parsed.get("action").and_then(Value::as_str), Some("configuration.set_system_filter_key_settings"));
        }
        for bad in [
            json!({}),
            json!({"enable_system_filter_key": 1}),
            json!({"enable_system_filter_key": "true"}),
            json!({"enable_system_filter_key": null}),
            json!({"disable_click_sound_on_enable": 0}),
            json!({"disable_click_sound_on_enable": "false"}),
            json!({"disable_click_sound_on_enable": null}),
            json!({"enable_system_filter_key": true, "extra": false}),
        ] {
            assert!(preview(&json!({
                "action": "configuration.set_system_filter_key_settings",
                "source_tab_ref": tab,
                "system_filter_key_settings": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn configuration_multi_input_filter_keys_checks_boolean_and_fields() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        for good in [true, false] {
            let parsed = preview(&json!({
                "action": "configuration.set_multi_input_filter_keys",
                "source_tab_ref": tab,
                "multi_input_filter_keys": good
            }))
            .unwrap();
            assert_eq!(parsed.get("action").and_then(Value::as_str), Some("configuration.set_multi_input_filter_keys"));
            assert_eq!(parsed.get("multi_input_filter_keys").and_then(Value::as_bool), Some(good));
        }
        for bad in [
            json!({"action": "configuration.set_multi_input_filter_keys", "source_tab_ref": tab}),
            json!({"action": "configuration.set_multi_input_filter_keys", "source_tab_ref": tab, "multi_input_filter_keys": 1}),
            json!({"action": "configuration.set_multi_input_filter_keys", "source_tab_ref": tab, "multi_input_filter_keys": "true"}),
            json!({"action": "configuration.set_multi_input_filter_keys", "source_tab_ref": tab, "multi_input_filter_keys": null}),
            json!({"action": "configuration.set_multi_input_filter_keys", "source_tab_ref": tab, "multi_input_filter_keys": true, "extra": false}),
        ] {
            assert!(preview(&bad).is_err());
        }
    }

    #[test]
    fn configuration_custom_icon_checks_relative_image_paths() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        for good in ["", "icons/game.png", "custom_trayicons/a.ico", "sub/logo.svg", "icons\\a.ICO"] {
            let parsed = preview(&json!({
                "action": "configuration.set_custom_icon",
                "source_tab_ref": tab,
                "custom_icon_path": good
            }))
            .unwrap();
            assert_eq!(parsed.get("action").and_then(Value::as_str), Some("configuration.set_custom_icon"));
            assert_eq!(parsed.get("custom_icon_path").and_then(Value::as_str), Some(good));
        }
        let too_long = format!("{}.png", "a".repeat(257));
        for bad in [
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": 123}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": null}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "../outside.png"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "/abs.png"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "\\abs.png"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "C:/abs.png"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "icons//a.png"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "icons/./a.png"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "icons/a.jpg"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "icons/a.png\n"}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": too_long}),
            json!({"action": "configuration.set_custom_icon", "source_tab_ref": tab, "custom_icon_path": "", "extra": 1}),
        ] {
            assert!(preview(&bad).is_err(), "expected error for {bad}");
        }
    }

    #[test]
    fn mapping_key_comments_checks_lists_and_bounds() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let row = format!("{}:row:0:0", "a".repeat(64));
        for good in [
            json!({"mapping_key_comments": []}),
            json!({"mapping_key_comments": ["step 1", ""]}),
            json!({"key_up_mapping_key_comments": ["up 1"]}),
            json!({"mapping_key_comments": ["a"], "key_up_mapping_key_comments": ["b"]}),
        ] {
            let parsed = preview(&json!({
                "action": "mapping.set_key_comments",
                "source_ref": row,
                "key_comments": good
            }))
            .unwrap();
            assert_eq!(parsed.get("action").and_then(Value::as_str), Some("mapping.set_key_comments"));
        }
        let too_long = "a".repeat(1025);
        let too_many: Vec<&str> = vec!["x"; 513];
        for bad in [
            json!({}),
            json!({"mapping_key_comments": "str"}),
            json!({"mapping_key_comments": [123]}),
            json!({"mapping_key_comments": null}),
            json!({"mapping_key_comments": [too_long]}),
            json!({"mapping_key_comments": too_many}),
            json!({"mapping_key_comments": ["bad\0nul"]}),
            json!({"mapping_key_comments": ["a"], "extra": []}),
        ] {
            assert!(
                preview(&json!({
                    "action": "mapping.set_key_comments",
                    "source_ref": row,
                    "key_comments": bad
                }))
                .is_err(),
                "expected error for {bad}"
            );
        }
    }

    #[test]
    fn tab_custom_image_validation() {
        let preview =
            |value: &Value| parse("qkm_preview_changes", value.as_object().unwrap().clone());
        let tab = format!("{}:source:0", "a".repeat(64));
        let wire = json!({
            "action": "tab.set_custom_image",
            "source_tab_ref": tab,
            "custom_image": {
                "image_path": "icons/Tab_01.ico",
                "show_position": 2,
                "padding": 12,
                "show_as_tray_icon": true,
                "show_as_floating_window": true,
                "tray_icon_pixel": "32x32"
            }
        });
        assert_eq!(preview(&wire).unwrap(), *wire.as_object().unwrap());

        let clear_wire = json!({
            "action": "tab.set_custom_image",
            "source_tab_ref": tab,
            "custom_image": {"image_path": "", "tray_icon_pixel": "default"}
        });
        assert_eq!(preview(&clear_wire).unwrap(), *clear_wire.as_object().unwrap());

        for bad in [
            json!({}),
            json!({"image_path": "C:/temp/a.ico"}),
            json!({"image_path": "../a.ico"}),
            json!({"image_path": "/a.ico"}),
            json!({"image_path": "icons/a.bmp"}),
            json!({"show_position": -1}),
            json!({"show_position": 3}),
            json!({"padding": -1}),
            json!({"padding": 1001}),
            json!({"show_as_tray_icon": 1}),
            json!({"show_as_floating_window": "true"}),
            json!({"tray_icon_pixel": "32×32"}),
            json!({"tray_icon_pixel": "0x32"}),
            json!({"tray_icon_pixel": "032x32"}),
            json!({"padding": null}),
            json!({"padding": 4, "extra": 1}),
        ] {
            assert!(preview(&json!({
                "action": "tab.set_custom_image",
                "source_tab_ref": tab,
                "custom_image": bad
            }))
            .is_err());
        }
    }

    #[test]
    fn macro_ops_checks_move_duplicate_and_rename() {
        let preview = |v: &Value| parse("qkm_preview_changes", v.as_object().unwrap().clone());
        let rev = "a".repeat(64);
        for good in [
            json!({"action":"macro.move","macro":{"catalog_revision":rev,"scope":"configuration","names":["M1"],"position":"up"}}),
            json!({"action":"macro.move","macro":{"catalog_revision":rev,"scope":"universal","names":["M1","M2"],"position":"bottom"}}),
            json!({"action":"macro.duplicate","macro":{"catalog_revision":rev,"scope":"configuration","names":["M1"],"copy_to":{"position":"top"}}}),
            json!({"action":"macro.duplicate","macro":{"catalog_revision":rev,"scope":"configuration","target_scope":"universal","names":["M1","M2"],"copy_to":{"position":"below","anchor_name":"U1"}}}),
            json!({"action":"macro.rename","macro":{"catalog_revision":rev,"scope":"configuration","old_name":"M1","new_name":"M1_new"}}),
        ] {
            assert!(preview(&good).is_ok(), "{good}");
        }
        for bad in [
            json!({"action":"macro.move","macro":{"catalog_revision":rev,"scope":"configuration","names":[],"position":"up"}}),
            json!({"action":"macro.move","macro":{"catalog_revision":rev,"scope":"configuration","names":["M1","M1"],"position":"up"}}),
            json!({"action":"macro.move","macro":{"catalog_revision":rev,"scope":"configuration","names":["M1"],"position":"left"}}),
            json!({"action":"macro.duplicate","macro":{"catalog_revision":rev,"scope":"configuration","names":["M1"],"copy_to":{"position":"top","anchor_name":"M1"}}}),
            json!({"action":"macro.duplicate","macro":{"catalog_revision":rev,"scope":"configuration","names":["M1"],"copy_to":{"position":"above"}}}),
            json!({"action":"macro.duplicate","macro":{"catalog_revision":rev,"scope":"configuration","target_scope":"bad","names":["M1"],"copy_to":{"position":"bottom"}}}),
            json!({"action":"macro.rename","macro":{"catalog_revision":rev,"scope":"configuration","old_name":"","new_name":"M2"}}),
            json!({"action":"macro.rename","macro":{"catalog_revision":rev,"scope":"configuration","old_name":"M1","new_name":"bad\u{0000}"}}),
            json!({"action":"macro.rename","macro":{"catalog_revision":rev,"scope":"configuration","old_name":"M1","new_name":"M2","extra":1}}),
        ] {
            assert!(preview(&bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn mapping_apply_mapping_code_validation() {
        let preview = |v: &Value| parse("qkm_preview_changes", v.as_object().unwrap().clone());
        let row = format!("{}:row:0:0", "a".repeat(64));
        let tab = format!("{}:source:0", "a".repeat(64));
        let good = json!({
            "action": "mapping.apply_mapping_code",
            "source_ref": row,
            "mapping_code": "KMC1;KeyMapData_Note=hello"
        });
        assert_eq!(preview(&good).unwrap(), *good.as_object().unwrap());
        for bad in [
            json!({"action": "mapping.apply_mapping_code", "source_ref": row}),
            json!({"action": "mapping.apply_mapping_code", "source_ref": tab, "mapping_code": "KMC1;KeyMapData_Note=a"}),
            json!({"action": "mapping.apply_mapping_code", "source_ref": row, "mapping_code": ""}),
            json!({"action": "mapping.apply_mapping_code", "source_ref": row, "mapping_code": "   "}),
            json!({"action": "mapping.apply_mapping_code", "source_ref": row, "mapping_code": "A".repeat(65537)}),
            json!({"action": "mapping.apply_mapping_code", "source_ref": row, "mapping_code": "KMC1;KeyMapData_Note=a\u{0000}"}),
            json!({"action": "mapping.apply_mapping_code", "source_ref": row, "mapping_code": "KMC1;KeyMapData_Note=a", "extra": 1}),
        ] {
            assert!(preview(&bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn extended_key_syntax_validation() {
        let preview = |v: &Value| parse("qkm_preview_changes", v.as_object().unwrap().clone());
        let rev = "a".repeat(64);
        let tab = format!("{rev}:source:0");
        let row = format!("{rev}:row:0:0");
        for good in [
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": "L-Ctrl+A⏲500", "mapping_key": "↓L-Shift»A⏱(30~60)»↑L-Shift"}),
            json!({"action": "mapping.update", "source_ref": row, "original_key": "VButton{My Button}", "mapping_key": "SendText(hello\nworld)", "key_up_mapping_key": ""}),
            json!({"action": "mapping.update", "source_ref": row, "key_up_mapping_key": "Repeat{A»B}x2"}),
        ] {
            assert!(preview(&good).is_ok(), "{good}");
        }
        for bad in [
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": "", "mapping_key": "A"}),
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": " A", "mapping_key": "A"}),
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": "A\nB", "mapping_key": "A"}),
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": "A\u{0000}B", "mapping_key": "A"}),
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": "A".repeat(1025), "mapping_key": "A"}),
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": "A", "mapping_key": "   "}),
            json!({"source_revision": rev, "source_tab_ref": tab, "original_key": "A", "mapping_key": "A\u{0000}B"}),
            json!({"action": "mapping.update", "source_ref": row, "key_up_mapping_key": "   "}),
            json!({"action": "mapping.update", "source_ref": row, "key_up_mapping_key": "A\u{0000}B"}),
        ] {
            assert!(preview(&bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn general_window_geometry_validation() {
        let rev = "a".repeat(64);
        let tab = format!("{rev}:source:0");
        let preview = |value: &Value| {
            parse(
                "qkm_preview_changes",
                value.as_object().unwrap().clone(),
            )
        };
        for ok in [
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"base_size": {"width": 1200, "height": 680}}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"position": {"x": 120, "y": 80}}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"splitter_sizes": [420, 680]}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"reset_splitter": true}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"base_size": {"width": 1130, "height": 462}, "position": {"x": -100, "y": 0}, "splitter_sizes": [500, 600]}}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"base_size": {"width": 1200, "height": 680}}}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"position": {"x": 120, "y": 80}}}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"splitter_sizes": [420, 680]}}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"reset_splitter": true}}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"position": {"x": 120, "y": 80}}, "after_stop_operation_id": "0123456789abcdef0123456789abcdef"}),
            json!({"action": "tab.rename", "source_tab_ref": tab, "tab_name": "AfterStop", "after_stop_operation_id": "0123456789abcdef0123456789abcdef"}),
        ] {
            let parsed = preview(&ok);
            assert!(parsed.is_ok(), "{ok}");
            if let Some(expected_stop) = ok.get("after_stop_operation_id") {
                assert_eq!(parsed.unwrap().get("after_stop_operation_id"), Some(expected_stop));
            }
        }
        for bad in [
            json!({"action": "general.set_window_geometry", "source_tab_ref": null, "window_geometry": {"reset_splitter": true}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": "", "window_geometry": {"reset_splitter": true}}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"reset_splitter": true}, "after_stop_operation_id": null}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"reset_splitter": true}, "after_stop_operation_id": "not-hex"}),
            json!({"action": "general.set_window_geometry", "window_geometry": {"reset_splitter": true}, "after_stop_operation_id": "0123456789ABCDEF0123456789abcdef"}),
            json!({"action": "tab.rename", "source_tab_ref": tab, "tab_name": "BadStop", "after_stop_operation_id": "012345"}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"base_size": {"width": 1129, "height": 500}}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"base_size": {"width": 1200, "height": 461}}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"position": {"x": 50001, "y": 0}}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"splitter_sizes": [0, 500]}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"splitter_sizes": [500]}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"reset_splitter": false}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"splitter_sizes": [400, 500], "reset_splitter": true}}),
            json!({"action": "general.set_window_geometry", "source_tab_ref": tab, "window_geometry": {"base_size": null}}),
        ] {
            assert!(preview(&bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn query_wire_arguments_omit_null_and_send_original_defaults() {
        let cases = [
            (
                "qkm_get_help",
                json!({"topic": "basic_mapping"}),
                json!({"topic": "basic_mapping", "offset": 0, "limit": 50}),
            ),
            (
                "qkm_get_help",
                json!({"topic": "topics_index"}),
                json!({"topic": "topics_index", "offset": 0, "limit": 50}),
            ),
            (
                "qkm_get_help",
                json!({"topic": "extended_syntax", "offset": 2, "limit": 3}),
                json!({"topic": "extended_syntax", "offset": 2, "limit": 3}),
            ),
            (
                "qkm_get_help",
                json!({"topic": "workflows_and_targets"}),
                json!({"topic": "workflows_and_targets", "offset": 0, "limit": 50}),
            ),
            (
                "qkm_get_help",
                json!({"topic": "diagnostics_and_ibinput", "offset": 1, "limit": 2}),
                json!({"topic": "diagnostics_and_ibinput", "offset": 1, "limit": 2}),
            ),
            (
                "qkm_query",
                json!({"entity":"windows", "source_revision":null, "catalog_revision":null,
                                "source_tab_ref":null, "window_role":"ibinput_settings", "offset": 3}),
                json!({"entity":"windows", "window_role":"ibinput_settings", "offset":3, "limit":50}),
            ),
            (
                "qkm_get_operation",
                json!({"operation_id": "abcd".repeat(8)}),
                json!({"operation_id":"abcd".repeat(8)}),
            ),
        ];
        for (tool, input, output) in cases {
            assert_eq!(
                parse(tool, input.as_object().unwrap().clone()).unwrap(),
                *output.as_object().unwrap()
            );
        }
        assert!(tab_ref(&format!("{}:source:0", "a".repeat(64))));
        assert!(tab_ref(&format!("{}:source:9999999999", "a".repeat(64))));
        assert!(!tab_ref(&format!("{}:source:01", "a".repeat(64))));
        assert!(!tab_ref(&format!("{}:source:3:row:4", "a".repeat(64))));
    }

    #[test]
    fn diagnostic_queries_and_ibinput_probe_arguments_match_contract() {
        for (tool, input, expected) in [
            (
                "qkm_query",
                json!({"entity": "diagnostic_events"}),
                json!({"entity": "diagnostic_events"}),
            ),
            (
                "qkm_query",
                json!({"entity": "diagnostic_events", "since_seq": 12, "limit": 25, "category": "ibinput"}),
                json!({"entity": "diagnostic_events", "since_seq": 12, "limit": 25, "category": "ibinput"}),
            ),
            (
                "qkm_query",
                json!({"entity": "diagnostic_events", "since_seq": null, "category": null, "limit": 50}),
                json!({"entity": "diagnostic_events", "limit": 50}),
            ),
            (
                "qkm_query",
                json!({"entity": "diagnostics"}),
                json!({"entity": "diagnostics"}),
            ),
            (
                "qkm_query",
                json!({"entity": "diagnostics", "limit": 10}),
                json!({"entity": "diagnostics", "limit": 10}),
            ),
            (
                "qkm_query",
                json!({"entity": "devices"}),
                json!({"entity": "devices"}),
            ),
            ("qkm_probe_ibinput", json!({}), json!({})),
            (
                "qkm_probe_ibinput",
                json!({"mode": "connection_check", "backend": "preferred"}),
                json!({"mode": "connection_check", "backend": "preferred"}),
            ),
            (
                "qkm_probe_ibinput",
                json!({"mode": "probe_send", "backend": "logitech_ghub", "payload": "mouse_move_zero", "confirm_probe_send": true}),
                json!({"mode": "probe_send", "backend": "logitech_ghub", "payload": "mouse_move_zero", "confirm_probe_send": true}),
            ),
            (
                "qkm_probe_ibinput",
                json!({"mode": "probe_send", "backend": "razer", "payload": "mouse_move_zero"}),
                json!({"mode": "probe_send", "backend": "razer", "payload": "mouse_move_zero"}),
            ),
        ] {
            assert_eq!(
                parse(tool, input.as_object().unwrap().clone()).unwrap(),
                *expected.as_object().unwrap(),
                "{tool} {input}"
            );
        }
        for (tool, bad) in [
            ("qkm_query", json!({"entity": "diagnostic_events", "offset": 0})),
            ("qkm_query", json!({"entity": "diagnostic_events", "offset": null})),
            ("qkm_query", json!({"entity": "diagnostic_events", "catalog_revision": null})),
            ("qkm_query", json!({"entity": "diagnostic_events", "limit": null})),
            ("qkm_query", json!({"entity": "diagnostic_events", "limit": 0})),
            ("qkm_query", json!({"entity": "diagnostic_events", "limit": 101})),
            ("qkm_query", json!({"entity": "diagnostic_events", "category": "unknown"})),
            ("qkm_query", json!({"entity": "diagnostics", "offset": 0})),
            ("qkm_query", json!({"entity": "diagnostics", "limit": null})),
            ("qkm_query", json!({"entity": "diagnostics", "limit": 21})),
            ("qkm_query", json!({"entity": "diagnostics", "limit": 50})),
            ("qkm_query", json!({"entity": "diagnostics", "since_seq": 0})),
            ("qkm_query", json!({"entity": "devices", "offset": 0})),
            ("qkm_query", json!({"entity": "devices", "offset": null})),
            ("qkm_query", json!({"entity": "devices", "limit": 10})),
            ("qkm_query", json!({"entity": "devices", "limit": null})),
            ("qkm_query", json!({"entity": "devices", "since_seq": 0})),
            ("qkm_query", json!({"entity": "devices", "category": "ibinput"})),
            ("qkm_query", json!({"entity": "devices", "window_role": "main"})),
            ("qkm_query", json!({"entity": "devices", "catalog_revision": null})),
            ("qkm_query", json!({"entity": "devices", "unknown": true})),
            ("qkm_query", json!({"entity": "windows", "offset": null})),
            ("qkm_query", json!({"entity": "windows", "limit": null})),
            ("qkm_query", json!({"entity": "windows", "since_seq": 0})),
            ("qkm_query", json!({"entity": "windows", "since_seq": null})),
            ("qkm_query", json!({"entity": "windows", "category": "ibinput"})),
            ("qkm_query", json!({"entity": "windows", "category": null})),
            ("qkm_probe_ibinput", json!({"backend": "auto"})),
            ("qkm_probe_ibinput", json!({"mode": "connection_check", "payload": "mouse_move_zero"})),
            ("qkm_probe_ibinput", json!({"mode": "connection_check", "confirm_probe_send": true})),
            ("qkm_probe_ibinput", json!({"mode": "probe_send", "confirm_probe_send": true})),
            ("qkm_probe_ibinput", json!({"mode": "probe_send", "payload": "key_a", "confirm_probe_send": true})),
            ("qkm_probe_ibinput", json!({"mode": null})),
            ("qkm_probe_ibinput", json!({"unknown": 1})),
        ] {
            assert!(
                parse(tool, bad.as_object().unwrap().clone()).is_err(),
                "{tool} {bad}"
            );
        }
    }

    #[test]
    fn target_discovery_display_and_binding_arguments_match_contract() {
        let tid = "a".repeat(32);
        let did = "b".repeat(32);
        for (tool, input) in [
            ("qkm_list_targets", json!({})),
            ("qkm_connect", json!({})),
            ("qkm_connect", json!({"target_id": tid})),
            ("qkm_request_pairing", json!({})),
            ("qkm_request_pairing", json!({"target_id": tid})),
            ("qkm_import_target", json!({"discovery_file": r"C:\QKM\instance.json"})),
            ("qkm_import_target", json!({"discovery_file": r"C:\QKM\instance.json", "executable": r"C:\QKM\QKeyMapper.exe"})),
            ("qkm_show_target_window", json!({})),
            ("qkm_show_target_window", json!({"target_id": tid})),
            ("qkm_show_target_window", json!({"purpose": "confirm_binding"})),
            ("qkm_show_target_window", json!({"purpose": "show_only"})),
            ("qkm_show_target_window", json!({"target_id": tid, "purpose": "confirm_binding"})),
            ("qkm_show_target_window", json!({"target_id": tid, "purpose": "show_only"})),
            ("qkm_observe_target_window", json!({})),
            ("qkm_observe_target_window", json!({"target_id": tid, "display_id": did})),
            ("qkm_confirm_target_binding", json!({"action": "confirm", "target_id": tid, "display_id": did})),
            ("qkm_confirm_target_binding", json!({"action": "deny"})),
            ("qkm_confirm_target_binding", json!({"action": "cancel", "target_id": tid})),
        ] {
            assert!(
                parse(tool, input.as_object().unwrap().clone()).is_ok(),
                "{tool} {input}"
            );
        }
        for (tool, bad) in [
            ("qkm_list_targets", json!({"extra": 1})),
            ("qkm_connect", json!({"target_id": null})),
            ("qkm_connect", json!({"target_id": "short"})),
            ("qkm_connect", json!({"target_id": "A".repeat(32)})),
            ("qkm_request_pairing", json!({"target_id": null})),
            ("qkm_import_target", json!({})),
            ("qkm_import_target", json!({"discovery_file": ""})),
            ("qkm_import_target", json!({"discovery_file": "a\nb"})),
            ("qkm_import_target", json!({"discovery_file": r"C:\QKM\instance.json", "executable": null})),
            ("qkm_show_target_window", json!({"pid": 123})),
            ("qkm_show_target_window", json!({"target_id": null})),
            ("qkm_show_target_window", json!({"purpose": null})),
            ("qkm_show_target_window", json!({"purpose": "preview"})),
            ("qkm_show_target_window", json!({"purpose": 123})),
            ("qkm_show_target_window", json!({"target_id": tid, "purpose": "show_only", "extra": true})),
            ("qkm_observe_target_window", json!({"display_id": "bad"})),
            ("qkm_observe_target_window", json!({"target_id": null})),
            ("qkm_confirm_target_binding", json!({"action": "confirm", "target_id": tid})),
            ("qkm_confirm_target_binding", json!({"action": "confirm", "display_id": did})),
            ("qkm_confirm_target_binding", json!({"action": "confirm", "target_id": null, "display_id": did})),
            ("qkm_confirm_target_binding", json!({"action": "approve"})),
        ] {
            assert!(
                parse(tool, bad.as_object().unwrap().clone()).is_err(),
                "{tool} {bad}"
            );
        }
    }
}
