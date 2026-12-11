use std::{
    num::NonZeroU64,
    path::{Path, PathBuf},
    time::{Duration, Instant},
};

use serde_json::{Value, json};
use zeroize::Zeroizing;

use super::{
    Cancel, Credential, CredentialMode, CredentialStore, NativeError, Pipe, ResolvedTarget, Result,
    RootBinding,
    credentials::{default_targets_root, target_v2_hash},
    discover_resolved, file_identity, own_identity,
};
use crate::{
    auth::{AuthBinding, ProcessStamp, ProofRole},
    wire::{MAX_FRAME, MAX_HANDSHAKE, Object, decimal, hex_bytes, lower_hex, scope_bits},
};

const SHORT: Duration = Duration::from_secs(3);
const PAIR_WAIT: Duration = Duration::from_secs(62);
const CALL_WAIT: Duration = Duration::from_secs(10);

#[derive(Clone, Debug)]
pub struct Target {
    pub executable: PathBuf,
    pub discovery: Option<PathBuf>,
}

impl Target {
    pub fn resolve(&self, session: u32) -> Result<ResolvedTarget> {
        match &self.discovery {
            Some(path) => Ok(ResolvedTarget {
                executable: self.executable.clone(),
                discovery_path: path.clone(),
                credential_mode: CredentialMode::LegacyV1,
                root_binding: None,
                parent_binding: None,
            }),
            None => {
                let root_path = default_targets_root()?;
                let target_hash = target_v2_hash(&self.executable)?;
                let discovery_path = root_path
                    .join(&target_hash)
                    .join("sessions")
                    .join(session.to_string())
                    .join("instance.json");
                Ok(ResolvedTarget {
                    executable: self.executable.clone(),
                    discovery_path,
                    credential_mode: CredentialMode::PersistentV2,
                    root_binding: Some(RootBinding {
                        root_path,
                        root_identity: None,
                        target_hash,
                        session,
                    }),
                    parent_binding: None,
                })
            }
        }
    }
}

pub struct Connection {
    pub(super) pipe: Pipe,
    credential: Credential,
    pub(super) discovery_path: PathBuf,
    target: ResolvedTarget,
    file_id: (u64, [u8; 16]),
}

fn invalid() -> NativeError {
    NativeError::new("invalid_message")
}

fn object(value: Value) -> Object {
    match value {
        Value::Object(value) => value,
        _ => unreachable!("fixed IPC message always has an object payload"),
    }
}

fn string<'a>(value: &'a Object, key: &str) -> Result<&'a str> {
    value.get(key).and_then(Value::as_str).ok_or_else(invalid)
}

fn number(value: &Object, key: &str) -> Result<u64> {
    decimal(string(value, key)?, false).map_err(|_| invalid())
}

fn scope(value: &Object) -> Result<u16> {
    scope_bits(value.get("scopes").ok_or_else(invalid)?).map_err(|_| invalid())
}

fn nonce() -> Result<[u8; 32]> {
    let mut nonce = [0; 32];
    getrandom::fill(&mut nonce).map_err(|_| NativeError::new("random_unavailable"))?;
    Ok(nonce)
}

fn matches_stamp(value: &Object, pid: &str, created: &str, stamp: ProcessStamp) -> Result<bool> {
    Ok(number(value, pid)? == u64::from(stamp.pid.get())
        && number(value, created)? == stamp.created.get())
}

impl Connection {
    pub fn connect(
        target: &Target,
        pair: bool,
        cancel: &Cancel,
        awaiting_approval: impl FnOnce(),
    ) -> Result<Option<Self>> {
        let own = own_identity()?;
        let resolved = target.resolve(own.session)?;
        Self::connect_resolved(&resolved, pair, cancel, awaiting_approval)
    }

    pub fn connect_resolved(
        target: &ResolvedTarget,
        pair: bool,
        cancel: &Cancel,
        awaiting_approval: impl FnOnce(),
    ) -> Result<Option<Self>> {
        cancel.wait(0)?;
        let own = own_identity()?;
        let store = CredentialStore::for_target(
            &target.executable,
            &target.discovery_path,
            target.credential_mode,
            own.session,
        )?;
        let discovery = discover_resolved(target, &own)?;
        let file_id = file_identity(&discovery.server.executable)?;
        Self::handshake(
            target.clone(),
            discovery,
            file_id,
            own,
            store,
            pair,
            cancel,
            awaiting_approval,
        )
    }

    pub fn connect_exact_readonly(
        target: &ResolvedTarget,
        expected_instance: &str,
        expected_stamp: ProcessStamp,
        expected_file_id: (u64, [u8; 16]),
        cancel: &Cancel,
    ) -> Result<Self> {
        cancel.wait(0)?;
        let own = own_identity()?;
        let discovery = discover_resolved(target, &own)?;
        let file_id = file_identity(&discovery.server.executable)?;
        if lower_hex(&discovery.instance) != expected_instance
            || discovery.server.stamp != expected_stamp
            || file_id != expected_file_id
        {
            return Err(NativeError::new("identity_changed"));
        }
        let store = CredentialStore::for_target(
            &target.executable,
            &target.discovery_path,
            target.credential_mode,
            own.session,
        )?;
        let Some(conn) = Self::handshake(
            target.clone(),
            discovery,
            file_id,
            own,
            store,
            false,
            cancel,
            || {},
        )?
        else {
            return Err(NativeError::new("auth_failed"));
        };
        if conn.scopes() & 1 == 0 {
            return Err(NativeError::new("permission_denied"));
        }
        Ok(conn)
    }

    #[allow(clippy::too_many_arguments)]
    fn handshake(
        target: ResolvedTarget,
        discovery: super::Discovery,
        file_id: (u64, [u8; 16]),
        own: super::Identity,
        store: CredentialStore,
        pair: bool,
        cancel: &Cancel,
        awaiting_approval: impl FnOnce(),
    ) -> Result<Option<Self>> {
        let discovery_path = target.discovery_path.clone();
        let mut loaded = if pair { None } else { store.load()? };
        if !pair && loaded.is_none() {
            return Ok(None);
        }

        let client_stamp = own.stamp;
        let server_stamp = discovery.server.stamp;
        let instance = discovery.instance;
        let instance_text = lower_hex(&instance);
        let mut pipe = Pipe::open(discovery, own, cancel, Instant::now() + SHORT)?;
        let client_nonce = nonce()?;
        let mut hello = object(json!({
            "type": if pair { "pair.request" } else { "hello" },
            "version": 1, "instance": instance_text, "client_nonce": lower_hex(&client_nonce)
        }));
        if let Some(credential) = &loaded {
            hello.insert("pair_id".to_owned(), lower_hex(&credential.pair_id).into());
        } else {
            hello.insert("client_name".to_owned(), "QKeyMapper MCP bridge".into());
        }
        pipe.send(&hello, MAX_HANDSHAKE, cancel, Instant::now() + SHORT)?;
        if pair {
            awaiting_approval();
        }
        let mut challenge = pipe.receive(
            MAX_HANDSHAKE,
            cancel,
            Instant::now() + if pair { PAIR_WAIT } else { SHORT },
        )?;
        let deadline = Instant::now() + SHORT;
        if challenge.len() != if pair { 13 } else { 11 }
            || string(&challenge, "type")? != if pair { "pair.grant" } else { "challenge" }
            || challenge.get("version").and_then(Value::as_u64) != Some(1)
            || string(&challenge, "instance")? != instance_text
        {
            return Err(invalid());
        }
        if !matches_stamp(&challenge, "client_pid", "client_created", client_stamp)?
            || !matches_stamp(&challenge, "server_pid", "server_created", server_stamp)?
        {
            return Err(NativeError::new("identity_rejected"));
        }
        let epoch = NonZeroU64::new(number(&challenge, "epoch")?).ok_or_else(invalid)?;
        let pair_id = hex_bytes(string(&challenge, "pair_id")?).map_err(|_| invalid())?;
        let server_nonce = hex_bytes(string(&challenge, "server_nonce")?).map_err(|_| invalid())?;
        let server_proof = hex_bytes(string(&challenge, "server_proof")?).map_err(|_| invalid())?;
        let mut credential = if pair {
            let Some(Value::String(secret)) = challenge.remove("secret") else {
                return Err(invalid());
            };
            let secret = Zeroizing::new(secret);
            Credential {
                pair_id,
                epoch,
                scopes: scope(&challenge)?,
                secret: Zeroizing::new(hex_bytes(&secret).map_err(|_| invalid())?),
            }
        } else {
            loaded.take().ok_or_else(invalid)?
        };
        if credential.pair_id != pair_id || epoch < credential.epoch {
            return Err(NativeError::new("credential_rejected"));
        }
        let binding = AuthBinding {
            instance: &instance,
            pair_id: &pair_id,
            epoch,
            client: client_stamp,
            server: server_stamp,
            client_nonce: &client_nonce,
            server_nonce: &server_nonce,
        };
        if !binding.verify(ProofRole::Server, &credential.secret, &server_proof) {
            return Err(NativeError::new("server_proof_rejected"));
        }
        if pair {
            // The product may accept confirmation only after this client key is durable.
            store.save(&credential)?;
        }
        let role = if pair {
            ProofRole::PairingConfirmation
        } else {
            ProofRole::Client
        };
        let confirmation = object(json!({
            "type": if pair { "pair.confirm" } else { "proof" },
            "proof": lower_hex(&binding.proof(role, &credential.secret)),
        }));
        pipe.send(&confirmation, MAX_HANDSHAKE, cancel, deadline)?;
        let ready = pipe.receive(MAX_HANDSHAKE, cancel, deadline)?;
        let granted = scope(&ready)?;
        if ready.len() != 6
            || string(&ready, "type")? != "ready"
            || ready.get("version").and_then(Value::as_u64) != Some(1)
            || string(&ready, "instance")? != instance_text
            || string(&ready, "pair_id")? != lower_hex(&pair_id)
            || number(&ready, "epoch")? != epoch.get()
            || (pair && granted != credential.scopes)
        {
            return Err(invalid());
        }
        if (credential.epoch, credential.scopes) != (epoch, granted) {
            credential.epoch = epoch;
            credential.scopes = granted;
            store.save(&credential)?;
        }
        Ok(Some(Self {
            pipe,
            credential,
            discovery_path,
            target,
            file_id,
        }))
    }

    pub(crate) fn instance(&self) -> String {
        lower_hex(&self.pipe.target().instance)
    }

    pub(crate) fn server_stamp(&self) -> ProcessStamp {
        self.pipe.target().server.stamp
    }

    pub(crate) fn executable(&self) -> &Path {
        &self.target.executable
    }

    pub(crate) fn file_id(&self) -> (u64, [u8; 16]) {
        self.file_id
    }

    pub(crate) fn verify_pipe(&self) -> Result<()> {
        self.pipe.verify()
    }

    pub fn info(&self) -> Value {
        let timestamp = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap_or_default();
        json!({
            "status": "connected",
            "instance": self.instance(),
            "scopes": self.credential.scopes,
            "last_verified_unix": timestamp.as_secs_f64(),
        })
    }

    pub(crate) fn scopes(&self) -> u16 {
        self.credential.scopes
    }

    #[cfg(test)]
    pub(crate) fn from_pipe_for_test(
        pipe: Pipe,
        target: ResolvedTarget,
        file_id: (u64, [u8; 16]),
        scopes: u16,
    ) -> Self {
        let discovery_path = target.discovery_path.clone();
        Self {
            pipe,
            credential: Credential {
                pair_id: [0x11; 16],
                epoch: NonZeroU64::new(1).unwrap(),
                scopes,
                secret: Zeroizing::new([0x22; 32]),
            },
            discovery_path,
            target,
            file_id,
        }
    }

    pub(crate) fn call(
        &mut self,
        method: &'static str,
        arguments: Object,
        cancel: &Cancel,
    ) -> Result<Value> {
        self.call_before(method, arguments, cancel, Instant::now() + CALL_WAIT)
    }

    pub(crate) fn call_before(
        &mut self,
        method: &'static str,
        arguments: Object,
        cancel: &Cancel,
        deadline: Instant,
    ) -> Result<Value> {
        let mut random_id = [0; 16];
        getrandom::fill(&mut random_id).map_err(|_| NativeError::new("random_unavailable"))?;
        let id = lower_hex(&random_id);
        let request = object(json!({"id": id, "method": method, "arguments": arguments}));
        self.pipe.send(&request, MAX_FRAME, cancel, deadline)?;
        let mut response = self.pipe.receive(MAX_FRAME, cancel, deadline)?;
        if response.len() != 3 || string(&response, "id")? != id {
            return Err(invalid());
        }
        match response.get("ok").and_then(Value::as_bool) {
            Some(true) => match response.remove("result") {
                Some(mut value @ Value::Object(_)) => {
                    if method == "qkm_capture_window" {
                        super::capture::verify(&mut value, self.pipe.target(), &arguments)?;
                    }
                    Ok(json!({"id": id, "ok": true, "result": value}))
                }
                _ => Err(invalid()),
            },
            Some(false) => {
                let error = response
                    .get("error")
                    .and_then(Value::as_object)
                    .ok_or_else(invalid)?;
                let code = string(error, "code")?;
                let message = string(error, "message")?;
                if error.len() != 2
                    || !(1..=64).contains(&code.len())
                    || !code.as_bytes()[0].is_ascii_lowercase()
                    || !code
                        .bytes()
                        .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'_')
                    || message.len() > 1024
                {
                    return Err(invalid());
                }
                Ok(json!({"ok": false, "error": code, "message": message}))
            }
            None => Err(invalid()),
        }
    }
}
