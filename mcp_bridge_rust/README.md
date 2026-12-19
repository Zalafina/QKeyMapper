# QKeyMapper MCP Sidecar in Rust

Rust is the supported QKeyMapper MCP Sidecar. The Python Sidecar source
and its earlier evidence are archived. Python remains useful for test
clients, Windows fixture utilities and packaging.

The Rust Sidecar provides stdio MCP, authenticated IPC, configuration
transactions and restricted windows with verified PNG results. It also includes
a standalone protocol fixture.
See the [MCP development plan](../handoff/qkeymapper_mcp_control/qkeymapper_mcp_automation_plan_codex.md)
for current delivery work and the [Rust migration record](../handoff/qkeymapper_mcp_control/qkeymapper_mcp_rust_migration_plan.md)
for earlier validation.

The main `QKeyMapper.pro` build enables `QKM_BUILD_MCP_BRIDGE=1` for Qt5 and Qt6
Windows x64 MSVC. Pass `QKM_BUILD_MCP_BRIDGE=0` on the qmake command line or in
Qt Creator's additional qmake arguments to build only the Qt application.
Qt5 x86 skips the Sidecar. Qt Debug and Release share this Rust Release output
under the repository root, including across Qt shadow builds.

```text
QKeyMapper/build/mcp_bridge/x86_64-pc-windows-msvc/release/qkeymapper-mcp-rust.exe
```

For a separate build or a fixture, use the same build script from the repository
root in a normal Windows x64 MSVC development shell. It uses an installed Rust
`1.100.0-x86_64-pc-windows-msvc` toolchain or an installed x64 `stable` at
exactly `1.100.0`. Python is used for packaging and fixture tests.

```powershell
$rustTarget = Join-Path (Get-Location) 'out/rust_sidecar/release-cargo'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\mcp_bridge_rust\tools\build_windows.ps1 -TargetDirectory $rustTarget
if ($LASTEXITCODE -ne 0) { throw 'Sidecar build failed.' }
$exe = Join-Path $rustTarget 'x86_64-pc-windows-msvc/release/qkeymapper-mcp-rust.exe'
```

Run the stdio fixture with the prepared test environment.

```powershell
& 'out/mcp_bridge/venv/Scripts/python.exe' -B -X utf8 mcp_bridge_rust/tests/test_stdio.py --exe $exe -v
```

Add `--sample-startup` to measure process launch through the first modern
`tools/list` response. The first measurement is the first launch in the
sample. Subsequent launches reuse the same Windows environment.

The fixture accepts newline-delimited UTF-8 JSON-RPC on stdout/stdin. Connect
Inspector 2.15.0 in CLI mode to the absolute EXE path with
`args: ["--protocol-fixture"]`. Use `--protocol-era legacy` or
`--protocol-era modern` and call `qkm_protocol_fixture` with `mode=text`,
`mode=error`, or `mode=image`. The 2×2 PNG is fixed protocol test data.

The fixture drops input lines above 64 KiB under the SDK's bounded line
reader. Supported legacy versions use initialization. Modern requests use
their own metadata. On Windows the SDK can keep a blocking stdin read after
a failed write to stdout. The adapter stops the MCP service and bounds
runtime shutdown in that case. This shutdown path is for stdio. Product
work and native named-pipe cancellation need their own completion checks.

The IPC candidate uses `--executable PATH --discovery-file PATH/instance.json`
or `--executable PATH --persistent-target`. Starting it leaves the connection
disconnected. Use `qkm_connect` with an existing pairing or
`qkm_request_pairing` followed by approval on the verified target.
Add either `--demo-record PATH` or `--product-demo-record` to expose the
read-only demo readiness check for a dedicated private product. The
record is verified after authentication against the selected target.
Add `--enable-demo-mapping` only for the dedicated configuration-only
product. The bridge runs each scene as one native job, returns a verified
image after cleanup, and keeps the cleanup receipt in its own process.

On Windows, `cargo test --locked` also covers argument handling, framing,
proof vectors, identity and pipe cancellation. Edit the reviewed MCP contract
in `src/tool_catalog.json` directly when changing tools, schemas or reviewed
errors. Run `tests/test_tool_contract.py --exe $exe` in the locked test
environment. It checks published tools, independent invalid arguments and
structured error expectations in both protocol modes. The opt-in
`dedicated_credential_roundtrip` test verifies and removes its own v1 and v2
DPAPI-protected Windows entries. The private Qt fixture uses
`tests/test_ipc_interop.py` and the repository's asInvoker
`QKeyMapperMcpControlTest.exe`. Run the Windows credential and Qt cases in
ordinary Medium integrity.

`tests/test_product_transactions.py` is the private stock-product check
for configuration changes. It needs a separately approved and registered
product copy, the untouched synthetic persistence fixture, and an exact Rust
client executable for the Read and Configure approval. The test controller
and each Rust session stay at ordinary Medium integrity.

`tests/test_product_demo.py` uses an approved configuration-only product
and the fixed private GUI helper for the two window permissions. It
checks real product images and recovers both demonstration scenes.

## Reordering a mapping row

Query the current mapping source and pass its row's `source_ref` with
one of `mapping.move_up`, `mapping.move_down`, `mapping.move_to_top` or
`mapping.move_to_bottom` as the `action` to `qkm_preview_changes`. Read
and Configure are required. The preview lists every affected row and
its zero-based old and new positions. Review it and commit with
`qkm_apply_changes` using its `preview_id`. The four actions update the
memory draft of the current unfiltered normal table. For any of the four
moves, `source_refs` may replace `source_ref` with 2–100 consecutive references
from the same source and revision in ascending order. To persist the
draft, preview and confirm a separate `configuration.save`.
Query the source again before using row references.

## Choosing the send timing

Use `mapping.update` with a current visible `source_ref` and standalone
`send_timing`. The values 0–4 select normal, key down, key up, key down and up,
and normal plus key up. The product retains existing key-up data. Leaving
normal timing clears sequence hold-down as shown in the preview.
Save the configuration separately to persist the change.

## Configuring burst and lock on a mapping

Use `mapping.update` with the current visible `source_ref` and a standalone
`row_modes` object. Set the boolean `burst` or `lock`, or the integer timings
`burst_press_ms` and `burst_release_ms` from 1 to 99999. Supply at least one
supported field. Timings can be set while burst is off on an eligible row.
The boolean `mapping_key_unlock` and `disable_original_key_unlock` require
Lock enabled. You can enable Lock in the same request. Turning Lock off
retains the existing unlock values. Save separately to persist the change.

## Configuring sequence options

Use the standalone `row_modes` object of `mapping.update` with a current
visible sequence row. `sequence_hold_down` is a boolean and requires normal
send timing. Enabling it resets the repeat mode and preserves the count.
With hold off, use `repeat_mode` 0, 1 or 2 for off, by key or by count, and
`repeat_times` from 0 through 99999999. A request may turn hold off and
configure repeat together. Preview shows the resulting fields. Save separately.

## Configuring pass-through, key order and interruption

Use the standalone `row_modes` object of `mapping.update` with a current
visible source row. `pass_through` and `unbreakable` are independent booleans.
`check_combo_order` requires an original key combination. Omitted fields stay
as configured. Save separately.

## Configuring advanced item options

Use `mapping.update` with a current visible source row and a standalone
`row_modes` object. `fixed_vkey_code` accepts integers 0 through 255. Use
0 to leave the code unspecified. `key2mouse_x_speed` and `key2mouse_y_speed`
accept integers 0 through 99, where 0 follows the profile's Mapping Advanced
Setting mouse speed and 1–99 override that axis for the row.
`mouse2vjoy_x_sensitivity` and `mouse2vjoy_y_sensitivity` accept integers -1
through 50000 on `vJoy-Mouse2LS`/`vJoy-Mouse2RS` rows, where -1 follows the
profile's Virtual Gamepad sensitivity, 0 ignores mouse movement on that axis,
and 1–50000 override that axis for the row. `paste_text_mode`
selects Shift+Insert (0) or Ctrl+V (1). The `disable_fn_key_switch` option is
a boolean. Preview and apply update the setting in memory. Save separately.

## Configuring a row's trigger

Use `mapping.update` with a current visible `source_ref`. Set
`row_modes` to an object containing only `original_trigger`. Its `type`
is `normal`, `long_press` or `double_press`. Timed types can include
`duration_ms` from 1 through 9999. Omitting it keeps the current duration
or uses 500 ms for a previously untimed key. The product rejects unavailable
controls and conflicts with an enabled mapping group. Use 2–100 distinct,
visible `source_refs` from the same source revision to change a batch.
In a batch, omit `duration_ms`. Timed types use 500 ms for all selected rows.
Inspect every previewed row, then submit with `confirm_scope: true`.
Save separately.

## Duplicating a row

Preview `mapping.duplicate` with a visible `source_ref` and a `copy_to` object.
Select the destination first. When copying across Tabs, pass the destination's
fresh `target_tab_ref` in `copy_to`. An inheriting normal destination receives a
disabled copy when the Common row has priority. To copy several rows, supply 2–100 distinct
`source_refs` from the same source and revision instead. Include every visible
row between the endpoints. The product skips hidden rows and uses source order. Set `position` to `top`, `bottom`, `above` or
`below`. For above and below, include a visible `anchor_ref` in the target
Tab at the same revision. For a Common destination, review every ordinary row
listed for collateral disabling, including source rows. Apply with
`confirm_conflicts=true` only when the preview requires this confirmation.
Duplicates that conflict within the target are disabled as shown in the
preview. Save separately.

## Reading the macro lists

Call `qkm_query` with `{"entity":"macros"}` and Read permission after the
current configuration is loaded and idle. Results include the regular macros
(`scope: "configuration"`) followed by universal macros, each in list order.
The same name can appear in both scopes. Each item includes `name`, `content`,
`category`, `note` and `segment_comments`. Pass the returned `catalog.revision`
as `catalog_revision` on later pages. After a configuration change, read page
one again. The directory reflects the loaded lists.

## Adding or replacing a macro

Preview `macro.upsert` with a `macro` object containing the latest
`catalog_revision` from the macro list, `scope` (`configuration` or
`universal`), `name` and `content`. Optional `category` and `note` preserve
their values when omitted. Use an empty string to clear either. New macros
append to the selected list. Supported content uses A–Z or 0–9 keys joined
by `»`. For a new macro, optionally pass `insert_at` with `position`
(`above` or `below`) and an exact `anchor_name` in the selected list. An
existing name in that list keeps its position
and requires `confirm_overwrite=true` after review. Replacing the content
aligns existing segment comments with the new sequence. To set them explicitly,
pass `segment_comments` with one string per key step in the normalized content.
Use an empty string to clear an entry. Line breaks are removed and other whitespace
is preserved. Save separately.

## Exporting a macro backup

Start the Rust Sidecar with `--macro-backup-directory PATH` to offer
`qkm_export_macros`. Use an existing directory on a local fixed drive.
Call the tool with product Read permission, the latest macro
`catalog_revision`, a `scope`, and a single `file_name` ending in `.ini`.
Omit `names` for the entire scope or list exact names from that scope.
The file preserves macro order and segment comments. The limit is 100 macros
and 128 KiB per backup.

Set `overwrite: true` only when replacing a known file intentionally. The
Sidecar writes a complete temporary file in the configured directory before
publishing it. A successful result includes the absolute Windows file path
and byte count. If a call disconnects during publication, check the destination
before retrying. This action exports the loaded macros and leaves configuration
and mapping state unchanged.

## Deleting macros

Preview `macro.delete` with a `macro` object containing the latest
`catalog_revision`, the `scope` and 1–100 distinct exact `names` in that
list. Review the records and apply with `confirm_delete=true`. Existing
mapping and macro references stay in place and may no longer resolve. Save
separately.

## Editing a mapping note

Use `mapping.update` with the current visible row's `source_ref` and
single-line `note`. Submit the note on its own. An empty string clears it.
Spaces and Unicode characters are preserved. Save the configuration
separately to persist the change.

## Editing a mapping category

Use `mapping.update` with the current visible row's `source_ref` and
standalone single-line `category`. The product trims surrounding whitespace
and updates the category filter options, as in its context menu. An empty
value clears the category. Save the configuration separately to persist it.

For a batch, replace `source_ref` with 2–100 distinct `source_refs` from
the same current source and revision. The preview lists each row in source
order and rejects the entire request if any row is out of scope or hidden.

## Filtering categories in a tab

Use `tab.set_category_filter` with the current `source_tab_ref` while the
category column is visible. Set `category_filter` to `"all"`, `[]` to select
none, or a list of category names. An empty string in that list selects
the Blank option when it is available. The filter affects the current view.
Source references and the saved configuration stay stable.

## Showing disabled mapping rows

Use `configuration.set_show_disabled_rows` with the current
`source_tab_ref` and the boolean `show_disabled_rows`. The setting applies
to all mapping tables. The category filter continues to affect visibility.
Save the configuration separately to persist the preference.

## Changing mapping table display options

Use `configuration.set_mapping_display` with the current `source_tab_ref`
and a `mapping_display` object containing one or more boolean options:
`category_column`, `notes`, and `floating_column`. Hiding the category column
clears the current tab's category filter. Save the configuration separately
to persist these display preferences.

## Renaming a mapping tab

Use `tab.rename` with the current normal tab's `source_tab_ref` and the
new `tab_name` in `qkm_preview_changes`. Read and Configure are required.
The existing product rules reject empty, reserved and duplicate names.
Submitting the current name leaves the source revision and draft intact.
A successful change gives a new source reference, including after a
rename back to the old name. Persist the draft with `configuration.save`.

## Adding a blank mapping tab

Pass `action: "tab.add_blank"` and the current normal tab's `source_tab_ref`
to `qkm_preview_changes` with Read and Configure. The preview shows the
default name, insertion index, empty local source and Common inheritance
setting. Applying it selects the new tab and advances the source revision.
Query the sources again. Use a separate `configuration.save` to persist it.

Use `action: "tab.copy"` with the same reference and permissions to copy
the ordered local rows, macro references and tab properties. The copy
appears immediately after its source and the source stays selected.
The preview uses the GUI copy name and reports if the hotkey is copied.
A new snapshot is needed for source references after the commit.

Use `action: "tab.delete"` with the selected normal tab's `source_tab_ref`.
Review the whole-tab scope and the tab that will become selected. Apply
with `confirm_delete: true`. Common and the last normal tab are protected.
Persistence still requires the separate `configuration.save` action.

Use `action: "tab.clear"` and the selected tab's `source_tab_ref` to clear
all of its local rows, including hidden rows. A clear on a normal tab
keeps inherited Common rows. Selecting and clearing the Common source
refreshes the tabs that inherit it. Apply with `confirm_delete: true`
and save separately to persist the draft.

Use `action: "tab.move"` with `source_tab_ref` for the selected normal tab
and `target_tab_ref` for another normal tab from the same source snapshot.
The source moves into the target's former position and stays selected.
Review the affected order, apply the preview, then query fresh references.

Use `tab.set_common_inheritance` with the current normal tab's
`source_tab_ref` and boolean `include_common`. Common mapping must be
enabled. Applying the preview updates the inherited display and keeps
the source rows. Persist the draft with a separate save.

Use `tab.set_common_collapsed` with the current normal tab's
`source_tab_ref` and boolean `common_collapsed` when the inherited Common
rows have a separator. Review and apply the preview. Local and Common
source rows stay intact, and expanding reapplies the existing filters.
Persist the display choice with a separate save.

Use `configuration.set_common_enabled` with the current `source_tab_ref`
and boolean `common_feature_enabled`. The preview lists any local mappings
that Common priority will disable. Review the list and pass
`confirm_conflicts=true` when applying such a preview. Turning Common off
keeps its rows in the same configuration and preserves each row's disabled
state. From the Common tab, turning it off selects the first normal tab.
Save the configuration separately to persist the change.

Use `tab.select` with the current `source_tab_ref` and a `target_tab_ref`
from the same source revision. The destination may be a normal tab or an
attached Common tab. Applying selects the tab and preserves the draft and
source rows. When the current tab changes after preview, review a new
preview. The result reports `selection_changed`.

Use `tab.set_hotkey` with the current normal tab's `source_tab_ref` and a
single-line `tab_hotkey`. Preview shows the key after the same normalization
used by Tab settings. An empty string clears it. Tabs can share a shortcut
and retain their order as destinations. Use a separate save to persist it.

Use `tab.set_notification_mode` with the current normal tab's
`source_tab_ref` and integer `notification_mode`. Mode 0 lets the configured
notification policy handle mapping starts and tab switches. Mode 1
suppresses start notifications. Mode 2 suppresses both. Stop notifications
follow the existing stop policy. Save separately to persist the mode.

Use `tab.set_notification_colors` with the current normal `source_tab_ref`
and either or both fields. `notification_font_color` accepts `#RRGGBB` and
`notification_background_color` accepts `#AARRGGBB`. Use `default` for either
field to inherit the usual color for its configuration. Save separately.

## Monitoring and stop results

`qkm_wait_state` samples the authenticated target for `monitoring_enabled`,
`mapping_active` or `stopped_and_quiescent`. The caller sets a timeout of
100–5000 ms (default 1000). A condition timeout includes the last sample.

With Read and RunMapping permission, `qkm_start_mapping` accepts the
current `instance`, `request_id`, `source_revision`, `source_tab_ref` and
`save_policy="start_only"`. Select the loaded normal profile and query its
current source before starting. The supported scope is simple keyboard rows
with automatic profile switching and FilterKeys changes disabled. The
operation starts monitoring using the current memory configuration.
Use `qkm_wait_state` to observe actual mapping activation.

With the same permissions, `qkm_stop_mapping` accepts the current
`instance` from `qkm_get_state` and a new 32-character lowercase hex
`request_id`. It can stop unmatched monitoring with stable sources and no
configured stop actions. It also accepts an active match started through
`qkm_start_mapping` if the source identity still matches. The tool observes
an existing GUI stop and returns `already_idle` for an idle target. Use the
GUI for other active configurations and configured stop actions.
The configuration-only demo omits the run controls.

The request ID is also the operation ID. Poll `qkm_get_operation` after
`waiting_cleanup` or a disconnect. `completed` means the product observed
cleanup for that operation. A cleanup timeout leaves the operation pending.
A repeated ID returns the retained result for the same instance, pairing
and permission epoch. Verify current state if the history is unavailable.
`tests/test_product_stop.py` covers the selected private GUI and Rust flow.

## Read-only device and backend observation

With `Read` (`1`) permission, call `qkm_query` with `{"entity":"devices"}`
(no extra parameters, no pagination, and no `null` keys) to inspect a
read-only snapshot of:

- `gamepads`: `sdl_initialized`, `classification_scope`
  (`"known_vigem_blacklist_only"`), `total_count`, `non_blacklisted_count`
  (controllers not matching QKeyMapper's known ViGEm X360/DS4 virtual
  blacklist; does not prove physical hardware when third-party virtual
  controllers are present), `virtual_blacklisted_count`, `max_items` (`16`),
  `truncated`, and `items[]` (`index`, `instance_id`, `player_index`,
  `player_suffix`, `vendor_id_hex`, `product_id_hex`, `has_name`,
  `has_serial`, `catalog_vendor_name`, `catalog_product_name`, `axes_count`,
  `buttons_count`, `povs_count`, `power_level`, `has_gyro`, `has_accel`,
  `sensor_disabled`, `gyro_state`, `is_virtual_blacklisted`). Raw SDL device
  names and raw serial strings are never emitted; optional catalog names come
  solely from the static bundled `usb.ids` table by 16-bit VID/PID.
- `virtual_backends`:
  - `vigem`: `compiled_support`, `driver_installed`, `connect_state`,
    `available`, `virtual_gamepad_enabled`, `enable_control_available`,
    `accept_virtual_gamepad_input`, `configured_count`, `active_target_count`,
    `max_slots`, `configured_slots[]` (`index`, `type`, `attached`), and
    `manual_install_required_when_unavailable`. Standard mode checks
    installation via read-only SetupDi and copies connection/target state
    under a short lock on `s_ViGEmClient_Mutex` (shared with the ViGEm input
    send path), building JSON outside the lock.
  - `fakerinput`: `compiled_support`, `driver_installed`, `connect_state`,
    `available`, `mcp_start_mapping_blocked`, and
    `manual_install_required_when_unavailable` (standard mode checks
    installation via read-only SetupDi and reads cached connection state).
  - `ibinput`: `compiled_support`, `preferred_backend`, `unavailable_policy`,
    `connected`, `actual_backend`, `release_incomplete`, `probe_active`, and
    `detailed_diagnostics_entity` (`"diagnostics"`).
- `interception`: `driver_state` (`available` / `reboot_required` /
  `unavailable` / `unavailable_in_demo`), `driver_file_present`,
  `context_loaded`, `reboot_required` (derived from the same classification as
  `driver_state`), `reboot_flag_set` (raw `s_RebootRequired` flag),
  `intercept_active`, `multi_input_enabled`, `filter_keys_enabled`,
  `libusb_available`, slot capacities, populated/disabled/configured counts,
  selected keyboard/mouse indices, and cached `keyboards[]` / `mice[]`
  (`slot_index`, `interception_device_id`, `hardware_model_id`,
  `vendor_id_hex`, `product_id_hex`, `catalog_vendor_name`,
  `catalog_product_name`, `disabled`, `is_last_operated`). Standard mode
  performs a read-only `keyboard.sys` file-version check, reads only the
  already-cached device lists and atomic last-operated device IDs (no live
  Interception/libusb re-enumeration), omits raw OS/USB descriptor strings,
  and redacts `hardware_model_id` via a strict whitelist
  (`HID`/`USB`/`BTHENUM`/`BTHLEDEVICE` `VID/PID[/MI]` or `ACPI\PNP*`; unknown
  formats return `null`, with no cross-session hash).

This query never lazy-initializes SDL/QJoysticks, ViGEm, FakerInput, or
Interception, never installs or reconnects drivers, and never mutates
configuration or `dirty` state. Serialized responses are bounded at 12 KiB
(`result_too_large` on overflow) with surrogate-pair-safe text sanitization.
In configuration-only demo mode, the unified collector short-circuits before
calling any hardware, SetupDi, or file-version probe and returns memory
configuration with explicit unavailable/disabled flags.

## Offline help and topic index

Once connected, bound to an authenticated target, and granted `Read` (`1`)
permission, call `qkm_get_help` to retrieve offline syntax, workflow, and
diagnostic reference pages without touching mappings, `dirty` state, or INI
files:

- `topics_index`: directory of all 7 topics, descriptions, current execution
  mode, prerequisites, and recommended MCP call order (`offset` / `limit`
  `1..100`).
- `basic_mapping`: A→B example, separators, wait/burst/repeat ranges and
  defaults, and existing exclusive `KEY_SEQUENCE_MAX` (`1,000,000`) upper bound.
- `extended_syntax`: 6 paginated reference items covering sequence/repeat/wait
  and sequence-control commands (`KeySequenceBreak`, `KeySequenceToggle`,
  `KeySequencePause`, `KeySequenceContinue`, `Unlock(Key)`), `Macro` /
  `UniversalMacro` / `SendText` / `PasteText`, `SwitchTab` / `ShowFButton` /
  `VButton{Name}` / `Crosshair-*`, parser-valid mouse (`Mouse-L(x,y)`,
  `Mouse-Move(x,y)`, `Mouse-Move:R(dx,dy)`, `Mouse-Wheel*`, `Key2Mouse-*`,
  `Gyro2Mouse-*`) and `Joy-` / `vJoy-` syntax, send methods/timings/triggers,
  and MCP safety gates (`Run(...)` direct or transitive via macro and
  `SendOnMappingStart` / `SendOnMappingStop` / `SendOnSwitchTab` are blocked in
  MCP edit/import and `qkm_start_mapping` with no override flags, plus
  `mapping.apply_mapping_code` rules).
- `workflows_and_targets`: 6 paginated workflow contracts covering zero-argument
  discovery (`qkm_list_targets`) and explicit import (`qkm_import_target` with
  `discovery_file`), display/observe/confirm binding (`#FFD400` 4 px 500 ms
  prompt frame, 300,000 ms TTL, 60,000 ms pairing timeout), permission bitmask
  (`Read=1`, `Configure=2`, `RunMapping=4`, `ShowWindows=128`,
  `CaptureWindows=256`), separate draft preview/apply vs `configuration.save`
  preview/confirm flow, `qkm_start_mapping` / `qkm_wait_state` /
  `qkm_stop_mapping` and follow-up `qkm_preview_changes(after_stop_operation_id)`
  chaining conditions, safe window roles (2 default + 10 explicit settings roles,
  excluding `mcp_control` and native file/color dialogs), and configuration-only
  demo policy (run/stop/probe/system-side-effects disabled; authorized
  `configuration.save` still writes the isolated demo instance INI).
- `diagnostics_and_ibinput`: 4 paginated reference items covering
  `diagnostic_events` (256-slot ring buffer, `limit 1..100`), external
  `diagnostics` snapshots (`QKM_Diag_v1_*` metadata, `limit 1..20`, default 10),
  `qkm_probe_ibinput` (`Read | RunMapping`, standard mode only, idle +
  cleanup-complete admission, and `probe_send` real-driver `(0, 0)` submission
  semantics), and read-only `devices` snapshots (`qkm_query({"entity":"devices"})`,
  `has_serial`/`has_name` & static `usb.ids`-only redaction, known-ViGEm-blacklist
  gamepad counts, strict whitelist Interception model IDs, 16-gamepad / 12 KiB
  caps, standard read-only install/file-version checks on cached device lists,
  and demo zero-probe guard).
- `original_keys` / `mapping_keys`: paginated parser key lists from
  `QItemSetupDialog` (`reference_scope=parser_help_only`).

## Windows x64 component

Package the static build above using the same installed Rust toolchain and a
clean Rust source tree. Use `stable-x86_64-pc-windows-msvc` for `$rust` if that is
the exact-version toolchain reported by the build script. The packager uses
the selected toolchain's installed Rust standard library notices.

```powershell
$rust = '1.100.0-x86_64-pc-windows-msvc'
$component = Join-Path (Get-Location) 'out/rust_sidecar/release-input/QKeyMapperMcp-x64'
$dumpbin = (Get-Command dumpbin.exe).Source
rustup.exe run $rust python.exe -B -X utf8 mcp_bridge_rust/tools/package_windows.py --executable $exe --dumpbin $dumpbin --output $component
```

The packager checks x64 PE imports, retains the locked dependency notices and
source identities, and generates `QKeyMapperMcp-x64.zip` with its SHA-256 printed
in the result. The two x64 Release variants share this input. Their product
ZIPs copy `qkeymapper_mcp.exe` next to `QKeyMapper.exe` and the combined notice
to `licenses/QKeyMapper-MCP-Licenses.txt`. The guide, file manifest and original
dependency notices stay in the build component. See the
[client configuration examples](BUNDLE_README.md) and
[Win10 Release instructions](../scripts/release/Release使用说明.md).

For a separate dynamic test component, build with the default MSVC runtime
linkage and pass the installed x64 `VCRUNTIME140.dll` with `--crt`.

`tools/smoke_windows_bundle.ps1 -Archive PATH -Sha256 DIGEST -OutputDirectory NEW_PATH`
verifies package hashes, the runtime modules actually loaded, an MCP image
with structured content, and normal exit. The synthetic smoke uses Windows
PowerShell and runs independently of QKeyMapper and Python.
