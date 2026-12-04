use std::{
    ffi::OsString,
    fs::{self, File},
    io::Read,
    mem::{offset_of, size_of},
    os::windows::{
        ffi::OsStringExt,
        io::{AsRawHandle, OwnedHandle},
    },
    path::{Component, Path, PathBuf, Prefix},
    ptr::{NonNull, null, null_mut},
};

use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use windows_sys::{
    Win32::{
        Foundation::{ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND, GENERIC_READ},
        Globalization::{LCMAP_LOWERCASE, LCMapStringEx},
        Security::{
            ACCESS_ALLOWED_ACE, ACE_HEADER,
            Authorization::{GetSecurityInfo, SE_FILE_OBJECT},
            CONTAINER_INHERIT_ACE, DACL_SECURITY_INFORMATION, GetAce, GetSecurityDescriptorControl,
            OBJECT_INHERIT_ACE, OWNER_SECURITY_INFORMATION, SE_DACL_PROTECTED,
        },
        Storage::FileSystem::{
            BY_HANDLE_FILE_INFORMATION, FILE_ALL_ACCESS, FILE_ATTRIBUTE_DIRECTORY,
            FILE_ATTRIBUTE_REPARSE_POINT, FILE_FLAG_BACKUP_SEMANTICS, FILE_FLAG_OPEN_REPARSE_POINT,
            FILE_ID_INFO, FILE_READ_ATTRIBUTES, FILE_SHARE_DELETE, FILE_SHARE_READ,
            FILE_SHARE_WRITE, FILE_TYPE_DISK, FileIdInfo, GetFileInformationByHandle,
            GetFileInformationByHandleEx, GetFileType, GetFullPathNameW, READ_CONTROL,
        },
        System::SystemServices::ACCESS_ALLOWED_ACE_TYPE,
    },
    w,
};

use super::{
    CredentialMode, CredentialStore, Identity, LocalAllocation, NativeError, Result,
    credentials::{default_targets_root, persistent_discovery_path, target_v2_hash},
    identity,
    identity::read_sid,
    open_file, wide,
};
use crate::wire::{decimal, decode, hex_bytes, lower_hex};

pub(super) const PIPE_PREFIX: &str = r"\\.\pipe\QKeyMapper.Automation.";
const DISCOVERY_LIMIT: usize = 128 * 1024;
pub const MAX_ENUMERATED_TARGETS: usize = 32;
const MAX_ROOT_SCAN_ENTRIES: usize = 512;

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ResolvedTarget {
    pub executable: PathBuf,
    pub discovery_path: PathBuf,
    pub credential_mode: CredentialMode,
}

impl ResolvedTarget {
    pub fn target_id(&self) -> String {
        let disc = normalized(&self.discovery_path)
            .unwrap_or_else(|_| self.discovery_path.to_string_lossy().to_lowercase());
        let exe = normalized(&self.executable)
            .unwrap_or_else(|_| self.executable.to_string_lossy().to_lowercase());
        let mut digest = Sha256::new();
        digest.update(b"QKeyMapper-MCP-TargetId/v1\0");
        digest.update(self.credential_mode.as_str().as_bytes());
        digest.update(b"\0");
        digest.update(disc.as_bytes());
        digest.update(b"\0");
        digest.update(exe.as_bytes());
        let full = digest.finalize();
        lower_hex(&full[..16])
    }
}

#[derive(Clone, Debug)]
pub struct TargetCandidate {
    pub target_id: String,
    pub source: &'static str,
    pub credential_mode: CredentialMode,
    pub status: &'static str,
    pub operable: bool,
    pub discovery_path: PathBuf,
    pub executable: Option<PathBuf>,
    pub pid: Option<u32>,
    pub created: Option<u64>,
    pub session: Option<u32>,
    pub instance: Option<String>,
    pub has_stored_credential: bool,
    pub failure_reason: Option<&'static str>,
    pub resolved: Option<ResolvedTarget>,
}

impl TargetCandidate {
    pub fn to_json(&self) -> Value {
        json!({
            "target_id": self.target_id,
            "source": self.source,
            "credential_mode": self.credential_mode.as_str(),
            "status": self.status,
            "operable": self.operable,
            "discovery_path": self.discovery_path.to_string_lossy(),
            "executable": self.executable.as_ref().map(|p| p.to_string_lossy().into_owned()),
            "pid": self.pid,
            "created": self.created.map(|v| v.to_string()),
            "session": self.session,
            "instance": self.instance,
            "has_stored_credential": self.has_stored_credential,
            "failure_reason": self.failure_reason,
        })
    }
}

pub struct Discovery {
    pub instance: [u8; 16],
    pub(super) pipe: String,
    pub server: Identity,
}

impl Discovery {
    pub fn pipe_name(&self) -> &str {
        &self.pipe
    }
}

fn absolute_file_path(path: &Path) -> bool {
    path.is_absolute()
        && matches!(
            path.components().next(),
            Some(Component::Prefix(prefix))
                if matches!(prefix.kind(), Prefix::Disk(_) | Prefix::VerbatimDisk(_)
                    | Prefix::UNC(..) | Prefix::VerbatimUNC(..))
        )
}

fn info(handle: &OwnedHandle, code: &'static str) -> Result<BY_HANDLE_FILE_INFORMATION> {
    let mut value = BY_HANDLE_FILE_INFORMATION::default();
    if unsafe { GetFileInformationByHandle(handle.as_raw_handle(), &mut value) } == 0 {
        return Err(NativeError::last(code));
    }
    Ok(value)
}

pub(super) fn open_executable(path: &Path) -> Result<OwnedHandle> {
    let code = "executable_rejected";
    if !absolute_file_path(path) {
        return Err(NativeError::new(code));
    }
    let handle = open_file(
        path.as_os_str(),
        FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        0,
        code,
    )?;
    if unsafe { GetFileType(handle.as_raw_handle()) } != FILE_TYPE_DISK
        || info(&handle, code)?.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY != 0
    {
        return Err(NativeError::new(code));
    }
    Ok(handle)
}

pub fn file_identity(path: &Path) -> Result<(u64, [u8; 16])> {
    let handle = open_executable(path)?;
    let mut value = FILE_ID_INFO::default();
    if unsafe {
        GetFileInformationByHandleEx(
            handle.as_raw_handle(),
            FileIdInfo,
            (&mut value as *mut FILE_ID_INFO).cast(),
            size_of::<FILE_ID_INFO>() as u32,
        )
    } == 0
    {
        return Err(NativeError::last("executable_rejected"));
    }
    Ok((value.VolumeSerialNumber, value.FileId.Identifier))
}

fn open_private(path: &Path, own: &Identity, directory: bool) -> Result<OwnedHandle> {
    let rejected = "unsafe_discovery";
    let access = FILE_READ_ATTRIBUTES | READ_CONTROL | if directory { 0 } else { GENERIC_READ };
    let share = FILE_SHARE_READ | if directory { FILE_SHARE_WRITE } else { 0 };
    let flags = FILE_FLAG_OPEN_REPARSE_POINT
        | if directory {
            FILE_FLAG_BACKUP_SEMANTICS
        } else {
            0
        };
    let handle = open_file(path.as_os_str(), access, share, flags, "discovery_rejected").map_err(
        |error| {
            if matches!(
                error.win32,
                Some(ERROR_FILE_NOT_FOUND | ERROR_PATH_NOT_FOUND)
            ) {
                NativeError {
                    code: "application_unavailable",
                    ..error
                }
            } else {
                error
            }
        },
    )?;
    let file = info(&handle, "discovery_rejected")?;
    if file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
        || (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY != 0) != directory
        || (!directory
            && (file.nNumberOfLinks != 1
                || unsafe { GetFileType(handle.as_raw_handle()) } != FILE_TYPE_DISK))
    {
        return Err(NativeError::new(rejected));
    }

    let (mut owner, mut dacl, mut descriptor) = (null_mut(), null_mut(), null_mut());
    let status = unsafe {
        GetSecurityInfo(
            handle.as_raw_handle(),
            SE_FILE_OBJECT,
            OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
            &mut owner,
            null_mut(),
            &mut dacl,
            null_mut(),
            &mut descriptor,
        )
    };
    let _descriptor = NonNull::new(descriptor).map(LocalAllocation);
    if status != 0 {
        return Err(NativeError::from_win32("discovery_rejected", status));
    }
    // The security descriptor owns the owner SID and DACL pointers until LocalFree.
    let owner = unsafe { read_sid(owner) }.map_err(|_| NativeError::new(rejected))?;
    if owner != own.user_sid() || dacl.is_null() || unsafe { (*dacl).AceCount } != 1 {
        return Err(NativeError::new(rejected));
    }
    let mut ace = null_mut();
    if unsafe { GetAce(dacl, 0, &mut ace) } == 0 || ace.is_null() {
        return Err(NativeError::new(rejected));
    }
    let header = unsafe { ace.cast::<ACE_HEADER>().read_unaligned() };
    let sid_offset = offset_of!(ACCESS_ALLOWED_ACE, SidStart);
    let ace_size = header.AceSize as usize;
    if u32::from(header.AceType) != ACCESS_ALLOWED_ACE_TYPE || ace_size < sid_offset + 8 {
        return Err(NativeError::new(rejected));
    }
    // A variable-length SID starts after the mask. Its full length must fit in the ACE.
    let sid = unsafe { ace.cast::<u8>().add(sid_offset) };
    let sid_bytes = 8 + 4 * usize::from(unsafe { *sid.add(1) });
    let allow = unsafe { ace.cast::<ACCESS_ALLOWED_ACE>().read_unaligned() };
    if sid_offset + sid_bytes > ace_size
        || allow.Mask != FILE_ALL_ACCESS
        || unsafe { read_sid(sid.cast()) }.map_err(|_| NativeError::new(rejected))?
            != own.user_sid()
    {
        return Err(NativeError::new(rejected));
    }
    if directory {
        let (mut control, mut revision) = (0, 0);
        let inherit = OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE;
        if unsafe { GetSecurityDescriptorControl(descriptor, &mut control, &mut revision) } == 0
            || control & SE_DACL_PROTECTED == 0
            || u32::from(header.AceFlags) & inherit != inherit
        {
            return Err(NativeError::new(rejected));
        }
    }
    Ok(handle)
}

pub(super) fn normcase(path: &Path) -> Result<String> {
    let code = "executable_rejected";
    let mut source = wide(path.as_os_str(), code)?;
    source.pop();
    for unit in &mut source {
        if *unit == b'/' as u16 {
            *unit = b'\\' as u16;
        }
    }
    // CPython's Windows normcase uses the invariant locale for lowercase.
    let count = unsafe {
        LCMapStringEx(
            w!(""),
            LCMAP_LOWERCASE,
            source.as_ptr(),
            source.len() as i32,
            null_mut(),
            0,
            null(),
            null(),
            0,
        )
    };
    if !(1..32768).contains(&count) {
        return Err(NativeError::last(code));
    }
    let mut output = vec![0u16; count as usize];
    if unsafe {
        LCMapStringEx(
            w!(""),
            LCMAP_LOWERCASE,
            source.as_ptr(),
            source.len() as i32,
            output.as_mut_ptr(),
            count,
            null(),
            null(),
            0,
        )
    } != count
    {
        return Err(NativeError::last(code));
    }
    String::from_utf16(&output).map_err(|_| NativeError::new(code))
}

pub(super) fn normalized(path: &Path) -> Result<String> {
    let code = "executable_rejected";
    if !absolute_file_path(path) {
        return Err(NativeError::new(code));
    }
    let input = wide(path.as_os_str(), code)?;
    let mut buffer = vec![0u16; 32768];
    let count = unsafe {
        GetFullPathNameW(
            input.as_ptr(),
            buffer.len() as u32,
            buffer.as_mut_ptr(),
            null_mut(),
        )
    };
    if count == 0 || count as usize >= buffer.len() {
        return Err(NativeError::new(code));
    }
    normcase(&PathBuf::from(OsString::from_wide(
        &buffer[..count as usize],
    )))
}

pub(super) fn read_private_record(
    path: &Path,
    own: &Identity,
    limit: usize,
) -> Result<crate::wire::Object> {
    let invalid = NativeError::new("invalid_discovery");
    if !absolute_file_path(path) {
        return Err(invalid);
    }
    let parent = path.parent().ok_or(invalid)?;
    let _directory = open_private(parent, own, true)?;
    let mut file = File::from(open_private(path, own, false)?);
    let length = file
        .metadata()
        .map_err(|_| NativeError::new("discovery_rejected"))?
        .len();
    if !(1..=limit as u64).contains(&length) {
        return Err(invalid);
    }
    let mut bytes = vec![0u8; length as usize];
    file.read_exact(&mut bytes)
        .map_err(|_| NativeError::new("discovery_rejected"))?;
    decode(&bytes, limit).map_err(|_| invalid)
}

pub fn discover(path: &Path, expected_executable: &Path, own: &Identity) -> Result<Discovery> {
    discover_internal(path, Some(expected_executable), own)
}

pub(crate) fn discover_any(
    path: &Path,
    expected_executable: Option<&Path>,
    own: &Identity,
) -> Result<Discovery> {
    discover_internal(path, expected_executable, own)
}

fn discover_internal(
    path: &Path,
    expected_executable: Option<&Path>,
    own: &Identity,
) -> Result<Discovery> {
    let invalid = NativeError::new("invalid_discovery");
    if let Some(expected) = expected_executable
        && !absolute_file_path(expected)
    {
        return Err(invalid);
    }
    let mut record = read_private_record(path, own, DISCOVERY_LIMIT)?;
    if record.len() != 7 || record.get("version").and_then(Value::as_u64) != Some(1) {
        return Err(invalid);
    }
    let field = |name| record.get(name).and_then(Value::as_str).ok_or(invalid);
    let instance = hex_bytes::<16>(field("instance")?).map_err(|_| invalid)?;
    let pipe = field("pipe")?;
    if pipe.strip_prefix(PIPE_PREFIX) != Some(field("instance")?) {
        return Err(invalid);
    }
    let number = |name, zero| decimal(field(name)?, zero).map_err(|_| invalid);
    let pid = u32::try_from(number("pid", false)?).map_err(|_| invalid)?;
    let created = number("created", false)?;
    let session = u32::try_from(number("session", true)?).map_err(|_| invalid)?;
    let server = identity(pid)?;
    if !own.same_login(&server)
        || (server.stamp.created.get(), server.session) != (created, session)
    {
        return Err(NativeError::new("identity_rejected"));
    }
    // The path in the record is a hint. Only the OS process path and explicit EXE are opened.
    let executable = field("executable")?;
    let hint = Path::new(executable);
    if executable.contains('\0') || executable.chars().count() > 32768 || !absolute_file_path(hint)
    {
        return Err(invalid);
    }
    if normalized(hint)? != normalized(&server.executable)? {
        return Err(NativeError::new("executable_rejected"));
    }
    let server_file_id = file_identity(&server.executable)?;
    if let Some(expected) = expected_executable
        && server_file_id != file_identity(expected)?
    {
        return Err(NativeError::new("executable_rejected"));
    }
    let pipe = match record.remove("pipe") {
        Some(Value::String(pipe)) => pipe,
        _ => return Err(invalid),
    };
    Ok(Discovery {
        instance,
        pipe,
        server,
    })
}

fn is_lower_hex_64(name: &str) -> bool {
    name.len() == 64
        && name
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
}

fn check_non_reparse_directory(path: &Path) -> Result<bool> {
    if !absolute_file_path(path) {
        return Err(NativeError::new("unsafe_discovery"));
    }
    let handle = match open_file(
        path.as_os_str(),
        FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,
        "discovery_rejected",
    ) {
        Ok(handle) => handle,
        Err(error)
            if matches!(
                error.win32,
                Some(ERROR_FILE_NOT_FOUND | ERROR_PATH_NOT_FOUND)
            ) =>
        {
            return Ok(false);
        }
        Err(error) => return Err(error),
    };
    let file = info(&handle, "discovery_rejected")?;
    if file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
        || file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY == 0
    {
        return Err(NativeError::new("unsafe_discovery"));
    }
    Ok(true)
}

fn fallback_target_id(source: &str, discovery_path: &Path) -> String {
    let norm = normalized(discovery_path)
        .unwrap_or_else(|_| discovery_path.to_string_lossy().to_lowercase());
    let mut digest = Sha256::new();
    digest.update(b"QKeyMapper-MCP-CandidateFallback/v1\0");
    digest.update(source.as_bytes());
    digest.update(b"\0");
    digest.update(norm.as_bytes());
    let full = digest.finalize();
    lower_hex(&full[..16])
}

fn error_candidate_status(code: &str) -> &'static str {
    match code {
        "unsafe_discovery" | "hash_mismatch" => "unsafe",
        "identity_rejected" | "application_unavailable" => "stale",
        _ => "invalid",
    }
}

pub fn classify_credential_mode(
    discovery_path: &Path,
    executable: &Path,
    session: u32,
) -> CredentialMode {
    let Ok(expected) = persistent_discovery_path(executable, session) else {
        return CredentialMode::LegacyV1;
    };
    match (normalized(discovery_path), normalized(&expected)) {
        (Ok(actual), Ok(expected)) if actual == expected => CredentialMode::PersistentV2,
        _ => CredentialMode::LegacyV1,
    }
}

pub fn enumerate_default_targets(
    root_override: Option<&Path>,
    own: &Identity,
) -> Result<(Vec<TargetCandidate>, bool)> {
    let root = match root_override {
        Some(path) => path.to_path_buf(),
        None => default_targets_root()?,
    };
    if !check_non_reparse_directory(&root)? {
        return Ok((Vec::new(), false));
    }
    let read_dir = fs::read_dir(&root).map_err(|_| NativeError::new("discovery_rejected"))?;
    let mut names = Vec::new();
    let mut truncated = false;
    let mut scanned = 0usize;
    for entry in read_dir {
        scanned += 1;
        if scanned > MAX_ROOT_SCAN_ENTRIES {
            truncated = true;
            break;
        }
        let Ok(entry) = entry else {
            continue;
        };
        let Ok(name) = entry.file_name().into_string() else {
            continue;
        };
        if is_lower_hex_64(&name) {
            names.push(name);
        }
    }
    names.sort();

    let mut candidates = Vec::new();
    for dir_name in names {
        let target_dir = root.join(&dir_name);
        match check_non_reparse_directory(&target_dir) {
            Ok(false) => continue,
            Err(err) => {
                if candidates.len() >= MAX_ENUMERATED_TARGETS {
                    truncated = true;
                    break;
                }
                candidates.push(TargetCandidate {
                    target_id: fallback_target_id("default_root", &target_dir),
                    source: "default_root",
                    credential_mode: CredentialMode::PersistentV2,
                    status: error_candidate_status(err.code),
                    operable: false,
                    discovery_path: target_dir,
                    executable: None,
                    pid: None,
                    created: None,
                    session: Some(own.session),
                    instance: None,
                    has_stored_credential: false,
                    failure_reason: Some(err.code),
                    resolved: None,
                });
                continue;
            }
            Ok(true) => {}
        }
        let sessions_dir = target_dir.join("sessions");
        match check_non_reparse_directory(&sessions_dir) {
            Ok(false) => continue,
            Err(err) => {
                if candidates.len() >= MAX_ENUMERATED_TARGETS {
                    truncated = true;
                    break;
                }
                candidates.push(TargetCandidate {
                    target_id: fallback_target_id("default_root", &sessions_dir),
                    source: "default_root",
                    credential_mode: CredentialMode::PersistentV2,
                    status: error_candidate_status(err.code),
                    operable: false,
                    discovery_path: sessions_dir,
                    executable: None,
                    pid: None,
                    created: None,
                    session: Some(own.session),
                    instance: None,
                    has_stored_credential: false,
                    failure_reason: Some(err.code),
                    resolved: None,
                });
                continue;
            }
            Ok(true) => {}
        }
        let session_dir = sessions_dir.join(own.session.to_string());
        match check_non_reparse_directory(&session_dir) {
            Ok(false) => continue,
            Err(err) => {
                if candidates.len() >= MAX_ENUMERATED_TARGETS {
                    truncated = true;
                    break;
                }
                candidates.push(TargetCandidate {
                    target_id: fallback_target_id("default_root", &session_dir),
                    source: "default_root",
                    credential_mode: CredentialMode::PersistentV2,
                    status: error_candidate_status(err.code),
                    operable: false,
                    discovery_path: session_dir,
                    executable: None,
                    pid: None,
                    created: None,
                    session: Some(own.session),
                    instance: None,
                    has_stored_credential: false,
                    failure_reason: Some(err.code),
                    resolved: None,
                });
                continue;
            }
            Ok(true) => {}
        }
        let instance_path = session_dir.join("instance.json");
        match discover_any(&instance_path, None, own) {
            Ok(disc) => {
                if candidates.len() >= MAX_ENUMERATED_TARGETS {
                    truncated = true;
                    break;
                }
                let expected_hash = target_v2_hash(&disc.server.executable);
                if expected_hash.as_deref() != Ok(dir_name.as_str()) {
                    candidates.push(TargetCandidate {
                        target_id: fallback_target_id("default_root", &instance_path),
                        source: "default_root",
                        credential_mode: CredentialMode::PersistentV2,
                        status: "unsafe",
                        operable: false,
                        discovery_path: instance_path,
                        executable: Some(disc.server.executable),
                        pid: Some(disc.server.stamp.pid.get()),
                        created: Some(disc.server.stamp.created.get()),
                        session: Some(disc.server.session),
                        instance: Some(lower_hex(&disc.instance)),
                        has_stored_credential: false,
                        failure_reason: Some("hash_mismatch"),
                        resolved: None,
                    });
                    continue;
                }
                let resolved = ResolvedTarget {
                    executable: disc.server.executable.clone(),
                    discovery_path: instance_path.clone(),
                    credential_mode: CredentialMode::PersistentV2,
                };
                let has_stored_credential = CredentialStore::for_target(
                    &resolved.executable,
                    &resolved.discovery_path,
                    resolved.credential_mode,
                    own.session,
                )
                .map(|store| store.has_stored_credential())
                .unwrap_or(false);
                candidates.push(TargetCandidate {
                    target_id: resolved.target_id(),
                    source: "default_root",
                    credential_mode: CredentialMode::PersistentV2,
                    status: "ready",
                    operable: true,
                    discovery_path: instance_path,
                    executable: Some(disc.server.executable),
                    pid: Some(disc.server.stamp.pid.get()),
                    created: Some(disc.server.stamp.created.get()),
                    session: Some(disc.server.session),
                    instance: Some(lower_hex(&disc.instance)),
                    has_stored_credential,
                    failure_reason: None,
                    resolved: Some(resolved),
                });
            }
            Err(err) if err.code == "application_unavailable" => continue,
            Err(err) => {
                if candidates.len() >= MAX_ENUMERATED_TARGETS {
                    truncated = true;
                    break;
                }
                candidates.push(TargetCandidate {
                    target_id: fallback_target_id("default_root", &instance_path),
                    source: "default_root",
                    credential_mode: CredentialMode::PersistentV2,
                    status: error_candidate_status(err.code),
                    operable: false,
                    discovery_path: instance_path,
                    executable: None,
                    pid: None,
                    created: None,
                    session: Some(own.session),
                    instance: None,
                    has_stored_credential: false,
                    failure_reason: Some(err.code),
                    resolved: None,
                });
            }
        }
    }
    Ok((candidates, truncated))
}

pub fn inspect_imported_target(
    discovery_file: &Path,
    expected_executable: Option<&Path>,
    own: &Identity,
) -> Result<TargetCandidate> {
    if !absolute_file_path(discovery_file)
        || discovery_file.file_name().and_then(|n| n.to_str()) != Some("instance.json")
    {
        return Err(NativeError::new("invalid_discovery"));
    }
    let disc = discover_any(discovery_file, expected_executable, own)?;
    let credential_mode =
        classify_credential_mode(discovery_file, &disc.server.executable, own.session);
    let resolved = ResolvedTarget {
        executable: disc.server.executable.clone(),
        discovery_path: discovery_file.to_path_buf(),
        credential_mode,
    };
    let has_stored_credential = CredentialStore::for_target(
        &resolved.executable,
        &resolved.discovery_path,
        resolved.credential_mode,
        own.session,
    )
    .map(|store| store.has_stored_credential())
    .unwrap_or(false);
    Ok(TargetCandidate {
        target_id: resolved.target_id(),
        source: "imported",
        credential_mode,
        status: "ready",
        operable: true,
        discovery_path: discovery_file.to_path_buf(),
        executable: Some(disc.server.executable),
        pid: Some(disc.server.stamp.pid.get()),
        created: Some(disc.server.stamp.created.get()),
        session: Some(disc.server.session),
        instance: Some(lower_hex(&disc.instance)),
        has_stored_credential,
        failure_reason: None,
        resolved: Some(resolved),
    })
}

pub fn inspect_resolved_target(
    target: &ResolvedTarget,
    source: &'static str,
    own: &Identity,
) -> TargetCandidate {
    let target_id = target.target_id();
    let has_stored_credential = CredentialStore::for_target(
        &target.executable,
        &target.discovery_path,
        target.credential_mode,
        own.session,
    )
    .map(|store| store.has_stored_credential())
    .unwrap_or(false);
    match discover(&target.discovery_path, &target.executable, own) {
        Ok(disc) => TargetCandidate {
            target_id,
            source,
            credential_mode: target.credential_mode,
            status: "ready",
            operable: true,
            discovery_path: target.discovery_path.clone(),
            executable: Some(disc.server.executable),
            pid: Some(disc.server.stamp.pid.get()),
            created: Some(disc.server.stamp.created.get()),
            session: Some(disc.server.session),
            instance: Some(lower_hex(&disc.instance)),
            has_stored_credential,
            failure_reason: None,
            resolved: Some(target.clone()),
        },
        Err(err) => TargetCandidate {
            target_id,
            source,
            credential_mode: target.credential_mode,
            status: error_candidate_status(err.code),
            operable: false,
            discovery_path: target.discovery_path.clone(),
            executable: Some(target.executable.clone()),
            pid: None,
            created: None,
            session: Some(own.session),
            instance: None,
            has_stored_credential,
            failure_reason: Some(err.code),
            resolved: Some(target.clone()),
        },
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::native::own_identity;

    #[test]
    fn executable_identity_and_path_rules() {
        let a = std::env::current_exe().unwrap();
        let b = std::fs::canonicalize(&a).unwrap();
        assert_eq!(file_identity(&a).unwrap(), file_identity(&b).unwrap());
        assert_eq!(
            normcase(Path::new("D:/Demo/İ 日本語.EXE")).unwrap(),
            normcase(Path::new(r"D:\Demo\İ 日本語.EXE")).unwrap()
        );
        assert!(file_identity(Path::new(r"\\.\pipe\QKeyMapper.Automation.other")).is_err());
        assert!(file_identity(Path::new("relative.exe")).is_err());
        assert!(file_identity(a.parent().unwrap()).is_err());
    }

    #[test]
    fn credential_mode_classification_distinguishes_default_v2_vs_legacy_v1() {
        let own = own_identity().unwrap();
        let exe = std::env::current_exe().unwrap();
        let persistent = persistent_discovery_path(&exe, own.session).unwrap();
        assert_eq!(
            classify_credential_mode(&persistent, &exe, own.session),
            CredentialMode::PersistentV2
        );
        let custom = exe.with_file_name("instance.json");
        assert_eq!(
            classify_credential_mode(&custom, &exe, own.session),
            CredentialMode::LegacyV1
        );
    }

    #[test]
    fn enumeration_enforces_32_entry_cap_and_rejects_reparse_root_and_subdir() {
        let own = own_identity().unwrap();
        let mut nonce = [0u8; 8];
        getrandom::fill(&mut nonce).unwrap();
        let base = std::env::temp_dir().join(format!("qkm-enum-test-{}", lower_hex(&nonce)));
        let root = base.join("targets-v2");
        let real_target = base.join("junction-target");
        fs::create_dir_all(&root).unwrap();
        fs::create_dir_all(&real_target).unwrap();

        struct Cleanup(PathBuf);
        impl Drop for Cleanup {
            fn drop(&mut self) {
                let _ = fs::remove_dir_all(&self.0);
            }
        }
        let _cleanup = Cleanup(base.clone());

        // Create 35 valid 64-hex dirs; enumeration must cap at 32 and mark truncated=true.
        for i in 0..35u32 {
            let name = format!("{i:064x}");
            let session_dir = root.join(&name).join("sessions").join(own.session.to_string());
            fs::create_dir_all(&session_dir).unwrap();
            // Write an unprivileged-ACL instance.json so it is reported non-operable (unsafe) without deleting it.
            fs::write(session_dir.join("instance.json"), b"{}").unwrap();
        }
        let (cands, truncated) = enumerate_default_targets(Some(&root), &own).unwrap();
        assert!(truncated);
        assert_eq!(cands.len(), MAX_ENUMERATED_TARGETS);
        assert!(cands.iter().all(|c| !c.operable && c.status == "unsafe"));

        // Historical empty directories (without sessions/<sid>/instance.json) must not crowd out later active candidates.
        let sparse_root = base.join("sparse-root");
        fs::create_dir_all(&sparse_root).unwrap();
        for i in 0..40u32 {
            fs::create_dir_all(sparse_root.join(format!("{i:064x}"))).unwrap();
        }
        let late_dir = sparse_root
            .join("e".repeat(64))
            .join("sessions")
            .join(own.session.to_string());
        fs::create_dir_all(&late_dir).unwrap();
        fs::write(late_dir.join("instance.json"), b"{}").unwrap();
        let (sparse_cands, sparse_truncated) =
            enumerate_default_targets(Some(&sparse_root), &own).unwrap();
        assert!(!sparse_truncated);
        assert_eq!(sparse_cands.len(), 1);

        // Create an NTFS directory junction as a root -> must reject with unsafe_discovery.
        let junction_root = base.join("root-junction");
        let status = std::process::Command::new("cmd")
            .args([
                "/c",
                "mklink",
                "/J",
                &junction_root.to_string_lossy(),
                &real_target.to_string_lossy(),
            ])
            .status()
            .unwrap();
        assert!(status.success());
        let err = enumerate_default_targets(Some(&junction_root), &own).unwrap_err();
        assert_eq!(err.code, "unsafe_discovery");

        // Create a junction inside a clean root under a 64-hex name -> reported as unsafe, never followed.
        let clean_root = base.join("clean-root");
        fs::create_dir_all(&clean_root).unwrap();
        let bad_hex = "f".repeat(64);
        let sub_junction = clean_root.join(&bad_hex);
        let status = std::process::Command::new("cmd")
            .args([
                "/c",
                "mklink",
                "/J",
                &sub_junction.to_string_lossy(),
                &real_target.to_string_lossy(),
            ])
            .status()
            .unwrap();
        assert!(status.success());
        let (cands, truncated) = enumerate_default_targets(Some(&clean_root), &own).unwrap();
        assert!(!truncated);
        assert_eq!(cands.len(), 1);
        assert!(!cands[0].operable);
        assert_eq!(cands[0].status, "unsafe");
        assert_eq!(cands[0].failure_reason, Some("unsafe_discovery"));

        // Explicit import rejects non-instance.json and relative paths.
        assert_eq!(
            inspect_imported_target(Path::new("instance.json"), None, &own)
                .unwrap_err()
                .code,
            "invalid_discovery"
        );
        assert_eq!(
            inspect_imported_target(&base.join("other.json"), None, &own)
                .unwrap_err()
                .code,
            "invalid_discovery"
        );
    }
}
