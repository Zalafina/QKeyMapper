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
    Target, TargetCandidate, backup_bytes, configuration_backup_bytes, discover,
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
    active: Option<Cancel>,
    closing: bool,
    stopped: bool,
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

struct SessionContext {
    mode: LaunchMode,
    bound: Option<BoundSession>,
    pending: Option<PendingSession>,
    last_bound_identity: Option<SessionIdentity>,
    imported: Vec<ResolvedTarget>,
    known_candidates: Vec<ResolvedTarget>,
    op_history: VecDeque<RecordedOperation>,
    last_error: Option<String>,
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
            last_error: None,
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
        let pending_json = self.pending.as_ref().map(|p| {
            json!({
                "target_id": p.identity.target_id,
                "instance": p.identity.instance,
                "executable": p.resolved.executable.to_string_lossy(),
                "discovery_path": p.resolved.discovery_path.to_string_lossy(),
                "credential_mode": p.resolved.credential_mode.as_str(),
                "scopes": p.connection.scopes(),
                "display_id": p.display.as_ref().map(|d| d.display_id.as_str()),
                "display_generation": p.display.as_ref().map(|d| d.display_generation),
                "foreground_verified": p.display.as_ref().is_some_and(|d| d.foreground_verified),
            })
        });
        if let Some(bound) = &self.bound {
            let mut info = bound.connection.info();
            info["mode"] = self.mode_str().into();
            info["bound"] = true.into();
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
            if let Some(pending) = pending_json {
                info["pending"] = pending;
                info["switching"] = true.into();
            }
            if let Some(err) = &self.last_error {
                info["last_error"] = err.clone().into();
            }
            info
        } else if let Some(pending) = pending_json {
            let mut value = json!({
                "status": "pending_confirmation",
                "mode": self.mode_str(),
                "bound": false,
                "pending": pending,
            });
            if let Some(err) = &self.last_error {
                value["last_error"] = err.clone().into();
            }
            value
        } else {
            let mut value = json!({
                "status": "disconnected",
                "mode": self.mode_str(),
                "bound": false,
            });
            if let Some(err) = &self.last_error {
                value["last_error"] = err.clone().into();
            }
            value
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
        let state = Arc::new(Mutex::new(State {
            status: json!({"status": "disconnected", "mode": mode_str, "bound": false}),
            active: None,
            closing: false,
            stopped: false,
        }));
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
        let inner = self.state.lock().unwrap();
        let mut result = inner.status.clone();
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

    pub fn show_target_window(&self, target_id: Option<String>) -> Result<Pending> {
        self.submit(Operation::ShowTargetWindow { target_id })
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
    let mut scene = demo
        .as_ref()
        .filter(|options| options.enable_mapping)
        .map(|_| DemoSession::default());
    while let Ok(command) = queue.recv() {
        match command {
            Command::Run(operation, cancel, reply) => {
                let touches_bound = matches!(
                    operation,
                    Operation::Request(..)
                        | Operation::ExportBackup { .. }
                        | Operation::PreviewBackupImport { .. }
                );
                let result = require_pristine_thread().and_then(|()| {
                    perform(operation, &mut ctx, demo.as_ref(), &cancel, &state, scene.as_mut())
                });
                if let Err(error) = &result {
                    if touches_bound {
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
                        state.lock().unwrap().status = st;
                    } else {
                        // Candidate/target operations never destroy a healthy existing bound session.
                        ctx.last_error = Some(error.code.to_owned());
                        let mut st = ctx.status_json();
                        if ctx.bound.is_none() && ctx.pending.is_none() {
                            st["status"] = if error.code == "cancelled" {
                                "disconnected"
                            } else {
                                "failed"
                            }
                            .into();
                        }
                        st["error"] = error.code.into();
                        state.lock().unwrap().status = st;
                    }
                }
                // Native work and its buffers are finished before the next job can enter.
                state.lock().unwrap().active = None;
                let _ = reply.send(result);
            }
            Command::Disconnect | Command::Stop => {
                drop(ctx.pending.take());
                drop(ctx.bound.take());
                ctx.last_bound_identity = None;
                ctx.last_error = None;
                let mut inner = state.lock().unwrap();
                inner.status = ctx.status_json();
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
        let code = if ctx.is_multi_target() {
            "target_not_bound"
        } else {
            "not_connected"
        };
        return Err(json!({"ok": false, "error": code}));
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
    let mut temp = match Connection::connect_exact_readonly(
        &recorded.target,
        &recorded.instance,
        recorded.stamp,
        recorded.file_id,
        cancel,
    ) {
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
) -> Result<Value> {
    match operation {
        Operation::ListTargets => {
            ctx.last_error = None;
            let value = ctx.list_targets()?;
            state.lock().unwrap().status = ctx.status_json();
            Ok(value)
        }
        Operation::ImportTarget {
            discovery_file,
            executable,
        } => {
            let own = own_identity()?;
            match inspect_imported_target(&discovery_file, executable.as_deref(), &own) {
                Ok(cand) => {
                    if let Some(resolved) = cand.resolved.clone() {
                        ctx.add_imported(resolved);
                    }
                    ctx.last_error = None;
                    state.lock().unwrap().status = ctx.status_json();
                    Ok(json!({"ok": true, "result": {"target": cand.to_json()}}))
                }
                Err(err) => {
                    state.lock().unwrap().status = ctx.status_json();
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
                state.lock().unwrap().status = st;
            }
            let connected = Connection::connect_resolved(&resolved, pair, cancel, || {
                let mut st = json!({
                    "status": "awaiting_gui_approval",
                    "mode": ctx.mode_str(),
                    "bound": ctx.bound.is_some(),
                    "target_id": resolved_id,
                });
                if let Some(b) = &ctx.bound {
                    st["instance"] = b.identity.instance.clone().into();
                }
                state.lock().unwrap().status = st;
            })?;

            let Some(connection) = connected else {
                let mut st = ctx.status_json();
                st["pending_status"] = "pairing_required".into();
                st["pending_target_id"] = resolved_id.clone().into();
                st["pending_credential_mode"] = resolved.credential_mode.as_str().into();
                if ctx.bound.is_none() {
                    st["status"] = "pairing_required".into();
                    st["target_id"] = resolved_id.into();
                    st["credential_mode"] = resolved.credential_mode.as_str().into();
                } else {
                    st["switching"] = true.into();
                }
                state.lock().unwrap().status = st.clone();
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
            }
            let st = ctx.status_json();
            state.lock().unwrap().status = st.clone();
            Ok(st)
        }
        Operation::ShowTargetWindow { target_id } => {
            let use_pending = select_display_slot(ctx, target_id.as_deref())?;
            let response = if use_pending {
                let p = ctx.pending.as_mut().unwrap();
                let resp = p.connection.call("qkm_show_target_window", Object::new(), cancel)?;
                decorate_and_update_display(
                    resp,
                    &p.identity,
                    &p.resolved,
                    &mut p.display,
                    true,
                )
            } else {
                let b = ctx.bound.as_mut().unwrap();
                let resp = b.connection.call("qkm_show_target_window", Object::new(), cancel)?;
                decorate_and_update_display(
                    resp,
                    &b.identity,
                    &b.resolved,
                    &mut b.display,
                    true,
                )
            };
            ctx.last_error = None;
            state.lock().unwrap().status = ctx.status_json();
            Ok(response)
        }
        Operation::ObserveTargetWindow {
            target_id,
            display_id,
        } => {
            let use_pending = select_display_slot(ctx, target_id.as_deref())?;
            let response = if use_pending {
                let p = ctx.pending.as_mut().unwrap();
                let mut args = Object::new();
                if let Some(id) = display_id
                    .as_deref()
                    .or_else(|| p.display.as_ref().map(|d| d.display_id.as_str()))
                {
                    args.insert("display_id".to_owned(), id.into());
                }
                let resp = p
                    .connection
                    .call("qkm_observe_target_window", args, cancel)?;
                decorate_and_update_display(
                    resp,
                    &p.identity,
                    &p.resolved,
                    &mut p.display,
                    false,
                )
            } else {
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
                )
            };
            ctx.last_error = None;
            state.lock().unwrap().status = ctx.status_json();
            Ok(response)
        }
        Operation::ConfirmTargetBinding {
            action,
            target_id,
            display_id,
        } => {
            let value = handle_confirm_binding(ctx, &action, target_id.as_deref(), display_id.as_deref(), cancel)?;
            state.lock().unwrap().status = ctx.status_json();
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
                    state.lock().unwrap().status = ctx.status_json();
                    return Ok(err_val);
                }
            };
            let expected = Value::Object(arguments.clone());
            let mut response = bound.connection.call(method, arguments, cancel)?;
            let instance = bound.connection.instance();
            state.lock().unwrap().status = ctx.status_json();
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
                    state.lock().unwrap().status = ctx.status_json();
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
            let response = bound
                .connection
                .call("qkm_preview_changes", arguments, cancel)?;
            if let Some(op_id) = extract_operation_id(&response) {
                ctx.record_operation(op_id);
            }
            state.lock().unwrap().status = ctx.status_json();
            Ok(response)
        }
        Operation::Request(method, arguments) => {
            // Read-only historical operation query for previously bound targets (never routed to B).
            if method == "qkm_get_operation"
                && let Some(op_id) = arguments.get("operation_id").and_then(Value::as_str)
                && let Some(recorded) = ctx.find_operation(op_id)
            {
                let active_instance = ctx
                    .bound
                    .as_ref()
                    .map(|b| b.identity.instance.clone());
                if active_instance.as_deref() != Some(recorded.instance.as_str()) {
                    let value = query_previous_operation(
                        &recorded,
                        arguments,
                        active_instance.as_deref(),
                        cancel,
                    )?;
                    state.lock().unwrap().status = ctx.status_json();
                    return Ok(value);
                }
            }

            let bound = match require_bound(ctx) {
                Ok(b) => b,
                Err(err_val) => {
                    state.lock().unwrap().status = ctx.status_json();
                    return Ok(err_val);
                }
            };

            if let Some(requested_instance) = arguments.get("instance").and_then(Value::as_str)
                && requested_instance != bound.identity.instance
            {
                let bound_instance = bound.identity.instance.clone();
                state.lock().unwrap().status = ctx.status_json();
                return Ok(json!({
                    "ok": false,
                    "error": "target_mismatch",
                    "requested_instance": requested_instance,
                    "bound_instance": bound_instance,
                }));
            }

            let bound_executable = bound.connection.executable().to_path_buf();
            let value = match method {
                "qkm_wait_state" => {
                    let Ok(wait) = serde_json::from_value::<StateWait>(Value::Object(arguments))
                    else {
                        return Ok(json!({"ok": false, "error": "invalid_arguments"}));
                    };
                    if !wait.valid() {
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
                    let options = demo.ok_or_else(|| NativeError::new("demo_not_configured"))?;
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
            state.lock().unwrap().status = ctx.status_json();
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

fn handle_confirm_binding(
    ctx: &mut SessionContext,
    action: &str,
    target_id: Option<&str>,
    display_id: Option<&str>,
    cancel: &Cancel,
) -> Result<Value> {
    if action == "confirm" {
        let Some(target_id) = target_id else {
            return Ok(json!({"ok": false, "error": "invalid_arguments"}));
        };
        let Some(display_id) = display_id else {
            return Ok(json!({"ok": false, "error": "invalid_arguments"}));
        };

        // Determine whether we are confirming a pending switch/initial target or re-confirming bound.
        let confirming_pending = if let Some(p) = &ctx.pending {
            if p.identity.target_id != target_id {
                return Ok(json!({"ok": false, "error": "target_mismatch"}));
            }
            true
        } else if let Some(b) = &ctx.bound {
            if b.identity.target_id != target_id {
                return Ok(json!({"ok": false, "error": "target_mismatch"}));
            }
            false
        } else {
            return Ok(json!({"ok": false, "error": "display_not_active"}));
        };

        // Re-verify live OS identity and active display before calling consume_confirm.
        let own = own_identity()?;
        if confirming_pending {
            let p = ctx.pending.as_mut().unwrap();
            let Some(disp) = &p.display else {
                return Ok(json!({"ok": false, "error": "display_not_active"}));
            };
            if disp.display_id != display_id {
                return Ok(json!({"ok": false, "error": "display_not_active"}));
            }
            if Instant::now() >= disp.expires_at {
                p.display = None;
                let (preserved, lost) = verify_prior_bound(ctx);
                return Ok(json!({
                    "ok": false,
                    "error": if lost { "prior_binding_lost" } else { "display_expired" },
                    "prior_binding_preserved": preserved,
                    "prior_binding_lost": lost,
                }));
            }
            let live_ok = p.connection.verify_pipe().is_ok()
                && discover(&p.resolved.discovery_path, &p.resolved.executable, &own)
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
                let (preserved, lost) = verify_prior_bound(ctx);
                return Ok(json!({
                    "ok": false,
                    "error": if lost { "prior_binding_lost" } else { "identity_rejected" },
                    "prior_binding_preserved": preserved,
                    "prior_binding_lost": lost,
                }));
            }

            let mut clear_args = Object::new();
            clear_args.insert("mode".to_owned(), "consume_confirm".into());
            clear_args.insert("display_id".to_owned(), display_id.into());
            let clear_resp = p
                .connection
                .call("qkm_clear_target_display", clear_args, cancel)?;
            if clear_resp["ok"].as_bool() != Some(true) {
                let code = clear_resp["error"]
                    .as_str()
                    .unwrap_or("display_not_active");
                if code != "foreground_not_verified" {
                    p.display = None;
                }
                let (preserved, lost) = verify_prior_bound(ctx);
                return Ok(json!({
                    "ok": false,
                    "error": code,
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
                return Ok(json!({"ok": false, "error": "display_not_active"}));
            };
            if disp.display_id != display_id {
                return Ok(json!({"ok": false, "error": "display_not_active"}));
            }
            let mut clear_args = Object::new();
            clear_args.insert("mode".to_owned(), "consume_confirm".into());
            clear_args.insert("display_id".to_owned(), display_id.into());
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
        if let Some(mut p) = ctx.pending.take() {
            if target_id.is_none_or(|id| id == p.identity.target_id) {
                let mut clear_args = Object::new();
                clear_args.insert("mode".to_owned(), "cancel".into());
                if let Some(id) = display_id
                    .or_else(|| p.display.as_ref().map(|d| d.display_id.as_str()))
                {
                    clear_args.insert("display_id".to_owned(), id.into());
                }
                let _ = p
                    .connection
                    .call("qkm_clear_target_display", clear_args, cancel);
            } else {
                // Put it back if caller named a different target_id.
                ctx.pending = Some(p);
                return Ok(json!({"ok": false, "error": "target_mismatch"}));
            }
        } else if let Some(b) = ctx.bound.as_mut()
            && target_id.is_none_or(|id| id == b.identity.target_id)
            && b.display.is_some()
        {
            let mut clear_args = Object::new();
            clear_args.insert("mode".to_owned(), "cancel".into());
            if let Some(id) = display_id
                .or_else(|| b.display.as_ref().map(|d| d.display_id.as_str()))
            {
                clear_args.insert("display_id".to_owned(), id.into());
            }
            let _ = b
                .connection
                .call("qkm_clear_target_display", clear_args, cancel);
            b.display = None;
        }
        let (preserved, lost) = verify_prior_bound(ctx);
        if lost {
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
        Ok(json!({"ok": false, "error": "invalid_arguments"}))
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
        );
        assert!(slot.as_ref().unwrap().foreground_verified);
        assert_eq!(slot.as_ref().unwrap().expires_at, initial_exp);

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
            });
        }
        assert_eq!(ctx.imported.len(), MAX_IMPORTED_TARGETS);
    }
}
