use std::{
    ffi::{OsStr, OsString, c_void},
    fs::File,
    io::Read,
    mem::{offset_of, size_of},
    os::windows::{
        ffi::{OsStrExt, OsStringExt},
        io::{AsRawHandle, FromRawHandle, OwnedHandle},
    },
    path::{Component, Path, PathBuf, Prefix},
    ptr::{NonNull, null, null_mut},
};

use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use windows_sys::{
    Win32::{
        Foundation::{ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND, HANDLE, INVALID_HANDLE_VALUE},
        Globalization::{LCMAP_LOWERCASE, LCMapStringEx},
        Security::{
            ACCESS_ALLOWED_ACE, ACE_HEADER,
            Authorization::{GetSecurityInfo, SE_FILE_OBJECT},
            CONTAINER_INHERIT_ACE, DACL_SECURITY_INFORMATION, GetAce, GetSecurityDescriptorControl,
            OBJECT_INHERIT_ACE, OWNER_SECURITY_INFORMATION, SE_DACL_PROTECTED,
        },
        Storage::FileSystem::{
            BY_HANDLE_FILE_INFORMATION, FILE_ALL_ACCESS, FILE_ATTRIBUTE_DIRECTORY,
            FILE_ATTRIBUTE_NORMAL, FILE_ATTRIBUTE_REPARSE_POINT, FILE_FLAG_BACKUP_SEMANTICS,
            FILE_FLAG_OPEN_REPARSE_POINT, FILE_ID_INFO, FILE_LIST_DIRECTORY, FILE_NAME_NORMALIZED,
            FILE_READ_ATTRIBUTES, FILE_READ_DATA, FILE_SHARE_DELETE, FILE_SHARE_READ,
            FILE_SHARE_WRITE, FILE_TYPE_DISK, FileIdInfo, GetFileInformationByHandle,
            GetFileInformationByHandleEx, GetFileType, GetFinalPathNameByHandleW, GetFullPathNameW,
            GetLongPathNameW, READ_CONTROL, SYNCHRONIZE,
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

const OBJ_CASE_INSENSITIVE: u32 = 0x0000_0040;
const FILE_OPEN: u32 = 0x0000_0001;
const FILE_SYNCHRONOUS_IO_NONALERT: u32 = 0x0000_0020;
const FILE_NON_DIRECTORY_FILE: u32 = 0x0000_0040;
const FILE_OPEN_FOR_BACKUP_INTENT: u32 = 0x0000_4000;
const FILE_OPEN_REPARSE_POINT: u32 = 0x0020_0000;
const FILE_DIRECTORY_INFORMATION_CLASS: u32 = 1;

const STATUS_NO_MORE_FILES: i32 = 0x8000_0006u32 as i32;
const STATUS_NO_SUCH_FILE: i32 = 0xC000_000Fu32 as i32;
const STATUS_OBJECT_NAME_NOT_FOUND: i32 = 0xC000_0034u32 as i32;
const STATUS_OBJECT_PATH_NOT_FOUND: i32 = 0xC000_003Au32 as i32;
const STATUS_FILE_IS_A_DIRECTORY: i32 = 0xC000_00BAu32 as i32;
const STATUS_NOT_A_DIRECTORY: i32 = 0xC000_0103u32 as i32;
const STATUS_REPARSE_POINT_ENCOUNTERED: i32 = 0xC000_050Bu32 as i32;

#[repr(C)]
struct UnicodeString {
    length: u16,
    maximum_length: u16,
    buffer: *mut u16,
}

#[repr(C)]
struct ObjectAttributes {
    length: u32,
    root_directory: HANDLE,
    object_name: *mut UnicodeString,
    attributes: u32,
    security_descriptor: *mut c_void,
    security_quality_of_service: *mut c_void,
}

#[repr(C)]
union IoStatusBlockHeader {
    status: i32,
    pointer: *mut c_void,
}

#[repr(C)]
struct IoStatusBlock {
    header: IoStatusBlockHeader,
    information: usize,
}

#[repr(C)]
struct FileDirectoryInformation {
    next_entry_offset: u32,
    file_index: u32,
    creation_time: i64,
    last_access_time: i64,
    last_write_time: i64,
    change_time: i64,
    end_of_file: i64,
    allocation_size: i64,
    file_attributes: u32,
    file_name_length: u32,
    file_name: [u16; 1],
}

const _: () = assert!(size_of::<IoStatusBlock>() == 2 * size_of::<usize>());
const _: () = assert!(offset_of!(FileDirectoryInformation, file_name) == 64);

#[link(name = "ntdll")]
unsafe extern "system" {
    fn NtCreateFile(
        file_handle: *mut HANDLE,
        desired_access: u32,
        object_attributes: *mut ObjectAttributes,
        io_status_block: *mut IoStatusBlock,
        allocation_size: *mut i64,
        file_attributes: u32,
        share_access: u32,
        create_disposition: u32,
        create_options: u32,
        ea_buffer: *mut c_void,
        ea_length: u32,
    ) -> i32;

    fn NtQueryDirectoryFile(
        file_handle: HANDLE,
        event: HANDLE,
        apc_routine: *mut c_void,
        apc_context: *mut c_void,
        io_status_block: *mut IoStatusBlock,
        file_information: *mut c_void,
        length: u32,
        file_information_class: u32,
        return_single_entry: u8,
        file_name: *mut UnicodeString,
        restart_scan: u8,
    ) -> i32;

    fn RtlNtStatusToDosError(status: i32) -> u32;
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DirBinding {
    pub volume_serial: u32,
    pub file_index_high: u32,
    pub file_index_low: u32,
    pub file_id_128: Option<(u64, [u8; 16])>,
    pub norm_final_path: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RootBinding {
    pub root_path: PathBuf,
    pub root_identity: Option<DirBinding>,
    pub target_hash: String,
    pub session: u32,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ResolvedTarget {
    pub executable: PathBuf,
    pub discovery_path: PathBuf,
    pub credential_mode: CredentialMode,
    pub root_binding: Option<RootBinding>,
    pub parent_binding: Option<DirBinding>,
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

fn verify_private_security(handle: &OwnedHandle, own: &Identity, directory: bool) -> Result<()> {
    let rejected = "unsafe_discovery";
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
    Ok(())
}

fn query_file_id_128(handle: &OwnedHandle) -> Option<(u64, [u8; 16])> {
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
        None
    } else {
        Some((value.VolumeSerialNumber, value.FileId.Identifier))
    }
}

fn query_final_path(handle: &OwnedHandle, code: &'static str) -> Result<String> {
    let mut buffer = vec![0u16; 32768];
    let length = unsafe {
        GetFinalPathNameByHandleW(
            handle.as_raw_handle(),
            buffer.as_mut_ptr(),
            buffer.len() as u32,
            FILE_NAME_NORMALIZED,
        )
    };
    if length == 0 || length as usize >= buffer.len() {
        return Err(NativeError::last(code));
    }
    String::from_utf16(&buffer[..length as usize]).map_err(|_| NativeError::new(code))
}

fn expected_verbatim_normcase(path: &Path, code: &'static str) -> Result<String> {
    if !absolute_file_path(path) {
        return Err(NativeError::new(code));
    }
    for component in path.components() {
        if matches!(component, Component::CurDir | Component::ParentDir) {
            return Err(NativeError::new(code));
        }
    }
    let input = wide(path.as_os_str(), code)?;
    let mut full = vec![0u16; 32768];
    let full_len = unsafe {
        GetFullPathNameW(
            input.as_ptr(),
            full.len() as u32,
            full.as_mut_ptr(),
            null_mut(),
        )
    };
    if full_len == 0 || full_len as usize >= full.len() {
        return Err(NativeError::new(code));
    }
    full.truncate(full_len as usize);
    full.push(0);

    // Expand any 8.3 short path components without following junctions or symlinks.
    let mut long = vec![0u16; 32768];
    let long_len = unsafe { GetLongPathNameW(full.as_ptr(), long.as_mut_ptr(), long.len() as u32) };
    let resolved_units = if long_len > 0 && (long_len as usize) < long.len() {
        &long[..long_len as usize]
    } else {
        &full[..full_len as usize]
    };
    let mut text = String::from_utf16(resolved_units).map_err(|_| NativeError::new(code))?;
    while text.len() > 3 && text.ends_with('\\') && !text.ends_with(":\\") {
        text.pop();
    }
    let verbatim = if text.starts_with(r"\\?\") {
        text
    } else if let Some(unc) = text.strip_prefix(r"\\") {
        format!(r"\\?\UNC\{unc}")
    } else {
        format!(r"\\?\{text}")
    };
    normcase(Path::new(&verbatim)).map_err(|_| NativeError::new(code))
}

fn is_single_component(name: &str) -> bool {
    !name.is_empty()
        && name != "."
        && name != ".."
        && !name.contains('\\')
        && !name.contains('/')
        && !name.contains('\0')
}

fn child_final_path(parent_final: &str, child_name: &str) -> String {
    if parent_final.ends_with('\\') {
        format!("{parent_final}{child_name}")
    } else {
        format!("{parent_final}\\{child_name}")
    }
}

fn nt_open_relative(
    parent: &OwnedHandle,
    name: &str,
    desired_access: u32,
    share_access: u32,
    create_options: u32,
) -> std::result::Result<OwnedHandle, i32> {
    let mut units: Vec<u16> = OsStr::new(name).encode_wide().collect();
    let byte_len = units.len().saturating_mul(2);
    if units.is_empty() || byte_len > 0xFFFE || units.contains(&0) {
        return Err(STATUS_OBJECT_NAME_NOT_FOUND);
    }
    units.push(0);
    let mut unicode = UnicodeString {
        length: byte_len as u16,
        maximum_length: (byte_len + 2) as u16,
        buffer: units.as_mut_ptr(),
    };
    let mut oa = ObjectAttributes {
        length: size_of::<ObjectAttributes>() as u32,
        root_directory: parent.as_raw_handle(),
        object_name: &mut unicode,
        attributes: OBJ_CASE_INSENSITIVE,
        security_descriptor: null_mut(),
        security_quality_of_service: null_mut(),
    };
    let mut iosb = IoStatusBlock {
        header: IoStatusBlockHeader { status: 0 },
        information: 0,
    };
    let mut raw: HANDLE = INVALID_HANDLE_VALUE;
    let status = unsafe {
        NtCreateFile(
            &mut raw,
            desired_access,
            &mut oa,
            &mut iosb,
            null_mut(),
            FILE_ATTRIBUTE_NORMAL,
            share_access,
            FILE_OPEN,
            create_options,
            null_mut(),
            0,
        )
    };
    if status < 0 || raw.is_null() || raw == INVALID_HANDLE_VALUE {
        return Err(status);
    }
    Ok(unsafe { OwnedHandle::from_raw_handle(raw) })
}

struct VerifiedDir {
    handle: OwnedHandle,
    final_path: String,
    norm_final_path: String,
    volume_serial: u32,
    file_index_high: u32,
    file_index_low: u32,
    file_id_128: Option<(u64, [u8; 16])>,
}

impl VerifiedDir {
    fn binding(&self) -> DirBinding {
        DirBinding {
            volume_serial: self.volume_serial,
            file_index_high: self.file_index_high,
            file_index_low: self.file_index_low,
            file_id_128: self.file_id_128,
            norm_final_path: self.norm_final_path.clone(),
        }
    }

    fn matches_binding(&self, expected: &DirBinding) -> bool {
        if self.volume_serial != expected.volume_serial
            || self.file_index_high != expected.file_index_high
            || self.file_index_low != expected.file_index_low
            || self.norm_final_path != expected.norm_final_path
        {
            return false;
        }
        if let Some(exp_128) = expected.file_id_128
            && self.file_id_128 != Some(exp_128)
        {
            return false;
        }
        true
    }

    fn open_root(path: &Path) -> Result<Option<Self>> {
        if !absolute_file_path(path) {
            return Err(NativeError::new("unsafe_discovery"));
        }
        for component in path.components() {
            if matches!(component, Component::CurDir | Component::ParentDir) {
                return Err(NativeError::new("unsafe_discovery"));
            }
        }
        // Omit FILE_SHARE_DELETE and request FILE_LIST_DIRECTORY (non-metadata access) so
        // NTFS share-access checks actively block concurrent rename/delete of this root.
        let handle = match open_file(
            path.as_os_str(),
            FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
            "discovery_rejected",
        ) {
            Ok(handle) => handle,
            Err(error)
                if matches!(
                    error.win32,
                    Some(ERROR_FILE_NOT_FOUND | ERROR_PATH_NOT_FOUND)
                ) =>
            {
                return Ok(None);
            }
            Err(error) => return Err(error),
        };
        let file = info(&handle, "discovery_rejected")?;
        if unsafe { GetFileType(handle.as_raw_handle()) } != FILE_TYPE_DISK
            || file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY == 0
            || file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        let final_path = query_final_path(&handle, "unsafe_discovery")?;
        let norm_final_path =
            normcase(Path::new(&final_path)).map_err(|_| NativeError::new("unsafe_discovery"))?;
        let expected_norm = expected_verbatim_normcase(path, "unsafe_discovery")?;
        if norm_final_path != expected_norm {
            return Err(NativeError::new("unsafe_discovery"));
        }
        let file_id_128 = query_file_id_128(&handle);
        Ok(Some(Self {
            handle,
            final_path,
            norm_final_path,
            volume_serial: file.dwVolumeSerialNumber,
            file_index_high: file.nFileIndexHigh,
            file_index_low: file.nFileIndexLow,
            file_id_128,
        }))
    }

    fn open_private_dir(path: &Path, own: &Identity) -> Result<Self> {
        if !absolute_file_path(path) {
            return Err(NativeError::new("unsafe_discovery"));
        }
        for component in path.components() {
            if matches!(component, Component::CurDir | Component::ParentDir) {
                return Err(NativeError::new("unsafe_discovery"));
            }
        }
        let handle = open_file(
            path.as_os_str(),
            FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | READ_CONTROL | SYNCHRONIZE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
            "discovery_rejected",
        )
        .map_err(|error| {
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
        })?;
        let file = info(&handle, "discovery_rejected")?;
        if unsafe { GetFileType(handle.as_raw_handle()) } != FILE_TYPE_DISK
            || file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY == 0
            || file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        verify_private_security(&handle, own, true)?;
        let final_path = query_final_path(&handle, "unsafe_discovery")?;
        let norm_final_path =
            normcase(Path::new(&final_path)).map_err(|_| NativeError::new("unsafe_discovery"))?;
        let expected_norm = expected_verbatim_normcase(path, "unsafe_discovery")?;
        if norm_final_path != expected_norm {
            return Err(NativeError::new("unsafe_discovery"));
        }
        let file_id_128 = query_file_id_128(&handle);
        Ok(Self {
            handle,
            final_path,
            norm_final_path,
            volume_serial: file.dwVolumeSerialNumber,
            file_index_high: file.nFileIndexHigh,
            file_index_low: file.nFileIndexLow,
            file_id_128,
        })
    }

    fn verify_unchanged(&self, ancestors: &[&VerifiedDir]) -> Result<()> {
        let file = info(&self.handle, "unsafe_discovery")?;
        if file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY == 0
            || file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
            || file.dwVolumeSerialNumber != self.volume_serial
            || file.nFileIndexHigh != self.file_index_high
            || file.nFileIndexLow != self.file_index_low
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        if let Some(expected_128) = self.file_id_128
            && query_file_id_128(&self.handle) != Some(expected_128)
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        let current_final = query_final_path(&self.handle, "unsafe_discovery")?;
        let current_norm = normcase(Path::new(&current_final))
            .map_err(|_| NativeError::new("unsafe_discovery"))?;
        if current_norm != self.norm_final_path {
            return Err(NativeError::new("unsafe_discovery"));
        }
        for ancestor in ancestors {
            ancestor.verify_unchanged(&[])?;
        }
        Ok(())
    }

    fn list_hex_children(&self, max_scan: usize) -> Result<(Vec<String>, bool)> {
        self.verify_unchanged(&[])?;
        let mut names = Vec::new();
        let mut truncated = false;
        let mut scanned = 0usize;
        let mut buffer = vec![0u64; 2048];
        let mut restart_scan = 1u8;

        loop {
            let mut iosb = IoStatusBlock {
                header: IoStatusBlockHeader { status: 0 },
                information: 0,
            };
            let status = unsafe {
                NtQueryDirectoryFile(
                    self.handle.as_raw_handle(),
                    null_mut(),
                    null_mut(),
                    null_mut(),
                    &mut iosb,
                    buffer.as_mut_ptr().cast(),
                    (buffer.len() * size_of::<u64>()) as u32,
                    FILE_DIRECTORY_INFORMATION_CLASS,
                    0,
                    null_mut(),
                    restart_scan,
                )
            };
            restart_scan = 0;
            if status == STATUS_NO_MORE_FILES || status == STATUS_NO_SUCH_FILE {
                break;
            }
            if status < 0 {
                let dos = unsafe { RtlNtStatusToDosError(status) };
                return Err(NativeError::from_win32("discovery_rejected", dos));
            }
            let bytes_returned = iosb.information.min(buffer.len() * size_of::<u64>());
            let raw_bytes = unsafe {
                std::slice::from_raw_parts(buffer.as_ptr().cast::<u8>(), bytes_returned)
            };
            let mut offset = 0usize;
            let header_size = offset_of!(FileDirectoryInformation, file_name);
            while offset + header_size <= bytes_returned {
                let entry = unsafe {
                    raw_bytes
                        .as_ptr()
                        .add(offset)
                        .cast::<FileDirectoryInformation>()
                        .read_unaligned()
                };
                let name_bytes = entry.file_name_length as usize;
                let units: Option<Vec<u16>> = if name_bytes.is_multiple_of(2)
                    && offset + header_size + name_bytes <= bytes_returned
                {
                    let name_slice =
                        &raw_bytes[offset + header_size..offset + header_size + name_bytes];
                    Some(
                        name_slice
                            .chunks_exact(2)
                            .map(|pair| u16::from_ne_bytes([pair[0], pair[1]]))
                            .collect(),
                    )
                } else {
                    None
                };
                let is_dot_entry = matches!(
                    units.as_deref(),
                    Some([0x002E]) | Some([0x002E, 0x002E])
                );
                if !is_dot_entry {
                    // Always charge the raw scan budget per directory entry BEFORE UTF-16
                    // decoding so names with unpaired UTF-16 surrogates cannot bypass the cap.
                    scanned += 1;
                    if scanned > max_scan {
                        truncated = true;
                        break;
                    }
                    if let Some(units) = units
                        && let Ok(name) = String::from_utf16(&units)
                        && is_lower_hex_64(&name)
                    {
                        names.push(name);
                    }
                }
                if entry.next_entry_offset == 0 {
                    break;
                }
                let next = entry.next_entry_offset as usize;
                if next < header_size || offset.saturating_add(next) > bytes_returned {
                    break;
                }
                offset += next;
            }
            if truncated {
                break;
            }
        }

        self.verify_unchanged(&[])?;
        names.sort();
        Ok((names, truncated))
    }

    fn open_child_dir(
        &self,
        ancestors: &[&VerifiedDir],
        child_name: &str,
        require_private_acl: Option<&Identity>,
    ) -> Result<Option<Self>> {
        if !is_single_component(child_name) {
            return Err(NativeError::new("unsafe_discovery"));
        }
        self.verify_unchanged(ancestors)?;
        let access = FILE_LIST_DIRECTORY
            | FILE_READ_ATTRIBUTES
            | SYNCHRONIZE
            | if require_private_acl.is_some() {
                READ_CONTROL
            } else {
                0
            };
        let handle = match nt_open_relative(
            &self.handle,
            child_name,
            access,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            FILE_OPEN_REPARSE_POINT | FILE_OPEN_FOR_BACKUP_INTENT | FILE_SYNCHRONOUS_IO_NONALERT,
        ) {
            Ok(handle) => handle,
            Err(STATUS_OBJECT_NAME_NOT_FOUND | STATUS_OBJECT_PATH_NOT_FOUND) => {
                self.verify_unchanged(ancestors)?;
                return Ok(None);
            }
            Err(STATUS_NOT_A_DIRECTORY | STATUS_REPARSE_POINT_ENCOUNTERED) => {
                return Err(NativeError::new("unsafe_discovery"));
            }
            Err(status) => {
                self.verify_unchanged(ancestors)?;
                let dos = unsafe { RtlNtStatusToDosError(status) };
                return Err(NativeError::from_win32("discovery_rejected", dos));
            }
        };
        let file = info(&handle, "discovery_rejected")?;
        if unsafe { GetFileType(handle.as_raw_handle()) } != FILE_TYPE_DISK
            || file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY == 0
            || file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
            || file.dwVolumeSerialNumber != self.volume_serial
            || (file.nFileIndexHigh == self.file_index_high
                && file.nFileIndexLow == self.file_index_low)
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        if let Some(own) = require_private_acl {
            verify_private_security(&handle, own, true)?;
        }
        let final_path = query_final_path(&handle, "unsafe_discovery")?;
        let norm_final_path =
            normcase(Path::new(&final_path)).map_err(|_| NativeError::new("unsafe_discovery"))?;
        let expected_final = child_final_path(&self.final_path, child_name);
        let expected_norm = normcase(Path::new(&expected_final))
            .map_err(|_| NativeError::new("unsafe_discovery"))?;
        if norm_final_path != expected_norm {
            return Err(NativeError::new("unsafe_discovery"));
        }
        self.verify_unchanged(ancestors)?;
        let file_id_128 = query_file_id_128(&handle);
        Ok(Some(Self {
            handle,
            final_path,
            norm_final_path,
            volume_serial: file.dwVolumeSerialNumber,
            file_index_high: file.nFileIndexHigh,
            file_index_low: file.nFileIndexLow,
            file_id_128,
        }))
    }

    fn read_private_file(
        &self,
        ancestors: &[&VerifiedDir],
        file_name: &str,
        own: &Identity,
        limit: usize,
    ) -> Result<crate::wire::Object> {
        let invalid = NativeError::new("invalid_discovery");
        if !is_single_component(file_name) {
            return Err(NativeError::new("unsafe_discovery"));
        }
        self.verify_unchanged(ancestors)?;
        let handle = match nt_open_relative(
            &self.handle,
            file_name,
            FILE_READ_DATA | FILE_READ_ATTRIBUTES | READ_CONTROL | SYNCHRONIZE,
            FILE_SHARE_READ,
            FILE_NON_DIRECTORY_FILE | FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT,
        ) {
            Ok(handle) => handle,
            Err(STATUS_OBJECT_NAME_NOT_FOUND | STATUS_OBJECT_PATH_NOT_FOUND) => {
                self.verify_unchanged(ancestors)?;
                return Err(NativeError::new("application_unavailable"));
            }
            Err(STATUS_FILE_IS_A_DIRECTORY | STATUS_REPARSE_POINT_ENCOUNTERED) => {
                return Err(NativeError::new("unsafe_discovery"));
            }
            Err(status) => {
                self.verify_unchanged(ancestors)?;
                let dos = unsafe { RtlNtStatusToDosError(status) };
                return Err(NativeError::from_win32("discovery_rejected", dos));
            }
        };
        let file_info = info(&handle, "discovery_rejected")?;
        if unsafe { GetFileType(handle.as_raw_handle()) } != FILE_TYPE_DISK
            || file_info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0
            || file_info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY != 0
            || file_info.nNumberOfLinks != 1
            || file_info.dwVolumeSerialNumber != self.volume_serial
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        verify_private_security(&handle, own, false)?;
        let actual_final = query_final_path(&handle, "unsafe_discovery")?;
        let actual_norm =
            normcase(Path::new(&actual_final)).map_err(|_| NativeError::new("unsafe_discovery"))?;
        let expected_final = child_final_path(&self.final_path, file_name);
        let expected_norm = normcase(Path::new(&expected_final))
            .map_err(|_| NativeError::new("unsafe_discovery"))?;
        if actual_norm != expected_norm {
            return Err(NativeError::new("unsafe_discovery"));
        }
        self.verify_unchanged(ancestors)?;
        let mut file = File::from(handle);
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
        self.verify_unchanged(ancestors)?;
        decode(&bytes, limit).map_err(|_| invalid)
    }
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
    let file_name = path
        .file_name()
        .and_then(|name| name.to_str())
        .filter(|name| is_single_component(name))
        .ok_or(invalid)?;
    let directory = VerifiedDir::open_private_dir(parent, own)?;
    directory.read_private_file(&[], file_name, own, limit)
}

fn parse_and_verify_discovery(
    mut record: crate::wire::Object,
    expected_executable: Option<&Path>,
    own: &Identity,
) -> Result<Discovery> {
    let invalid = NativeError::new("invalid_discovery");
    if let Some(expected) = expected_executable
        && !absolute_file_path(expected)
    {
        return Err(invalid);
    }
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

pub fn discover(path: &Path, expected_executable: &Path, own: &Identity) -> Result<Discovery> {
    let record = read_private_record(path, own, DISCOVERY_LIMIT)?;
    parse_and_verify_discovery(record, Some(expected_executable), own)
}

pub fn discover_resolved(target: &ResolvedTarget, own: &Identity) -> Result<Discovery> {
    if let Some(rb) = &target.root_binding {
        if rb.session != own.session {
            return Err(NativeError::new("identity_rejected"));
        }
        let root_dir = VerifiedDir::open_root(&rb.root_path)?
            .ok_or_else(|| NativeError::new("application_unavailable"))?;
        if let Some(expected_root) = &rb.root_identity
            && !root_dir.matches_binding(expected_root)
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        let target_dir = root_dir
            .open_child_dir(&[], &rb.target_hash, None)?
            .ok_or_else(|| NativeError::new("application_unavailable"))?;
        let sessions_dir = target_dir
            .open_child_dir(&[&root_dir], "sessions", None)?
            .ok_or_else(|| NativeError::new("application_unavailable"))?;
        let session_str = own.session.to_string();
        let session_dir = sessions_dir
            .open_child_dir(&[&root_dir, &target_dir], &session_str, Some(own))?
            .ok_or_else(|| NativeError::new("application_unavailable"))?;
        if let Some(expected_parent) = &target.parent_binding
            && !session_dir.matches_binding(expected_parent)
        {
            return Err(NativeError::new("unsafe_discovery"));
        }
        let record = session_dir.read_private_file(
            &[&root_dir, &target_dir, &sessions_dir],
            "instance.json",
            own,
            DISCOVERY_LIMIT,
        )?;
        let expected_instance_norm =
            expected_verbatim_normcase(&target.discovery_path, "unsafe_discovery")?;
        let actual_instance_final = child_final_path(&session_dir.final_path, "instance.json");
        let actual_instance_norm = normcase(Path::new(&actual_instance_final))
            .map_err(|_| NativeError::new("unsafe_discovery"))?;
        if expected_instance_norm != actual_instance_norm {
            return Err(NativeError::new("unsafe_discovery"));
        }
        let disc = parse_and_verify_discovery(record, Some(&target.executable), own)?;
        if target_v2_hash(&disc.server.executable).as_deref() != Ok(rb.target_hash.as_str()) {
            return Err(NativeError::new("hash_mismatch"));
        }
        root_dir.verify_unchanged(&[])?;
        return Ok(disc);
    }

    let invalid = NativeError::new("invalid_discovery");
    if !absolute_file_path(&target.discovery_path) {
        return Err(invalid);
    }
    let parent = target.discovery_path.parent().ok_or(invalid)?;
    let file_name = target
        .discovery_path
        .file_name()
        .and_then(|name| name.to_str())
        .filter(|name| is_single_component(name))
        .ok_or(invalid)?;
    let parent_dir = VerifiedDir::open_private_dir(parent, own)?;
    if let Some(expected_parent) = &target.parent_binding
        && !parent_dir.matches_binding(expected_parent)
    {
        return Err(NativeError::new("unsafe_discovery"));
    }
    let record = parent_dir.read_private_file(&[], file_name, own, DISCOVERY_LIMIT)?;
    parse_and_verify_discovery(record, Some(&target.executable), own)
}

fn is_lower_hex_64(name: &str) -> bool {
    name.len() == 64
        && name
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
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
    enumerate_default_targets_with_hook(root_override, own, |_| {})
}

fn enumerate_default_targets_with_hook(
    root_override: Option<&Path>,
    own: &Identity,
    after_root_open: impl FnOnce(&Path),
) -> Result<(Vec<TargetCandidate>, bool)> {
    let root = match root_override {
        Some(path) => path.to_path_buf(),
        None => default_targets_root()?,
    };
    let Some(root_dir) = VerifiedDir::open_root(&root)? else {
        return Ok((Vec::new(), false));
    };
    after_root_open(&root);
    let (names, mut truncated) = root_dir.list_hex_children(MAX_ROOT_SCAN_ENTRIES)?;
    let root_binding_id = root_dir.binding();
    let session_str = own.session.to_string();

    let mut candidates = Vec::new();
    for dir_name in names {
        let target_dir_path = root.join(&dir_name);
        let target_dir = match root_dir.open_child_dir(&[], &dir_name, None) {
            Ok(None) => continue,
            Ok(Some(dir)) => dir,
            Err(err) => {
                root_dir.verify_unchanged(&[])?;
                if candidates.len() >= MAX_ENUMERATED_TARGETS {
                    truncated = true;
                    break;
                }
                candidates.push(TargetCandidate {
                    target_id: fallback_target_id("default_root", &target_dir_path),
                    source: "default_root",
                    credential_mode: CredentialMode::PersistentV2,
                    status: error_candidate_status(err.code),
                    operable: false,
                    discovery_path: target_dir_path,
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
        };
        let sessions_dir_path = target_dir_path.join("sessions");
        let sessions_dir = match target_dir.open_child_dir(&[&root_dir], "sessions", None) {
            Ok(None) => continue,
            Ok(Some(dir)) => dir,
            Err(err) => {
                root_dir.verify_unchanged(&[])?;
                if candidates.len() >= MAX_ENUMERATED_TARGETS {
                    truncated = true;
                    break;
                }
                candidates.push(TargetCandidate {
                    target_id: fallback_target_id("default_root", &sessions_dir_path),
                    source: "default_root",
                    credential_mode: CredentialMode::PersistentV2,
                    status: error_candidate_status(err.code),
                    operable: false,
                    discovery_path: sessions_dir_path,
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
        };
        let session_dir_path = sessions_dir_path.join(&session_str);
        let session_dir =
            match sessions_dir.open_child_dir(&[&root_dir, &target_dir], &session_str, Some(own)) {
                Ok(None) => continue,
                Ok(Some(dir)) => dir,
                Err(err) => {
                    root_dir.verify_unchanged(&[])?;
                    if candidates.len() >= MAX_ENUMERATED_TARGETS {
                        truncated = true;
                        break;
                    }
                    candidates.push(TargetCandidate {
                        target_id: fallback_target_id("default_root", &session_dir_path),
                        source: "default_root",
                        credential_mode: CredentialMode::PersistentV2,
                        status: error_candidate_status(err.code),
                        operable: false,
                        discovery_path: session_dir_path,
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
            };
        let instance_path = session_dir_path.join("instance.json");
        let record_result = session_dir.read_private_file(
            &[&root_dir, &target_dir, &sessions_dir],
            "instance.json",
            own,
            DISCOVERY_LIMIT,
        );
        let disc_result = record_result.and_then(|record| parse_and_verify_discovery(record, None, own));
        match disc_result {
            Ok(disc) => {
                root_dir.verify_unchanged(&[])?;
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
                    root_binding: Some(RootBinding {
                        root_path: root.clone(),
                        root_identity: Some(root_binding_id.clone()),
                        target_hash: dir_name.clone(),
                        session: own.session,
                    }),
                    parent_binding: Some(session_dir.binding()),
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
            Err(err) if err.code == "application_unavailable" => {
                root_dir.verify_unchanged(&[])?;
                continue;
            }
            Err(err) => {
                root_dir.verify_unchanged(&[])?;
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
    root_dir.verify_unchanged(&[])?;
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
    let parent = discovery_file
        .parent()
        .ok_or_else(|| NativeError::new("invalid_discovery"))?;
    let parent_dir = VerifiedDir::open_private_dir(parent, own)?;
    let record = parent_dir.read_private_file(&[], "instance.json", own, DISCOVERY_LIMIT)?;
    let disc = parse_and_verify_discovery(record, expected_executable, own)?;
    let credential_mode =
        classify_credential_mode(discovery_file, &disc.server.executable, own.session);
    let (root_binding, parent_binding) = if credential_mode == CredentialMode::PersistentV2 {
        let default_root = default_targets_root()?;
        let expected_hash = target_v2_hash(&disc.server.executable)?;
        let root_dir = VerifiedDir::open_root(&default_root)?
            .ok_or_else(|| NativeError::new("unsafe_discovery"))?;
        let target_dir = root_dir
            .open_child_dir(&[], &expected_hash, None)?
            .ok_or_else(|| NativeError::new("unsafe_discovery"))?;
        let sessions_dir = target_dir
            .open_child_dir(&[&root_dir], "sessions", None)?
            .ok_or_else(|| NativeError::new("unsafe_discovery"))?;
        let session_dir = sessions_dir
            .open_child_dir(&[&root_dir, &target_dir], &own.session.to_string(), Some(own))?
            .ok_or_else(|| NativeError::new("unsafe_discovery"))?;
        if !session_dir.matches_binding(&parent_dir.binding()) {
            return Err(NativeError::new("unsafe_discovery"));
        }
        (
            Some(RootBinding {
                root_path: default_root,
                root_identity: Some(root_dir.binding()),
                target_hash: expected_hash,
                session: own.session,
            }),
            Some(session_dir.binding()),
        )
    } else {
        (None, Some(parent_dir.binding()))
    };
    let resolved = ResolvedTarget {
        executable: disc.server.executable.clone(),
        discovery_path: discovery_file.to_path_buf(),
        credential_mode,
        root_binding,
        parent_binding,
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
    match discover_resolved(target, own) {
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
    use std::fs;

    use super::*;
    use crate::native::own_identity;

    fn format_sid(bytes: &[u8]) -> String {
        assert!(bytes.len() >= 8);
        let rev = bytes[0];
        let sub_count = usize::from(bytes[1]);
        assert_eq!(bytes.len(), 8 + sub_count * 4);
        let mut auth = 0u64;
        for &b in &bytes[2..8] {
            auth = (auth << 8) | u64::from(b);
        }
        let mut out = format!("S-{rev}-{auth}");
        for chunk in bytes[8..].chunks_exact(4) {
            let sub = u32::from_le_bytes([chunk[0], chunk[1], chunk[2], chunk[3]]);
            out.push('-');
            out.push_str(&sub.to_string());
        }
        out
    }

    fn write_private_live_record(session_dir: &Path, own: &Identity, instance_hex: &str) -> PathBuf {
        fs::create_dir_all(session_dir).unwrap();
        let sid = format_sid(own.user_sid());
        let grant_dir = format!("*{sid}:(OI)(CI)F");
        let output = std::process::Command::new("icacls")
            .arg(session_dir)
            .args(["/inheritance:r", "/grant:r", &grant_dir, "/Q"])
            .output()
            .unwrap();
        assert!(output.status.success());

        let instance_path = session_dir.join("instance.json");
        let payload = json!({
            "version": 1,
            "instance": instance_hex,
            "pipe": format!("{PIPE_PREFIX}{instance_hex}"),
            "pid": own.stamp.pid.get().to_string(),
            "created": own.stamp.created.get().to_string(),
            "session": own.session.to_string(),
            "executable": own.executable.to_string_lossy(),
        });
        fs::write(&instance_path, serde_json::to_vec(&payload).unwrap()).unwrap();
        let grant_file = format!("*{sid}:F");
        let output = std::process::Command::new("icacls")
            .arg(&instance_path)
            .args(["/inheritance:r", "/grant:r", &grant_file, "/Q"])
            .output()
            .unwrap();
        assert!(output.status.success());
        instance_path
    }

    fn make_junction(link: &Path, target: &Path) {
        let output = std::process::Command::new("cmd")
            .args([
                "/c",
                "mklink",
                "/J",
                &link.to_string_lossy(),
                &target.to_string_lossy(),
            ])
            .output()
            .unwrap();
        assert!(output.status.success());
    }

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

    #[test]
    fn handle_bound_discovery_rejects_dynamic_directory_identity_changes() {
        let own = own_identity().unwrap();
        let exe_hash = target_v2_hash(&own.executable).unwrap();
        let mut nonce = [0u8; 8];
        getrandom::fill(&mut nonce).unwrap();
        let base = std::env::temp_dir().join(format!("qkm-dir-bind-test-{}", lower_hex(&nonce)));
        fs::create_dir_all(&base).unwrap();

        struct Cleanup(PathBuf);
        impl Drop for Cleanup {
            fn drop(&mut self) {
                let _ = fs::remove_dir_all(&self.0);
            }
        }
        let _cleanup = Cleanup(base.clone());

        // 1. VerifiedDir omits FILE_SHARE_DELETE so renaming the active root fails while held.
        let lock_root = base.join("lock-root");
        fs::create_dir_all(&lock_root).unwrap();
        let held = VerifiedDir::open_root(&lock_root).unwrap().unwrap();
        assert!(fs::rename(&lock_root, base.join("lock-root-moved")).is_err());
        drop(held);

        // 2. Static ancestor junction above root is rejected with unsafe_discovery even when
        //    the leaf directory itself is a real non-reparse directory with valid private data.
        let real_ancestor = base.join("real-ancestor");
        let real_session = real_ancestor
            .join("targets-v2")
            .join(&exe_hash)
            .join("sessions")
            .join(own.session.to_string());
        write_private_live_record(&real_session, &own, &"1".repeat(32));
        let ancestor_link = base.join("ancestor-link");
        make_junction(&ancestor_link, &real_ancestor);
        let err = enumerate_default_targets(Some(&ancestor_link.join("targets-v2")), &own)
            .unwrap_err();
        assert_eq!(err.code, "unsafe_discovery");

        // 3. While root_dir is held open during enumeration:
        //    (a) NTFS actively blocks renaming both root and its ancestor directory;
        //    (b) dynamically swapping <hash> for a junction to an outside decoy with a valid
        //        private live record is rejected with unsafe_discovery (never followed).
        let holder = base.join("holder");
        let holder_root = holder.join("targets-v2");
        let holder_hash_dir = holder_root.join(&exe_hash);
        let holder_session = holder_hash_dir
            .join("sessions")
            .join(own.session.to_string());
        write_private_live_record(&holder_session, &own, &"2".repeat(32));

        let decoy = base.join("decoy");
        let decoy_hash_dir = decoy.join(&exe_hash);
        let decoy_session = decoy_hash_dir
            .join("sessions")
            .join(own.session.to_string());
        write_private_live_record(&decoy_session, &own, &"3".repeat(32));

        let holder_moved = base.join("holder-moved");
        let hash_moved = base.join("hash-moved");
        let (cands_dyn, trunc_dyn) =
            enumerate_default_targets_with_hook(Some(&holder_root), &own, |opened_root| {
                // Ancestor & root renames are actively denied while VerifiedDir holds the handle.
                assert!(fs::rename(&holder, &holder_moved).is_err());
                assert!(fs::rename(opened_root, base.join("opened-root-moved")).is_err());
                // Swap the child <hash> directory for a junction pointing to the valid decoy.
                fs::rename(&holder_hash_dir, &hash_moved).unwrap();
                make_junction(&holder_hash_dir, &decoy_hash_dir);
            })
            .unwrap();
        assert!(!trunc_dyn);
        assert_eq!(cands_dyn.len(), 1);
        assert!(!cands_dyn[0].operable);
        assert_eq!(cands_dyn[0].status, "unsafe");
        assert_eq!(cands_dyn[0].failure_reason, Some("unsafe_discovery"));
        assert!(cands_dyn[0].resolved.is_none());

        // 4. Cached ResolvedTarget re-verifies root and session directory identity on reuse:
        //    swapping the root directory for another directory with a valid live record is rejected.
        let root_a = base.join("root-a");
        let root_a_session = root_a
            .join(&exe_hash)
            .join("sessions")
            .join(own.session.to_string());
        write_private_live_record(&root_a_session, &own, &"4".repeat(32));

        let root_b = base.join("root-b");
        let root_b_session = root_b
            .join(&exe_hash)
            .join("sessions")
            .join(own.session.to_string());
        write_private_live_record(&root_b_session, &own, &"5".repeat(32));

        let (cands, truncated) = enumerate_default_targets(Some(&root_a), &own).unwrap();
        assert!(!truncated);
        assert_eq!(cands.len(), 1);
        assert!(cands[0].operable);
        let cached = cands[0].resolved.clone().unwrap();
        assert!(cached.root_binding.is_some());
        assert!(cached.parent_binding.is_some());
        assert_eq!(
            lower_hex(&discover_resolved(&cached, &own).unwrap().instance),
            "4".repeat(32)
        );

        let root_a_moved = base.join("root-a-moved");
        fs::rename(&root_a, &root_a_moved).unwrap();
        fs::rename(&root_b, &root_a).unwrap();
        assert_eq!(
            discover_resolved(&cached, &own).err().unwrap().code,
            "unsafe_discovery"
        );
        let reinspected = inspect_resolved_target(&cached, "default_root", &own);
        assert!(!reinspected.operable);
        assert_eq!(reinspected.status, "unsafe");
        assert_eq!(reinspected.failure_reason, Some("unsafe_discovery"));

        // 5. Swapping only the session directory under the same root is also rejected on reuse.
        fs::rename(&root_a, &root_b).unwrap();
        fs::rename(&root_a_moved, &root_a).unwrap();
        assert!(discover_resolved(&cached, &own).is_ok());
        let sessions_parent = root_a.join(&exe_hash).join("sessions");
        let moved_session = sessions_parent.join("moved-session");
        fs::rename(&root_a_session, &moved_session).unwrap();
        write_private_live_record(&root_a_session, &own, &"6".repeat(32));
        assert_eq!(
            discover_resolved(&cached, &own).err().unwrap().code,
            "unsafe_discovery"
        );

        // 6. LegacyV1 imported target binds its private parent directory and rejects parent swap.
        let legacy_a = base.join("legacy-a");
        let legacy_a_file = write_private_live_record(&legacy_a, &own, &"7".repeat(32));
        let legacy_b = base.join("legacy-b");
        write_private_live_record(&legacy_b, &own, &"8".repeat(32));
        let imported = inspect_imported_target(&legacy_a_file, None, &own).unwrap();
        assert!(imported.operable);
        let cached_legacy = imported.resolved.unwrap();
        assert!(cached_legacy.root_binding.is_none());
        assert!(cached_legacy.parent_binding.is_some());
        assert_eq!(
            lower_hex(&discover_resolved(&cached_legacy, &own).unwrap().instance),
            "7".repeat(32)
        );
        let legacy_a_moved = base.join("legacy-a-moved");
        fs::rename(&legacy_a, &legacy_a_moved).unwrap();
        fs::rename(&legacy_b, &legacy_a).unwrap();
        assert_eq!(
            discover_resolved(&cached_legacy, &own).err().unwrap().code,
            "unsafe_discovery"
        );
    }

    #[test]
    fn raw_scan_budget_counts_non_utf8_surrogate_filenames_and_sets_truncated() {
        let own = own_identity().unwrap();
        let mut nonce = [0u8; 8];
        getrandom::fill(&mut nonce).unwrap();
        let base =
            std::env::temp_dir().join(format!("qkm-surrogate-budget-{}", lower_hex(&nonce)));
        fs::create_dir_all(&base).unwrap();

        struct Cleanup(PathBuf);
        impl Drop for Cleanup {
            fn drop(&mut self) {
                let _ = fs::remove_dir_all(&self.0);
            }
        }
        let _cleanup = Cleanup(base.clone());

        // Create 515 files whose UTF-16 names contain an unpaired high surrogate (0xD800),
        // which Windows NTFS accepts natively but String::from_utf16 rejects.
        for i in 0..(MAX_ROOT_SCAN_ENTRIES + 3) {
            let mut units: Vec<u16> = format!("surr_{i:04}_").encode_utf16().collect();
            units.push(0xD800);
            let name = OsString::from_wide(&units);
            let path = base.join(name);
            File::create(&path).unwrap();
        }

        let (cands, truncated) = enumerate_default_targets(Some(&base), &own).unwrap();
        assert!(truncated, "unpaired-surrogate entries must still exhaust the 512 raw scan budget");
        assert!(cands.is_empty());
    }
}
