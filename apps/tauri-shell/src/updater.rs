use semver::Version;
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use std::ffi::c_void;
use std::fs::{self, File, OpenOptions};
use std::io::{Read, Write};
use std::os::windows::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{SystemTime, UNIX_EPOCH};
use tauri::{AppHandle, Emitter};
use url::Url;

pub const REPO_OWNER: &str = "Daylight2k";
pub const REPO_NAME: &str = "OpenMapper";
pub const CHECKSUM_FILENAME: &str = "SHA256SUMS.txt";
const CREATE_NO_WINDOW: u32 = 0x0800_0000;
const METADATA_TIMEOUT_MS: i32 = 15_000;
const DOWNLOAD_TIMEOUT_MS: i32 = 60_000;
const SHUTDOWN_TIMEOUT_SECS: u32 = 30;
const INSTALLER_TIMEOUT_SECS: u32 = 900;

// ---- WinHTTP FFI (zero external TLS crate bloat; uses Windows native TLS & proxy) ----
type HInternet = *mut c_void;
const WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY: u32 = 4;
const WINHTTP_FLAG_SECURE: u32 = 0x0080_0000;
const WINHTTP_QUERY_STATUS_CODE: u32 = 19;
const WINHTTP_QUERY_CONTENT_LENGTH: u32 = 5;
const WINHTTP_QUERY_FLAG_NUMBER: u32 = 0x2000_0000;

#[link(name = "winhttp")]
extern "system" {
    fn WinHttpOpen(
        user_agent: *const u16,
        access_type: u32,
        proxy_name: *const u16,
        proxy_bypass: *const u16,
        flags: u32,
    ) -> HInternet;
    fn WinHttpSetTimeouts(
        handle: HInternet,
        resolve_timeout: i32,
        connect_timeout: i32,
        send_timeout: i32,
        receive_timeout: i32,
    ) -> i32;
    fn WinHttpConnect(
        session: HInternet,
        server_name: *const u16,
        server_port: u16,
        reserved: u32,
    ) -> HInternet;
    fn WinHttpOpenRequest(
        connect: HInternet,
        verb: *const u16,
        object_name: *const u16,
        version: *const u16,
        referrer: *const u16,
        accept_types: *const *const u16,
        flags: u32,
    ) -> HInternet;
    fn WinHttpAddRequestHeaders(
        request: HInternet,
        headers: *const u16,
        headers_len: u32,
        modifiers: u32,
    ) -> i32;
    fn WinHttpSendRequest(
        request: HInternet,
        headers: *const u16,
        headers_len: u32,
        optional: *mut c_void,
        optional_len: u32,
        total_len: u32,
        context: usize,
    ) -> i32;
    fn WinHttpReceiveResponse(request: HInternet, reserved: *mut c_void) -> i32;
    fn WinHttpQueryHeaders(
        request: HInternet,
        info_level: u32,
        name: *const u16,
        buffer: *mut c_void,
        buffer_len: *mut u32,
        index: *mut u32,
    ) -> i32;
    fn WinHttpReadData(
        request: HInternet,
        buffer: *mut c_void,
        bytes_to_read: u32,
        bytes_read: *mut u32,
    ) -> i32;
    fn WinHttpCloseHandle(handle: HInternet) -> i32;
}

struct WinHttpHandle(HInternet);
impl Drop for WinHttpHandle {
    fn drop(&mut self) {
        if !self.0.is_null() {
            unsafe {
                WinHttpCloseHandle(self.0);
            }
        }
    }
}

fn to_wide_null(s: &str) -> Vec<u16> {
    s.encode_utf16().chain(std::iter::once(0)).collect()
}

// ---- Public DTOs ----

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct UpdateCheckResult {
    pub session_id: String,
    pub current_version: String,
    pub latest_version: String,
    pub tag_name: String,
    pub has_update: bool,
    pub release_url: String,
    pub release_notes: String,
    pub installer_name: Option<String>,
    pub installer_size_bytes: Option<u64>,
    pub has_checksum_manifest: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct UpdateProgressEvent {
    pub session_id: String,
    pub stage: String,
    pub downloaded_bytes: u64,
    pub total_bytes: Option<u64>,
    pub percent: Option<f64>,
    pub message: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct VerifiedUpdateSummary {
    pub session_id: String,
    pub tag_name: String,
    pub latest_version: String,
    pub installer_name: String,
    pub sha256: String,
    pub verified: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct PostUpdateVerification {
    pub status: String, // "none" | "verified" | "mismatch" | "cancelled" | "failed"
    pub expected_version: String,
    pub running_version: String,
    pub exit_code: Option<i32>,
    pub message: String,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum InstallerOutcome {
    Success,
    CancelledByUser,
    Failed(i32),
}

// ---- Pure Validated Logic (Unit Tested) ----

pub fn parse_semver_strict(raw: &str) -> Result<Version, String> {
    let trimmed = raw.trim();
    if trimmed.is_empty() {
        return Err("Version string is empty.".to_string());
    }
    let without_v = trimmed
        .strip_prefix('v')
        .or_else(|| trimmed.strip_prefix('V'))
        .unwrap_or(trimmed);
    Version::parse(without_v).map_err(|e| format!("Invalid SemVer '{raw}': {e}"))
}

pub fn is_newer_semver(latest_raw: &str, current_raw: &str) -> Result<bool, String> {
    let latest = parse_semver_strict(latest_raw)?;
    let current = parse_semver_strict(current_raw)?;
    Ok(latest.cmp_precedence(&current) == std::cmp::Ordering::Greater)
}

pub fn expected_installer_filename(tag: &str) -> String {
    format!("OpenMapper-{tag}-windows-x64-setup.exe")
}

pub fn validate_installer_filename(filename: &str, tag: &str) -> Result<(), String> {
    if filename.contains('/') || filename.contains('\\') || filename.contains("..") {
        return Err(format!("Unsafe filename rejected: {filename}"));
    }
    let expected = expected_installer_filename(tag);
    if filename != expected {
        return Err(format!(
            "Installer filename '{filename}' does not match expected release artifact '{expected}'."
        ));
    }
    Ok(())
}

pub fn validate_github_release_url(
    raw_url: &str,
    expected_tag: &str,
    expected_filename: &str,
) -> Result<Url, String> {
    let parsed = Url::parse(raw_url).map_err(|e| format!("Invalid URL: {e}"))?;

    if parsed.scheme() != "https" {
        return Err(format!("Only HTTPS URLs are allowed (got '{}').", parsed.scheme()));
    }
    if !parsed.username().is_empty() || parsed.password().is_some() {
        return Err("URLs with embedded userinfo are rejected.".to_string());
    }
    if parsed.port().is_some() {
        return Err("URLs with explicit non-default ports are rejected.".to_string());
    }
    if parsed.host_str() != Some("github.com") {
        return Err(format!(
            "Unexpected host '{}' (expected 'github.com').",
            parsed.host_str().unwrap_or("")
        ));
    }

    let expected_path = format!(
        "/{REPO_OWNER}/{REPO_NAME}/releases/download/{expected_tag}/{expected_filename}"
    );
    if parsed.path() != expected_path {
        return Err(format!(
            "URL path '{}' does not match expected release asset path '{expected_path}'.",
            parsed.path()
        ));
    }
    Ok(parsed)
}

pub fn parse_sha256_manifest(manifest: &str, expected_filename: &str) -> Result<String, String> {
    for raw_line in manifest.lines() {
        let line = raw_line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        // Standard format: "<64-hex>  <filename>" or "<64-hex> *<filename>"
        let mut parts = line.splitn(2, |c: char| c.is_whitespace());
        let hash_part = parts.next().unwrap_or("").trim();
        let file_part = parts
            .next()
            .unwrap_or("")
            .trim()
            .trim_start_matches('*');

        if file_part == expected_filename {
            if hash_part.len() != 64 || !hash_part.bytes().all(|b| b.is_ascii_hexdigit()) {
                return Err(format!(
                    "Malformed SHA-256 entry for '{expected_filename}' in {CHECKSUM_FILENAME}."
                ));
            }
            return Ok(hash_part.to_ascii_lowercase());
        }
    }
    Err(format!(
        "Checksum entry for '{expected_filename}' not found in {CHECKSUM_FILENAME}."
    ))
}

pub fn compute_file_sha256(path: &Path) -> Result<String, String> {
    let mut file = File::open(path).map_err(|e| format!("Failed to open file for hashing: {e}"))?;
    let mut hasher = Sha256::new();
    let mut buf = [0u8; 64 * 1024];
    loop {
        let n = file
            .read(&mut buf)
            .map_err(|e| format!("Failed reading file for hashing: {e}"))?;
        if n == 0 {
            break;
        }
        hasher.update(&buf[..n]);
    }
    let digest = hasher.finalize();
    Ok(digest.iter().map(|b| format!("{b:02x}")).collect())
}

pub fn verify_file_sha256(path: &Path, expected_hex: &str) -> Result<String, String> {
    if expected_hex.len() != 64 || !expected_hex.bytes().all(|b| b.is_ascii_hexdigit()) {
        return Err("Expected SHA-256 hash is malformed.".to_string());
    }
    let actual = compute_file_sha256(path)?;
    let expected_lower = expected_hex.to_ascii_lowercase();
    // Constant-time equality over equal-length 64-byte ASCII hex strings
    let mut diff = 0u8;
    for (a, b) in actual.bytes().zip(expected_lower.bytes()) {
        diff |= a ^ b;
    }
    if diff != 0 {
        return Err(format!(
            "SHA-256 mismatch: expected {expected_lower}, got {actual}."
        ));
    }
    Ok(actual)
}

/// Official NSIS installer exit codes:
/// 0 = Success, 2 = Cancelled by user, 1/other = Failure.
pub fn classify_nsis_exit_code(code: i32) -> InstallerOutcome {
    match code {
        0 => InstallerOutcome::Success,
        2 => InstallerOutcome::CancelledByUser,
        other => InstallerOutcome::Failed(other),
    }
}

pub fn build_install_helper_script(
    parent_pid: u32,
    installer_path: &Path,
    session_dir: &Path,
    expected_version: &str,
    app_exe_path: &Path,
    receipt_path: &Path,
    log_path: &Path,
) -> String {
    let esc = |p: &Path| p.to_string_lossy().replace('\'', "''");
    let inst = esc(installer_path);
    let sdir = esc(session_dir);
    let app_exe = esc(app_exe_path);
    let receipt = esc(receipt_path);
    let log = esc(log_path);
    let ver = expected_version.replace('\'', "''");

    format!(
        r#"$ErrorActionPreference = 'Stop'
$logFile = '{log}'
function Write-UpdLog([string]$msg) {{
    $ts = (Get-Date).ToUniversalTime().ToString('o')
    Add-Content -LiteralPath $logFile -Value "[$ts] [helper] $msg" -ErrorAction SilentlyContinue
}}
function Write-Receipt([string]$status, [int]$exitCode, [string]$msg) {{
    $dir = Split-Path -Parent '{receipt}'
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    $obj = @{{ status = $status; expected_version = '{ver}'; exit_code = $exitCode; message = $msg }}
    $obj | ConvertTo-Json | Set-Content -LiteralPath '{receipt}' -Encoding utf8
}}

Write-UpdLog "Waiting for OpenMapper PID {parent_pid} to exit (timeout {SHUTDOWN_TIMEOUT_SECS}s)..."
try {{
    Wait-Process -Id {parent_pid} -Timeout {SHUTDOWN_TIMEOUT_SECS} -ErrorAction SilentlyContinue
}} catch {{
    Write-UpdLog "SHUTDOWN_TIMEOUT: OpenMapper PID {parent_pid} did not exit within {SHUTDOWN_TIMEOUT_SECS}s."
    Write-Receipt 'failed' -1 'Application did not shut down cleanly in time. Verified installer kept for retry.'
    exit 10
}}

if (Get-Process -Id {parent_pid} -ErrorAction SilentlyContinue) {{
    Write-UpdLog "SHUTDOWN_TIMEOUT: Process {parent_pid} still running."
    Write-Receipt 'failed' -1 'Application still running after shutdown timeout. Installer not launched.'
    exit 10
}}

Write-UpdLog "App exited cleanly. Launching verified NSIS installer..."
try {{
    $proc = Start-Process -FilePath '{inst}' -PassThru
}} catch {{
    Write-UpdLog "INSTALLER_LAUNCH_FAILED: $($_.Exception.Message)"
    Write-Receipt 'failed' -2 'Failed to launch installer executable.'
    exit 11
}}

$finished = $proc.WaitForExit({INSTALLER_TIMEOUT_SECS} * 1000)
if (-not $finished) {{
    Write-UpdLog "INSTALLER_TIMEOUT after {INSTALLER_TIMEOUT_SECS}s."
    Write-Receipt 'failed' -3 'Installer timed out. Verified installer kept for manual retry.'
    exit 12
}}

$code = $proc.ExitCode
Write-UpdLog "NSIS installer exited with code=$code"

if ($code -eq 0) {{
    Write-Receipt 'installed' 0 'Installer completed successfully.'
    Start-Sleep -Milliseconds 300
    Remove-Item -LiteralPath '{inst}' -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath '{sdir}' -Recurse -Force -ErrorAction SilentlyContinue
    Write-UpdLog "Cleaned up session temp directory."
    $alreadyRunning = Get-Process -Name 'openmapper-shell' -ErrorAction SilentlyContinue
    if (-not $alreadyRunning -and (Test-Path -LiteralPath '{app_exe}')) {{
        Write-UpdLog "Relaunching updated OpenMapper..."
        Start-Process -FilePath '{app_exe}'
    }}
}} elseif ($code -eq 2) {{
    Write-Receipt 'cancelled' 2 'Update installation was cancelled by user. Verified installer kept.'
    Write-UpdLog "User cancelled installation; keeping verified installer."
}} else {{
    Write-Receipt 'failed' $code "Installer failed with exit code $code. Verified installer kept."
    Write-UpdLog "Installation failed (exit code $code); keeping verified installer."
}}
"#
    )
}

// ---- Structured Updater Logging ----

fn updater_log_path() -> PathBuf {
    let base = std::env::var_os("LOCALAPPDATA")
        .map(PathBuf::from)
        .unwrap_or_else(std::env::temp_dir);
    base.join("OpenMapper").join("logs").join("updater.log")
}

fn update_receipt_path() -> PathBuf {
    let base = std::env::var_os("APPDATA")
        .map(PathBuf::from)
        .unwrap_or_else(std::env::temp_dir);
    base.join("OpenMapper").join("last_update_result.json")
}

fn log_updater(session_id: &str, msg: &str) {
    let path = updater_log_path();
    if let Some(parent) = path.parent() {
        let _ = fs::create_dir_all(parent);
    }
    let ts = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);
    if let Ok(mut f) = OpenOptions::new().create(true).append(true).open(&path) {
        let _ = writeln!(f, "[{ts}] [{session_id}] {msg}");
    }
}

// ---- WinHTTP Streaming GET ----

fn winhttp_get_to_writer<W: Write, F>(
    raw_url: &str,
    timeout_ms: i32,
    cancel_flag: Option<&AtomicBool>,
    mut writer: W,
    mut on_progress: F,
) -> Result<(u32, u64, Option<u64>), String>
where
    F: FnMut(u64, Option<u64>),
{
    let parsed = Url::parse(raw_url).map_err(|e| format!("Invalid URL: {e}"))?;
    if parsed.scheme() != "https" {
        return Err("Only HTTPS requests are permitted.".to_string());
    }
    let host = parsed.host_str().ok_or("URL missing host.")?;
    let mut object = parsed.path().to_string();
    if let Some(q) = parsed.query() {
        object.push('?');
        object.push_str(q);
    }

    let ua = to_wide_null("OpenMapper-Updater/1.0");
    let session = WinHttpHandle(unsafe {
        WinHttpOpen(
            ua.as_ptr(),
            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            std::ptr::null(),
            std::ptr::null(),
            0,
        )
    });
    if session.0.is_null() {
        return Err("WinHttpOpen failed.".to_string());
    }
    unsafe {
        WinHttpSetTimeouts(session.0, timeout_ms, timeout_ms, timeout_ms, timeout_ms);
    }

    let host_w = to_wide_null(host);
    let conn = WinHttpHandle(unsafe { WinHttpConnect(session.0, host_w.as_ptr(), 443, 0) });
    if conn.0.is_null() {
        return Err("WinHttpConnect failed.".to_string());
    }

    let verb_w = to_wide_null("GET");
    let obj_w = to_wide_null(&object);
    let req = WinHttpHandle(unsafe {
        WinHttpOpenRequest(
            conn.0,
            verb_w.as_ptr(),
            obj_w.as_ptr(),
            std::ptr::null(),
            std::ptr::null(),
            std::ptr::null(),
            WINHTTP_FLAG_SECURE,
        )
    });
    if req.0.is_null() {
        return Err("WinHttpOpenRequest failed.".to_string());
    }

    let headers = to_wide_null("Accept: application/vnd.github+json, application/octet-stream\r\n");
    unsafe {
        WinHttpAddRequestHeaders(req.0, headers.as_ptr(), u32::MAX, 0x2000_0000);
    }

    let sent = unsafe {
        WinHttpSendRequest(
            req.0,
            std::ptr::null(),
            0,
            std::ptr::null_mut(),
            0,
            0,
            0,
        )
    };
    if sent == 0 {
        return Err("Network request failed or timed out.".to_string());
    }

    if unsafe { WinHttpReceiveResponse(req.0, std::ptr::null_mut()) } == 0 {
        return Err("Failed receiving HTTP response (timeout or connection reset).".to_string());
    }

    let mut status_code: u32 = 0;
    let mut status_len: u32 = std::mem::size_of::<u32>() as u32;
    unsafe {
        WinHttpQueryHeaders(
            req.0,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            std::ptr::null(),
            (&mut status_code as *mut u32).cast::<c_void>(),
            &mut status_len,
            std::ptr::null_mut(),
        );
    }

    if status_code != 200 {
        return Err(format!("GitHub returned HTTP {status_code}."));
    }

    // Query Content-Length if provided
    let mut cl_buf = [0u16; 64];
    let mut cl_bytes: u32 = (cl_buf.len() * 2) as u32;
    let total_bytes: Option<u64> = unsafe {
        if WinHttpQueryHeaders(
            req.0,
            WINHTTP_QUERY_CONTENT_LENGTH,
            std::ptr::null(),
            cl_buf.as_mut_ptr().cast::<c_void>(),
            &mut cl_bytes,
            std::ptr::null_mut(),
        ) != 0
        {
            let chars = (cl_bytes as usize) / 2;
            String::from_utf16_lossy(&cl_buf[..chars])
                .trim()
                .parse::<u64>()
                .ok()
        } else {
            None
        }
    };

    let mut downloaded: u64 = 0;
    let mut chunk = vec![0u8; 64 * 1024];
    loop {
        if let Some(flag) = cancel_flag {
            if flag.load(Ordering::Acquire) {
                return Err("CANCELLED".to_string());
            }
        }
        let mut read_now: u32 = 0;
        let ok = unsafe {
            WinHttpReadData(
                req.0,
                chunk.as_mut_ptr().cast::<c_void>(),
                chunk.len() as u32,
                &mut read_now,
            )
        };
        if ok == 0 {
            return Err("Connection interrupted during download.".to_string());
        }
        if read_now == 0 {
            break;
        }
        writer
            .write_all(&chunk[..read_now as usize])
            .map_err(|e| format!("Failed writing update file: {e}"))?;
        downloaded += read_now as u64;
        on_progress(downloaded, total_bytes);
    }

    writer
        .flush()
        .map_err(|e| format!("Failed flushing update file: {e}"))?;
    Ok((status_code, downloaded, total_bytes))
}

// ---- Updater Session State ----

#[derive(Debug, Clone)]
struct PendingRelease {
    session_id: String,
    tag_name: String,
    latest_version: String,
    installer_name: String,
    installer_url: String,
    checksum_url: String,
    verified_installer_path: Option<PathBuf>,
    session_dir: Option<PathBuf>,
    verified_sha256: Option<String>,
}

pub struct UpdaterManager {
    next_seq: AtomicU64,
    busy: AtomicBool,
    cancel_flag: Arc<AtomicBool>,
    pending: Mutex<Option<PendingRelease>>,
}

#[derive(Deserialize)]
struct GitHubAsset {
    name: String,
    browser_download_url: String,
    size: u64,
}

#[derive(Deserialize)]
struct GitHubRelease {
    tag_name: String,
    html_url: String,
    body: Option<String>,
    assets: Vec<GitHubAsset>,
}

impl UpdaterManager {
    pub fn new() -> Arc<Self> {
        Arc::new(Self {
            next_seq: AtomicU64::new(1),
            busy: AtomicBool::new(false),
            cancel_flag: Arc::new(AtomicBool::new(false)),
            pending: Mutex::new(None),
        })
    }

    fn new_session_id(&self) -> String {
        let ts = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_secs())
            .unwrap_or(0);
        let seq = self.next_seq.fetch_add(1, Ordering::Relaxed);
        format!("upd-{ts}-{seq}")
    }

    pub fn cancel_active(&self) {
        self.cancel_flag.store(true, Ordering::Release);
    }

    pub fn check_for_updates(&self, current_version: &str) -> Result<UpdateCheckResult, String> {
        if self.busy.load(Ordering::Acquire) {
            return Err("Another update operation is already in progress.".to_string());
        }
        let session_id = self.new_session_id();
        log_updater(&session_id, "Checking latest GitHub Release metadata...");

        let api_url = format!("https://api.github.com/repos/{REPO_OWNER}/{REPO_NAME}/releases/latest");
        let mut body_bytes = Vec::new();
        let (status, _, _) =
            winhttp_get_to_writer(&api_url, METADATA_TIMEOUT_MS, None, &mut body_bytes, |_, _| {})?;
        log_updater(&session_id, &format!("GitHub API responded HTTP {status}"));

        let release: GitHubRelease = serde_json::from_slice(&body_bytes)
            .map_err(|e| format!("Failed parsing GitHub Release JSON: {e}"))?;

        let latest_ver = parse_semver_strict(&release.tag_name)?;
        let has_update = is_newer_semver(&release.tag_name, current_version)?;

        let expected_name = expected_installer_filename(&release.tag_name);
        let installer_asset = release.assets.iter().find(|a| a.name == expected_name);
        let checksum_asset = release.assets.iter().find(|a| a.name == CHECKSUM_FILENAME);

        let mut valid_installer_name = None;
        let mut valid_installer_size = None;

        if let (Some(inst), Some(chk)) = (installer_asset, checksum_asset) {
            validate_installer_filename(&inst.name, &release.tag_name)?;
            validate_github_release_url(&inst.browser_download_url, &release.tag_name, &inst.name)?;
            validate_github_release_url(&chk.browser_download_url, &release.tag_name, CHECKSUM_FILENAME)?;

            valid_installer_name = Some(inst.name.clone());
            valid_installer_size = Some(inst.size);

            if let Ok(mut guard) = self.pending.lock() {
                *guard = Some(PendingRelease {
                    session_id: session_id.clone(),
                    tag_name: release.tag_name.clone(),
                    latest_version: latest_ver.to_string(),
                    installer_name: inst.name.clone(),
                    installer_url: inst.browser_download_url.clone(),
                    checksum_url: chk.browser_download_url.clone(),
                    verified_installer_path: None,
                    session_dir: None,
                    verified_sha256: None,
                });
            }
        } else if let Ok(mut guard) = self.pending.lock() {
            *guard = None;
        }

        Ok(UpdateCheckResult {
            session_id,
            current_version: current_version.to_string(),
            latest_version: latest_ver.to_string(),
            tag_name: release.tag_name,
            has_update,
            release_url: release.html_url,
            release_notes: release.body.unwrap_or_default(),
            installer_name: valid_installer_name,
            installer_size_bytes: valid_installer_size,
            has_checksum_manifest: checksum_asset.is_some(),
        })
    }

    pub fn download_and_verify(
        &self,
        app: &AppHandle,
        session_id: &str,
    ) -> Result<VerifiedUpdateSummary, String> {
        if self.busy.swap(true, Ordering::AcqRel) {
            return Err("An update download is already in progress.".to_string());
        }
        self.cancel_flag.store(false, Ordering::Release);

        let res = self.download_and_verify_inner(app, session_id);
        self.busy.store(false, Ordering::Release);
        res
    }

    fn download_and_verify_inner(
        &self,
        app: &AppHandle,
        session_id: &str,
    ) -> Result<VerifiedUpdateSummary, String> {
        let pending = {
            let guard = self.pending.lock().map_err(|_| "Updater mutex poisoned")?;
            guard
                .clone()
                .filter(|p| p.session_id == session_id)
                .ok_or("No matching release session found. Please check for updates again.")?
        };

        // Re-validate security invariants right before downloading
        validate_installer_filename(&pending.installer_name, &pending.tag_name)?;
        validate_github_release_url(&pending.installer_url, &pending.tag_name, &pending.installer_name)?;
        validate_github_release_url(&pending.checksum_url, &pending.tag_name, CHECKSUM_FILENAME)?;

        let emit = |stage: &str, dl: u64, total: Option<u64>, msg: &str| {
            let pct = total.and_then(|t| if t > 0 { Some((dl as f64 / t as f64) * 100.0) } else { None });
            let _ = app.emit(
                "openmapper://update_progress",
                UpdateProgressEvent {
                    session_id: pending.session_id.clone(),
                    stage: stage.to_string(),
                    downloaded_bytes: dl,
                    total_bytes: total,
                    percent: pct,
                    message: msg.to_string(),
                },
            );
        };

        let session_dir = std::env::temp_dir()
            .join("OpenMapper-Update")
            .join(&pending.session_id);
        fs::create_dir_all(&session_dir)
            .map_err(|e| format!("Failed creating update temp directory: {e}"))?;

        let part_path = session_dir.join(format!("{}.part", pending.installer_name));
        let final_path = session_dir.join(&pending.installer_name);

        emit("downloading", 0, None, "Downloading installer...");
        log_updater(&pending.session_id, "Starting streaming installer download...");

        let dl_result = (|| -> Result<u64, String> {
            let mut file = File::create(&part_path)
                .map_err(|e| format!("Failed creating temporary installer file: {e}"))?;
            let mut last_emit_bytes = 0u64;
            let (_, downloaded, total) = winhttp_get_to_writer(
                &pending.installer_url,
                DOWNLOAD_TIMEOUT_MS,
                Some(&self.cancel_flag),
                &mut file,
                |dl, tot| {
                    if dl.saturating_sub(last_emit_bytes) >= 128 * 1024 || tot == Some(dl) {
                        last_emit_bytes = dl;
                        emit("downloading", dl, tot, "Downloading installer...");
                    }
                },
            )?;
            emit("downloading", downloaded, total, "Download complete.");
            Ok(downloaded)
        })();

        if let Err(err) = dl_result {
            let _ = fs::remove_file(&part_path);
            let _ = fs::remove_dir(&session_dir);
            if err == "CANCELLED" {
                emit("cancelled", 0, None, "Update download cancelled.");
                log_updater(&pending.session_id, "Download cancelled by user; partial file removed.");
                return Err("Update download cancelled.".to_string());
            }
            emit("failed", 0, None, &err);
            log_updater(&pending.session_id, &format!("Download failed: {err}"));
            return Err(err);
        }

        // Download SHA256SUMS.txt from the exact same GitHub Release
        emit("verifying", 0, None, "Verifying SHA-256 checksum...");
        log_updater(&pending.session_id, "Downloading SHA256SUMS.txt manifest...");
        let mut manifest_bytes = Vec::new();
        if let Err(err) = winhttp_get_to_writer(
            &pending.checksum_url,
            METADATA_TIMEOUT_MS,
            Some(&self.cancel_flag),
            &mut manifest_bytes,
            |_, _| {},
        ) {
            let _ = fs::remove_file(&part_path);
            let _ = fs::remove_dir(&session_dir);
            emit("failed", 0, None, "Failed downloading checksum manifest.");
            log_updater(&pending.session_id, &format!("Checksum manifest fetch failed: {err}"));
            return Err(format!("Checksum manifest could not be downloaded: {err}"));
        }

        let manifest_text = String::from_utf8_lossy(&manifest_bytes);
        let expected_hash = match parse_sha256_manifest(&manifest_text, &pending.installer_name) {
            Ok(h) => h,
            Err(err) => {
                let _ = fs::remove_file(&part_path);
                let _ = fs::remove_dir(&session_dir);
                emit("failed", 0, None, &err);
                log_updater(&pending.session_id, &format!("Manifest parse error: {err}"));
                return Err(err);
            }
        };

        let verified_hash = match verify_file_sha256(&part_path, &expected_hash) {
            Ok(h) => h,
            Err(err) => {
                let _ = fs::remove_file(&part_path);
                let _ = fs::remove_dir(&session_dir);
                emit("failed", 0, None, "Checksum verification failed! Installer blocked.");
                log_updater(&pending.session_id, &format!("SHA-256 verification failed: {err}"));
                return Err(err);
            }
        };

        fs::rename(&part_path, &final_path)
            .map_err(|e| format!("Failed finalizing verified installer file: {e}"))?;

        if let Ok(mut guard) = self.pending.lock() {
            if let Some(p) = guard.as_mut() {
                if p.session_id == session_id {
                    p.verified_installer_path = Some(final_path);
                    p.session_dir = Some(session_dir);
                    p.verified_sha256 = Some(verified_hash.clone());
                }
            }
        }

        emit("ready_to_install", 0, None, "SHA-256 verified. Ready to install.");
        log_updater(&pending.session_id, &format!("SHA-256 verified OK ({verified_hash})."));

        Ok(VerifiedUpdateSummary {
            session_id: pending.session_id,
            tag_name: pending.tag_name,
            latest_version: pending.latest_version,
            installer_name: pending.installer_name,
            sha256: verified_hash,
            verified: true,
        })
    }

    pub fn prepare_verified_install(
        &self,
        session_id: &str,
    ) -> Result<(PathBuf, PathBuf, String), String> {
        let guard = self.pending.lock().map_err(|_| "Updater mutex poisoned")?;
        let pending = guard
            .as_ref()
            .filter(|p| p.session_id == session_id)
            .ok_or("No matching verified update session.")?;

        let path = pending
            .verified_installer_path
            .clone()
            .ok_or("Installer has not been downloaded and verified yet.")?;
        let sdir = pending
            .session_dir
            .clone()
            .ok_or("Update session directory missing.")?;
        let expected_hash = pending
            .verified_sha256
            .clone()
            .ok_or("Installer checksum not verified.")?;

        // Re-verify right before execution to guard against TOCTOU file tampering
        verify_file_sha256(&path, &expected_hash)?;
        Ok((path, sdir, pending.latest_version.clone()))
    }

    pub fn launch_install_helper(
        &self,
        session_id: &str,
        installer_path: &Path,
        session_dir: &Path,
        expected_version: &str,
    ) -> Result<(), String> {
        let parent_pid = std::process::id();
        let app_exe = std::env::current_exe()
            .map_err(|e| format!("Failed resolving current executable path: {e}"))?;
        let receipt = update_receipt_path();
        let log_path = updater_log_path();

        let script = build_install_helper_script(
            parent_pid,
            installer_path,
            session_dir,
            expected_version,
            &app_exe,
            &receipt,
            &log_path,
        );

        let helper_script_path = session_dir.join("run_update.ps1");
        fs::write(&helper_script_path, script)
            .map_err(|e| format!("Failed writing updater helper script: {e}"))?;

        log_updater(
            session_id,
            &format!("Spawning detached install helper waiting on PID {parent_pid}..."),
        );

        Command::new("powershell")
            .args([
                "-NoProfile",
                "-ExecutionPolicy",
                "Bypass",
                "-WindowStyle",
                "Hidden",
                "-File",
                &helper_script_path.to_string_lossy(),
            ])
            .creation_flags(CREATE_NO_WINDOW)
            .spawn()
            .map_err(|e| format!("Failed spawning update helper: {e}"))?;

        Ok(())
    }

    pub fn consume_post_update_verification(&self, running_version: &str) -> PostUpdateVerification {
        let receipt_path = update_receipt_path();
        let raw = match fs::read_to_string(&receipt_path) {
            Ok(s) => s,
            Err(_) => {
                return PostUpdateVerification {
                    status: "none".to_string(),
                    expected_version: String::new(),
                    running_version: running_version.to_string(),
                    exit_code: None,
                    message: String::new(),
                };
            }
        };
        let _ = fs::remove_file(&receipt_path);

        let val: serde_json::Value = match serde_json::from_str(&raw) {
            Ok(v) => v,
            Err(_) => {
                return PostUpdateVerification {
                    status: "none".to_string(),
                    expected_version: String::new(),
                    running_version: running_version.to_string(),
                    exit_code: None,
                    message: String::new(),
                };
            }
        };

        let status = val.get("status").and_then(|v| v.as_str()).unwrap_or("failed");
        let expected = val.get("expected_version").and_then(|v| v.as_str()).unwrap_or("");
        let exit_code = val.get("exit_code").and_then(|v| v.as_i64()).map(|n| n as i32);
        let msg = val.get("message").and_then(|v| v.as_str()).unwrap_or("");

        if status == "installed" {
            let matched = parse_semver_strict(running_version)
                .ok()
                .zip(parse_semver_strict(expected).ok())
                .map(|(a, b)| a.cmp_precedence(&b) == std::cmp::Ordering::Equal)
                .unwrap_or(false);
            if matched {
                return PostUpdateVerification {
                    status: "verified".to_string(),
                    expected_version: expected.to_string(),
                    running_version: running_version.to_string(),
                    exit_code,
                    message: format!("Updated and verified running OpenMapper v{running_version}."),
                };
            }
            return PostUpdateVerification {
                status: "mismatch".to_string(),
                expected_version: expected.to_string(),
                running_version: running_version.to_string(),
                exit_code,
                message: format!(
                    "Installer ran, but running version (v{running_version}) could not be verified as v{expected}."
                ),
            };
        }

        PostUpdateVerification {
            status: status.to_string(),
            expected_version: expected.to_string(),
            running_version: running_version.to_string(),
            exit_code,
            message: msg.to_string(),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn semver_precedence_and_prerelease_rules() {
        assert!(is_newer_semver("v1.0.7", "1.0.6").unwrap());
        assert!(!is_newer_semver("1.0.6", "1.0.6").unwrap());
        assert!(!is_newer_semver("1.0.5", "1.0.6").unwrap());
        // Prerelease precedence
        assert!(is_newer_semver("1.0.0", "1.0.0-alpha").unwrap());
        assert!(!is_newer_semver("1.0.0-rc.1", "1.0.0").unwrap());
        assert!(is_newer_semver("1.0.0-alpha.10", "1.0.0-alpha.2").unwrap());
        // Build metadata does not affect precedence
        assert!(!is_newer_semver("1.0.6+build.2", "1.0.6+build.1").unwrap());
        // Malformed versions must fail safely (never silently become 0.0.0)
        assert!(is_newer_semver("not-a-version", "1.0.0").is_err());
        assert!(parse_semver_strict("1.0").is_err());
        assert!(parse_semver_strict("").is_err());
    }

    #[test]
    fn sha256_manifest_parser_handles_valid_and_invalid_entries() {
        let hash = "A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718293A4B5C6D7E8F90";
        let manifest = format!(
            "# OpenMapper checksums\n{hash}  OpenMapper-v1.0.7-windows-x64-setup.exe\n"
        );
        let parsed = parse_sha256_manifest(&manifest, "OpenMapper-v1.0.7-windows-x64-setup.exe").unwrap();
        assert_eq!(parsed, hash.to_ascii_lowercase());

        // Missing entry must fail
        assert!(parse_sha256_manifest(&manifest, "OpenMapper-v1.0.8-windows-x64-setup.exe").is_err());
        // Malformed hash length must fail
        let bad = "1234  OpenMapper-v1.0.7-windows-x64-setup.exe";
        assert!(parse_sha256_manifest(bad, "OpenMapper-v1.0.7-windows-x64-setup.exe").is_err());
    }

    #[test]
    fn file_sha256_verification_blocks_tampered_files() {
        let tmp = std::env::temp_dir().join("openmapper_sha_test.bin");
        fs::write(&tmp, b"hello-openmapper-installer").unwrap();

        let good_hash = compute_file_sha256(&tmp).unwrap();
        assert!(verify_file_sha256(&tmp, &good_hash.to_uppercase()).is_ok());

        // Tamper / truncate file -> must fail
        fs::write(&tmp, b"hello-openmapper-tampered").unwrap();
        assert!(verify_file_sha256(&tmp, &good_hash).is_err());

        let _ = fs::remove_file(&tmp);
    }

    #[test]
    fn url_and_filename_validation_rejects_spoofed_inputs() {
        let tag = "v1.0.7";
        let fname = "OpenMapper-v1.0.7-windows-x64-setup.exe";
        let ok_url = format!("https://github.com/Daylight2k/OpenMapper/releases/download/{tag}/{fname}");
        assert!(validate_github_release_url(&ok_url, tag, fname).is_ok());

        // HTTP rejected
        let http_url = format!("http://github.com/Daylight2k/OpenMapper/releases/download/{tag}/{fname}");
        assert!(validate_github_release_url(&http_url, tag, fname).is_err());

        // Spoofed host rejected
        let spoof = format!("https://github.com.evil.com/Daylight2k/OpenMapper/releases/download/{tag}/{fname}");
        assert!(validate_github_release_url(&spoof, tag, fname).is_err());

        // Userinfo rejected
        let userinfo = format!("https://user:pass@github.com/Daylight2k/OpenMapper/releases/download/{tag}/{fname}");
        assert!(validate_github_release_url(&userinfo, tag, fname).is_err());

        // Non-default port rejected
        let port = format!("https://github.com:8443/Daylight2k/OpenMapper/releases/download/{tag}/{fname}");
        assert!(validate_github_release_url(&port, tag, fname).is_err());

        // Wrong repo rejected
        let wrong_repo = format!("https://github.com/OtherUser/OpenMapper/releases/download/{tag}/{fname}");
        assert!(validate_github_release_url(&wrong_repo, tag, fname).is_err());

        // Wrong filename / non-installer .exe rejected
        assert!(validate_installer_filename("openmapper-core.exe", tag).is_err());
        assert!(validate_installer_filename("../evil.exe", tag).is_err());
        assert!(validate_installer_filename(fname, tag).is_ok());
    }

    #[test]
    fn nsis_exit_code_classification_and_helper_script_invariants() {
        assert_eq!(classify_nsis_exit_code(0), InstallerOutcome::Success);
        assert_eq!(classify_nsis_exit_code(2), InstallerOutcome::CancelledByUser);
        assert_eq!(classify_nsis_exit_code(1), InstallerOutcome::Failed(1));

        let script = build_install_helper_script(
            4242,
            Path::new("C:\\Temp\\OpenMapper-Update\\upd-1\\OpenMapper-v1.0.7-windows-x64-setup.exe"),
            Path::new("C:\\Temp\\OpenMapper-Update\\upd-1"),
            "1.0.7",
            Path::new("C:\\Program Files\\OpenMapper\\OpenMapper.exe"),
            Path::new("C:\\Users\\Test\\AppData\\Roaming\\OpenMapper\\last_update_result.json"),
            Path::new("C:\\Users\\Test\\AppData\\Local\\OpenMapper\\logs\\updater.log"),
        );
        assert!(script.contains("Wait-Process -Id 4242"));
        assert!(!script.contains("Start-Sleep -Milliseconds 900"));
        assert!(script.contains("if ($code -eq 0)"));
        assert!(script.contains("elseif ($code -eq 2)"));
    }
}
