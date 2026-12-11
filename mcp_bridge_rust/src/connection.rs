use std::{
    collections::{BTreeMap, BTreeSet},
    ffi::OsString,
    path::{self, PathBuf},
    sync::Arc,
};

use qkeymapper_mcp_rust::{
    bridge::{BackupImportKind, Bridge, LaunchMode, Worker},
    native::{DemoOptions, DemoRecord, MacroBackupDirectory, NativeError, Target},
    wire::Object,
};
use rmcp::{
    ErrorData, RoleServer, ServerHandler,
    model::{
        CallToolRequestParams, CallToolResponse, CallToolResult, ContentBlock, Implementation,
        ListToolsResult, PaginatedRequestParams, ServerCapabilities, ServerConfig, Tool,
    },
    service::RequestContext,
};
use serde::Deserialize;
use serde_json::{Value, json};

// The largest setting name can occupy roughly 384 KiB with JSON Unicode escapes.
const MAX_REQUEST_LINE: usize = 512 * 1024;

#[derive(Deserialize)]
struct Contracts {
    tools: Vec<Tool>,
    feedback: BTreeMap<String, (String, String)>,
    reviewed_product_errors: BTreeSet<String>,
}

pub fn parse_launch(
    args: &mut impl Iterator<Item = OsString>,
) -> Option<(LaunchMode, Option<DemoOptions>, Option<PathBuf>)> {
    let (mut executable, mut discovery, mut persistent) = (None, None, false);
    let (mut multi_target, mut discovery_root) = (false, None);
    let mut demo = None;
    let mut backup_dir = None;
    let mut enable_mapping = false;
    while let Some(flag) = args.next() {
        match flag.to_str()? {
            "--multi-target" if !multi_target => multi_target = true,
            "--discovery-root" if discovery_root.is_none() => {
                discovery_root = Some(path::absolute(args.next()?).ok()?);
            }
            "--executable" if executable.is_none() => {
                executable = Some(path::absolute(args.next()?).ok()?)
            }
            "--discovery-file" if discovery.is_none() && !persistent => {
                let name = path::absolute(args.next()?).ok()?;
                if name.file_name()? != "instance.json" {
                    return None;
                }
                discovery = Some(name);
            }
            "--persistent-target" if discovery.is_none() && !persistent => persistent = true,
            "--demo-record" if demo.is_none() => {
                demo = Some(DemoRecord::Explicit(path::absolute(args.next()?).ok()?));
            }
            "--product-demo-record" if demo.is_none() => demo = Some(DemoRecord::Product),
            "--macro-backup-directory" if backup_dir.is_none() => {
                backup_dir = Some(path::absolute(args.next()?).ok()?)
            }
            "--enable-demo-mapping" if !enable_mapping => enable_mapping = true,
            _ => return None,
        }
    }
    let has_single_flags = executable.is_some() || discovery.is_some() || persistent;
    let has_multi_flags = multi_target || discovery_root.is_some();
    if has_single_flags && has_multi_flags {
        return None;
    }
    if enable_mapping && demo.is_none() {
        return None;
    }
    if has_single_flags {
        if discovery.is_none() && !persistent {
            return None;
        }
        return Some((
            LaunchMode::SingleTarget(Target {
                executable: executable?,
                discovery,
            }),
            demo.map(|record| DemoOptions {
                record,
                enable_mapping,
            }),
            backup_dir,
        ));
    }
    if demo.is_some() {
        return None;
    }
    Some((
        LaunchMode::MultiTarget { discovery_root },
        None,
        backup_dir,
    ))
}

fn server_instructions(is_multi_target: bool) -> &'static str {
    if is_multi_target {
        "QKeyMapper MCP zero-arg multi-target mode. Call qkm_list_targets to discover ready QKeyMapper instances (or qkm_import_target for an explicit instance.json), then call qkm_connect(target_id) if has_stored_credential is true, or qkm_request_pairing(target_id) if false (remind the user to verify the client path and check 显示窗口 / ShowWindows alongside needed scopes in QKeyMapper's Agent / MCP 控制 dialog). Note: qkm_connect and qkm_request_pairing enqueue asynchronously and return immediately, so always poll qkm_get_connection_state to check actual status. Whenever qkm_get_connection_state includes a pending object (either unbound status=pending_confirmation, or bound status=connected with switching=true while switching to pending.target_id), inspect pending.has_show_windows, pending.display_id, and next_steps: if pending.display_id is already non-null, do NOT call qkm_show_target_window again (re-showing invalidates the current display_id); instead follow next_steps to observe foreground (qkm_observe_target_window) if pending.foreground_verified is false and, after user confirmation, call qkm_confirm_target_binding(action=confirm, target_id=pending.target_id, display_id=pending.display_id). If pending.display_id is null (not shown yet or expired) and pending.has_show_windows is true, proactively call qkm_show_target_window(target_id=pending.target_id) to display the 4px #FFD400 yellow frame and ask the user to visually confirm before calling qkm_confirm_target_binding(action=confirm, target_id, display_id) (calling qkm_observe_target_window first if display_foreground_verified is false). If pending.has_show_windows is false, instruct the user to click 授权窗口权限 in QKeyMapper to grant 显示窗口 and reconnect (or switch to --executable --persistent-target for single-instance use). Once a target is bound, to merely unhide its main window without starting a 5-minute blinking yellow frame, call qkm_show_target_window(purpose=\"show_only\") (passing explicit target_id=<bound target_id> if switching=true with a pending target). To dismiss an active yellow frame on a bound target when no pending target switch is active, call qkm_confirm_target_binding(action=\"cancel\", target_id, display_id) without unbinding (never send bare cancel while a pending target exists). Note on qkm_stop_mapping: MCP only stops stable unmatched monitoring or MCP-started matched mapping, not user- or auto-started global/matched mapping; if such mapping is running, ask the user to stop mapping manually into idle, after which MCP can edit and save QKeyMapperGlobalSetting."
    } else {
        "QKeyMapper MCP single-target mode (--executable with --persistent-target or --discovery-file). Call qkm_connect and poll qkm_get_connection_state (qkm_connect and qkm_request_pairing enqueue asynchronously and return immediately). If status is pairing_required, call qkm_request_pairing and pause so the user can verify the client path and approve minimal permissions in QKeyMapper's Agent / MCP 控制 dialog (ShowWindows is not required for ordinary Read/Configure in single-target mode). Once approved and connected (bound=true), proceed directly with qkm_get_capabilities, qkm_get_state, qkm_query, and preview/apply/save workflows. If ShowWindows is granted and the user only asks to show or unhide the main window, call qkm_show_target_window(purpose=\"show_only\") to avoid starting a 5-minute blinking yellow frame; if a yellow frame was started on the bound target, call qkm_confirm_target_binding(action=\"cancel\", target_id, display_id) to clear it without unbinding. Note on qkm_stop_mapping: MCP only stops stable unmatched monitoring or MCP-started matched mapping, not user- or auto-started global/matched mapping; if such mapping is running, ask the user to stop mapping manually into idle, after which MCP can edit and save QKeyMapperGlobalSetting."
    }
}

struct Handler {
    bridge: Bridge,
    contracts: Contracts,
    is_multi_target: bool,
    demo_configured: bool,
    demo_mapping: bool,
    macro_backup: Option<Arc<MacroBackupDirectory>>,
}

impl ServerHandler for Handler {
    fn get_info(&self) -> ServerConfig {
        ServerConfig::new(ServerCapabilities::builder().enable_tools().build())
            .with_server_info(Implementation::new(
                "QKeyMapper Rust bridge",
                env!("CARGO_PKG_VERSION"),
            ))
            .with_instructions(server_instructions(self.is_multi_target))
    }

    async fn list_tools(
        &self,
        _: Option<PaginatedRequestParams>,
        _: RequestContext<RoleServer>,
    ) -> Result<ListToolsResult, ErrorData> {
        Ok(ListToolsResult::with_all_items(
            self.contracts.tools.clone(),
        ))
    }

    async fn call_tool(
        &self,
        request: CallToolRequestParams,
        context: RequestContext<RoleServer>,
    ) -> Result<CallToolResponse, ErrorData> {
        let Ok(arguments) =
            crate::tool_args::parse(&request.name, request.arguments.unwrap_or_default())
        else {
            return Ok(
                CallToolResult::error(vec![ContentBlock::text("请求参数不符合接口约束。")]).into(),
            );
        };
        let value = match request.name.as_ref() {
            "qkm_get_connection_state" => self.bridge.state(),
            "qkm_list_targets" => self.target_op("qkm_list_targets", arguments, context).await,
            "qkm_import_target" => self.target_op("qkm_import_target", arguments, context).await,
            "qkm_show_target_window" => {
                self.target_op("qkm_show_target_window", arguments, context)
                    .await
            }
            "qkm_observe_target_window" => {
                self.target_op("qkm_observe_target_window", arguments, context)
                    .await
            }
            "qkm_confirm_target_binding" => {
                self.target_op("qkm_confirm_target_binding", arguments, context)
                    .await
            }
            "qkm_connect" => {
                let target_id = arguments
                    .get("target_id")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                self.bridge.connect(false, target_id)
            }
            "qkm_request_pairing" => {
                let target_id = arguments
                    .get("target_id")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                self.bridge.connect(true, target_id)
            }
            "qkm_disconnect" => self.bridge.disconnect(),
            "qkm_get_capabilities" => {
                self.request("qkm_get_capabilities", arguments, context)
                    .await
            }
            "qkm_get_state" => self.request("qkm_get_state", arguments, context).await,
            "qkm_wait_state" => self.request("qkm_wait_state", arguments, context).await,
            "qkm_get_help" => self.request("qkm_get_help", arguments, context).await,
            "qkm_query" => self.request("qkm_query", arguments, context).await,
            "qkm_export_macros" if self.macro_backup.is_some() => {
                self.request("qkm_export_macros", arguments, context).await
            }
            "qkm_export_mapping_table" if self.macro_backup.is_some() => {
                self.request("qkm_export_mapping_table", arguments, context)
                    .await
            }
            "qkm_export_configurations" if self.macro_backup.is_some() => {
                self.request("qkm_export_configurations", arguments, context)
                    .await
            }
            "qkm_get_operation" => self.request("qkm_get_operation", arguments, context).await,
            "qkm_stop_mapping" => self.request("qkm_stop_mapping", arguments, context).await,
            "qkm_start_mapping" => self.request("qkm_start_mapping", arguments, context).await,
            "qkm_preview_changes" => {
                self.request("qkm_preview_changes", arguments, context)
                    .await
            }
            "qkm_apply_changes" => self.request("qkm_apply_changes", arguments, context).await,
            "qkm_cancel_changes" => self.request("qkm_cancel_changes", arguments, context).await,
            "qkm_open_mapping_editor" => {
                self.request("qkm_open_mapping_editor", arguments, context)
                    .await
            }
            "qkm_close_mapping_editor" => {
                self.request("qkm_close_mapping_editor", arguments, context)
                    .await
            }
            "qkm_open_mapping_settings" => {
                self.request("qkm_open_mapping_settings", arguments, context)
                    .await
            }
            "qkm_close_mapping_settings" => {
                self.request("qkm_close_mapping_settings", arguments, context)
                    .await
            }
            "qkm_capture_window" => self.request("qkm_capture_window", arguments, context).await,
            "qkm_probe_ibinput" => self.request("qkm_probe_ibinput", arguments, context).await,
            "qkm_get_demo_state" if self.demo_configured => {
                self.request("qkm_get_demo_state", arguments, context).await
            }
            "qkm_demo_mapping" if self.demo_mapping => {
                self.request("qkm_demo_mapping", arguments, context).await
            }
            _ => return Ok(CallToolResult::error(vec![ContentBlock::text("未知工具。")]).into()),
        };
        let result = if matches!(
            request.name.as_ref(),
            "qkm_capture_window" | "qkm_demo_mapping"
        ) {
            self.contracts.image_tool_result(value)
        } else {
            self.contracts.tool_result(value)
        };
        Ok(result.into())
    }
}

impl Handler {
    async fn target_op(
        &self,
        method: &'static str,
        arguments: Object,
        context: RequestContext<RoleServer>,
    ) -> Value {
        if context.ct.is_cancelled() {
            return json!({"ok": false, "error": "cancelled"});
        }
        let admitted = match method {
            "qkm_list_targets" => self.bridge.list_targets(),
            "qkm_import_target" => {
                let Some(discovery_file) = arguments.get("discovery_file").and_then(Value::as_str)
                else {
                    return json!({"ok": false, "error": "invalid_arguments"});
                };
                let executable = arguments
                    .get("executable")
                    .and_then(Value::as_str)
                    .map(PathBuf::from);
                self.bridge
                    .import_target(PathBuf::from(discovery_file), executable)
            }
            "qkm_show_target_window" => {
                let target_id = arguments
                    .get("target_id")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                let purpose = arguments
                    .get("purpose")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                self.bridge.show_target_window(target_id, purpose)
            }
            "qkm_observe_target_window" => {
                let target_id = arguments
                    .get("target_id")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                let display_id = arguments
                    .get("display_id")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                self.bridge.observe_target_window(target_id, display_id)
            }
            "qkm_confirm_target_binding" => {
                let Some(action) = arguments.get("action").and_then(Value::as_str) else {
                    return json!({"ok": false, "error": "invalid_arguments"});
                };
                let target_id = arguments
                    .get("target_id")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                let display_id = arguments
                    .get("display_id")
                    .and_then(Value::as_str)
                    .map(str::to_owned);
                self.bridge
                    .confirm_target_binding(action.to_owned(), target_id, display_id)
            }
            _ => return json!({"ok": false, "error": "unsupported_method"}),
        };
        let mut job = match admitted {
            Ok(job) => job,
            Err(error) => return json!({"ok": false, "error": error.code}),
        };
        let result = tokio::select! {
            response = &mut job.reply => response,
            _ = context.ct.cancelled() => {
                let _ = job.cancel.signal();
                job.reply.await
            }
        };
        result
            .unwrap_or(Err(NativeError {
                code: "internal_error",
                win32: None,
            }))
            .unwrap_or_else(|error| json!({"ok": false, "error": error.code}))
    }

    async fn request(
        &self,
        method: &'static str,
        mut arguments: Object,
        context: RequestContext<RoleServer>,
    ) -> Value {
        if context.ct.is_cancelled() {
            return json!({"ok": false, "error": "cancelled"});
        }
        let import = match (method, arguments.get("action").and_then(Value::as_str)) {
            ("qkm_preview_changes", Some("macro.import")) => Some(BackupImportKind::Macro),
            ("qkm_preview_changes", Some("table.import")) => Some(BackupImportKind::MappingTable),
            ("qkm_preview_changes", Some("configuration.import")) => Some(BackupImportKind::Configuration),
            _ => None,
        };
        let admitted = if matches!(
            method,
            "qkm_export_macros" | "qkm_export_mapping_table" | "qkm_export_configurations"
        ) {
            let directory = self
                .macro_backup
                .as_ref()
                .expect("backup tool requires a configured directory");
            let Some(Value::String(name)) = arguments.remove("file_name") else {
                return json!({"ok":false, "error":"invalid_arguments"});
            };
            let overwrite = arguments.remove("overwrite") == Some(Value::Bool(true));
            self.bridge
                .export_backup(method, arguments, directory.clone(), name, overwrite)
        } else if let Some(kind) = import {
            let Some(directory) = self.macro_backup.as_ref() else {
                return json!({"ok":false, "error":"backup_directory_unavailable"});
            };
            let Some(Value::String(name)) = kind
                .fields(&mut arguments)
                .and_then(|fields| fields.remove("file_name"))
            else {
                return json!({"ok":false, "error":"invalid_arguments"});
            };
            self.bridge
                .preview_backup_import(kind, arguments, directory.clone(), name)
        } else {
            self.bridge.request(method, arguments)
        };
        let mut job = match admitted {
            Ok(job) => job,
            Err(error) => return json!({"ok": false, "error": error.code}),
        };
        let result = tokio::select! {
            response = &mut job.reply => response,
            _ = context.ct.cancelled() => {
                let _ = job.cancel.signal();
                // The reply is sent only after the native worker has drained the call.
                job.reply.await
            }
        };
        let mut value = result
            .unwrap_or(Err(NativeError {
                code: "internal_error",
                win32: None,
            }))
            .unwrap_or_else(|error| json!({"ok": false, "error": error.code}));
        if method == "qkm_get_capabilities"
            && self.macro_backup.is_none()
            && let Some(capabilities) = value
                .get_mut("result")
                .and_then(|result| result.get_mut("business_capabilities"))
                .and_then(Value::as_array_mut)
        {
            capabilities.retain(|capability| {
                !matches!(
                    capability["id"].as_str(),
                    Some(
                        "macro.import.preview"
                            | "macro.import.apply"
                            | "mapping.table.backup.read"
                            | "configuration.backup.read"
                            | "table.import.preview"
                            | "table.import.apply"
                            | "configuration.import.preview"
                            | "configuration.import.apply"
                    )
                )
            });
        }
        value
    }
}

impl Contracts {
    fn image_tool_result(&self, mut value: Value) -> CallToolResult {
        if value["ok"].as_bool() != Some(true) {
            return self.tool_result(value);
        }
        let Some(Value::String(encoded)) = value
            .get_mut("result")
            .and_then(Value::as_object_mut)
            .and_then(|result| result.remove("png_base64"))
        else {
            return self.tool_result(json!({"ok": false, "error": "invalid_image"}));
        };
        let mut result = self.tool_result(value);
        result
            .content
            .insert(0, ContentBlock::image(encoded, "image/png"));
        result
    }

    fn tool_result(&self, mut value: Value) -> CallToolResult {
        if value["ok"].as_bool() != Some(false) && value["accepted"].as_bool() != Some(false) {
            return CallToolResult::structured(value);
        }
        let code = value["error"]
            .as_str()
            .unwrap_or("busy_or_closed")
            .to_owned();
        let (message, step) = self
            .feedback
            .get(&code)
            .map(|(message, step)| (message.as_str(), step.as_str()))
            .unwrap_or((
                "操作未完成。",
                "核对连接状态与实际能力；保留错误码用于调查。",
            ));
        let reviewed = self
            .reviewed_product_errors
            .contains(&code)
            .then(|| value["message"].as_str())
            .flatten()
            .filter(|message| !message.is_empty())
            .unwrap_or(message)
            .to_owned();
        let keep_dynamic_steps = matches!(
            code.as_str(),
            "target_not_bound" | "unsupported_capability" | "invalid_arguments"
        ) && value
            .get("next_steps")
            .and_then(Value::as_array)
            .is_some_and(|steps| {
                !steps.is_empty()
                    && steps
                        .iter()
                        .all(|item| item.as_str().is_some_and(|s| !s.is_empty()))
            });
        value["ok"] = false.into();
        value["error"] = code.into();
        value["message"] = reviewed.into();
        if !keep_dynamic_steps {
            value["next_steps"] = json!([step]);
        }
        CallToolResult::structured_error(value)
    }
}

pub fn run(
    mode: LaunchMode,
    demo: Option<DemoOptions>,
    backup_dir: Option<PathBuf>,
) -> Result<(), &'static str> {
    let macro_backup = backup_dir
        .map(MacroBackupDirectory::open)
        .transpose()
        .map_err(|_| "The macro backup directory must be an existing local directory without reparse points")?
        .map(Arc::new);
    let mut contracts: Contracts = serde_json::from_str(include_str!("tool_catalog.json"))
        .map_err(|_| "Invalid embedded MCP tool catalog")?;
    let demo_configured = demo.is_some();
    let demo_mapping = demo.as_ref().is_some_and(|options| options.enable_mapping);
    contracts.tools.retain(|tool| match tool.name.as_ref() {
        "qkm_get_demo_state" => demo_configured,
        "qkm_demo_mapping" => demo_mapping,
        "qkm_export_macros" | "qkm_export_mapping_table" | "qkm_export_configurations" => {
            macro_backup.is_some()
        }
        _ => true,
    });
    let is_multi_target = matches!(mode, LaunchMode::MultiTarget { .. });
    let worker = Worker::start(mode, demo).map_err(|_| "Could not start the IPC worker")?;
    let client = worker.client.clone();
    let handler = Handler {
        bridge: worker.client.clone(),
        contracts,
        is_multi_target,
        demo_configured,
        demo_mapping,
        macro_backup,
    };
    let outcome = crate::stdio::run(handler, MAX_REQUEST_LINE, move || client.stop());
    worker.join().map_err(|_| "IPC worker did not finish")?;
    outcome
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn capture_image_is_returned_once_and_errors_have_no_picture() {
        let contracts: Contracts = serde_json::from_str(include_str!("tool_catalog.json")).unwrap();
        let result = serde_json::to_value(
            contracts
                .image_tool_result(json!({"ok": true, "result":{"width": 2, "png_base64":"cG5n"}})),
        )
        .unwrap();
        assert_eq!(
            result["content"][0],
            json!({"type":"image","data":"cG5n","mimeType":"image/png"})
        );
        assert_eq!(
            result["structuredContent"],
            json!({"ok": true, "result":{"width": 2}})
        );
        assert_eq!(
            serde_json::from_str::<Value>(result["content"][1]["text"].as_str().unwrap()).unwrap(),
            result["structuredContent"]
        );
        for value in [
            json!({"ok": true, "result":{}}),
            json!({"ok": false, "error":"stale_window"}),
        ] {
            let result = serde_json::to_value(contracts.image_tool_result(value)).unwrap();
            assert_eq!(result["isError"], true);
            assert_eq!(result["content"].as_array().unwrap().len(), 1);
            assert_eq!(result["content"][0]["type"], "text");
        }
    }

    #[test]
    fn cli_launch_modes_cover_multi_target_and_backward_compatible_single_target() {
        let parse = |args: &[&str]| parse_launch(&mut args.iter().map(OsString::from));
        // Zero args -> default multi-target mode.
        assert!(matches!(
            parse(&[]),
            Some((LaunchMode::MultiTarget { discovery_root: None }, None, None))
        ));
        assert!(matches!(
            parse(&["--multi-target", "--discovery-root", r"C:\Temp\targets"]),
            Some((
                LaunchMode::MultiTarget {
                    discovery_root: Some(_)
                },
                None,
                None
            ))
        ));
        // Backward-compatible single-target modes.
        assert!(matches!(
            parse(&[
                "--executable",
                r"C:\App\QKeyMapper.exe",
                "--persistent-target"
            ]),
            Some((LaunchMode::SingleTarget(_), None, None))
        ));
        assert!(matches!(
            parse(&[
                "--executable",
                r"C:\App\QKeyMapper.exe",
                "--discovery-file",
                r"C:\App\instance.json"
            ]),
            Some((LaunchMode::SingleTarget(_), None, None))
        ));
        // Invalid mixes rejected.
        assert!(
            parse(&[
                "--multi-target",
                "--executable",
                r"C:\App\QKeyMapper.exe",
                "--persistent-target"
            ])
            .is_none()
        );
        assert!(parse(&["--multi-target", "--product-demo-record"]).is_none());
        assert!(parse(&["--executable", r"C:\App\QKeyMapper.exe"]).is_none());
    }

    #[test]
    fn server_instructions_distinguish_single_and_multi_target_guidance() {
        let single = server_instructions(false);
        assert!(single.contains("single-target mode"));
        assert!(single.contains("qkm_connect"));
        assert!(single.contains("qkm_get_connection_state"));
        assert!(single.contains("ShowWindows is not required"));
        assert!(single.contains("bound=true"));
        assert!(single.contains("purpose=\"show_only\""));
        assert!(single.contains("qkm_confirm_target_binding(action=\"cancel\", target_id, display_id)"));
        assert!(single.contains("QKeyMapperGlobalSetting"));

        let multi = server_instructions(true);
        assert!(multi.contains("multi-target mode"));
        assert!(multi.contains("qkm_list_targets"));
        assert!(multi.contains("pending.has_show_windows"));
        assert!(multi.contains("switching=true"));
        assert!(multi.contains("pending.display_id is already non-null"));
        assert!(multi.contains("do NOT call qkm_show_target_window again"));
        assert!(multi.contains("qkm_show_target_window(target_id=pending.target_id)"));
        assert!(multi.contains("qkm_confirm_target_binding"));
        assert!(multi.contains("purpose=\"show_only\""));
        assert!(multi.contains("never send bare cancel while a pending target exists"));
        assert!(multi.contains("QKeyMapperGlobalSetting"));
        assert!(multi.contains("授权窗口权限"));
        assert_ne!(single, multi);
    }

    #[test]
    fn tool_result_preserves_dynamic_target_not_bound_next_steps_and_respects_catalog_fallback() {
        let contracts: Contracts =
            serde_json::from_str(include_str!("tool_catalog.json")).unwrap();

        // target_not_bound is NOT in reviewed_product_errors: keeps static catalog message + dynamic next_steps.
        let dynamic_step = "继续用当前 display_id 观察或确认";
        let dynamic = contracts.tool_result(json!({
            "ok": false,
            "error": "target_not_bound",
            "message": "unreviewed message must not override static feedback",
            "next_steps": [dynamic_step],
        }));
        assert_eq!(dynamic.is_error, Some(true));
        let structured = dynamic.structured_content.unwrap();
        assert_eq!(structured["error"], "target_not_bound");
        assert_eq!(
            structured["message"],
            "当前多实例会话尚未绑定已确认的目标 QKeyMapper 实例。"
        );
        assert_eq!(structured["next_steps"], json!([dynamic_step]));

        // invalid_arguments and unsupported_capability ARE in reviewed_product_errors:
        // keep BOTH custom Sidecar message and dynamic next_steps, while falling back to catalog when absent.
        for (code, custom_msg, custom_step, fallback_step) in [
            (
                "invalid_arguments",
                "purpose=\"show_only\" 仅适用于已绑定目标。",
                "省略 purpose 调用 qkm_show_target_window。",
                "核对工具参数、范围及示例后修正请求。",
            ),
            (
                "unsupported_capability",
                "当前连接的 QKeyMapper.exe 为旧版本，不支持 purpose=\"show_only\"。",
                "升级目标 QKeyMapper.exe 或待展示成功后携带 target_id 与 display_id 取消展示。",
                "查询实际能力，选择已支持的操作。",
            ),
        ] {
            let with_steps = contracts.tool_result(json!({
                "ok": false,
                "error": code,
                "message": custom_msg,
                "next_steps": [custom_step],
            }));
            assert_eq!(with_steps.is_error, Some(true), "{code}");
            let sc = with_steps.structured_content.unwrap();
            assert_eq!(sc["error"], code);
            assert_eq!(sc["message"], custom_msg);
            assert_eq!(sc["next_steps"], json!([custom_step]));

            let without_steps = contracts.tool_result(json!({
                "ok": false,
                "error": code,
                "message": custom_msg,
            }));
            let sc_fallback = without_steps.structured_content.unwrap();
            assert_eq!(sc_fallback["message"], custom_msg);
            assert_eq!(sc_fallback["next_steps"], json!([fallback_step]));
        }

        // Without dynamic next_steps, catalog fallback instructs checking pending.display_id first.
        let fallback = contracts.tool_result(json!({
            "ok": false,
            "error": "target_not_bound",
        }));
        let fallback_sc = fallback.structured_content.unwrap();
        let step = fallback_sc["next_steps"][0].as_str().unwrap();
        assert!(step.contains("pending.display_id"), "{step}");
        assert!(step.contains("切勿重复调用 qkm_show_target_window"), "{step}");
        assert!(step.contains("qkm_observe_target_window"), "{step}");
        assert!(step.contains("qkm_confirm_target_binding"), "{step}");

        // Non-whitelisted errors always use catalog feedback (preserves not_connected contract).
        let not_conn = contracts.tool_result(json!({
            "ok": false,
            "error": "not_connected",
            "next_steps": ["ignored"],
        }));
        assert_eq!(
            not_conn.structured_content.unwrap()["next_steps"],
            json!(["查询连接状态，再使用已有配对连接；需要配对时由用户在产品内批准。"])
        );
    }
}
