use std::{
    collections::VecDeque,
    io,
    path::PathBuf,
    sync::{Arc, Mutex, mpsc},
    thread::{self, JoinHandle},
    time::{Duration, Instant, SystemTime, UNIX_EPOCH},
};

use base64::{Engine, engine::general_purpose::STANDARD};
use serde_json::{Value, json};
use tokio::sync::oneshot;

use crate::auth::ProcessStamp;
use crate::demo_scene::DemoSession;
use crate::native::{
    Cancel, Connection, DemoOptions, MacroBackupDirectory, NativeError, ResolvedTarget, Result,
    Target, TargetCandidate, backup_bytes, configuration_backup_bytes, discover_resolved,
    enumerate_default_targets, file_identity, inspect_imported_target, inspect_resolved_target,
    own_identity, require_pristine_thread, table_backup_bytes,
};
use crate::state_wait::StateWait;
use crate::wire::{Object, lower_hex};

const MAX_IMPORTED_TARGETS: usize = 16;
const MAX_OPERATION_HISTORY: usize = 256;

#[derive(Clone, Debug)]
pub enum LaunchMode {
    SingleTarget(Target),
    MultiTarget { discovery_root: Option<PathBuf> },
}

#[derive(Clone, Copy)]
pub enum BackupImportKind {
    Macro,
    MappingTable,
    Configuration,
}

impl BackupImportKind {
    pub fn fields(self, arguments: &mut Object) -> Option<&mut Object> {
        match self {
            Self::Macro => arguments.get_mut("macro").and_then(Value::as_object_mut),
            Self::MappingTable | Self::Configuration => Some(arguments),
        }
    }
}

enum Operation {
    Connect {
        pair: bool,
        target_id: Option<String>,
    },
    ListTargets,
    ImportTarget {
        discovery_file: PathBuf,
        executable: Option<PathBuf>,
    },
    ShowTargetWindow {
        target_id: Option<String>,
        purpose: Option<String>,
    },
    ObserveTargetWindow {
        target_id: Option<String>,
        display_id: Option<String>,
    },
    ConfirmTargetBinding {
        action: String,
        target_id: Option<String>,
        display_id: Option<String>,
    },
    Request(&'static str, Object),
    ExportBackup {
        method: &'static str,
        arguments: Object,
        directory: Arc<MacroBackupDirectory>,
        name: String,
        overwrite: bool,
    },
    PreviewBackupImport {
        kind: BackupImportKind,
        arguments: Object,
        directory: Arc<MacroBackupDirectory>,
        name: String,
    },
}

enum Command {
    Run(Operation, Cancel, oneshot::Sender<Result<Value>>),
    Disconnect,
    Stop,
}

struct State {
    status: Value,
    pending_display_expires_at: Option<Instant>,
    active: Option<Cancel>,
    closing: bool,
    stopped: bool,
}

impl State {
    fn new(status: Value) -> Self {
        Self {
            status,
            pending_display_expires_at: None,
            active: None,
            closing: false,
            stopped: false,
        }
    }

    fn publish(&mut self, status: Value, pending_display_expires_at: Option<Instant>) {
        self.status = status;
        self.pending_display_expires_at = pending_display_expires_at;
    }

    fn publish_ctx(&mut self, ctx: &SessionContext) {
        let (status, expires_at) = ctx.status_snapshot_at(Instant::now());
        self.publish(status, expires_at);
    }
}

#[derive(Clone)]
pub struct Bridge {
    state: Arc<Mutex<State>>,
    sender: mpsc::Sender<Command>,
}

pub struct Worker {
    pub client: Bridge,
    thread: Option<JoinHandle<()>>,
}

pub struct Pending {
    pub cancel: Cancel,
    pub reply: oneshot::Receiver<Result<Value>>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
struct SessionIdentity {
    target_id: String,
    instance: String,
    stamp: ProcessStamp,
    file_id: (u64, [u8; 16]),
}

struct DisplayState {
    display_id: String,
    display_generation: u64,
    expires_at: Instant,
    foreground_verified: bool,
    last_observation: Option<Value>,
}

struct BoundSession {
    connection: Connection,
    identity: SessionIdentity,
    resolved: ResolvedTarget,
    bound_at_unix: f64,
    display: Option<DisplayState>,
}

struct PendingSession {
    connection: Connection,
    identity: SessionIdentity,
    resolved: ResolvedTarget,
    display: Option<DisplayState>,
}

#[derive(Clone, Debug)]
struct RecordedOperation {
    operation_id: String,
    target: ResolvedTarget,
    target_id: String,
    instance: String,
    stamp: ProcessStamp,
    file_id: (u64, [u8; 16]),
}

#[cfg(test)]
type PreviousOpConnector =
    Box<dyn FnMut(&RecordedOperation, &Cancel) -> Result<Connection> + Send>;

struct SessionContext {
    mode: LaunchMode,
    bound: Option<BoundSession>,
    pending: Option<PendingSession>,
    last_bound_identity: Option<SessionIdentity>,
    imported: Vec<ResolvedTarget>,
    known_candidates: Vec<ResolvedTarget>,
    op_history: VecDeque<RecordedOperation>,
    op_history_evicted: bool,
    has_switched_targets: bool,
    last_error: Option<String>,
    #[cfg(test)]
    test_previous_op_connector: Option<PreviousOpConnector>,
}

const SCOPE_READ: u16 = 1;
const SCOPE_CONFIGURE: u16 = 2;
const SCOPE_RUN_MAPPING: u16 = 4;
const SCOPE_SHOW_WINDOWS: u16 = 128;
const SCOPE_CAPTURE_WINDOWS: u16 = 256;

fn scope_names(scopes: u16) -> Vec<&'static str> {
    let mut names = Vec::new();
    if scopes & SCOPE_READ != 0 {
        names.push("read");
    }
    if scopes & SCOPE_CONFIGURE != 0 {
        names.push("configure");
    }
    if scopes & SCOPE_RUN_MAPPING != 0 {
        names.push("run_mapping");
    }
    if scopes & SCOPE_SHOW_WINDOWS != 0 {
        names.push("show_windows");
    }
    if scopes & SCOPE_CAPTURE_WINDOWS != 0 {
        names.push("capture_windows");
    }
    names
}

fn format_pending_next_steps(
    target_id: &str,
    has_show_windows: bool,
    active_display: Option<(&str, bool)>,
    switching: bool,
    expired: bool,
) -> Vec<String> {
    if !has_show_windows {
        return vec![format!(
            "待确认目标 {target_id} 缺少「显示窗口」(ShowWindows) 权限，无法在零参数多目标模式下展示黄色外框完成绑定；请引导用户在目标 QKeyMapper 的「Agent / MCP 控制」窗口点击「授权窗口权限」勾选「显示窗口」后重新调用 qkm_connect(target_id=\"{target_id}\")，或改用 --executable 与 --persistent-target 固定单目标模式。"
        )];
    }
    match active_display {
        None => {
            let prefix = if switching && expired {
                format!("正在切换至待确认目标 {target_id}（既有目标绑定仍保持），原黄色外框展示已超过 5 分钟有效期；")
            } else if expired {
                format!("目标 {target_id} 的原黄色外框展示已超过 5 分钟有效期；")
            } else if switching {
                format!("正在切换至待确认目标 {target_id}（既有目标绑定仍保持）；")
            } else {
                format!("目标 {target_id} 已完成配对认证，尚未完成目标窗口绑定；")
            };
            let verb = if expired { "请重新调用" } else { "请立即调用" };
            vec![format!(
                "{prefix}该目标已具备 ShowWindows 权限，{verb} qkm_show_target_window(target_id=\"{target_id}\") 展示 4px 黄色闪烁外框并请用户目视确认，核实前台后再用本次 display_id 调用 qkm_confirm_target_binding(action=\"confirm\", target_id=\"{target_id}\", display_id=...) 完成绑定。"
            )]
        }
        Some((display_id, false)) => vec![format!(
            "目标 {target_id}（display_id=\"{display_id}\"）已展示黄色外框，但尚未核实其位于系统前台；请引导用户点击目标 QKeyMapper 窗口使其置前，再调用 qkm_observe_target_window(target_id=\"{target_id}\", display_id=\"{display_id}\") 取得 display_foreground_verified=true，经用户确认无误后再调用 qkm_confirm_target_binding(action=\"confirm\", target_id=\"{target_id}\", display_id=\"{display_id}\") 完成绑定（如非目标窗口可传 action=\"deny\" 或 \"cancel\"）。"
        )],
        Some((display_id, true)) => vec![format!(
            "目标 {target_id}（display_id=\"{display_id}\"）已展示黄色外框并核实位于前台；经用户确认无误后，请调用 qkm_confirm_target_binding(action=\"confirm\", target_id=\"{target_id}\", display_id=\"{display_id}\") 完成绑定（如非目标窗口可传 action=\"deny\" 或 \"cancel\"）。"
        )],
    }
}

fn pending_next_steps_at(pending: &PendingSession, switching: bool, now: Instant) -> Vec<String> {
    let has_show = (pending.connection.scopes() & SCOPE_SHOW_WINDOWS) != 0;
    let active_disp = pending
        .display
        .as_ref()
        .filter(|d| now < d.expires_at)
        .map(|d| (d.display_id.as_str(), d.foreground_verified));
    let expired = pending.display.is_some() && active_disp.is_none();
    format_pending_next_steps(
        &pending.identity.target_id,
        has_show,
        active_disp,
        switching,
        expired,
    )
}

impl SessionContext {
    fn new(mode: LaunchMode) -> Self {
        Self {
            mode,
            bound: None,
            pending: None,
            last_bound_identity: None,
            imported: Vec::new(),
            known_candidates: Vec::new(),
            op_history: VecDeque::new(),
            op_history_evicted: false,
            has_switched_targets: false,
            last_error: None,
            #[cfg(test)]
            test_previous_op_connector: None,
        }
    }

    fn is_multi_target(&self) -> bool {
        matches!(self.mode, LaunchMode::MultiTarget { .. })
    }

    fn mode_str(&self) -> &'static str {
        if self.is_multi_target() {
            "multi_target"
        } else {
            "single_target"
        }
    }

    fn cache_candidate(&mut self, resolved: ResolvedTarget) {
        let id = resolved.target_id();
        if let Some(existing) = self
            .known_candidates
            .iter_mut()
            .find(|item| item.target_id() == id)
        {
            *existing = resolved;
        } else {
            if self.known_candidates.len() >= 64 {
                self.known_candidates.remove(0);
            }
            self.known_candidates.push(resolved);
        }
    }

    fn add_imported(&mut self, resolved: ResolvedTarget) {
        let id = resolved.target_id();
        self.imported.retain(|item| item.target_id() != id);
        if self.imported.len() >= MAX_IMPORTED_TARGETS {
            self.imported.remove(0);
        }
        self.imported.push(resolved.clone());
        self.cache_candidate(resolved);
    }

    fn record_operation(&mut self, operation_id: String) {
        let Some(bound) = &self.bound else {
            return;
        };
        if let Some(existing) = self
            .op_history
            .iter_mut()
            .find(|entry| entry.operation_id == operation_id)
        {
            existing.target = bound.resolved.clone();
            existing.target_id = bound.identity.target_id.clone();
            existing.instance = bound.identity.instance.clone();
            existing.stamp = bound.identity.stamp;
            existing.file_id = bound.identity.file_id;
            return;
        }
        if self.op_history.len() >= MAX_OPERATION_HISTORY {
            self.op_history.pop_front();
            self.op_history_evicted = true;
        }
        self.op_history.push_back(RecordedOperation {
            operation_id,
            target: bound.resolved.clone(),
            target_id: bound.identity.target_id.clone(),
            instance: bound.identity.instance.clone(),
            stamp: bound.identity.stamp,
            file_id: bound.identity.file_id,
        });
    }

    fn find_operation(&self, operation_id: &str) -> Option<RecordedOperation> {
        self.op_history
            .iter()
            .rev()
            .find(|entry| entry.operation_id == operation_id)
            .cloned()
    }

    fn status_json(&self) -> Value {
        self.status_snapshot_at(Instant::now()).0
    }

    fn status_snapshot_at(&self, now: Instant) -> (Value, Option<Instant>) {
        let mut pending_expires_at = None;
        let pending_json = self.pending.as_ref().map(|p| {
            let scopes = p.connection.scopes();
            let active_disp = p.display.as_ref().filter(|d| now < d.expires_at);
            pending_expires_at = active_disp.map(|d| d.expires_at);
            json!({
                "target_id": p.identity.target_id,
                "instance": p.identity.instance,
                "executable": p.resolved.executable.to_string_lossy(),
                "discovery_path": p.resolved.discovery_path.to_string_lossy(),
                "credential_mode": p.resolved.credential_mode.as_str(),
                "scopes": scopes,
                "scope_names": scope_names(scopes),
                "has_show_windows": (scopes & SCOPE_SHOW_WINDOWS) != 0,
                "display_id": active_disp.map(|d| d.display_id.as_str()),
                "display_generation": active_disp.map(|d| d.display_generation),
                "foreground_verified": active_disp.is_some_and(|d| d.foreground_verified),
            })
        });
        if let Some(bound) = &self.bound {
            let mut info = bound.connection.info();
            info["mode"] = self.mode_str().into();
            info["bound"] = true.into();
            info["scope_names"] = json!(scope_names(bound.connection.scopes()));
            info["target_id"] = bound.identity.target_id.clone().into();
            info["executable"] = bound.resolved.executable.to_string_lossy().into_owned().into();
            info["discovery_path"] = bound
                .resolved
                .discovery_path
                .to_string_lossy()
                .into_owned()
                .into();
            info["credential_mode"] = bound.resolved.credential_mode.as_str().into();
            info["bound_at_unix"] = bound.bound_at_unix.into();
            if let (Some(pending_ref), Some(pending)) = (self.pending.as_ref(), pending_json) {
                info["pending"] = pending;
                info["switching"] = true.into();
                info["next_steps"] = json!(pending_next_steps_at(pending_ref, true, now));
            }
            if let Some(err) = &self.last_error {
                info["last_error"] = err.clone().into();
            }
            (info, pending_expires_at)
        } else if let (Some(pending_ref), Some(pending)) = (self.pending.as_ref(), pending_json) {
            let mut value = json!({
                "status": "pending_confirmation",
                "mode": self.mode_str(),
                "bound": false,
                "pending": pending,
                "next_steps": pending_next_steps_at(pending_ref, false, now),
            });
            if let Some(err) = &self.last_error {
                value["last_error"] = err.clone().into();
            }
            (value, pending_expires_at)
        } else {
            let mut value = json!({
                "status": "disconnected",
                "mode": self.mode_str(),
                "bound": false,
            });
            if let Some(err) = &self.last_error {
                value["last_error"] = err.clone().into();
            }
            (value, None)
        }
    }

    fn resolve_target_for_connect(&mut self, target_id: Option<&str>) -> Result<ResolvedTarget> {
        let own = own_identity()?;
        match &self.mode {
            LaunchMode::SingleTarget(target) => {
                let resolved = target.resolve(own.session)?;
                if let Some(requested) = target_id
                    && requested != resolved.target_id()
                {
                    return Err(NativeError::new("target_mismatch"));
                }
                Ok(resolved)
            }
            LaunchMode::MultiTarget { discovery_root } => {
                let Some(requested) = target_id else {
                    return Err(NativeError::new("target_not_found"));
                };
                if let Some(found) = self
                    .imported
                    .iter()
                    .find(|item| item.target_id() == requested)
                    .cloned()
                {
                    return Ok(found);
                }
                if let Some(found) = self
                    .known_candidates
                    .iter()
                    .find(|item| item.target_id() == requested)
                    .cloned()
                {
                    return Ok(found);
                }
                let (candidates, _) = enumerate_default_targets(discovery_root.as_deref(), &own)?;
                let mut matched = None;
                for candidate in candidates {
                    if let Some(resolved) = candidate.resolved {
                        if resolved.target_id() == requested {
                            matched = Some(resolved.clone());
                        }
                        self.cache_candidate(resolved);
                    }
                }
                matched.ok_or_else(|| NativeError::new("target_not_found"))
            }
        }
    }

    fn list_targets(&mut self) -> Result<Value> {
        let own = own_identity()?;
        let (candidates, truncated) = match &self.mode {
            LaunchMode::SingleTarget(target) => {
                let resolved = target.resolve(own.session)?;
                self.cache_candidate(resolved.clone());
                let cand = inspect_resolved_target(&resolved, "configured", &own);
                (vec![cand], false)
            }
            LaunchMode::MultiTarget { discovery_root } => {
                let (mut default_cands, truncated) =
                    enumerate_default_targets(discovery_root.as_deref(), &own)?;
                let mut seen_ids: Vec<String> = Vec::new();
                for cand in &default_cands {
                    seen_ids.push(cand.target_id.clone());
                    if let Some(resolved) = &cand.resolved {
                        self.cache_candidate(resolved.clone());
                    }
                }
                let imported_snapshot = self.imported.clone();
                for resolved in imported_snapshot {
                    let id = resolved.target_id();
                    if seen_ids.iter().any(|existing| existing == &id) {
                        continue;
                    }
                    let cand = inspect_resolved_target(&resolved, "imported", &own);
                    seen_ids.push(cand.target_id.clone());
                    default_cands.push(cand);
                }
                (default_cands, truncated)
            }
        };
        let items: Vec<Value> = candidates.iter().map(TargetCandidate::to_json).collect();
        Ok(json!({
            "ok": true,
            "result": {
                "mode": self.mode_str(),
                "targets": items,
                "truncated": truncated,
                "imported_count": self.imported.len(),
                "bound_target_id": self.bound.as_ref().map(|b| b.identity.target_id.as_str()),
                "bound_instance": self.bound.as_ref().map(|b| b.identity.instance.as_str()),
                "pending_target_id": self.pending.as_ref().map(|p| p.identity.target_id.as_str()),
                "pending_instance": self.pending.as_ref().map(|p| p.identity.instance.as_str()),
            }
        }))
    }
}

fn now_unix() -> f64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_secs_f64()
}

fn format_binding_confirmation(resolved: &ResolvedTarget) -> String {
    let exe_name = resolved
        .executable
        .file_name()
        .map(|name| name.to_string_lossy().into_owned())
        .unwrap_or_else(|| "QKeyMapper.exe".to_owned());
    let exe_path = resolved.executable.to_string_lossy();
    format!(
        "已绑定：{exe_name}（目标路径 {exe_path}）。后续操作将使用此实例。如需更换，请输入“切换 QKeyMapper”。"
    )
}

impl Worker {
    pub fn start(mode: LaunchMode, demo: Option<DemoOptions>) -> io::Result<Self> {
        let mode_str = match &mode {
            LaunchMode::SingleTarget(_) => "single_target",
            LaunchMode::MultiTarget { .. } => "multi_target",
        };
        let (sender, queue) = mpsc::channel();
        let state = Arc::new(Mutex::new(State::new(json!({
            "status": "disconnected",
            "mode": mode_str,
            "bound": false
        }))));
        let client = Bridge {
            state: state.clone(),
            sender,
        };
        let thread = thread::Builder::new()
            .name("qkm-pipe".to_owned())
            .spawn(move || run(mode, demo, queue, state))?;
        Ok(Self {
            client,
            thread: Some(thread),
        })
    }

    pub fn join(mut self) -> thread::Result<()> {
        self.client.stop();
        self.thread.take().map(JoinHandle::join).unwrap_or(Ok(()))
    }
}

impl Drop for Worker {
    fn drop(&mut self) {
        if let Some(thread) = self.thread.take() {
            self.client.stop();
            let _ = thread.join();
        }
    }
}

impl Bridge {
    pub fn state(&self) -> Value {
        self.state_at(Instant::now())
    }

    fn state_at(&self, now: Instant) -> Value {
        let inner = self.state.lock().unwrap();
        let mut result = inner.status.clone();
        if inner
            .pending_display_expires_at
            .is_some_and(|exp| now >= exp)
        {
            let switching = result["switching"].as_bool() == Some(true);
            let expired_target = result.get_mut("pending").and_then(Value::as_object_mut).and_then(|pending| {
                let target_id = pending.get("target_id")?.as_str()?.to_owned();
                let has_show = pending
                    .get("has_show_windows")
                    .and_then(Value::as_bool)
                    .unwrap_or(false);
                pending.insert("display_id".to_owned(), Value::Null);
                pending.insert("display_generation".to_owned(), Value::Null);
                pending.insert("foreground_verified".to_owned(), false.into());
                Some((target_id, has_show))
            });
            if let Some((target_id, has_show)) = expired_target {
                result["next_steps"] = json!(format_pending_next_steps(
                    &target_id, has_show, None, switching, true,
                ));
            }
        }
        result["busy"] = (inner.active.is_some() || inner.closing).into();
        result
    }

    fn submit(&self, operation: Operation) -> Result<Pending> {
        let mut state = self.state.lock().unwrap();
        if state.active.is_some() || state.closing || state.stopped {
            return Err(NativeError::new("busy_or_closed"));
        }
        let cancel = Cancel::new()?;
        let (sender, reply) = oneshot::channel();
        // Admission and publication are atomic with respect to disconnect and stop.
        state.active = Some(cancel.clone());
        if self
            .sender
            .send(Command::Run(operation, cancel.clone(), sender))
            .is_err()
        {
            state.active = None;
            state.stopped = true;
            return Err(NativeError::new("busy_or_closed"));
        }
        Ok(Pending { cancel, reply })
    }

    pub fn connect(&self, pair: bool, target_id: Option<String>) -> Value {
        let result = self.submit(Operation::Connect { pair, target_id });
        let mut state = self.state();
        state["accepted"] = result.is_ok().into();
        if let Err(error) = result {
            state["ok"] = false.into();
            state["error"] = error.code.into();
        } else {
            let is_multi = state["mode"].as_str() == Some("multi_target");
            let step = if pair && is_multi {
                "异步配对请求已入队（此时返回的 status 可能尚未刷新）；请调用 qkm_get_connection_state 确认实际状态，并提醒用户在 60 秒内到目标 QKeyMapper「Agent / MCP 控制」核对程序路径、勾选所需业务权限及「显示窗口」(ShowWindows) 后点击批准。用户回复已批准后，请再次查询 qkm_get_connection_state 并按 next_steps 完成目标窗口确认绑定。"
            } else if pair {
                "异步配对请求已入队（此时返回的 status 可能尚未刷新）；请调用 qkm_get_connection_state 确认实际状态，并提醒用户在 60 秒内到目标 QKeyMapper「Agent / MCP 控制」核对程序路径与最小权限后点击批准（单目标模式普通读写不要求勾选「显示窗口」）；批准后会话将自动绑定可用。"
            } else {
                "异步连接请求已入队（此时返回的 status 可能尚未刷新）；请随后调用 qkm_get_connection_state 查看实际连接／绑定状态并按返回字段或 next_steps 继续。"
            };
            state["next_steps"] = json!([step]);
        }
        state
    }

    pub fn list_targets(&self) -> Result<Pending> {
        self.submit(Operation::ListTargets)
    }

    pub fn import_target(
        &self,
        discovery_file: PathBuf,
        executable: Option<PathBuf>,
    ) -> Result<Pending> {
        self.submit(Operation::ImportTarget {
            discovery_file,
            executable,
        })
    }

    pub fn show_target_window(
        &self,
        target_id: Option<String>,
        purpose: Option<String>,
    ) -> Result<Pending> {
        self.submit(Operation::ShowTargetWindow { target_id, purpose })
    }

    pub fn observe_target_window(
        &self,
        target_id: Option<String>,
        display_id: Option<String>,
    ) -> Result<Pending> {
        self.submit(Operation::ObserveTargetWindow {
            target_id,
            display_id,
        })
    }

    pub fn confirm_target_binding(
        &self,
        action: String,
        target_id: Option<String>,
        display_id: Option<String>,
    ) -> Result<Pending> {
        self.submit(Operation::ConfirmTargetBinding {
            action,
            target_id,
            display_id,
        })
    }

    pub fn request(&self, method: &'static str, arguments: Object) -> Result<Pending> {
        if !matches!(
            method,
            "qkm_get_state"
                | "qkm_wait_state"
                | "qkm_get_capabilities"
                | "qkm_get_help"
                | "qkm_query"
                | "qkm_get_operation"
                | "qkm_stop_mapping"
                | "qkm_start_mapping"
                | "qkm_preview_changes"
                | "qkm_apply_changes"
                | "qkm_cancel_changes"
                | "qkm_open_mapping_editor"
                | "qkm_close_mapping_editor"
                | "qkm_open_mapping_settings"
                | "qkm_close_mapping_settings"
                | "qkm_capture_window"
                | "qkm_probe_ibinput"
                | "qkm_get_demo_state"
                | "qkm_demo_mapping"
        ) {
            return Err(NativeError::new("unsupported_method"));
        }
        self.submit(Operation::Request(method, arguments))
    }

    pub fn export_backup(
        &self,
        method: &'static str,
        arguments: Object,
        directory: Arc<MacroBackupDirectory>,
        name: String,
        overwrite: bool,
    ) -> Result<Pending> {
        if !matches!(
            method,
            "qkm_export_macros" | "qkm_export_mapping_table" | "qkm_export_configurations"
        ) {
            return Err(NativeError::new("unsupported_method"));
        }
        self.submit(Operation::ExportBackup {
            method,
            arguments,
            directory,
            name,
            overwrite,
        })
    }

    pub fn preview_backup_import(
        &self,
        kind: BackupImportKind,
        arguments: Object,
        directory: Arc<MacroBackupDirectory>,
        name: String,
    ) -> Result<Pending> {
        self.submit(Operation::PreviewBackupImport {
            kind,
            arguments,
            directory,
            name,
        })
    }

    pub fn disconnect(&self) -> Value {
        self.close(false);
        json!({"accepted": true, "status": "disconnecting"})
    }

    pub fn stop(&self) {
        self.close(true);
    }

    fn close(&self, stop: bool) {
        let mut state = self.state.lock().unwrap();
        if state.stopped || (state.closing && !stop) {
            return;
        }
        state.closing = true;
        state.stopped = stop;
        if let Some(cancel) = &state.active {
            let _ = cancel.signal();
        }
        let command = if stop {
            Command::Stop
        } else {
            Command::Disconnect
        };
        if self.sender.send(command).is_err() {
            state.stopped = true;
        }
    }
}

fn run(
    mode: LaunchMode,
    demo: Option<DemoOptions>,
    queue: mpsc::Receiver<Command>,
    state: Arc<Mutex<State>>,
) {
    let mut ctx = SessionContext::new(mode);
    run_command_loop(&mut ctx, demo, queue, state);
}

fn run_command_loop(
    ctx: &mut SessionContext,
    demo: Option<DemoOptions>,
    queue: mpsc::Receiver<Command>,
    state: Arc<Mutex<State>>,
) {
    let mut scene = demo
        .as_ref()
        .filter(|options| options.enable_mapping)
        .map(|_| DemoSession::default());
    while let Ok(command) = queue.recv() {
        match command {
            Command::Run(operation, cancel, reply) => {
                let mut touched_bound = false;
                let result = require_pristine_thread().and_then(|()| {
                    perform(
                        operation,
                        ctx,
                        demo.as_ref(),
                        &cancel,
                        &state,
                        scene.as_mut(),
                        &mut touched_bound,
                    )
                });
                let reply_result = match result {
                    Ok(value) => Ok(value),
                    Err(error) => {
                        if touched_bound {
                            drop(ctx.bound.take());
                            let status = if error.code == "cancelled" {
                                "disconnected"
                            } else {
                                "failed"
                            };
                            ctx.last_error = Some(error.code.to_owned());
                            let mut st = json!({
                                "status": status,
                                "mode": ctx.mode_str(),
                                "bound": false,
                                "error": error.code,
                            });
                            if let Some(p) = &ctx.pending {
                                st["pending_target_id"] = p.identity.target_id.clone().into();
                            }
                            state.lock().unwrap().publish(st, None);
                            Err(error)
                        } else {
                            // Candidate/historical operations never destroy a healthy bound session,
                            // but must actively re-verify any prior bound pipe before publishing status.
                            let (preserved, lost) = verify_prior_bound(ctx);
                            if lost {
                                ctx.last_error = Some("prior_binding_lost".to_owned());
                                let (mut st, exp) = ctx.status_snapshot_at(Instant::now());
                                if ctx.bound.is_none() && ctx.pending.is_none() {
                                    st["status"] = "disconnected".into();
                                }
                                st["error"] = "prior_binding_lost".into();
                                st["candidate_error"] = error.code.into();
                                st["prior_binding_preserved"] = false.into();
                                st["prior_binding_lost"] = true.into();
                                state.lock().unwrap().publish(st, exp);
                                Ok(json!({
                                    "ok": false,
                                    "error": "prior_binding_lost",
                                    "candidate_error": error.code,
                                    "prior_binding_preserved": false,
                                    "prior_binding_lost": true,
                                }))
                            } else {
                                ctx.last_error = Some(error.code.to_owned());
                                let (mut st, exp) = ctx.status_snapshot_at(Instant::now());
                                if ctx.bound.is_none() && ctx.pending.is_none() {
                                    st["status"] = if error.code == "cancelled" {
                                        "disconnected"
                                    } else {
                                        "failed"
                                    }
                                    .into();
                                }
                                st["error"] = error.code.into();
                                st["candidate_error"] = error.code.into();
                                if preserved {
                                    st["prior_binding_preserved"] = true.into();
                                    st["prior_binding_lost"] = false.into();
                                }
                                state.lock().unwrap().publish(st, exp);
                                if preserved {
                                    Ok(json!({
                                        "ok": false,
                                        "error": error.code,
                                        "candidate_error": error.code,
                                        "prior_binding_preserved": true,
                                        "prior_binding_lost": false,
                                    }))
                                } else {
                                    Err(error)
                                }
                            }
                        }
                    }
                };
                // Native work and its buffers are finished before the next job can enter.
                state.lock().unwrap().active = None;
                let _ = reply.send(reply_result);
            }
            Command::Disconnect | Command::Stop => {
                drop(ctx.pending.take());
                drop(ctx.bound.take());
                ctx.last_bound_identity = None;
                ctx.op_history.clear();
                ctx.op_history_evicted = false;
                ctx.has_switched_targets = false;
                ctx.last_error = None;
                let mut inner = state.lock().unwrap();
                inner.publish_ctx(&ctx);
                inner.closing = false;
                if matches!(command, Command::Stop) {
                    break;
                }
            }
        }
    }
}

fn require_bound<'a>(ctx: &'a mut SessionContext) -> std::result::Result<&'a mut BoundSession, Value> {
    if ctx.bound.is_none() {
        if ctx.is_multi_target() {
            let mut err = json!({"ok": false, "error": "target_not_bound"});
            if let Some(pending) = &ctx.pending {
                err["next_steps"] = json!(pending_next_steps_at(pending, false, Instant::now()));
            }
            return Err(err);
        }
        return Err(json!({"ok": false, "error": "not_connected"}));
    }
    let bound = ctx.bound.as_mut().unwrap();
    if let Err(err) = bound.connection.verify_pipe() {
        drop(ctx.bound.take());
        return Err(json!({"ok": false, "error": err.code}));
    }
    Ok(ctx.bound.as_mut().unwrap())
}

fn extract_operation_id(response: &Value) -> Option<String> {
    if response["ok"].as_bool() != Some(true) {
        return None;
    }
    response["result"]
        .get("operation_id")
        .and_then(Value::as_str)
        .filter(|id| id.len() == 32)
        .map(str::to_owned)
}

fn query_previous_operation(
    recorded: &RecordedOperation,
    arguments: Object,
    active_bound_instance: Option<&str>,
    cancel: &Cancel,
) -> Result<Value> {
    query_previous_operation_with_connector(
        recorded,
        arguments,
        active_bound_instance,
        cancel,
        |rec, cancel| {
            Connection::connect_exact_readonly(
                &rec.target,
                &rec.instance,
                rec.stamp,
                rec.file_id,
                cancel,
            )
        },
    )
}

fn query_previous_operation_with_connector(
    recorded: &RecordedOperation,
    arguments: Object,
    active_bound_instance: Option<&str>,
    cancel: &Cancel,
    connect: impl FnOnce(&RecordedOperation, &Cancel) -> Result<Connection>,
) -> Result<Value> {
    let unavailable = |reason: &str| {
        json!({
            "ok": false,
            "error": "previous_target_unavailable",
            "result_known": false,
            "status": "unknown",
            "operation_id": recorded.operation_id,
            "operation_target_scope": "previous_target",
            "reason": reason,
            "target_id": recorded.target_id,
            "instance": recorded.instance,
            "active_bound_instance": active_bound_instance,
        })
    };
    let mut temp = match connect(recorded, cancel) {
        Ok(conn) => conn,
        Err(err) if err.code == "cancelled" => return Err(err),
        Err(err) => {
            let reason = match err.code {
                "identity_changed" => "identity_changed",
                "auth_failed" | "permission_denied" | "credential_rejected"
                | "server_proof_rejected" => "auth_failed",
                "application_unavailable" | "identity_rejected" => "target_exited",
                other => other,
            };
            return Ok(unavailable(reason));
        }
    };
    let response = temp.call("qkm_get_operation", arguments, cancel);
    drop(temp);
    match response {
        Ok(mut value) => {
            if value["ok"].as_bool() == Some(true) {
                if let Some(obj) = value.get_mut("result").and_then(Value::as_object_mut) {
                    obj.insert(
                        "operation_target_scope".to_owned(),
                        "previous_target".into(),
                    );
                    obj.insert("target_id".to_owned(), recorded.target_id.clone().into());
                    obj.insert(
                        "active_bound_instance".to_owned(),
                        active_bound_instance
                            .map(|s| Value::String(s.to_owned()))
                            .unwrap_or(Value::Null),
                    );
                }
                Ok(value)
            } else {
                let reason = value["error"].as_str().unwrap_or("query_failed");
                Ok(unavailable(reason))
            }
        }
        Err(err) if err.code == "cancelled" => Err(err),
        Err(err) => Ok(unavailable(err.code)),
    }
}

fn perform(
    operation: Operation,
    ctx: &mut SessionContext,
    demo: Option<&DemoOptions>,
    cancel: &Cancel,
    state: &Mutex<State>,
    scene: Option<&mut DemoSession>,
    touched_bound: &mut bool,
) -> Result<Value> {
    match operation {
        Operation::ListTargets => {
            let (_, lost) = verify_prior_bound(ctx);
            ctx.last_error = if lost {
                Some("prior_binding_lost".to_owned())
            } else {
                None
            };
            let value = ctx.list_targets()?;
            state.lock().unwrap().publish_ctx(ctx);
            Ok(value)
        }
        Operation::ImportTarget {
            discovery_file,
            executable,
        } => {
            let (_, lost) = verify_prior_bound(ctx);
            let own = own_identity()?;
            match inspect_imported_target(&discovery_file, executable.as_deref(), &own) {
                Ok(cand) => {
                    if let Some(resolved) = cand.resolved.clone() {
                        ctx.add_imported(resolved);
                    }
                    ctx.last_error = if lost {
                        Some("prior_binding_lost".to_owned())
                    } else {
                        None
                    };
                    state.lock().unwrap().publish_ctx(ctx);
                    Ok(json!({"ok": true, "result": {"target": cand.to_json()}}))
                }
                Err(err) => {
                    if lost {
                        ctx.last_error = Some("prior_binding_lost".to_owned());
                    }
                    state.lock().unwrap().publish_ctx(ctx);
                    Ok(json!({"ok": false, "error": err.code}))
                }
            }
        }
        Operation::Connect { pair, target_id } => {
            let resolved = ctx.resolve_target_for_connect(target_id.as_deref())?;
            let resolved_id = resolved.target_id();
            ctx.last_error = None;
            drop(ctx.pending.take());

            // In single-target mode, or when reconnecting to the currently bound target,
            // release the single pipe slot on that target before opening the new pipe.
            let mut reconnecting_same_bound: Option<SessionIdentity> = None;
            if !ctx.is_multi_target() {
                drop(ctx.bound.take());
            } else if ctx
                .bound
                .as_ref()
                .is_some_and(|b| b.identity.target_id == resolved_id)
            {
                reconnecting_same_bound = ctx.bound.take().map(|b| b.identity);
            }

            {
                let mut st = ctx.status_json();
                st["status"] = "connecting".into();
                state.lock().unwrap().publish(st, None);
            }
            let connected = Connection::connect_resolved(&resolved, pair, cancel, || {
                let mut st = json!({
                    "status": "awaiting_gui_approval",
                    "mode": ctx.mode_str(),
                    "bound": ctx.bound.is_some(),
                    "target_id": resolved_id,
                    "next_steps": [
                        "正在等待用户在目标 QKeyMapper「Agent / MCP 控制」窗口 60 秒内核对程序路径并批准配对；请暂停操作，待用户回复已批准后再调用 qkm_get_connection_state 核实状态并继续。"
                    ],
                });
                if let Some(b) = &ctx.bound {
                    st["instance"] = b.identity.instance.clone().into();
                }
                state.lock().unwrap().publish(st, None);
            })?;

            let Some(connection) = connected else {
                let (preserved, lost) = verify_prior_bound(ctx);
                let mut st = ctx.status_json();
                st["pending_status"] = "pairing_required".into();
                st["pending_target_id"] = resolved_id.clone().into();
                st["pending_credential_mode"] = resolved.credential_mode.as_str().into();
                let pairing_step = if ctx.is_multi_target() {
                    format!(
                        "目标 {resolved_id} 尚无有效配对凭据；请调用 qkm_request_pairing(target_id=\"{resolved_id}\") 发起配对，并提醒用户在目标 QKeyMapper 审批窗口核对程序路径、勾选所需业务权限及「显示窗口」(ShowWindows)。"
                    )
                } else {
                    "当前固定目标尚无有效配对凭据；请调用 qkm_request_pairing 发起配对，并提醒用户在目标 QKeyMapper 审批窗口核对程序路径并按最小权限原则勾选所需权限后批准（单目标模式普通读写不要求勾选「显示窗口」）。".to_owned()
                };
                st["next_steps"] = json!([pairing_step]);
                if lost {
                    ctx.last_error = Some("prior_binding_lost".to_owned());
                    st["status"] = "disconnected".into();
                    st["error"] = "prior_binding_lost".into();
                    st["candidate_error"] = "pairing_required".into();
                    st["prior_binding_preserved"] = false.into();
                    st["prior_binding_lost"] = true.into();
                } else if ctx.bound.is_none() {
                    st["status"] = "pairing_required".into();
                    st["target_id"] = resolved_id.into();
                    st["credential_mode"] = resolved.credential_mode.as_str().into();
                } else {
                    st["switching"] = true.into();
                    st["prior_binding_preserved"] = preserved.into();
                    st["prior_binding_lost"] = false.into();
                }
                state.lock().unwrap().publish(st.clone(), None);
                return Ok(st);
            };

            let identity = SessionIdentity {
                target_id: resolved_id,
                instance: connection.instance(),
                stamp: connection.server_stamp(),
                file_id: connection.file_id(),
            };

            let auto_bind = if !ctx.is_multi_target() {
                true
            } else if let Some(prior) = reconnecting_same_bound {
                prior == identity
            } else if ctx.bound.is_none() {
                ctx.last_bound_identity
                    .as_ref()
                    .is_some_and(|prior| *prior == identity)
            } else {
                false
            };

            if auto_bind {
                ctx.last_bound_identity = Some(identity.clone());
                ctx.bound = Some(BoundSession {
                    connection,
                    identity,
                    resolved,
                    bound_at_unix: now_unix(),
                    display: None,
                });
                let st = ctx.status_json();
                state.lock().unwrap().publish(st.clone(), None);
                Ok(st)
            } else {
                // If the previously bound process restarted (same target_id, changed identity),
                // invalidate last_bound_identity so visual re-confirmation is mandatory.
                if ctx
                    .last_bound_identity
                    .as_ref()
                    .is_some_and(|prior| prior.target_id == identity.target_id && *prior != identity)
                {
                    ctx.last_bound_identity = None;
                }
                ctx.pending = Some(PendingSession {
                    connection,
                    identity,
                    resolved,
                    display: None,
                });
                let (preserved, lost) = verify_prior_bound(ctx);
                let mut st = ctx.status_json();
                if lost {
                    st["prior_binding_preserved"] = false.into();
                    st["prior_binding_lost"] = true.into();
                } else if preserved {
                    st["prior_binding_preserved"] = true.into();
                    st["prior_binding_lost"] = false.into();
                }
                state.lock().unwrap().publish(st.clone(), None);
                Ok(st)
            }
        }
        Operation::ShowTargetWindow { target_id, purpose } => {
            const LEGACY_SHOW_WINDOW_NO_ARGS_MESSAGE: &str =
                "qkm_show_target_window does not accept arguments.";
            let use_pending = select_display_slot(ctx, target_id.as_deref())?;
            let is_show_only = purpose.as_deref() == Some("show_only");
            let response = if is_show_only && use_pending {
                json!({
                    "ok": false,
                    "error": "invalid_arguments",
                    "message": "purpose=\"show_only\" 仅适用于已绑定目标；待确认目标必须使用默认 confirm_binding 展示黄色确认外框。",
                    "next_steps": [
                        "若需确认待绑定目标，请省略 purpose 调用 qkm_show_target_window 展示 4px #FFD400 黄色闪烁外框；若在切换期间仅需唤出先前已绑定目标，请显式传入已绑定目标的 target_id 与 purpose=\"show_only\"。"
                    ],
                })
            } else if use_pending {
                // Omitted purpose and explicit confirm_binding both send {} to keep legacy compatibility.
                let resp = match ctx
                    .pending
                    .as_mut()
                    .unwrap()
                    .connection
                    .call("qkm_show_target_window", Object::new(), cancel)
                {
                    Ok(resp) => resp,
                    Err(err) => {
                        drop(ctx.pending.take());
                        return Err(err);
                    }
                };
                let p = ctx.pending.as_mut().unwrap();
                decorate_and_update_display(
                    resp,
                    &p.identity,
                    &p.resolved,
                    &mut p.display,
                    true,
                    None,
                )
            } else {
                if let Err(err) = ctx.bound.as_ref().unwrap().connection.verify_pipe() {
                    drop(ctx.bound.take());
                    return Err(err);
                }
                *touched_bound = true;
                let pending_id = ctx.pending.as_ref().map(|p| p.identity.target_id.clone());
                let b = ctx.bound.as_mut().unwrap();
                let mut call_args = Object::new();
                if is_show_only {
                    call_args.insert("purpose".to_owned(), "show_only".into());
                }
                let resp = b
                    .connection
                    .call("qkm_show_target_window", call_args, cancel)?;
                if is_show_only
                    && resp["ok"].as_bool() == Some(false)
                    && resp["error"].as_str() == Some("invalid_arguments")
                    && resp["message"].as_str() == Some(LEGACY_SHOW_WINDOW_NO_ARGS_MESSAGE)
                {
                    let bound_id = b.identity.target_id.clone();
                    let step = if let Some(p_id) = pending_id {
                        format!(
                            "建议升级目标 QKeyMapper.exe 以支持无黄框 show_only；由于当前存在待确认切换目标 {p_id}，请勿在此时使用无参展示或「先展示再取消」变通（会干扰 {p_id}），请先完成或取消 {p_id} 的确认流程。"
                        )
                    } else {
                        format!(
                            "建议升级目标 QKeyMapper.exe 以支持无黄框 show_only；若暂不升级且当前无待确认目标，可省略 purpose 调用 qkm_show_target_window(target_id=\"{bound_id}\") 唤出主窗口，待该次展示成功后，使用返回的 target_id=\"{bound_id}\" 与 display_id 调用 qkm_confirm_target_binding(action=\"cancel\", target_id=\"{bound_id}\", display_id=\"<返回的display_id>\") 立即消除 5 分钟闪烁黄框（不会解除当前绑定）。"
                        )
                    };
                    return Ok(json!({
                        "ok": false,
                        "error": "unsupported_capability",
                        "legacy_product_error": "invalid_arguments",
                        "message": "当前连接的 QKeyMapper.exe 为旧版本，不支持 qkm_show_target_window(purpose=\"show_only\")。",
                        "next_steps": [step],
                    }));
                }
                let mut decorated = decorate_and_update_display(
                    resp,
                    &b.identity,
                    &b.resolved,
                    &mut b.display,
                    true,
                    None,
                );
                if is_show_only {
                    if decorated["ok"].as_bool() == Some(true)
                        && decorated["result"]["display_active"].as_bool() == Some(false)
                    {
                        b.display = None;
                    }
                } else if decorated["ok"].as_bool() == Some(true) {
                    let bound_id = b.identity.target_id.clone();
                    let display_id_opt = decorated["result"]["display_id"]
                        .as_str()
                        .map(str::to_owned);
                    if let Some(p_id) = pending_id {
                        decorated["next_steps"] = json!([format!(
                            "当前存在待确认切换目标 {p_id}，切勿调用无参 qkm_confirm_target_binding(action=\"cancel\")（会取消待确认目标 {p_id}）；如需仅唤出已绑定目标 {bound_id} 并消除其旧黄框而不影响 {p_id}，请显式调用 qkm_show_target_window(target_id=\"{bound_id}\", purpose=\"show_only\")，或先完成／取消 {p_id} 后再携带 target_id 与 display_id 取消展示。"
                        )]);
                    } else if let Some(did) = display_id_opt {
                        decorated["next_steps"] = json!([format!(
                            "已绑定目标 {bound_id} 当前正显示 5 分钟黄色闪烁外框；如果仅需唤出主窗口而非确认绑定，可调用 qkm_confirm_target_binding(action=\"cancel\", target_id=\"{bound_id}\", display_id=\"{did}\") 立即消除外框（不会解除当前目标绑定）。下次仅唤出已绑定主窗口时建议改传 purpose=\"show_only\"。"
                        )]);
                    }
                }
                decorated
            };
            let mut prior_lost = false;
            if use_pending {
                let (_, lost) = verify_prior_bound(ctx);
                if lost {
                    prior_lost = true;
                    ctx.last_error = Some("prior_binding_lost".to_owned());
                    let (mut st, exp) = ctx.status_snapshot_at(Instant::now());
                    st["error"] = "prior_binding_lost".into();
                    st["prior_binding_preserved"] = false.into();
                    st["prior_binding_lost"] = true.into();
                    state.lock().unwrap().publish(st, exp);
                    if response["ok"].as_bool() != Some(true) {
                        let candidate_error = response["error"]
                            .as_str()
                            .unwrap_or("display_failed")
                            .to_owned();
                        return Ok(json!({
                            "ok": false,
                            "error": "prior_binding_lost",
                            "candidate_error": candidate_error,
                            "prior_binding_preserved": false,
                            "prior_binding_lost": true,
                        }));
                    }
                }
            }
            if !prior_lost {
                ctx.last_error = None;
                state.lock().unwrap().publish_ctx(ctx);
            }
            Ok(response)
        }
        Operation::ObserveTargetWindow {
            target_id,
            display_id,
        } => {
            let use_pending = select_display_slot(ctx, target_id.as_deref())?;
            let response = if use_pending {
                let mut args = Object::new();
                if let Some(id) = display_id
                    .as_deref()
                    .or_else(|| ctx.pending.as_ref().unwrap().display.as_ref().map(|d| d.display_id.as_str()))
                {
                    args.insert("display_id".to_owned(), id.into());
                }
                let resp = match ctx
                    .pending
                    .as_mut()
                    .unwrap()
                    .connection
                    .call("qkm_observe_target_window", args, cancel)
                {
                    Ok(resp) => resp,
                    Err(err) => {
                        drop(ctx.pending.take());
                        return Err(err);
                    }
                };
                let p = ctx.pending.as_mut().unwrap();
                decorate_and_update_display(
                    resp,
                    &p.identity,
                    &p.resolved,
                    &mut p.display,
                    false,
                    display_id.as_deref(),
                )
            } else {
                if let Err(err) = ctx.bound.as_ref().unwrap().connection.verify_pipe() {
                    drop(ctx.bound.take());
                    return Err(err);
                }
                *touched_bound = true;
                let b = ctx.bound.as_mut().unwrap();
                let mut args = Object::new();
                if let Some(id) = display_id
                    .as_deref()
                    .or_else(|| b.display.as_ref().map(|d| d.display_id.as_str()))
                {
                    args.insert("display_id".to_owned(), id.into());
                }
                let resp = b
                    .connection
                    .call("qkm_observe_target_window", args, cancel)?;
                decorate_and_update_display(
                    resp,
                    &b.identity,
                    &b.resolved,
                    &mut b.display,
                    false,
                    display_id.as_deref(),
                )
            };
            let mut prior_lost = false;
            if use_pending {
                let (_, lost) = verify_prior_bound(ctx);
                if lost {
                    prior_lost = true;
                    ctx.last_error = Some("prior_binding_lost".to_owned());
                    let (mut st, exp) = ctx.status_snapshot_at(Instant::now());
                    st["error"] = "prior_binding_lost".into();
                    st["prior_binding_preserved"] = false.into();
                    st["prior_binding_lost"] = true.into();
                    state.lock().unwrap().publish(st, exp);
                    if response["ok"].as_bool() != Some(true) {
                        let candidate_error = response["error"]
                            .as_str()
                            .unwrap_or("observe_failed")
                            .to_owned();
                        return Ok(json!({
                            "ok": false,
                            "error": "prior_binding_lost",
                            "candidate_error": candidate_error,
                            "prior_binding_preserved": false,
                            "prior_binding_lost": true,
                        }));
                    }
                }
            }
            if !prior_lost {
                ctx.last_error = None;
                state.lock().unwrap().publish_ctx(ctx);
            }
            Ok(response)
        }
        Operation::ConfirmTargetBinding {
            action,
            target_id,
            display_id,
        } => {
            let value = handle_confirm_binding(
                ctx,
                &action,
                target_id.as_deref(),
                display_id.as_deref(),
                cancel,
                touched_bound,
            )?;
            let (mut st, exp) = ctx.status_snapshot_at(Instant::now());
            if value["prior_binding_lost"].as_bool() == Some(true) {
                st["error"] = "prior_binding_lost".into();
                if let Some(cand_err) = value.get("candidate_error").and_then(Value::as_str) {
                    st["candidate_error"] = cand_err.into();
                }
                st["prior_binding_preserved"] = false.into();
                st["prior_binding_lost"] = true.into();
            }
            state.lock().unwrap().publish(st, exp);
            Ok(value)
        }
        Operation::ExportBackup {
            method,
            arguments,
            directory,
            name,
            overwrite,
        } => {
            let bound = match require_bound(ctx) {
                Ok(b) => b,
                Err(err_val) => {
                    state.lock().unwrap().publish_ctx(ctx);
                    return Ok(err_val);
                }
            };
            let expected = Value::Object(arguments.clone());
            *touched_bound = true;
            let mut response = bound.connection.call(method, arguments, cancel)?;
            let instance = bound.connection.instance();
            state.lock().unwrap().publish_ctx(ctx);
            if response["ok"].as_bool() != Some(true) {
                return Ok(response);
            }
            let result = &mut response["result"];
            let bytes = match method {
                "qkm_export_macros" => backup_bytes(
                    result,
                    &instance,
                    &expected["catalog_revision"],
                    &expected["scope"],
                )?,
                "qkm_export_mapping_table" => {
                    table_backup_bytes(result, &instance, &expected["source_tab_ref"])?
                }
                "qkm_export_configurations" => configuration_backup_bytes(
                    result,
                    &instance,
                    &expected["catalog_revision"],
                    &expected["groups"],
                )?,
                _ => return Err(NativeError::new("unsupported_method")),
            };
            match directory.write(&name, overwrite, &bytes, cancel) {
                Ok(path) => {
                    result.as_object_mut().unwrap().remove("document_base64");
                    result["file_path"] = path.into();
                    Ok(response)
                }
                Err(error) => Ok(json!({"ok":false, "error":error.code})),
            }
        }
        Operation::PreviewBackupImport {
            kind,
            mut arguments,
            directory,
            name,
        } => {
            let bound = match require_bound(ctx) {
                Ok(b) => b,
                Err(err_val) => {
                    state.lock().unwrap().publish_ctx(ctx);
                    return Ok(err_val);
                }
            };
            const READ_CONFIGURE: u16 = 1 | 2;
            if bound.connection.scopes() & READ_CONFIGURE != READ_CONFIGURE {
                return Ok(json!({"ok":false, "error":"permission_denied"}));
            }
            let bytes = match directory.read(&name, cancel) {
                Ok(bytes) => bytes,
                Err(error) if error.code == "cancelled" => return Err(error),
                Err(error) if error.code == "invalid_macro_backup" => {
                    let code = match kind {
                        BackupImportKind::Macro => "invalid_macro_backup",
                        BackupImportKind::MappingTable => "invalid_table_backup",
                        BackupImportKind::Configuration => "invalid_configuration_backup",
                    };
                    return Ok(json!({"ok":false, "error":code}));
                }
                Err(error) => return Ok(json!({"ok":false, "error":error.code})),
            };
            let Some(fields) = kind.fields(&mut arguments) else {
                return Ok(json!({"ok":false, "error":"invalid_arguments"}));
            };
            fields.insert("document_base64".to_owned(), STANDARD.encode(bytes).into());
            *touched_bound = true;
            let response = bound
                .connection
                .call("qkm_preview_changes", arguments, cancel)?;
            if let Some(op_id) = extract_operation_id(&response) {
                ctx.record_operation(op_id);
            }
            state.lock().unwrap().publish_ctx(ctx);
            Ok(response)
        }
        Operation::Request(method, arguments) => {
            // Always enforce mode and bound-session gate first (preserves SingleTarget
            // not_connected and MultiTarget target_not_bound after disconnect or unbind).
            if let Err(err_val) = require_bound(ctx) {
                state.lock().unwrap().publish_ctx(ctx);
                return Ok(err_val);
            }

            let bound_instance = ctx.bound.as_ref().unwrap().identity.instance.clone();
            if let Some(requested_instance) = arguments.get("instance").and_then(Value::as_str)
                && requested_instance != bound_instance
            {
                state.lock().unwrap().publish_ctx(ctx);
                return Ok(json!({
                    "ok": false,
                    "error": "target_mismatch",
                    "requested_instance": requested_instance,
                    "bound_instance": bound_instance,
                }));
            }

            // Route qkm_get_operation strictly by proven ownership.
            if method == "qkm_get_operation"
                && let Some(op_id) = arguments.get("operation_id").and_then(Value::as_str)
            {
                match ctx.find_operation(op_id) {
                    Some(recorded) if recorded.instance == bound_instance => {
                        // Proven to belong to the active bound instance; fall through below.
                    }
                    Some(recorded) => {
                        // Proven to belong to a previously bound instance; query on a temporary
                        // read-only pipe without marking touched_bound so cancellation preserves B.
                        #[cfg(test)]
                        let mut value = if let Some(connector) =
                            ctx.test_previous_op_connector.as_mut()
                        {
                            query_previous_operation_with_connector(
                                &recorded,
                                arguments,
                                Some(&bound_instance),
                                cancel,
                                |rec, c| connector(rec, c),
                            )?
                        } else {
                            query_previous_operation(
                                &recorded,
                                arguments,
                                Some(&bound_instance),
                                cancel,
                            )?
                        };
                        #[cfg(not(test))]
                        let mut value = query_previous_operation(
                            &recorded,
                            arguments,
                            Some(&bound_instance),
                            cancel,
                        )?;
                        let (_, lost) = verify_prior_bound(ctx);
                        if lost {
                            // Never discard an identity-verified result already obtained from A;
                            // preserve it and report current binding loss independently.
                            ctx.last_error = Some("prior_binding_lost".to_owned());
                            let (mut st, exp) = ctx.status_snapshot_at(Instant::now());
                            if ctx.bound.is_none() && ctx.pending.is_none() {
                                st["status"] = "disconnected".into();
                            }
                            st["error"] = "prior_binding_lost".into();
                            st["prior_binding_preserved"] = false.into();
                            st["prior_binding_lost"] = true.into();
                            state.lock().unwrap().publish(st, exp);

                            let target_obj = if value["ok"].as_bool() == Some(true) {
                                value.get_mut("result").and_then(Value::as_object_mut)
                            } else {
                                value.as_object_mut()
                            };
                            if let Some(obj) = target_obj {
                                obj.insert("active_bound_instance".to_owned(), Value::Null);
                                obj.insert(
                                    "previous_active_bound_instance".to_owned(),
                                    bound_instance.into(),
                                );
                                obj.insert("active_bound_lost".to_owned(), true.into());
                                obj.insert(
                                    "active_bound_error".to_owned(),
                                    "prior_binding_lost".into(),
                                );
                            }
                        } else {
                            state.lock().unwrap().publish_ctx(ctx);
                        }
                        return Ok(value);
                    }
                    None if ctx.is_multi_target() => {
                        // In multi-target mode, never guess ownership of an unrecorded or evicted
                        // operation_id by sending it to the active bound instance.
                        let reason = if ctx.op_history_evicted {
                            "operation_history_evicted"
                        } else {
                            "operation_provenance_unknown"
                        };
                        state.lock().unwrap().publish_ctx(ctx);
                        return Ok(json!({
                            "ok": true,
                            "result": {
                                "operation_id": op_id,
                                "status": "unknown",
                                "result_known": false,
                                "operation_target_scope": "unknown_provenance",
                                "reason": reason,
                                "active_bound_instance": bound_instance,
                            }
                        }));
                    }
                    None => {
                        // Single-target mode forwards unrecorded operation IDs to its sole target.
                    }
                }
            }

            let bound = ctx.bound.as_mut().unwrap();
            let bound_executable = bound.connection.executable().to_path_buf();
            *touched_bound = true;
            let value = match method {
                "qkm_wait_state" => {
                    let Ok(wait) = serde_json::from_value::<StateWait>(Value::Object(arguments))
                    else {
                        *touched_bound = false;
                        return Ok(json!({"ok": false, "error": "invalid_arguments"}));
                    };
                    if !wait.valid() {
                        *touched_bound = false;
                        return Ok(json!({"ok": false, "error": "invalid_arguments"}));
                    }
                    let inst = bound.connection.instance();
                    wait.observe(
                        &inst,
                        |deadline| {
                            bound
                                .connection
                                .call_before("qkm_get_state", Object::new(), cancel, deadline)
                        },
                        |delay| cancel.wait(delay.as_nanos().div_ceil(1_000_000) as u32),
                    )?
                }
                "qkm_get_demo_state" => {
                    let options = demo.ok_or_else(|| {
                        *touched_bound = false;
                        NativeError::new("demo_not_configured")
                    })?;
                    let mut value =
                        bound
                            .connection
                            .demo_state(&options.record, &bound_executable, cancel)?;
                    if let Some(scene) = scene {
                        value["result"]["demo_session"] = scene.status();
                    }
                    value
                }
                "qkm_demo_mapping" => {
                    let (Some(options), Some(scene)) = (demo, scene) else {
                        *touched_bound = false;
                        return Ok(json!({"ok":false, "error":"demo_not_enabled"}));
                    };
                    let binding = bound
                        .connection
                        .demo_binding(&options.record, &bound_executable)?;
                    let granted = bound.connection.scopes();
                    scene.run(
                        &mut |m, args| bound.connection.call(m, args, cancel),
                        &binding,
                        granted,
                        &arguments,
                    )?
                }
                "qkm_probe_ibinput" => bound.connection.call_before(
                    method,
                    arguments,
                    cancel,
                    Instant::now() + Duration::from_secs(15),
                )?,
                _ => bound.connection.call(method, arguments, cancel)?,
            };

            if matches!(
                method,
                "qkm_preview_changes"
                    | "qkm_apply_changes"
                    | "qkm_start_mapping"
                    | "qkm_stop_mapping"
            ) && let Some(op_id) = extract_operation_id(&value)
            {
                ctx.record_operation(op_id);
            }
            ctx.last_error = None;
            state.lock().unwrap().publish_ctx(ctx);
            Ok(value)
        }
    }
}

fn select_display_slot(ctx: &SessionContext, target_id: Option<&str>) -> Result<bool> {
    if let Some(requested) = target_id {
        if ctx
            .pending
            .as_ref()
            .is_some_and(|p| p.identity.target_id == requested)
        {
            return Ok(true);
        }
        if ctx
            .bound
            .as_ref()
            .is_some_and(|b| b.identity.target_id == requested)
        {
            return Ok(false);
        }
        return Err(NativeError::new("target_not_found"));
    }
    if ctx.pending.is_some() {
        Ok(true)
    } else if ctx.bound.is_some() {
        Ok(false)
    } else {
        Err(NativeError::new("not_connected"))
    }
}

fn decorate_and_update_display(
    mut response: Value,
    identity: &SessionIdentity,
    resolved: &ResolvedTarget,
    slot: &mut Option<DisplayState>,
    is_show: bool,
    requested_display_id: Option<&str>,
) -> Value {
    if response["ok"].as_bool() != Some(true) {
        return response;
    }
    if let Some(result) = response.get_mut("result").and_then(Value::as_object_mut) {
        result.insert("target_id".to_owned(), identity.target_id.clone().into());
        result.insert(
            "executable".to_owned(),
            resolved.executable.to_string_lossy().into_owned().into(),
        );
        result.insert(
            "discovery_path".to_owned(),
            resolved
                .discovery_path
                .to_string_lossy()
                .into_owned()
                .into(),
        );
        result.insert(
            "credential_mode".to_owned(),
            resolved.credential_mode.as_str().into(),
        );
        if is_show {
            if let (Some(id), Some(generation)) = (
                result.get("display_id").and_then(Value::as_str),
                result.get("display_generation").and_then(Value::as_f64),
            ) {
                let ttl_ms = result
                    .get("ttl_ms")
                    .and_then(Value::as_u64)
                    .unwrap_or(300_000);
                *slot = Some(DisplayState {
                    display_id: id.to_owned(),
                    display_generation: generation as u64,
                    expires_at: Instant::now() + Duration::from_millis(ttl_ms),
                    foreground_verified: result
                        .get("display_foreground_verified")
                        .and_then(Value::as_bool)
                        .unwrap_or(false),
                    last_observation: Some(Value::Object(result.clone())),
                });
            }
        } else if let Some(current) = slot.as_mut() {
            // A stale observe targeting an older display_id must never overwrite or clear
            // the newer active display generation or its latched foreground proof.
            let matches_requested =
                requested_display_id.is_none_or(|req| req == current.display_id.as_str());
            if matches_requested {
                let active = result
                    .get("display_active")
                    .and_then(Value::as_bool)
                    .unwrap_or(false);
                let resp_id = result.get("display_id").and_then(Value::as_str);
                if active && resp_id == Some(current.display_id.as_str()) {
                    if result
                        .get("display_foreground_verified")
                        .and_then(Value::as_bool)
                        .unwrap_or(false)
                    {
                        current.foreground_verified = true;
                    }
                    current.last_observation = Some(Value::Object(result.clone()));
                } else if !active {
                    *slot = None;
                }
            }
        }
    }
    response
}

fn verify_prior_bound(ctx: &mut SessionContext) -> (bool, bool) {
    let Some(bound) = &ctx.bound else {
        return (false, false);
    };
    if bound.connection.verify_pipe().is_ok() {
        (true, false)
    } else {
        drop(ctx.bound.take());
        (false, true)
    }
}

fn reject_confirm_preserving_pending(ctx: &mut SessionContext, code: &'static str) -> Value {
    let (preserved, lost) = verify_prior_bound(ctx);
    if lost {
        ctx.last_error = Some("prior_binding_lost".to_owned());
        json!({
            "ok": false,
            "error": "prior_binding_lost",
            "candidate_error": code,
            "prior_binding_preserved": false,
            "prior_binding_lost": true,
        })
    } else {
        json!({
            "ok": false,
            "error": code,
            "candidate_error": code,
            "prior_binding_preserved": preserved,
            "prior_binding_lost": false,
        })
    }
}

fn handle_confirm_binding(
    ctx: &mut SessionContext,
    action: &str,
    target_id: Option<&str>,
    display_id: Option<&str>,
    cancel: &Cancel,
    touched_bound: &mut bool,
) -> Result<Value> {
    if action == "confirm" {
        let Some(target_id) = target_id else {
            return Ok(reject_confirm_preserving_pending(ctx, "invalid_arguments"));
        };
        let Some(display_id) = display_id else {
            return Ok(reject_confirm_preserving_pending(ctx, "invalid_arguments"));
        };

        // Determine whether we are confirming a pending switch/initial target or re-confirming bound.
        let confirming_pending = if let Some(p) = &ctx.pending {
            if p.identity.target_id != target_id {
                return Ok(reject_confirm_preserving_pending(ctx, "target_mismatch"));
            }
            true
        } else if let Some(b) = &ctx.bound {
            if b.identity.target_id != target_id {
                return Ok(reject_confirm_preserving_pending(ctx, "target_mismatch"));
            }
            false
        } else {
            return Ok(json!({"ok": false, "error": "display_not_active"}));
        };

        // Re-verify live OS identity, handle-bound discovery root, and active display before consume_confirm.
        let own = own_identity()?;
        if confirming_pending {
            let p = ctx.pending.as_mut().unwrap();
            let Some(disp) = &p.display else {
                return Ok(reject_confirm_preserving_pending(ctx, "display_not_active"));
            };
            if disp.display_id != display_id {
                return Ok(reject_confirm_preserving_pending(ctx, "display_not_active"));
            }
            if Instant::now() >= disp.expires_at {
                p.display = None;
                return Ok(reject_confirm_preserving_pending(ctx, "display_expired"));
            }
            let live_ok = p.connection.verify_pipe().is_ok()
                && discover_resolved(&p.resolved, &own)
                    .ok()
                    .and_then(|d| {
                        let fid = file_identity(&d.server.executable).ok()?;
                        Some(
                            lower_hex(&d.instance) == p.identity.instance
                                && d.server.stamp == p.identity.stamp
                                && fid == p.identity.file_id,
                        )
                    })
                    .unwrap_or(false);
            if !live_ok {
                drop(ctx.pending.take());
                return Ok(reject_confirm_preserving_pending(ctx, "identity_rejected"));
            }

            let mut clear_args = Object::new();
            clear_args.insert("mode".to_owned(), "consume_confirm".into());
            clear_args.insert("display_id".to_owned(), display_id.into());
            let clear_resp = match p
                .connection
                .call("qkm_clear_target_display", clear_args, cancel)
            {
                Ok(resp) => resp,
                Err(err) => {
                    drop(ctx.pending.take());
                    return Err(err);
                }
            };
            if clear_resp["ok"].as_bool() != Some(true) {
                let code = clear_resp["error"]
                    .as_str()
                    .unwrap_or("display_not_active");
                if code != "foreground_not_verified" {
                    p.display = None;
                }
                let (preserved, lost) = verify_prior_bound(ctx);
                if lost {
                    ctx.last_error = Some("prior_binding_lost".to_owned());
                }
                return Ok(json!({
                    "ok": false,
                    "error": if lost { "prior_binding_lost" } else { code },
                    "candidate_error": code,
                    "message": clear_resp.get("message").cloned().unwrap_or(Value::Null),
                    "prior_binding_preserved": preserved,
                    "prior_binding_lost": lost,
                }));
            }

            // Atomically promote pending -> bound. Previous bound pipe is dropped cleanly.
            let mut promoted = ctx.pending.take().unwrap();
            promoted.display = None;
            let previous_instance = ctx.bound.as_ref().map(|b| b.identity.instance.clone());
            let previous_target_id = ctx.bound.as_ref().map(|b| b.identity.target_id.clone());
            let switched_from_prior = previous_instance
                .as_deref()
                .is_some_and(|prev| prev != promoted.identity.instance.as_str())
                || ctx
                    .last_bound_identity
                    .as_ref()
                    .is_some_and(|prev| prev.instance != promoted.identity.instance)
                || ctx
                    .op_history
                    .iter()
                    .any(|entry| entry.instance != promoted.identity.instance);
            if switched_from_prior {
                ctx.has_switched_targets = true;
            }
            drop(ctx.bound.take());

            let confirmation_message = format_binding_confirmation(&promoted.resolved);
            let result = json!({
                "ok": true,
                "result": {
                    "action": "confirm",
                    "bound": true,
                    "target_id": promoted.identity.target_id,
                    "instance": promoted.identity.instance,
                    "executable": promoted.resolved.executable.to_string_lossy(),
                    "discovery_path": promoted.resolved.discovery_path.to_string_lossy(),
                    "credential_mode": promoted.resolved.credential_mode.as_str(),
                    "scopes": promoted.connection.scopes(),
                    "display_id": display_id,
                    "previous_target_id": previous_target_id,
                    "previous_instance": previous_instance,
                    "confirmation_message": confirmation_message,
                }
            });
            ctx.last_bound_identity = Some(promoted.identity.clone());
            ctx.bound = Some(BoundSession {
                connection: promoted.connection,
                identity: promoted.identity,
                resolved: promoted.resolved,
                bound_at_unix: now_unix(),
                display: None,
            });
            ctx.last_error = None;
            Ok(result)
        } else {
            let b = ctx.bound.as_mut().unwrap();
            let Some(disp) = &b.display else {
                return Ok(reject_confirm_preserving_pending(ctx, "display_not_active"));
            };
            if disp.display_id != display_id {
                return Ok(reject_confirm_preserving_pending(ctx, "display_not_active"));
            }
            if Instant::now() >= disp.expires_at {
                b.display = None;
                return Ok(reject_confirm_preserving_pending(ctx, "display_expired"));
            }
            let live_ok = b.connection.verify_pipe().is_ok()
                && discover_resolved(&b.resolved, &own)
                    .ok()
                    .and_then(|d| {
                        let fid = file_identity(&d.server.executable).ok()?;
                        Some(
                            lower_hex(&d.instance) == b.identity.instance
                                && d.server.stamp == b.identity.stamp
                                && fid == b.identity.file_id,
                        )
                    })
                    .unwrap_or(false);
            if !live_ok {
                drop(ctx.bound.take());
                ctx.last_error = Some("identity_rejected".to_owned());
                return Ok(json!({
                    "ok": false,
                    "error": "identity_rejected",
                    "prior_binding_preserved": false,
                    "prior_binding_lost": true,
                }));
            }
            let mut clear_args = Object::new();
            clear_args.insert("mode".to_owned(), "consume_confirm".into());
            clear_args.insert("display_id".to_owned(), display_id.into());
            *touched_bound = true;
            let clear_resp = b
                .connection
                .call("qkm_clear_target_display", clear_args, cancel)?;
            if clear_resp["ok"].as_bool() != Some(true) {
                let code = clear_resp["error"]
                    .as_str()
                    .unwrap_or("display_not_active");
                if code != "foreground_not_verified" {
                    b.display = None;
                }
                return Ok(json!({
                    "ok": false,
                    "error": code,
                    "message": clear_resp.get("message").cloned().unwrap_or(Value::Null),
                    "prior_binding_preserved": true,
                    "prior_binding_lost": false,
                }));
            }
            b.display = None;
            b.bound_at_unix = now_unix();
            let confirmation_message = format_binding_confirmation(&b.resolved);
            Ok(json!({
                "ok": true,
                "result": {
                    "action": "confirm",
                    "bound": true,
                    "target_id": b.identity.target_id,
                    "instance": b.identity.instance,
                    "executable": b.resolved.executable.to_string_lossy(),
                    "discovery_path": b.resolved.discovery_path.to_string_lossy(),
                    "credential_mode": b.resolved.credential_mode.as_str(),
                    "scopes": b.connection.scopes(),
                    "display_id": display_id,
                    "confirmation_message": confirmation_message,
                }
            }))
        }
    } else if action == "deny" || action == "cancel" {
        if let Some(p) = ctx.pending.as_mut() {
            if target_id.is_some_and(|id| id != p.identity.target_id) {
                return Ok(reject_confirm_preserving_pending(ctx, "target_mismatch"));
            }
            if let Some(req_id) = display_id {
                // Verify explicit display_id against the active display BEFORE clearing or
                // dropping ctx.pending so a stale cancel/deny never tears down a newer generation.
                if !p.display.as_ref().is_some_and(|d| d.display_id == req_id) {
                    return Ok(reject_confirm_preserving_pending(ctx, "display_not_active"));
                }
                let mut clear_args = Object::new();
                clear_args.insert("mode".to_owned(), "cancel".into());
                clear_args.insert("display_id".to_owned(), req_id.into());
                match p
                    .connection
                    .call("qkm_clear_target_display", clear_args, cancel)
                {
                    Ok(resp)
                        if resp["ok"].as_bool() == Some(true)
                            && resp["result"]["cleared"].as_bool() == Some(true) =>
                    {
                        drop(ctx.pending.take());
                    }
                    Ok(_) => {
                        let (preserved, lost) = verify_prior_bound(ctx);
                        if lost {
                            ctx.last_error = Some("prior_binding_lost".to_owned());
                        }
                        return Ok(json!({
                            "ok": false,
                            "error": if lost { "prior_binding_lost" } else { "display_not_active" },
                            "candidate_error": "display_not_active",
                            "cleared": false,
                            "prior_binding_preserved": preserved,
                            "prior_binding_lost": lost,
                        }));
                    }
                    Err(err) if err.code == "cancelled" => {
                        drop(ctx.pending.take());
                        return Err(err);
                    }
                    Err(_) => {
                        drop(ctx.pending.take());
                    }
                }
            } else {
                if let Some(id) = p.display.as_ref().map(|d| d.display_id.clone()) {
                    let mut clear_args = Object::new();
                    clear_args.insert("mode".to_owned(), "cancel".into());
                    clear_args.insert("display_id".to_owned(), id.into());
                    if let Err(err) = p
                        .connection
                        .call("qkm_clear_target_display", clear_args, cancel)
                        && err.code == "cancelled"
                    {
                        drop(ctx.pending.take());
                        return Err(err);
                    }
                }
                drop(ctx.pending.take());
            }
        } else if let Some(b) = ctx.bound.as_mut() {
            if target_id.is_some_and(|id| id != b.identity.target_id) {
                return Ok(reject_confirm_preserving_pending(ctx, "target_mismatch"));
            }
            if let Some(req_id) = display_id {
                if !b.display.as_ref().is_some_and(|d| d.display_id == req_id) {
                    return Ok(reject_confirm_preserving_pending(ctx, "display_not_active"));
                }
                let mut clear_args = Object::new();
                clear_args.insert("mode".to_owned(), "cancel".into());
                clear_args.insert("display_id".to_owned(), req_id.into());
                if let Err(err) = b.connection.verify_pipe() {
                    drop(ctx.bound.take());
                    ctx.last_error = Some("prior_binding_lost".to_owned());
                    return Ok(json!({
                        "ok": false,
                        "error": "prior_binding_lost",
                        "candidate_error": err.code,
                        "prior_binding_preserved": false,
                        "prior_binding_lost": true,
                    }));
                }
                *touched_bound = true;
                let resp = b
                    .connection
                    .call("qkm_clear_target_display", clear_args, cancel)?;
                if resp["ok"].as_bool() == Some(true)
                    && resp["result"]["cleared"].as_bool() == Some(true)
                {
                    b.display = None;
                } else {
                    return Ok(json!({
                        "ok": false,
                        "error": "display_not_active",
                        "cleared": false,
                        "prior_binding_preserved": true,
                        "prior_binding_lost": false,
                    }));
                }
            } else if let Some(id) = b.display.as_ref().map(|d| d.display_id.clone()) {
                let mut clear_args = Object::new();
                clear_args.insert("mode".to_owned(), "cancel".into());
                clear_args.insert("display_id".to_owned(), id.into());
                if b.connection.verify_pipe().is_ok() {
                    *touched_bound = true;
                    let resp = b
                        .connection
                        .call("qkm_clear_target_display", clear_args, cancel)?;
                    if resp["ok"].as_bool() == Some(true)
                        && resp["result"]["cleared"].as_bool() == Some(true)
                    {
                        b.display = None;
                    }
                }
            }
        } else if display_id.is_some() {
            return Ok(json!({"ok": false, "error": "display_not_active"}));
        }

        let (preserved, lost) = verify_prior_bound(ctx);
        if lost {
            ctx.last_error = Some("prior_binding_lost".to_owned());
            return Ok(json!({
                "ok": false,
                "error": "prior_binding_lost",
                "action": action,
                "cancelled": true,
                "prior_binding_preserved": false,
                "prior_binding_lost": true,
            }));
        }
        Ok(json!({
            "ok": true,
            "result": {
                "action": action,
                "cancelled": true,
                "prior_binding_preserved": preserved,
                "prior_binding_lost": false,
                "bound_target_id": ctx.bound.as_ref().map(|b| b.identity.target_id.as_str()),
                "bound_instance": ctx.bound.as_ref().map(|b| b.identity.instance.as_str()),
            }
        }))
    } else {
        Ok(reject_confirm_preserving_pending(ctx, "invalid_arguments"))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::native::CredentialMode;
    use std::num::{NonZeroU32, NonZeroU64};

    #[test]
    fn multi_target_worker_enforces_unbound_gate_and_empty_discovery() {
        let mut nonce = [0u8; 8];
        getrandom::fill(&mut nonce).unwrap();
        let empty_root =
            std::env::temp_dir().join(format!("qkm-bridge-empty-{}", lower_hex(&nonce)));
        std::fs::create_dir_all(&empty_root).unwrap();
        struct Cleanup(PathBuf);
        impl Drop for Cleanup {
            fn drop(&mut self) {
                let _ = std::fs::remove_dir_all(&self.0);
            }
        }
        let _cleanup = Cleanup(empty_root.clone());

        let worker = Worker::start(
            LaunchMode::MultiTarget {
                discovery_root: Some(empty_root),
            },
            None,
        )
        .unwrap();
        let state = worker.client.state();
        assert_eq!(state["mode"], "multi_target");
        assert_eq!(state["bound"], false);

        let rt = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();
        rt.block_on(async {
            let list = worker.client.list_targets().unwrap().reply.await.unwrap().unwrap();
            assert_eq!(list["ok"], true);
            assert_eq!(list["result"]["mode"], "multi_target");
            assert_eq!(list["result"]["targets"].as_array().unwrap().len(), 0);

            let blocked = worker
                .client
                .request("qkm_get_state", Object::new())
                .unwrap()
                .reply
                .await
                .unwrap()
                .unwrap();
            assert_eq!(blocked["ok"], false);
            assert_eq!(blocked["error"], "target_not_bound");

            let no_display = worker
                .client
                .confirm_target_binding(
                    "confirm".to_owned(),
                    Some("a".repeat(32)),
                    Some("b".repeat(32)),
                )
                .unwrap()
                .reply
                .await
                .unwrap()
                .unwrap();
            assert_eq!(no_display["ok"], false);
            assert_eq!(no_display["error"], "display_not_active");
        });
        worker.join().unwrap();
    }

    #[test]
    fn display_latch_and_history_previous_target_unavailable_behave_honestly() {
        let exe = std::env::current_exe().unwrap();
        let resolved = ResolvedTarget {
            executable: exe.clone(),
            discovery_path: std::env::temp_dir()
                .join("qkm-nonexistent-previous-target-dir")
                .join("instance.json"),
            credential_mode: CredentialMode::LegacyV1,
            root_binding: None,
            parent_binding: None,
        };
        let identity = SessionIdentity {
            target_id: resolved.target_id(),
            instance: "a".repeat(32),
            stamp: ProcessStamp {
                pid: NonZeroU32::new(1234).unwrap(),
                created: NonZeroU64::new(5678).unwrap(),
            },
            file_id: (1, [2u8; 16]),
        };

        // Display state: show without foreground -> false; observe with foreground=true latches without extending expiry.
        let mut slot: Option<DisplayState> = None;
        let disp_id = "1".repeat(32);
        let show_resp = decorate_and_update_display(
            json!({
                "ok": true,
                "result": {
                    "display_id": disp_id,
                    "display_generation": 1.0,
                    "ttl_ms": 300000,
                    "display_foreground_verified": false
                }
            }),
            &identity,
            &resolved,
            &mut slot,
            true,
            None,
        );
        assert_eq!(show_resp["result"]["target_id"], identity.target_id);
        assert!(!slot.as_ref().unwrap().foreground_verified);
        let initial_exp = slot.as_ref().unwrap().expires_at;

        decorate_and_update_display(
            json!({
                "ok": true,
                "result": {
                    "display_active": true,
                    "display_id": disp_id,
                    "display_foreground_verified": true
                }
            }),
            &identity,
            &resolved,
            &mut slot,
            false,
            Some(&disp_id),
        );
        assert!(slot.as_ref().unwrap().foreground_verified);
        assert_eq!(slot.as_ref().unwrap().expires_at, initial_exp);

        // Stale display_id observe returning display_active=false / mismatch MUST NOT clear newer generation or latch.
        let old_id = "0".repeat(32);
        decorate_and_update_display(
            json!({
                "ok": true,
                "result": {
                    "display_active": false,
                    "display_state": "mismatch",
                    "display_id": null,
                    "display_foreground_verified": false
                }
            }),
            &identity,
            &resolved,
            &mut slot,
            false,
            Some(&old_id),
        );
        assert_eq!(slot.as_ref().unwrap().display_id, disp_id);
        assert!(slot.as_ref().unwrap().foreground_verified);

        // Previous-target read-only operation query against exited/missing A reports unknown honestly.
        let recorded = RecordedOperation {
            operation_id: "c".repeat(32),
            target: resolved.clone(),
            target_id: identity.target_id.clone(),
            instance: identity.instance.clone(),
            stamp: identity.stamp,
            file_id: identity.file_id,
        };
        let cancel = Cancel::new().unwrap();
        let mut args = Object::new();
        args.insert("operation_id".to_owned(), recorded.operation_id.clone().into());
        let resp = query_previous_operation(&recorded, args, Some(&"b".repeat(32)), &cancel).unwrap();
        assert_eq!(resp["ok"], false);
        assert_eq!(resp["error"], "previous_target_unavailable");
        assert_eq!(resp["result_known"], false);
        assert_eq!(resp["status"], "unknown");
        assert_eq!(resp["operation_target_scope"], "previous_target");
        assert_eq!(resp["reason"], "target_exited");
        assert_eq!(resp["active_bound_instance"], "b".repeat(32));

        // Confirmation message matches formal Chinese contract.
        let msg = format_binding_confirmation(&resolved);
        assert!(msg.contains("已绑定：") && msg.contains("切换 QKeyMapper"));

        // Imported targets cap at 16 with deduplication.
        let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
            discovery_root: None,
        });
        for i in 0..20usize {
            ctx.add_imported(ResolvedTarget {
                executable: exe.clone(),
                discovery_path: PathBuf::from(format!(r"C:\tmp\t{i}\instance.json")),
                credential_mode: CredentialMode::LegacyV1,
                root_binding: None,
                parent_binding: None,
            });
        }
        assert_eq!(ctx.imported.len(), MAX_IMPORTED_TARGETS);
    }

    fn make_mock_bound(
        instance: [u8; 16],
        discovery_path: PathBuf,
        handler: impl FnMut(&str, &Object) -> Value + Send + 'static,
    ) -> (BoundSession, crate::native::MockPipeServer) {
        let own = own_identity().unwrap();
        let fid = file_identity(&own.executable).unwrap();
        let resolved = ResolvedTarget {
            executable: own.executable.clone(),
            discovery_path,
            credential_mode: CredentialMode::LegacyV1,
            root_binding: None,
            parent_binding: None,
        };
        let (pipe, server) = crate::native::MockPipeServer::spawn(instance, handler);
        let connection = Connection::from_pipe_for_test(pipe, resolved.clone(), fid, 1 | 2 | 128);
        let identity = SessionIdentity {
            target_id: resolved.target_id(),
            instance: lower_hex(&instance),
            stamp: own.stamp,
            file_id: fid,
        };
        (
            BoundSession {
                connection,
                identity,
                resolved,
                bound_at_unix: now_unix(),
                display: None,
            },
            server,
        )
    }

    fn make_mock_pending(
        instance: [u8; 16],
        discovery_path: PathBuf,
        handler: impl FnMut(&str, &Object) -> Value + Send + 'static,
    ) -> (PendingSession, crate::native::MockPipeServer) {
        let (bound, server) = make_mock_bound(instance, discovery_path, handler);
        (
            PendingSession {
                connection: bound.connection,
                identity: bound.identity,
                resolved: bound.resolved,
                display: None,
            },
            server,
        )
    }

    fn write_test_private_discovery(dir: &std::path::Path, instance_hex: &str) -> PathBuf {
        std::fs::create_dir_all(dir).unwrap();
        let own = own_identity().unwrap();
        let path = dir.join("instance.json");
        let payload = json!({
            "version": 1,
            "instance": instance_hex,
            "pipe": format!(r"\\.\pipe\QKeyMapper.Automation.{instance_hex}"),
            "pid": own.stamp.pid.get().to_string(),
            "created": own.stamp.created.get().to_string(),
            "session": own.session.to_string(),
            "executable": own.executable.to_string_lossy(),
        });
        std::fs::write(&path, serde_json::to_vec(&payload).unwrap()).unwrap();
        // Set private 1-ACE protected ACL on dir and file via PowerShell/icacls using current user.
        let whoami = std::process::Command::new("whoami")
            .arg("/user")
            .output()
            .unwrap();
        let out = String::from_utf8_lossy(&whoami.stdout);
        let sid = out
            .split_whitespace()
            .find(|tok| tok.starts_with("S-1-"))
            .unwrap()
            .to_owned();
        let grant_dir = format!("*{sid}:(OI)(CI)F");
        assert!(
            std::process::Command::new("icacls")
                .arg(dir)
                .args(["/inheritance:r", "/grant:r", &grant_dir, "/Q"])
                .output()
                .unwrap()
                .status
                .success()
        );
        let grant_file = format!("*{sid}:F");
        assert!(
            std::process::Command::new("icacls")
                .arg(&path)
                .args(["/inheritance:r", "/grant:r", &grant_file, "/Q"])
                .output()
                .unwrap()
                .status
                .success()
        );
        path
    }

    #[test]
    fn stale_display_generation_observe_cancel_and_deny_preserve_newer_display_and_bound() {
        let mut nonce = [0u8; 8];
        getrandom::fill(&mut nonce).unwrap();
        let base = std::env::temp_dir().join(format!("qkm-bridge-gen-{}", lower_hex(&nonce)));
        struct Cleanup(PathBuf);
        impl Drop for Cleanup {
            fn drop(&mut self) {
                let _ = std::fs::remove_dir_all(&self.0);
            }
        }
        let _cleanup = Cleanup(base.clone());

        let mut inst_a = [0u8; 16];
        let mut inst_p = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_p).unwrap();
        let disc_a = write_test_private_discovery(&base.join("a"), &lower_hex(&inst_a));
        let disc_p = write_test_private_discovery(&base.join("p"), &lower_hex(&inst_p));

        let (bound_a, _srv_a) = make_mock_bound(inst_a, disc_a, |method, _| {
            json!({"ok": true, "result": {"method": method}})
        });

        let id1 = "1".repeat(32);
        let id2 = "2".repeat(32);
        let id1_srv = id1.clone();
        let id2_srv = id2.clone();
        let mut show_count = 0u64;
        let (pending_p, _srv_p) = make_mock_pending(inst_p, disc_p, move |method, args| {
            match method {
                "qkm_show_target_window" => {
                    show_count += 1;
                    let id = if show_count == 1 { &id1_srv } else { &id2_srv };
                    json!({
                        "ok": true,
                        "result": {
                            "display_active": true,
                            "display_state": "active",
                            "display_id": id,
                            "display_generation": show_count as f64,
                            "ttl_ms": 300000,
                            "display_foreground_verified": false
                        }
                    })
                }
                "qkm_observe_target_window" => {
                    let req = args.get("display_id").and_then(Value::as_str);
                    if req == Some(id2_srv.as_str()) {
                        json!({
                            "ok": true,
                            "result": {
                                "display_active": true,
                                "display_state": "active",
                                "display_id": id2_srv,
                                "display_generation": 2.0,
                                "display_foreground_verified": true
                            }
                        })
                    } else {
                        json!({
                            "ok": true,
                            "result": {
                                "display_active": false,
                                "display_state": "mismatch",
                                "display_id": null,
                                "display_foreground_verified": false
                            }
                        })
                    }
                }
                "qkm_clear_target_display" => {
                    let mode = args.get("mode").and_then(Value::as_str).unwrap_or("");
                    let req = args.get("display_id").and_then(Value::as_str);
                    if req == Some(id2_srv.as_str()) {
                        json!({
                            "ok": true,
                            "result": {
                                "cleared": true,
                                "consumed": mode == "consume_confirm",
                                "mode": mode,
                                "display_id": id2_srv,
                                "display_generation": 2.0
                            }
                        })
                    } else {
                        json!({
                            "ok": true,
                            "result": {
                                "cleared": false,
                                "consumed": false,
                                "mode": mode,
                                "display_id": req
                            }
                        })
                    }
                }
                _ => json!({"ok": false, "error": {"code": "unsupported", "message": "x"}}),
            }
        });

        let target_p_id = pending_p.identity.target_id.clone();
        let target_a_id = bound_a.identity.target_id.clone();
        let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
            discovery_root: None,
        });
        ctx.bound = Some(bound_a);
        ctx.pending = Some(pending_p);

        let state = Mutex::new(State::new(ctx.status_json()));
        let cancel = Cancel::new().unwrap();
        let mut touched = false;

        // Show gen 1, then re-show gen 2, then observe gen 2 -> foreground latch becomes true.
        perform(
            Operation::ShowTargetWindow {
                target_id: Some(target_p_id.clone()),
                purpose: None,
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(ctx.pending.as_ref().unwrap().display.as_ref().unwrap().display_id, id1);

        perform(
            Operation::ShowTargetWindow {
                target_id: Some(target_p_id.clone()),
                purpose: None,
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(ctx.pending.as_ref().unwrap().display.as_ref().unwrap().display_id, id2);

        perform(
            Operation::ObserveTargetWindow {
                target_id: Some(target_p_id.clone()),
                display_id: Some(id2.clone()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert!(ctx.pending.as_ref().unwrap().display.as_ref().unwrap().foreground_verified);

        // Stale observe for id1 must NOT clear id2 or its latch.
        let stale_obs = perform(
            Operation::ObserveTargetWindow {
                target_id: Some(target_p_id.clone()),
                display_id: Some(id1.clone()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(stale_obs["result"]["display_state"], "mismatch");
        assert_eq!(ctx.pending.as_ref().unwrap().display.as_ref().unwrap().display_id, id2);
        assert!(ctx.pending.as_ref().unwrap().display.as_ref().unwrap().foreground_verified);

        // Stale cancel and deny for id1 must reject without dropping pending, id2, latch, or bound A.
        for action in ["cancel", "deny"] {
            let resp = perform(
                Operation::ConfirmTargetBinding {
                    action: action.to_owned(),
                    target_id: Some(target_p_id.clone()),
                    display_id: Some(id1.clone()),
                },
                &mut ctx,
                None,
                &cancel,
                &state,
                None,
                &mut touched,
            )
            .unwrap();
            assert_eq!(resp["ok"], false);
            assert_eq!(resp["error"], "display_not_active");
            assert_eq!(resp["prior_binding_preserved"], true);
            assert!(ctx.pending.is_some());
            assert_eq!(ctx.pending.as_ref().unwrap().display.as_ref().unwrap().display_id, id2);
            assert!(ctx.pending.as_ref().unwrap().display.as_ref().unwrap().foreground_verified);
            assert_eq!(ctx.bound.as_ref().unwrap().identity.target_id, target_a_id);
        }

        // Confirming with the live id2 succeeds and promotes P to bound!
        let confirmed = perform(
            Operation::ConfirmTargetBinding {
                action: "confirm".to_owned(),
                target_id: Some(target_p_id.clone()),
                display_id: Some(id2.clone()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(confirmed["ok"], true);
        assert_eq!(confirmed["result"]["target_id"], target_p_id);
        assert!(ctx.pending.is_none());
        assert_eq!(ctx.bound.as_ref().unwrap().identity.target_id, target_p_id);
        assert!(ctx.has_switched_targets);

        // Bound-slot regression: showing gen 3 (reusing id2 on mock server) on bound P,
        // latching foreground, then sending stale observe/cancel/deny for id1 preserves bound display!
        perform(
            Operation::ShowTargetWindow {
                target_id: Some(target_p_id.clone()),
                purpose: None,
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        perform(
            Operation::ObserveTargetWindow {
                target_id: Some(target_p_id.clone()),
                display_id: Some(id2.clone()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert!(ctx.bound.as_ref().unwrap().display.as_ref().unwrap().foreground_verified);

        let bound_stale_obs = perform(
            Operation::ObserveTargetWindow {
                target_id: Some(target_p_id.clone()),
                display_id: Some(id1.clone()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(bound_stale_obs["result"]["display_state"], "mismatch");
        assert_eq!(ctx.bound.as_ref().unwrap().display.as_ref().unwrap().display_id, id2);
        assert!(ctx.bound.as_ref().unwrap().display.as_ref().unwrap().foreground_verified);

        for action in ["cancel", "deny"] {
            let resp = perform(
                Operation::ConfirmTargetBinding {
                    action: action.to_owned(),
                    target_id: Some(target_p_id.clone()),
                    display_id: Some(id1.clone()),
                },
                &mut ctx,
                None,
                &cancel,
                &state,
                None,
                &mut touched,
            )
            .unwrap();
            assert_eq!(resp["ok"], false);
            assert_eq!(resp["error"], "display_not_active");
            assert_eq!(ctx.bound.as_ref().unwrap().display.as_ref().unwrap().display_id, id2);
            assert!(ctx.bound.as_ref().unwrap().display.as_ref().unwrap().foreground_verified);
        }
    }

    #[test]
    fn operation_routing_enforces_disconnect_gate_and_unknown_after_eviction() {
        use std::sync::atomic::{AtomicUsize, Ordering};

        let mut inst_a = [0u8; 16];
        let mut inst_b = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_b).unwrap();

        let b_get_op_calls = Arc::new(AtomicUsize::new(0));
        let b_calls_clone = b_get_op_calls.clone();

        let (bound_b, _srv_b) = make_mock_bound(
            inst_b,
            PathBuf::from(r"C:\tmp\qkm-op-route-b\instance.json"),
            move |method, args| {
                if method == "qkm_get_operation" {
                    b_calls_clone.fetch_add(1, Ordering::SeqCst);
                    json!({
                        "ok": true,
                        "result": {
                            "operation_id": args.get("operation_id").cloned().unwrap_or(Value::Null),
                            "status": "completed",
                            "from": "B"
                        }
                    })
                } else {
                    json!({"ok": true, "result": {"method": method}})
                }
            },
        );

        let own = own_identity().unwrap();
        let target_a = ResolvedTarget {
            executable: own.executable.clone(),
            discovery_path: PathBuf::from(r"C:\tmp\qkm-op-route-a\instance.json"),
            credential_mode: CredentialMode::LegacyV1,
            root_binding: None,
            parent_binding: None,
        };
        let op_a_evicted = "a".repeat(32);
        let op_b_live = "b".repeat(32);

        // 1. MultiTarget: record opA for A, then evict it by recording 256 operations on B.
        let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
            discovery_root: None,
        });
        ctx.op_history.push_back(RecordedOperation {
            operation_id: op_a_evicted.clone(),
            target: target_a.clone(),
            target_id: target_a.target_id(),
            instance: lower_hex(&inst_a),
            stamp: own.stamp,
            file_id: file_identity(&own.executable).unwrap(),
        });
        ctx.bound = Some(bound_b);
        ctx.has_switched_targets = true;
        for i in 0..MAX_OPERATION_HISTORY {
            ctx.record_operation(format!("{i:032x}"));
        }
        assert!(ctx.op_history_evicted);
        ctx.record_operation(op_b_live.clone());

        let state = Mutex::new(State::new(ctx.status_json()));
        let cancel = Cancel::new().unwrap();
        let mut touched = false;

        // Evicted opA must NOT be routed to B; returns unknown_provenance with operation_history_evicted.
        let mut args_evicted = Object::new();
        args_evicted.insert("operation_id".to_owned(), op_a_evicted.clone().into());
        let resp_evicted = perform(
            Operation::Request("qkm_get_operation", args_evicted),
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(resp_evicted["ok"], true);
        assert_eq!(resp_evicted["result"]["status"], "unknown");
        assert_eq!(resp_evicted["result"]["result_known"], false);
        assert_eq!(resp_evicted["result"]["operation_target_scope"], "unknown_provenance");
        assert_eq!(resp_evicted["result"]["reason"], "operation_history_evicted");
        assert_eq!(b_get_op_calls.load(Ordering::SeqCst), 0);
        assert!(!touched);

        // Proven opB IS routed to B.
        let mut args_b = Object::new();
        args_b.insert("operation_id".to_owned(), op_b_live.clone().into());
        let resp_b = perform(
            Operation::Request("qkm_get_operation", args_b),
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(resp_b["ok"], true);
        assert_eq!(resp_b["result"]["from"], "B");
        assert_eq!(b_get_op_calls.load(Ordering::SeqCst), 1);
        assert!(touched);

        // 2. Unbound MultiTarget (after disconnect/drop) rejects qkm_get_operation with target_not_bound
        //    even if an old op_id were supplied.
        drop(ctx.bound.take());
        let mut args_unbound = Object::new();
        args_unbound.insert("operation_id".to_owned(), op_b_live.clone().into());
        let resp_unbound = perform(
            Operation::Request("qkm_get_operation", args_unbound),
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(resp_unbound["ok"], false);
        assert_eq!(resp_unbound["error"], "target_not_bound");

        // 3. Explicit Disconnect in SingleTarget clears op_history and returns not_connected
        //    (never silently reconnects to the old target).
        for (is_multi, expected_err) in [(false, "not_connected"), (true, "target_not_bound")] {
            let mut inst = [0u8; 16];
            getrandom::fill(&mut inst).unwrap();
            let op_live = "e".repeat(32);
            let op_live_srv = op_live.clone();
            let (bound_disc, _srv_disc) = make_mock_bound(
                inst,
                PathBuf::from(r"C:\tmp\qkm-disc-test\instance.json"),
                move |method, _| {
                    if method == "qkm_start_mapping" {
                        json!({"ok": true, "result": {"operation_id": op_live_srv}})
                    } else {
                        json!({"ok": true, "result": {"method": method}})
                    }
                },
            );
            let mode = if is_multi {
                LaunchMode::MultiTarget {
                    discovery_root: None,
                }
            } else {
                LaunchMode::SingleTarget(Target {
                    executable: own.executable.clone(),
                    discovery: Some(target_a.discovery_path.clone()),
                })
            };
            let (sender, queue) = mpsc::channel();
            let st_arc = Arc::new(Mutex::new(State::new(json!({
                "status": "disconnected",
                "bound": false
            }))));
            let st_w = st_arc.clone();
            let th = thread::spawn(move || {
                let mut c = SessionContext::new(mode);
                c.bound = Some(bound_disc);
                st_w.lock().unwrap().status = c.status_json();
                run_command_loop(&mut c, None, queue, st_w);
            });
            let br = Bridge {
                state: st_arc,
                sender,
            };
            let rt = tokio::runtime::Builder::new_current_thread()
                .enable_all()
                .build()
                .unwrap();
            rt.block_on(async {
                // Issue op while connected so it enters op_history.
                let start = br
                    .request("qkm_start_mapping", Object::new())
                    .unwrap()
                    .reply
                    .await
                    .unwrap()
                    .unwrap();
                assert_eq!(start["ok"], true);
                assert_eq!(start["result"]["operation_id"], op_live);

                // Explicit disconnect must clear bound AND op_history.
                br.disconnect();
                // Wait briefly for Disconnect command to finish clearing closing=false.
                for _ in 0..100 {
                    if br.state()["busy"] == false && br.state()["bound"] == false {
                        break;
                    }
                    thread::sleep(Duration::from_millis(5));
                }
                let mut args_after = Object::new();
                args_after.insert("operation_id".to_owned(), op_live.clone().into());
                let after = br
                    .request("qkm_get_operation", args_after)
                    .unwrap()
                    .reply
                    .await
                    .unwrap()
                    .unwrap();
                assert_eq!(after["ok"], false);
                assert_eq!(after["error"], expected_err);
            });
            br.stop();
            th.join().unwrap();
        }
    }

    #[test]
    fn cancelling_previous_target_query_preserves_healthy_bound_session() {
        let mut inst_a = [0u8; 16];
        let mut inst_b = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_b).unwrap();

        let (bound_b, _srv_b) = make_mock_bound(
            inst_b,
            PathBuf::from(r"C:\tmp\qkm-cancel-b\instance.json"),
            |method, _| json!({"ok": true, "result": {"method": method, "alive": true}}),
        );
        let own = own_identity().unwrap();
        let target_a = ResolvedTarget {
            executable: own.executable.clone(),
            discovery_path: PathBuf::from(r"C:\tmp\qkm-cancel-a\instance.json"),
            credential_mode: CredentialMode::LegacyV1,
            root_binding: None,
            parent_binding: None,
        };
        let op_a = "d".repeat(32);

        let (sender, queue) = mpsc::channel();
        let state = Arc::new(Mutex::new(State::new(json!({
            "status": "disconnected",
            "mode": "multi_target",
            "bound": false
        }))));
        let state_worker = state.clone();
        let op_a_init = op_a.clone();
        let worker_thread = thread::spawn(move || {
            let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
                discovery_root: None,
            });
            ctx.op_history.push_back(RecordedOperation {
                operation_id: op_a_init,
                target: target_a.clone(),
                target_id: target_a.target_id(),
                instance: lower_hex(&inst_a),
                stamp: own.stamp,
                file_id: file_identity(&own.executable).unwrap(),
            });
            ctx.bound = Some(bound_b);
            ctx.has_switched_targets = true;
            state_worker.lock().unwrap().status = ctx.status_json();
            run_command_loop(&mut ctx, None, queue, state_worker);
        });
        let bridge = Bridge {
            state: state.clone(),
            sender: sender.clone(),
        };
        let rt = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();
        rt.block_on(async {
            // Submit a pre-cancelled qkm_get_operation(opA) through the real run_command_loop.
            let cancelled = Cancel::new().unwrap();
            cancelled.signal().unwrap();
            let (reply_tx, reply_rx) = oneshot::channel();
            let mut args = Object::new();
            args.insert("operation_id".to_owned(), op_a.into());
            {
                let mut inner = state.lock().unwrap();
                inner.active = Some(cancelled.clone());
            }
            sender
                .send(Command::Run(
                    Operation::Request("qkm_get_operation", args),
                    cancelled,
                    reply_tx,
                ))
                .unwrap();
            let resp = reply_rx.await.unwrap().unwrap();
            assert_eq!(resp["ok"], false);
            assert_eq!(resp["error"], "cancelled");
            assert_eq!(resp["prior_binding_preserved"], true);
            assert_eq!(resp["prior_binding_lost"], false);

            // Healthy bound B MUST stay connected and readable without re-confirming.
            let st = bridge.state();
            assert_eq!(st["status"], "connected");
            assert_eq!(st["bound"], true);
            let ok = bridge
                .request("qkm_get_state", Object::new())
                .unwrap()
                .reply
                .await
                .unwrap()
                .unwrap();
            assert_eq!(ok["ok"], true);
            assert_eq!(ok["result"]["alive"], true);
        });
        bridge.stop();
        worker_thread.join().unwrap();
    }

    #[test]
    fn candidate_failure_reports_prior_binding_lost_when_original_target_exited() {
        let mut inst_a = [0u8; 16];
        let mut inst_b = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_b).unwrap();

        let (bound_a, srv_a) = make_mock_bound(
            inst_a,
            PathBuf::from(r"C:\tmp\qkm-prior-a\instance.json"),
            |method, _| json!({"ok": true, "result": {"method": method}}),
        );
        let own = own_identity().unwrap();
        let missing_b = ResolvedTarget {
            executable: own.executable.clone(),
            discovery_path: PathBuf::from(r"C:\tmp\qkm-prior-b-missing\instance.json"),
            credential_mode: CredentialMode::LegacyV1,
            root_binding: None,
            parent_binding: None,
        };
        let b_id = missing_b.target_id();

        let (sender, queue) = mpsc::channel();
        let state = Arc::new(Mutex::new(State::new(json!({
            "status": "disconnected",
            "mode": "multi_target",
            "bound": false
        }))));
        let state_worker = state.clone();
        let worker_thread = thread::spawn(move || {
            let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
                discovery_root: None,
            });
            ctx.cache_candidate(missing_b);
            ctx.bound = Some(bound_a);
            state_worker.lock().unwrap().status = ctx.status_json();
            run_command_loop(&mut ctx, None, queue, state_worker);
        });
        let bridge = Bridge {
            state: state.clone(),
            sender,
        };
        let rt = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        rt.block_on(async {
            // Case 1: While A is alive, failing Connect to missing B preserves A as connected.
            let pending1 = bridge
                .submit(Operation::Connect {
                    pair: false,
                    target_id: Some(b_id.clone()),
                })
                .unwrap();
            let resp1 = pending1.reply.await.unwrap().unwrap();
            assert_eq!(resp1["ok"], false);
            assert_eq!(resp1["error"], "application_unavailable");
            assert_eq!(resp1["candidate_error"], "application_unavailable");
            assert_eq!(resp1["prior_binding_preserved"], true);
            assert_eq!(resp1["prior_binding_lost"], false);
            let st1 = bridge.state();
            assert_eq!(st1["status"], "connected");
            assert_eq!(st1["bound"], true);

            // Case 2: Server A exits (drops pipe), then Connect to missing B fails -> MUST
            // report prior_binding_lost (never status="connected" for dead A) + preserve B's candidate_error!
            srv_a.close();
            let pending2 = bridge
                .submit(Operation::Connect {
                    pair: false,
                    target_id: Some(b_id.clone()),
                })
                .unwrap();
            let resp2 = pending2.reply.await.unwrap().unwrap();
            assert_eq!(resp2["ok"], false);
            assert_eq!(resp2["error"], "prior_binding_lost");
            assert_eq!(resp2["candidate_error"], "application_unavailable");
            assert_eq!(resp2["prior_binding_preserved"], false);
            assert_eq!(resp2["prior_binding_lost"], true);
            let st2 = bridge.state();
            assert_eq!(st2["status"], "disconnected");
            assert_eq!(st2["bound"], false);
            assert_eq!(st2["error"], "prior_binding_lost");
            assert_eq!(st2["candidate_error"], "application_unavailable");
            assert_eq!(st2["prior_binding_lost"], true);
        });
        bridge.stop();
        worker_thread.join().unwrap();
    }

    #[test]
    fn mismatched_target_id_confirm_and_cancel_verify_dead_prior_bound_without_disturbing_pending() {
        use std::sync::atomic::{AtomicUsize, Ordering};

        for action in ["confirm", "cancel", "deny"] {
            let mut inst_a = [0u8; 16];
            let mut inst_b = [0u8; 16];
            getrandom::fill(&mut inst_a).unwrap();
            getrandom::fill(&mut inst_b).unwrap();

            let b_calls = Arc::new(AtomicUsize::new(0));
            let b_calls_srv = b_calls.clone();

            let (bound_a, srv_a) = make_mock_bound(
                inst_a,
                PathBuf::from(r"C:\tmp\qkm-mismatch-a\instance.json"),
                |method, _| json!({"ok": true, "result": {"method": method}}),
            );
            let (mut pending_b, _srv_b) = make_mock_pending(
                inst_b,
                PathBuf::from(r"C:\tmp\qkm-mismatch-b\instance.json"),
                move |method, _| {
                    b_calls_srv.fetch_add(1, Ordering::SeqCst);
                    json!({"ok": true, "result": {"method": method}})
                },
            );
            let id_b = "9".repeat(32);
            let target_b_id = pending_b.identity.target_id.clone();
            pending_b.display = Some(DisplayState {
                display_id: id_b.clone(),
                display_generation: 2,
                expires_at: Instant::now() + Duration::from_secs(300),
                foreground_verified: true,
                last_observation: None,
            });
            let wrong_target = "0".repeat(32);
            assert_ne!(wrong_target, target_b_id);

            let (sender, queue) = mpsc::channel();
            let state = Arc::new(Mutex::new(State::new(json!({
                "status": "disconnected",
                "mode": "multi_target",
                "bound": false
            }))));
            let state_worker = state.clone();
            let worker_thread = thread::spawn(move || {
                let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
                    discovery_root: None,
                });
                ctx.bound = Some(bound_a);
                ctx.pending = Some(pending_b);
                state_worker.lock().unwrap().status = ctx.status_json();
                run_command_loop(&mut ctx, None, queue, state_worker);
            });
            let bridge = Bridge { state, sender };
            let rt = tokio::runtime::Builder::new_current_thread()
                .enable_all()
                .build()
                .unwrap();

            rt.block_on(async {
                // While A is alive, mismatched target_id rejects cleanly without touching B's display.
                let r_alive = bridge
                    .confirm_target_binding(
                        action.to_owned(),
                        Some(wrong_target.clone()),
                        Some(id_b.clone()),
                    )
                    .unwrap()
                    .reply
                    .await
                    .unwrap()
                    .unwrap();
                assert_eq!(r_alive["ok"], false, "{action} alive");
                assert_eq!(r_alive["error"], "target_mismatch", "{action} alive");
                assert_eq!(r_alive["candidate_error"], "target_mismatch", "{action} alive");
                assert_eq!(r_alive["prior_binding_preserved"], true, "{action} alive");
                assert_eq!(r_alive["prior_binding_lost"], false, "{action} alive");
                let st_alive = bridge.state();
                assert_eq!(st_alive["bound"], true);
                assert_eq!(st_alive["status"], "connected");
                assert_eq!(st_alive["pending"]["display_id"], id_b);
                assert_eq!(st_alive["pending"]["foreground_verified"], true);
                assert_eq!(b_calls.load(Ordering::SeqCst), 0);

                // Once A exits, the same mismatched target_id MUST detect prior_binding_lost,
                // keep candidate_error=target_mismatch, stop publishing dead A as connected,
                // and leave pending B's display completely untouched.
                srv_a.close();
                let r_dead = bridge
                    .confirm_target_binding(
                        action.to_owned(),
                        Some(wrong_target.clone()),
                        Some(id_b.clone()),
                    )
                    .unwrap()
                    .reply
                    .await
                    .unwrap()
                    .unwrap();
                assert_eq!(r_dead["ok"], false, "{action} dead");
                assert_eq!(r_dead["error"], "prior_binding_lost", "{action} dead");
                assert_eq!(r_dead["candidate_error"], "target_mismatch", "{action} dead");
                assert_eq!(r_dead["prior_binding_preserved"], false, "{action} dead");
                assert_eq!(r_dead["prior_binding_lost"], true, "{action} dead");
                let st_dead = bridge.state();
                assert_eq!(st_dead["bound"], false, "{action} dead state");
                assert_eq!(st_dead["status"], "pending_confirmation", "{action} dead state");
                assert_eq!(st_dead["error"], "prior_binding_lost", "{action} dead state");
                assert_eq!(st_dead["candidate_error"], "target_mismatch", "{action} dead state");
                assert_eq!(st_dead["prior_binding_lost"], true, "{action} dead state");
                assert_eq!(st_dead["pending"]["target_id"], target_b_id);
                assert_eq!(st_dead["pending"]["display_id"], id_b);
                assert_eq!(st_dead["pending"]["foreground_verified"], true);
                assert_eq!(b_calls.load(Ordering::SeqCst), 0);
            });
            bridge.stop();
            worker_thread.join().unwrap();
        }
    }

    #[test]
    fn previous_target_known_result_preserved_when_active_bound_dies_concurrently() {
        let mut inst_a = [0u8; 16];
        let mut inst_b = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_b).unwrap();
        let inst_a_hex = lower_hex(&inst_a);
        let inst_b_hex = lower_hex(&inst_b);

        let (bound_b, srv_b) = make_mock_bound(
            inst_b,
            PathBuf::from(r"C:\tmp\qkm-prev-result-b\instance.json"),
            |method, _| json!({"ok": true, "result": {"method": method}}),
        );
        let srv_b_slot = Arc::new(Mutex::new(Some(srv_b)));

        let own = own_identity().unwrap();
        let fid = file_identity(&own.executable).unwrap();
        let target_a = ResolvedTarget {
            executable: own.executable.clone(),
            discovery_path: PathBuf::from(r"C:\tmp\qkm-prev-result-a\instance.json"),
            credential_mode: CredentialMode::LegacyV1,
            root_binding: None,
            parent_binding: None,
        };
        let target_a_id = target_a.target_id();
        let op_a = "7".repeat(32);

        let (sender, queue) = mpsc::channel();
        let state = Arc::new(Mutex::new(State::new(json!({
            "status": "disconnected",
            "mode": "multi_target",
            "bound": false
        }))));
        let state_worker = state.clone();
        let op_a_init = op_a.clone();
        let target_a_conn = target_a.clone();
        let srv_b_for_a = srv_b_slot.clone();
        let worker_thread = thread::spawn(move || {
            let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
                discovery_root: None,
            });
            ctx.op_history.push_back(RecordedOperation {
                operation_id: op_a_init.clone(),
                target: target_a.clone(),
                target_id: target_a.target_id(),
                instance: inst_a_hex,
                stamp: own.stamp,
                file_id: fid,
            });
            ctx.bound = Some(bound_b);
            ctx.has_switched_targets = true;

            // Keep mock server A alive until the worker thread ends.
            let servers_a: Arc<Mutex<Vec<crate::native::MockPipeServer>>> =
                Arc::new(Mutex::new(Vec::new()));
            let servers_a_hook = servers_a.clone();
            ctx.test_previous_op_connector = Some(Box::new(move |rec, cancel| {
                cancel.wait(0)?;
                let op_expected = rec.operation_id.clone();
                let kill_b = srv_b_for_a.clone();
                let (pipe_a, srv_a) = crate::native::MockPipeServer::spawn(inst_a, move |method, args| {
                    assert_eq!(method, "qkm_get_operation");
                    assert_eq!(args.get("operation_id").and_then(Value::as_str), Some(op_expected.as_str()));
                    // Simulate active bound B exiting concurrently while A serves its verified result.
                    if let Some(b_srv) = kill_b.lock().unwrap().take() {
                        b_srv.close();
                    }
                    json!({
                        "ok": true,
                        "result": {
                            "operation_id": op_expected,
                            "status": "completed",
                            "applied": true
                        }
                    })
                });
                servers_a_hook.lock().unwrap().push(srv_a);
                Ok(Connection::from_pipe_for_test(
                    pipe_a,
                    target_a_conn.clone(),
                    fid,
                    1,
                ))
            }));

            state_worker.lock().unwrap().status = ctx.status_json();
            run_command_loop(&mut ctx, None, queue, state_worker);
            drop(servers_a);
        });
        let bridge = Bridge { state, sender };
        let rt = tokio::runtime::Builder::new_current_thread()
            .enable_all()
            .build()
            .unwrap();

        rt.block_on(async {
            let mut args = Object::new();
            args.insert("operation_id".to_owned(), op_a.clone().into());
            let resp = bridge
                .request("qkm_get_operation", args)
                .unwrap()
                .reply
                .await
                .unwrap()
                .unwrap();
            // A's verified known terminal result MUST be preserved intact.
            assert_eq!(resp["ok"], true);
            assert_eq!(resp["result"]["operation_id"], op_a);
            assert_eq!(resp["result"]["status"], "completed");
            assert_eq!(resp["result"]["applied"], true);
            assert_eq!(resp["result"]["operation_target_scope"], "previous_target");
            assert_eq!(resp["result"]["target_id"], target_a_id);
            // Concurrent loss of current binding B MUST be reported independently.
            assert_eq!(resp["result"]["active_bound_lost"], true);
            assert_eq!(resp["result"]["active_bound_error"], "prior_binding_lost");
            assert!(resp["result"]["active_bound_instance"].is_null());
            assert_eq!(resp["result"]["previous_active_bound_instance"], inst_b_hex);

            // Connection state MUST immediately reflect B's loss (never connected).
            let st = bridge.state();
            assert_eq!(st["status"], "disconnected");
            assert_eq!(st["bound"], false);
            assert_eq!(st["error"], "prior_binding_lost");
            assert_eq!(st["prior_binding_lost"], true);

            // Subsequent business call fails cleanly with target_not_bound.
            let next = bridge
                .request("qkm_get_state", Object::new())
                .unwrap()
                .reply
                .await
                .unwrap()
                .unwrap();
            assert_eq!(next["ok"], false);
            assert_eq!(next["error"], "target_not_bound");
        });
        bridge.stop();
        worker_thread.join().unwrap();
    }

    fn make_mock_pending_with_scopes(
        instance: [u8; 16],
        discovery_path: PathBuf,
        scopes: u16,
    ) -> (PendingSession, crate::native::MockPipeServer) {
        let own = own_identity().unwrap();
        let fid = file_identity(&own.executable).unwrap();
        let resolved = ResolvedTarget {
            executable: own.executable.clone(),
            discovery_path,
            credential_mode: CredentialMode::LegacyV1,
            root_binding: None,
            parent_binding: None,
        };
        let (pipe, server) = crate::native::MockPipeServer::spawn(instance, |method, _| {
            json!({"ok": true, "result": {"method": method}})
        });
        let connection = Connection::from_pipe_for_test(pipe, resolved.clone(), fid, scopes);
        let identity = SessionIdentity {
            target_id: resolved.target_id(),
            instance: lower_hex(&instance),
            stamp: own.stamp,
            file_id: fid,
        };
        (
            PendingSession {
                connection,
                identity,
                resolved,
                display: None,
            },
            server,
        )
    }

    #[test]
    fn scope_names_decodes_known_scope_bits() {
        assert!(scope_names(0).is_empty());
        assert_eq!(scope_names(1 | 2), vec!["read", "configure"]);
        assert_eq!(
            scope_names(1 | 2 | 4 | 128 | 256),
            vec!["read", "configure", "run_mapping", "show_windows", "capture_windows"]
        );
    }

    #[test]
    fn status_json_pending_confirmation_and_switching_guidance() {
        let mut inst_a = [0u8; 16];
        let mut inst_b = [0u8; 16];
        let mut inst_c = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_b).unwrap();
        getrandom::fill(&mut inst_c).unwrap();

        let (bound_a, _srv_a) = make_mock_bound(
            inst_a,
            PathBuf::from(r"C:\tmp\qkm-guidance-a\instance.json"),
            |method, _| json!({"ok": true, "result": {"method": method}}),
        );
        let (pending_no_show, _srv_b) = make_mock_pending_with_scopes(
            inst_b,
            PathBuf::from(r"C:\tmp\qkm-guidance-b\instance.json"),
            1 | 2,
        );
        let b_id = pending_no_show.identity.target_id.clone();

        let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
            discovery_root: None,
        });

        // 1. Unbound pending without ShowWindows -> instructs granting ShowWindows.
        ctx.pending = Some(pending_no_show);
        let st_no_show = ctx.status_json();
        assert_eq!(st_no_show["status"], "pending_confirmation");
        assert_eq!(st_no_show["bound"], false);
        assert_eq!(st_no_show["pending"]["has_show_windows"], false);
        assert_eq!(st_no_show["pending"]["scope_names"], json!(["read", "configure"]));
        let step_no_show = st_no_show["next_steps"][0].as_str().unwrap();
        assert!(step_no_show.contains(&b_id), "{step_no_show}");
        assert!(step_no_show.contains("授权窗口权限"), "{step_no_show}");
        assert!(step_no_show.contains("ShowWindows"), "{step_no_show}");

        // 2. Unbound pending with ShowWindows, no display yet -> instructs qkm_show_target_window.
        let (pending_with_show, _srv_c) = make_mock_pending_with_scopes(
            inst_c,
            PathBuf::from(r"C:\tmp\qkm-guidance-c\instance.json"),
            1 | 2 | 128 | 256,
        );
        let c_id = pending_with_show.identity.target_id.clone();
        ctx.pending = Some(pending_with_show);
        let st_show = ctx.status_json();
        assert_eq!(st_show["status"], "pending_confirmation");
        assert_eq!(st_show["pending"]["has_show_windows"], true);
        assert_eq!(
            st_show["pending"]["scope_names"],
            json!(["read", "configure", "show_windows", "capture_windows"])
        );
        let step_show = st_show["next_steps"][0].as_str().unwrap();
        assert!(step_show.contains("qkm_show_target_window"), "{step_show}");
        assert!(step_show.contains(&c_id), "{step_show}");

        // 3. Display shown but foreground not verified -> instructs qkm_observe_target_window,
        // user confirmation, AND qkm_confirm_target_binding with BOTH required target_id & display_id.
        let disp_id = "d".repeat(32);
        ctx.pending.as_mut().unwrap().display = Some(DisplayState {
            display_id: disp_id.clone(),
            display_generation: 1,
            expires_at: Instant::now() + Duration::from_secs(60),
            foreground_verified: false,
            last_observation: None,
        });
        let st_unverified = ctx.status_json();
        let step_unverified = st_unverified["next_steps"][0].as_str().unwrap();
        let expected_observe = format!(
            "qkm_observe_target_window(target_id=\"{c_id}\", display_id=\"{disp_id}\")"
        );
        let expected_confirm = format!(
            "qkm_confirm_target_binding(action=\"confirm\", target_id=\"{c_id}\", display_id=\"{disp_id}\")"
        );
        assert!(step_unverified.contains(&expected_observe), "{step_unverified}");
        assert!(step_unverified.contains("经用户确认"), "{step_unverified}");
        assert!(step_unverified.contains(&expected_confirm), "{step_unverified}");
        assert!(!step_unverified.contains("qkm_show_target_window"), "{step_unverified}");

        // 4. Display shown and foreground verified -> instructs qkm_confirm_target_binding.
        ctx.pending
            .as_mut()
            .unwrap()
            .display
            .as_mut()
            .unwrap()
            .foreground_verified = true;
        let st_verified = ctx.status_json();
        let step_verified = st_verified["next_steps"][0].as_str().unwrap();
        assert!(step_verified.contains("qkm_confirm_target_binding"), "{step_verified}");
        assert!(step_verified.contains(&c_id), "{step_verified}");
        assert!(step_verified.contains(&disp_id), "{step_verified}");

        // 5. Switching mode: bound A + pending C (ShowWindows=true, display=None).
        ctx.pending.as_mut().unwrap().display = None;
        ctx.bound = Some(bound_a);
        let st_switch_ok = ctx.status_json();
        assert_eq!(st_switch_ok["status"], "connected");
        assert_eq!(st_switch_ok["bound"], true);
        assert_eq!(st_switch_ok["switching"], true);
        assert_eq!(
            st_switch_ok["scope_names"],
            json!(["read", "configure", "show_windows"])
        );
        assert_eq!(st_switch_ok["pending"]["target_id"], c_id);
        assert_eq!(st_switch_ok["pending"]["has_show_windows"], true);
        let step_switch_ok = st_switch_ok["next_steps"][0].as_str().unwrap();
        assert!(step_switch_ok.contains(&c_id), "{step_switch_ok}");
        assert!(step_switch_ok.contains("qkm_show_target_window"), "{step_switch_ok}");

        // 6. Switching mode: bound A + pending D (ShowWindows=false).
        let mut inst_d = [0u8; 16];
        getrandom::fill(&mut inst_d).unwrap();
        let (pending_b2, _srv_b2) = make_mock_pending_with_scopes(
            inst_d,
            PathBuf::from(r"C:\tmp\qkm-guidance-b2\instance.json"),
            1,
        );
        let b2_id = pending_b2.identity.target_id.clone();
        ctx.pending = Some(pending_b2);
        let st_switch_no_show = ctx.status_json();
        assert_eq!(st_switch_no_show["status"], "connected");
        assert_eq!(st_switch_no_show["switching"], true);
        assert_eq!(st_switch_no_show["pending"]["has_show_windows"], false);
        let step_switch_no_show = st_switch_no_show["next_steps"][0].as_str().unwrap();
        assert!(step_switch_no_show.contains(&b2_id), "{step_switch_no_show}");
        assert!(step_switch_no_show.contains("授权窗口权限"), "{step_switch_no_show}");
    }

    #[test]
    fn connect_async_enqueue_includes_polling_next_steps() {
        for (mode_str, pair, expect_substr) in [
            ("multi_target", true, "ShowWindows"),
            ("single_target", true, "单目标模式"),
            ("multi_target", false, "qkm_get_connection_state"),
            ("single_target", false, "qkm_get_connection_state"),
        ] {
            let (sender, _queue) = mpsc::channel();
            let state = Arc::new(Mutex::new(State::new(json!({
                "status": "disconnected",
                "mode": mode_str,
                "bound": false
            }))));
            let bridge = Bridge { state, sender };
            let resp = bridge.connect(pair, None);
            assert_eq!(resp["accepted"], true);
            let step = resp["next_steps"][0].as_str().unwrap();
            assert!(step.contains("qkm_get_connection_state"), "{mode_str}/{pair}: {step}");
            assert!(step.contains(expect_substr), "{mode_str}/{pair}: {step}");
        }
    }

    #[test]
    fn cached_state_and_target_not_bound_respect_active_and_expired_display_lifetime() {
        let mut inst_a = [0u8; 16];
        let mut inst_p = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_p).unwrap();

        let (bound_a, _srv_a) = make_mock_bound(
            inst_a,
            PathBuf::from(r"C:\tmp\qkm-lifetime-a\instance.json"),
            |method, _| json!({"ok": true, "result": {"method": method}}),
        );
        let (mut pending_p, _srv_p) = make_mock_pending_with_scopes(
            inst_p,
            PathBuf::from(r"C:\tmp\qkm-lifetime-p\instance.json"),
            1 | 2 | 128,
        );
        let p_id = pending_p.identity.target_id.clone();
        let disp_id = "e".repeat(32);
        let base_now = Instant::now();
        let expires_at = base_now + Duration::from_secs(300);

        // Part 1: Cached Bridge::state_at() must clear expired pending display and guide re-show,
        // for BOTH unbound pending_confirmation and bound-A + pending-P switching=true.
        pending_p.display = Some(DisplayState {
            display_id: disp_id.clone(),
            display_generation: 1,
            expires_at,
            foreground_verified: true,
            last_observation: None,
        });
        let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
            discovery_root: None,
        });
        ctx.pending = Some(pending_p);

        let (sender, _queue) = mpsc::channel();
        let state = Arc::new(Mutex::new(State::new(json!({"status": "disconnected"}))));
        {
            let (st, exp) = ctx.status_snapshot_at(base_now);
            assert_eq!(exp, Some(expires_at));
            state.lock().unwrap().publish(st, exp);
        }
        let bridge = Bridge {
            state: state.clone(),
            sender,
        };

        // Before expiry: active display kept, guides confirm with full args, never re-show.
        let before = bridge.state_at(base_now + Duration::from_secs(10));
        assert_eq!(before["status"], "pending_confirmation");
        assert_eq!(before["pending"]["display_id"], disp_id);
        assert_eq!(before["pending"]["foreground_verified"], true);
        let before_step = before["next_steps"][0].as_str().unwrap();
        assert!(
            before_step.contains(&format!(
                "qkm_confirm_target_binding(action=\"confirm\", target_id=\"{p_id}\", display_id=\"{disp_id}\")"
            )),
            "{before_step}"
        );
        assert!(!before_step.contains("qkm_show_target_window"), "{before_step}");

        // After expiry (idle cache without worker refresh): clears stale display_id & guides re-show.
        let after = bridge.state_at(expires_at + Duration::from_secs(1));
        assert_eq!(after["status"], "pending_confirmation");
        assert!(after["pending"]["display_id"].is_null());
        assert!(after["pending"]["display_generation"].is_null());
        assert_eq!(after["pending"]["foreground_verified"], false);
        let after_step = after["next_steps"][0].as_str().unwrap();
        assert!(
            after_step.contains(&format!("qkm_show_target_window(target_id=\"{p_id}\")")),
            "{after_step}"
        );
        assert!(!after_step.contains(&disp_id), "{after_step}");

        // Switching mode (bound A + pending P): cached expiry preserves bound A & switching=true while clearing expired display.
        ctx.bound = Some(bound_a);
        {
            let (st, exp) = ctx.status_snapshot_at(base_now);
            assert_eq!(exp, Some(expires_at));
            state.lock().unwrap().publish(st, exp);
        }
        let switch_after = bridge.state_at(expires_at + Duration::from_secs(1));
        assert_eq!(switch_after["status"], "connected");
        assert_eq!(switch_after["bound"], true);
        assert_eq!(switch_after["switching"], true);
        assert!(switch_after["pending"]["display_id"].is_null());
        let switch_after_step = switch_after["next_steps"][0].as_str().unwrap();
        assert!(
            switch_after_step.contains(&format!("qkm_show_target_window(target_id=\"{p_id}\")")),
            "{switch_after_step}"
        );
        assert!(!switch_after_step.contains(&disp_id), "{switch_after_step}");

        // Part 2: Business call returning target_not_bound must follow live display state:
        // - Active display (unverified) -> observe + user confirm + full confirm args (NEVER re-show).
        // - Active display (verified)   -> user confirm + full confirm args (NEVER re-show).
        // - Expired display             -> re-show same pending target_id (NEVER stale display_id).
        ctx.bound = None;
        ctx.pending.as_mut().unwrap().display = Some(DisplayState {
            display_id: disp_id.clone(),
            display_generation: 2,
            expires_at: Instant::now() + Duration::from_secs(300),
            foreground_verified: false,
            last_observation: None,
        });
        let err_active_unverified = require_bound(&mut ctx).err().unwrap();
        assert_eq!(err_active_unverified["error"], "target_not_bound");
        let step_au = err_active_unverified["next_steps"][0].as_str().unwrap();
        assert!(
            step_au.contains(&format!(
                "qkm_observe_target_window(target_id=\"{p_id}\", display_id=\"{disp_id}\")"
            )),
            "{step_au}"
        );
        assert!(step_au.contains("经用户确认"), "{step_au}");
        assert!(
            step_au.contains(&format!(
                "qkm_confirm_target_binding(action=\"confirm\", target_id=\"{p_id}\", display_id=\"{disp_id}\")"
            )),
            "{step_au}"
        );
        assert!(!step_au.contains("qkm_show_target_window"), "{step_au}");

        ctx.pending
            .as_mut()
            .unwrap()
            .display
            .as_mut()
            .unwrap()
            .foreground_verified = true;
        let err_active_verified = require_bound(&mut ctx).err().unwrap();
        assert_eq!(err_active_verified["error"], "target_not_bound");
        let step_av = err_active_verified["next_steps"][0].as_str().unwrap();
        assert!(
            step_av.contains(&format!(
                "qkm_confirm_target_binding(action=\"confirm\", target_id=\"{p_id}\", display_id=\"{disp_id}\")"
            )),
            "{step_av}"
        );
        assert!(!step_av.contains("qkm_show_target_window"), "{step_av}");

        ctx.pending
            .as_mut()
            .unwrap()
            .display
            .as_mut()
            .unwrap()
            .expires_at = Instant::now() - Duration::from_secs(1);
        let err_expired = require_bound(&mut ctx).err().unwrap();
        assert_eq!(err_expired["error"], "target_not_bound");
        let step_exp = err_expired["next_steps"][0].as_str().unwrap();
        assert!(
            step_exp.contains(&format!("qkm_show_target_window(target_id=\"{p_id}\")")),
            "{step_exp}"
        );
        assert!(!step_exp.contains(&disp_id), "{step_exp}");
    }

    #[test]
    fn show_target_window_purpose_and_ab_coexistence_and_legacy_compatibility() {
        use std::sync::{Arc, Mutex as StdMutex};

        let mut inst_a = [0u8; 16];
        let mut inst_b = [0u8; 16];
        getrandom::fill(&mut inst_a).unwrap();
        getrandom::fill(&mut inst_b).unwrap();

        let a_seen_args: Arc<StdMutex<Vec<Object>>> = Arc::new(StdMutex::new(Vec::new()));
        let b_seen_args: Arc<StdMutex<Vec<Object>>> = Arc::new(StdMutex::new(Vec::new()));
        let a_seen_srv = a_seen_args.clone();
        let b_seen_srv = b_seen_args.clone();
        let id_a = "a".repeat(32);
        let id_b = "b".repeat(32);
        let id_a_srv = id_a.clone();
        let id_b_srv = id_b.clone();

        let (bound_a, _srv_a) = make_mock_bound(
            inst_a,
            PathBuf::from(r"C:\tmp\qkm-purpose-a\instance.json"),
            move |method, args| {
                if method == "qkm_show_target_window" {
                    a_seen_srv.lock().unwrap().push(args.clone());
                    if args.get("purpose").and_then(Value::as_str) == Some("show_only") {
                        return json!({
                            "ok": true,
                            "result": {
                                "request_accepted": true,
                                "purpose": "show_only",
                                "display_active": false,
                                "display_state": "shown_without_prompt",
                                "window_visible": true,
                                "window_minimized": false,
                                "foreground_verified": true,
                                "foreground_belongs_to_instance": true,
                                "target_role": "main_window",
                                "prompt_frame": {"active": false}
                            }
                        });
                    }
                    return json!({
                        "ok": true,
                        "result": {
                            "request_accepted": true,
                            "purpose": "confirm_binding",
                            "display_active": true,
                            "display_state": "active",
                            "display_id": id_a_srv,
                            "display_generation": 1.0,
                            "ttl_ms": 300000,
                            "display_foreground_verified": true
                        }
                    });
                }
                json!({"ok": true, "result": {}})
            },
        );
        let (mut pending_b, _srv_b) = make_mock_pending(
            inst_b,
            PathBuf::from(r"C:\tmp\qkm-purpose-b\instance.json"),
            move |method, args| {
                if method == "qkm_show_target_window" {
                    b_seen_srv.lock().unwrap().push(args.clone());
                    return json!({
                        "ok": true,
                        "result": {
                            "request_accepted": true,
                            "purpose": "confirm_binding",
                            "display_active": true,
                            "display_state": "active",
                            "display_id": id_b_srv,
                            "display_generation": 1.0,
                            "ttl_ms": 300000,
                            "display_foreground_verified": false
                        }
                    });
                }
                json!({"ok": true, "result": {}})
            },
        );
        let target_a_id = bound_a.identity.target_id.clone();
        let target_b_id = pending_b.identity.target_id.clone();
        pending_b.display = Some(DisplayState {
            display_id: id_b.clone(),
            display_generation: 1,
            expires_at: Instant::now() + Duration::from_secs(300),
            foreground_verified: false,
            last_observation: None,
        });

        let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
            discovery_root: None,
        });
        ctx.bound = Some(bound_a);
        let state = Mutex::new(State::new(ctx.status_json()));
        let cancel = Cancel::new().unwrap();
        let mut touched = false;

        // 1. Bound-only (pending=None): omitted purpose and explicit confirm_binding BOTH send {}
        //    and return next_steps with explicit target_id + display_id for cancel.
        for purpose in [None, Some("confirm_binding".to_owned())] {
            let resp = perform(
                Operation::ShowTargetWindow {
                    target_id: None,
                    purpose,
                },
                &mut ctx,
                None,
                &cancel,
                &state,
                None,
                &mut touched,
            )
            .unwrap();
            assert_eq!(resp["ok"], true);
            assert!(touched);
            assert_eq!(
                ctx.bound.as_ref().unwrap().display.as_ref().unwrap().display_id,
                id_a
            );
            let step = resp["next_steps"][0].as_str().unwrap();
            assert!(
                step.contains(&format!(
                    "qkm_confirm_target_binding(action=\"cancel\", target_id=\"{target_a_id}\", display_id=\"{id_a}\")"
                )),
                "{step}"
            );
            assert!(step.contains("purpose=\"show_only\""), "{step}");
        }
        {
            let seen = a_seen_args.lock().unwrap();
            assert_eq!(seen.len(), 2);
            assert!(seen[0].is_empty(), "omitted purpose must send empty object");
            assert!(
                seen[1].is_empty(),
                "explicit confirm_binding must send empty object"
            );
        }

        // 2. Bound-only show_only sends {"purpose":"show_only"} and clears stale b.display.
        let show_only_resp = perform(
            Operation::ShowTargetWindow {
                target_id: None,
                purpose: Some("show_only".to_owned()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(show_only_resp["ok"], true);
        assert_eq!(show_only_resp["result"]["purpose"], "show_only");
        assert_eq!(show_only_resp["result"]["display_active"], false);
        assert!(show_only_resp.get("next_steps").is_none());
        assert!(
            ctx.bound.as_ref().unwrap().display.is_none(),
            "show_only must explicitly clear stale b.display"
        );
        assert_eq!(
            a_seen_args.lock().unwrap().last().unwrap().get("purpose"),
            Some(&json!("show_only"))
        );

        // 3. A bound + B pending coexistence matrix:
        ctx.pending = Some(pending_b);

        // 3a. Omitting target_id with show_only routes to pending B -> hard-rejected, A & B untouched.
        let rejected_pending = perform(
            Operation::ShowTargetWindow {
                target_id: None,
                purpose: Some("show_only".to_owned()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(rejected_pending["ok"], false);
        assert_eq!(rejected_pending["error"], "invalid_arguments");
        assert!(rejected_pending["next_steps"][0].as_str().unwrap().contains("purpose=\"show_only\""));
        assert_eq!(b_seen_args.lock().unwrap().len(), 0);
        assert_eq!(
            ctx.pending.as_ref().unwrap().display.as_ref().unwrap().display_id,
            id_b
        );

        // 3b. Pending explicit confirm_binding sends {} (legacy safe).
        let pending_confirm = perform(
            Operation::ShowTargetWindow {
                target_id: Some(target_b_id.clone()),
                purpose: Some("confirm_binding".to_owned()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(pending_confirm["ok"], true);
        assert!(
            b_seen_args.lock().unwrap()[0].is_empty(),
            "pending explicit confirm_binding must send empty object"
        );

        // 3c. Explicit target_id=A with confirm_binding while B pending -> warns NOT to send bare cancel.
        let bound_ab_confirm = perform(
            Operation::ShowTargetWindow {
                target_id: Some(target_a_id.clone()),
                purpose: None,
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(bound_ab_confirm["ok"], true);
        assert!(ctx.bound.as_ref().unwrap().display.is_some());
        let ab_step = bound_ab_confirm["next_steps"][0].as_str().unwrap();
        assert!(ab_step.contains(&target_b_id), "{ab_step}");
        assert!(ab_step.contains("切勿调用无参"), "{ab_step}");
        assert!(
            ab_step.contains(&format!(
                "qkm_show_target_window(target_id=\"{target_a_id}\", purpose=\"show_only\")"
            )),
            "{ab_step}"
        );
        assert_eq!(
            ctx.pending.as_ref().unwrap().display.as_ref().unwrap().display_id,
            id_b
        );

        // 3d. Explicit target_id=A with show_only while B pending -> clears A's stale frame, leaves B untouched!
        let bound_ab_show_only = perform(
            Operation::ShowTargetWindow {
                target_id: Some(target_a_id.clone()),
                purpose: Some("show_only".to_owned()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(bound_ab_show_only["ok"], true);
        assert_eq!(bound_ab_show_only["result"]["display_active"], false);
        assert!(ctx.bound.as_ref().unwrap().display.is_none());
        assert_eq!(
            ctx.pending.as_ref().unwrap().display.as_ref().unwrap().display_id,
            id_b
        );

        // 4. Legacy QKeyMapper.exe rejection handling: exact match vs other invalid_arguments,
        //    and pending=None vs pending=Some(B) next_steps gating.
        let mut inst_legacy = [0u8; 16];
        let mut inst_other_err = [0u8; 16];
        getrandom::fill(&mut inst_legacy).unwrap();
        getrandom::fill(&mut inst_other_err).unwrap();

        let (bound_legacy, _srv_legacy) = make_mock_bound(
            inst_legacy,
            PathBuf::from(r"C:\tmp\qkm-legacy-a\instance.json"),
            |method, args| {
                if method == "qkm_show_target_window" && !args.is_empty() {
                    return json!({
                        "ok": false,
                        "error": {
                            "code": "invalid_arguments",
                            "message": "qkm_show_target_window does not accept arguments."
                        }
                    });
                }
                json!({"ok": true, "result": {}})
            },
        );
        let legacy_id = bound_legacy.identity.target_id.clone();

        // 4a. Legacy bound + pending=Some(B): translates to unsupported_capability WITHOUT show-then-cancel workaround.
        ctx.bound = Some(bound_legacy);
        let legacy_with_pending = perform(
            Operation::ShowTargetWindow {
                target_id: Some(legacy_id.clone()),
                purpose: Some("show_only".to_owned()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(legacy_with_pending["ok"], false);
        assert_eq!(legacy_with_pending["error"], "unsupported_capability");
        assert_eq!(legacy_with_pending["legacy_product_error"], "invalid_arguments");
        let lp_step = legacy_with_pending["next_steps"][0].as_str().unwrap();
        assert!(lp_step.contains(&target_b_id), "{lp_step}");
        assert!(!lp_step.contains("qkm_confirm_target_binding"), "{lp_step}");
        assert!(ctx.pending.is_some());

        // 4b. Legacy bound + pending=None: translates to unsupported_capability WITH explicit target_id + returned display_id guidance.
        ctx.pending = None;
        let legacy_no_pending = perform(
            Operation::ShowTargetWindow {
                target_id: None,
                purpose: Some("show_only".to_owned()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(legacy_no_pending["ok"], false);
        assert_eq!(legacy_no_pending["error"], "unsupported_capability");
        assert_eq!(legacy_no_pending["legacy_product_error"], "invalid_arguments");
        let lnp_step = legacy_no_pending["next_steps"][0].as_str().unwrap();
        assert!(
            lnp_step.contains(&format!("qkm_show_target_window(target_id=\"{legacy_id}\")")),
            "{lnp_step}"
        );
        assert!(lnp_step.contains("待该次展示成功后"), "{lnp_step}");
        assert!(
            lnp_step.contains(&format!(
                "qkm_confirm_target_binding(action=\"cancel\", target_id=\"{legacy_id}\", display_id="
            )),
            "{lnp_step}"
        );

        // 4c. Different invalid_arguments message MUST NOT be misclassified as legacy unsupported_capability.
        let (bound_other_err, _srv_other) = make_mock_bound(
            inst_other_err,
            PathBuf::from(r"C:\tmp\qkm-other-err\instance.json"),
            |method, _| {
                if method == "qkm_show_target_window" {
                    return json!({
                        "ok": false,
                        "error": {
                            "code": "invalid_arguments",
                            "message": "Unsupported argument for qkm_show_target_window."
                        }
                    });
                }
                json!({"ok": true, "result": {}})
            },
        );
        ctx.bound = Some(bound_other_err);
        let non_legacy_err = perform(
            Operation::ShowTargetWindow {
                target_id: None,
                purpose: Some("show_only".to_owned()),
            },
            &mut ctx,
            None,
            &cancel,
            &state,
            None,
            &mut touched,
        )
        .unwrap();
        assert_eq!(non_legacy_err["ok"], false);
        assert_eq!(non_legacy_err["error"], "invalid_arguments");
        assert!(non_legacy_err.get("legacy_product_error").is_none());
        assert!(non_legacy_err.get("next_steps").is_none());
    }

    #[test]
    fn show_only_on_pending_verifies_dead_prior_bound_and_publishes_state_without_disturbing_pending() {
        use std::sync::atomic::{AtomicUsize, Ordering};

        for explicit_pending_target in [false, true] {
            let mut inst_a = [0u8; 16];
            let mut inst_b = [0u8; 16];
            getrandom::fill(&mut inst_a).unwrap();
            getrandom::fill(&mut inst_b).unwrap();

            let b_calls = Arc::new(AtomicUsize::new(0));
            let b_calls_srv = b_calls.clone();

            let (bound_a, srv_a) = make_mock_bound(
                inst_a,
                PathBuf::from(r"C:\tmp\qkm-showonly-dead-a\instance.json"),
                |method, _| json!({"ok": true, "result": {"method": method}}),
            );
            let (mut pending_b, _srv_b) = make_mock_pending(
                inst_b,
                PathBuf::from(r"C:\tmp\qkm-showonly-dead-b\instance.json"),
                move |method, _| {
                    b_calls_srv.fetch_add(1, Ordering::SeqCst);
                    json!({"ok": true, "result": {"method": method}})
                },
            );
            let id_b = "8".repeat(32);
            let target_b_id = pending_b.identity.target_id.clone();
            pending_b.display = Some(DisplayState {
                display_id: id_b.clone(),
                display_generation: 3,
                expires_at: Instant::now() + Duration::from_secs(300),
                foreground_verified: true,
                last_observation: None,
            });
            let requested_target = explicit_pending_target.then(|| target_b_id.clone());

            let (sender, queue) = mpsc::channel();
            let state = Arc::new(Mutex::new(State::new(json!({
                "status": "disconnected",
                "mode": "multi_target",
                "bound": false
            }))));
            let state_worker = state.clone();
            let worker_thread = thread::spawn(move || {
                let mut ctx = SessionContext::new(LaunchMode::MultiTarget {
                    discovery_root: None,
                });
                ctx.bound = Some(bound_a);
                ctx.pending = Some(pending_b);
                state_worker.lock().unwrap().status = ctx.status_json();
                run_command_loop(&mut ctx, None, queue, state_worker);
            });
            let bridge = Bridge { state, sender };
            let rt = tokio::runtime::Builder::new_current_thread()
                .enable_all()
                .build()
                .unwrap();

            rt.block_on(async {
                // While A is alive, show_only on pending rejects with invalid_arguments + guidance,
                // keeps A bound, leaves B's display_id & foreground proof intact, and never calls B.
                let r_alive = bridge
                    .show_target_window(requested_target.clone(), Some("show_only".to_owned()))
                    .unwrap()
                    .reply
                    .await
                    .unwrap()
                    .unwrap();
                assert_eq!(r_alive["ok"], false);
                assert_eq!(r_alive["error"], "invalid_arguments");
                assert!(
                    r_alive["next_steps"][0]
                        .as_str()
                        .unwrap()
                        .contains("purpose=\"show_only\"")
                );
                let st_alive = bridge.state();
                assert_eq!(st_alive["bound"], true);
                assert_eq!(st_alive["status"], "connected");
                assert_eq!(st_alive["switching"], true);
                assert_eq!(st_alive["pending"]["target_id"], target_b_id);
                assert_eq!(st_alive["pending"]["display_id"], id_b);
                assert_eq!(st_alive["pending"]["foreground_verified"], true);
                assert_eq!(b_calls.load(Ordering::SeqCst), 0);

                // Once A disconnects, show_only on pending MUST detect prior_binding_lost,
                // report candidate_error=invalid_arguments, publish bound=false + pending_confirmation,
                // keep B's original display_id & foreground_verified intact, and make zero calls to B.
                srv_a.close();
                let r_dead = bridge
                    .show_target_window(requested_target.clone(), Some("show_only".to_owned()))
                    .unwrap()
                    .reply
                    .await
                    .unwrap()
                    .unwrap();
                assert_eq!(r_dead["ok"], false);
                assert_eq!(r_dead["error"], "prior_binding_lost");
                assert_eq!(r_dead["candidate_error"], "invalid_arguments");
                assert_eq!(r_dead["prior_binding_preserved"], false);
                assert_eq!(r_dead["prior_binding_lost"], true);

                let st_dead = bridge.state();
                assert_eq!(st_dead["bound"], false);
                assert_eq!(st_dead["status"], "pending_confirmation");
                assert_eq!(st_dead["error"], "prior_binding_lost");
                assert_eq!(st_dead["prior_binding_preserved"], false);
                assert_eq!(st_dead["prior_binding_lost"], true);
                assert_eq!(st_dead["pending"]["target_id"], target_b_id);
                assert_eq!(st_dead["pending"]["display_id"], id_b);
                assert_eq!(st_dead["pending"]["foreground_verified"], true);
                assert_eq!(b_calls.load(Ordering::SeqCst), 0);
            });

            bridge.stop();
            worker_thread.join().unwrap();
        }
    }
}
