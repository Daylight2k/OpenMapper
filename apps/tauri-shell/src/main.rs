#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod ipc_client;
mod updater;

use ipc_client::NamedPipeClient;
use updater::{PostUpdateVerification, UpdateCheckResult, UpdaterManager, VerifiedUpdateSummary};
use serde_json::{json, Value};
use std::os::windows::process::CommandExt;
use std::path::PathBuf;
use std::process::{Child, Command};
use std::sync::{Arc, Mutex};
use std::time::Duration;
use tauri::menu::{Menu, MenuItem};
use tauri::tray::{MouseButton, MouseButtonState, TrayIconBuilder, TrayIconEvent};
use tauri::{AppHandle, Emitter, Manager, State, WindowEvent};

const CREATE_NO_WINDOW: u32 = 0x0800_0000;
const CORE_SHUTDOWN_TIMEOUT: Duration = Duration::from_secs(5);
const CORE_FORCE_KILL_WAIT: Duration = Duration::from_secs(2);
const PROCESS_SYNCHRONIZE: u32 = 0x0010_0000;
const PROCESS_TERMINATE: u32 = 0x0001;
const WAIT_OBJECT_0: u32 = 0x0000_0000;
const ERROR_ALREADY_EXISTS: u32 = 183;
const SW_SHOW: i32 = 5;
const SW_RESTORE: i32 = 9;

#[link(name = "kernel32")]
extern "system" {
    fn OpenProcess(desired_access: u32, inherit_handle: i32, process_id: u32) -> isize;
    fn WaitForSingleObject(handle: isize, milliseconds: u32) -> u32;
    fn TerminateProcess(handle: isize, exit_code: u32) -> i32;
    fn CloseHandle(handle: isize) -> i32;
    fn CreateMutexW(attributes: *const std::ffi::c_void, initial_owner: i32, name: *const u16) -> isize;
    fn GetLastError() -> u32;
}

#[link(name = "user32")]
extern "system" {
    fn FindWindowW(class_name: *const u16, window_name: *const u16) -> isize;
    fn ShowWindow(hwnd: isize, cmd_show: i32) -> i32;
    fn SetForegroundWindow(hwnd: isize) -> i32;
}

struct SingleInstanceGuard(isize);

impl Drop for SingleInstanceGuard {
    fn drop(&mut self) {
        if self.0 != 0 {
            unsafe { CloseHandle(self.0) };
        }
    }
}

fn acquire_single_instance() -> Option<SingleInstanceGuard> {
    let mut name: Vec<u16> = "Local\\OpenMapper_Desktop_Shell_SingleInstance_v1"
        .encode_utf16()
        .collect();
    name.push(0);
    let handle = unsafe { CreateMutexW(std::ptr::null(), 1, name.as_ptr()) };
    if handle == 0 {
        return Some(SingleInstanceGuard(0));
    }
    if unsafe { GetLastError() } == ERROR_ALREADY_EXISTS {
        unsafe { CloseHandle(handle) };
        // Bring existing OpenMapper window to foreground (even if hidden/minimized to tray).
        let mut title: Vec<u16> = "OpenMapper".encode_utf16().collect();
        title.push(0);
        let hwnd = unsafe { FindWindowW(std::ptr::null(), title.as_ptr()) };
        if hwnd != 0 {
            unsafe {
                ShowWindow(hwnd, SW_SHOW);
                ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
            }
        }
        return None;
    }
    Some(SingleInstanceGuard(handle))
}

fn parse_shutdown_ack(resp: &Value) -> Result<u32, String> {
    let ack = resp
        .get("shutdown_ack")
        .and_then(Value::as_bool)
        .unwrap_or(false);
    if !ack {
        return Err("Core Engine did not return shutdown_ack=true.".to_string());
    }
    let pid = resp
        .get("pid")
        .and_then(Value::as_u64)
        .and_then(|p| u32::try_from(p).ok())
        .filter(|&p| p > 0)
        .ok_or_else(|| "Core Engine shutdown ACK missing valid pid.".to_string())?;
    Ok(pid)
}

fn wait_for_pid_exit(pid: u32, timeout: Duration) -> bool {
    let handle = unsafe { OpenProcess(PROCESS_SYNCHRONIZE, 0, pid) };
    if handle == 0 {
        // Process has already exited (or cannot be opened because it no longer exists).
        return true;
    }
    let ms = timeout.as_millis().min(u32::MAX as u128) as u32;
    let res = unsafe { WaitForSingleObject(handle, ms) };
    unsafe { CloseHandle(handle) };
    res == WAIT_OBJECT_0
}

fn force_terminate_pid_and_wait(pid: u32, wait_timeout: Duration) -> bool {
    let handle = unsafe { OpenProcess(PROCESS_TERMINATE | PROCESS_SYNCHRONIZE, 0, pid) };
    if handle == 0 {
        return true;
    }
    let _ = unsafe { TerminateProcess(handle, 1) };
    let ms = wait_timeout.as_millis().min(u32::MAX as u128) as u32;
    let res = unsafe { WaitForSingleObject(handle, ms) };
    unsafe { CloseHandle(handle) };
    res == WAIT_OBJECT_0
}

fn wait_for_pipe_closed(timeout: Duration) -> bool {
    let start = std::time::Instant::now();
    while start.elapsed() < timeout {
        if !NamedPipeClient::is_pipe_available() {
            return true;
        }
        std::thread::sleep(Duration::from_millis(50));
    }
    !NamedPipeClient::is_pipe_available()
}

struct AppState {
    ipc: Arc<NamedPipeClient>,
    updater: Arc<UpdaterManager>,
    core_child: Mutex<Option<Child>>,
}

#[repr(C)]
struct OpenFileNameW {
    l_struct_size: u32,
    hwnd_owner: isize,
    h_instance: isize,
    lpstr_filter: *const u16,
    lpstr_custom_filter: *mut u16,
    n_max_cust_filter: u32,
    n_filter_index: u32,
    lpstr_file: *mut u16,
    n_max_file: u32,
    lpstr_file_title: *mut u16,
    n_max_file_title: u32,
    lpstr_initial_dir: *const u16,
    lpstr_title: *const u16,
    flags: u32,
    n_file_offset: u16,
    n_file_extension: u16,
    lpstr_def_ext: *const u16,
    l_cust_data: isize,
    lpfn_hook: isize,
    lp_template_name: *const u16,
    pv_reserved: *mut std::ffi::c_void,
    dw_reserved: u32,
    flags_ex: u32,
}

#[link(name = "comdlg32")]
extern "system" {
    fn GetOpenFileNameW(lpofn: *mut OpenFileNameW) -> i32;
    fn GetSaveFileNameW(lpofn: *mut OpenFileNameW) -> i32;
}

fn open_json_file_dialog() -> Option<String> {
    let filter: Vec<u16> = "OpenMapper Profile (*.json)\0*.json\0All Files (*.*)\0*.*\0\0"
        .encode_utf16()
        .collect();
    let title: Vec<u16> = "Nhập hồ sơ OpenMapper (.json)\0".encode_utf16().collect();
    let mut file_buf = vec![0u16; 1024];

    let mut ofn = OpenFileNameW {
        l_struct_size: std::mem::size_of::<OpenFileNameW>() as u32,
        hwnd_owner: 0,
        h_instance: 0,
        lpstr_filter: filter.as_ptr(),
        lpstr_custom_filter: std::ptr::null_mut(),
        n_max_cust_filter: 0,
        n_filter_index: 1,
        lpstr_file: file_buf.as_mut_ptr(),
        n_max_file: file_buf.len() as u32,
        lpstr_file_title: std::ptr::null_mut(),
        n_max_file_title: 0,
        lpstr_initial_dir: std::ptr::null(),
        lpstr_title: title.as_ptr(),
        flags: 0x0000_1808, // OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR
        n_file_offset: 0,
        n_file_extension: 0,
        lpstr_def_ext: std::ptr::null(),
        l_cust_data: 0,
        lpfn_hook: 0,
        lp_template_name: std::ptr::null(),
        pv_reserved: std::ptr::null_mut(),
        dw_reserved: 0,
        flags_ex: 0,
    };

    if unsafe { GetOpenFileNameW(&mut ofn) } == 0 {
        return None;
    }
    let len = file_buf.iter().position(|&c| c == 0).unwrap_or(file_buf.len());
    let path = String::from_utf16_lossy(&file_buf[..len]);
    if path.is_empty() { None } else { Some(path) }
}

fn save_json_file_dialog(default_name: &str) -> Option<String> {
    let filter: Vec<u16> = "OpenMapper Profile (*.json)\0*.json\0All Files (*.*)\0*.*\0\0"
        .encode_utf16()
        .collect();
    let title: Vec<u16> = "Xuất hồ sơ OpenMapper (.json)\0".encode_utf16().collect();
    let def_ext: Vec<u16> = "json\0".encode_utf16().collect();
    let mut file_buf = vec![0u16; 1024];
    let init: Vec<u16> = default_name.encode_utf16().take(240).collect();
    for (i, ch) in init.iter().enumerate() {
        file_buf[i] = *ch;
    }

    let mut ofn = OpenFileNameW {
        l_struct_size: std::mem::size_of::<OpenFileNameW>() as u32,
        hwnd_owner: 0,
        h_instance: 0,
        lpstr_filter: filter.as_ptr(),
        lpstr_custom_filter: std::ptr::null_mut(),
        n_max_cust_filter: 0,
        n_filter_index: 1,
        lpstr_file: file_buf.as_mut_ptr(),
        n_max_file: file_buf.len() as u32,
        lpstr_file_title: std::ptr::null_mut(),
        n_max_file_title: 0,
        lpstr_initial_dir: std::ptr::null(),
        lpstr_title: title.as_ptr(),
        flags: 0x0000_000A, // OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR
        n_file_offset: 0,
        n_file_extension: 0,
        lpstr_def_ext: def_ext.as_ptr(),
        l_cust_data: 0,
        lpfn_hook: 0,
        lp_template_name: std::ptr::null(),
        pv_reserved: std::ptr::null_mut(),
        dw_reserved: 0,
        flags_ex: 0,
    };

    if unsafe { GetSaveFileNameW(&mut ofn) } == 0 {
        return None;
    }
    let len = file_buf.iter().position(|&c| c == 0).unwrap_or(file_buf.len());
    let path = String::from_utf16_lossy(&file_buf[..len]);
    if path.is_empty() { None } else { Some(path) }
}

fn open_exe_file_dialog() -> Option<String> {
    let filter: Vec<u16> = "Game Executables (*.exe)\0*.exe\0All Files (*.*)\0*.*\0\0"
        .encode_utf16()
        .collect();
    let title: Vec<u16> = "Select Game Executable (.exe)\0".encode_utf16().collect();
    let mut file_buf = vec![0u16; 1024];

    let mut ofn = OpenFileNameW {
        l_struct_size: std::mem::size_of::<OpenFileNameW>() as u32,
        hwnd_owner: 0,
        h_instance: 0,
        lpstr_filter: filter.as_ptr(),
        lpstr_custom_filter: std::ptr::null_mut(),
        n_max_cust_filter: 0,
        n_filter_index: 1,
        lpstr_file: file_buf.as_mut_ptr(),
        n_max_file: file_buf.len() as u32,
        lpstr_file_title: std::ptr::null_mut(),
        n_max_file_title: 0,
        lpstr_initial_dir: std::ptr::null(),
        lpstr_title: title.as_ptr(),
        flags: 0x0000_1808,
        n_file_offset: 0,
        n_file_extension: 0,
        lpstr_def_ext: std::ptr::null(),
        l_cust_data: 0,
        lpfn_hook: 0,
        lp_template_name: std::ptr::null(),
        pv_reserved: std::ptr::null_mut(),
        dw_reserved: 0,
        flags_ex: 0,
    };

    let ok = unsafe { GetOpenFileNameW(&mut ofn) };
    if ok == 0 {
        return None;
    }

    let len = file_buf.iter().position(|&c| c == 0).unwrap_or(file_buf.len());
    let path = String::from_utf16_lossy(&file_buf[..len]);
    if path.is_empty() {
        None
    } else {
        Some(path)
    }
}

fn locate_core_binary() -> Option<PathBuf> {
    let mut candidates = vec![
        PathBuf::from("openmapper-core.exe"),
        PathBuf::from("../../build/windows-x64-release/apps/engine-host/openmapper-core.exe"),
        PathBuf::from("../../build/windows-x64-debug/apps/engine-host/openmapper-core.exe"),
    ];
    if let Ok(exe) = std::env::current_exe() {
        if let Some(dir) = exe.parent() {
            candidates.insert(0, dir.join("resources").join("openmapper-core.exe"));
            candidates.insert(0, dir.join("openmapper-core.exe"));
        }
    }
    candidates.into_iter().find(|p| p.exists())
}

fn stop_core_gracefully(app: &AppHandle, timeout: Duration) -> Result<(), String> {
    let Some(st) = app.try_state::<AppState>() else {
        return Ok(());
    };

    let has_managed_child = st
        .core_child
        .lock()
        .map(|g| g.is_some())
        .unwrap_or(false);

    // If no managed child and no Core pipe listening, Core is already stopped.
    if !has_managed_child && !NamedPipeClient::is_pipe_available() {
        return Ok(());
    }

    // 1. Send dedicated graceful `shutdown` IPC command and require explicit ACK.
    let ack_pid = match st.ipc.send_command("shutdown", json!({})) {
        Ok(resp) => {
            let pid = parse_shutdown_ack(&resp)?;
            st.ipc.disconnect();
            Some(pid)
        }
        Err(err) => {
            st.ipc.disconnect();
            // If Core pipe disappeared concurrently, verify managed child below.
            if NamedPipeClient::is_pipe_available() {
                // Fallback: try to fetch PID via status or fail safely if unresponsive.
                let fallback_pid = st
                    .ipc
                    .send_command("get_engine_status", json!({}))
                    .ok()
                    .and_then(|v| v.get("pid").and_then(Value::as_u64))
                    .and_then(|p| u32::try_from(p).ok());
                st.ipc.disconnect();
                if fallback_pid.is_none() && !has_managed_child {
                    return Err(format!(
                        "Core Engine did not acknowledge graceful shutdown ({err}); refusing to continue."
                    ));
                }
                fallback_pid
            } else {
                None
            }
        }
    };

    // 2. Wait for actual Core process termination (both managed and independent cases).
    if let Ok(mut guard) = st.core_child.lock() {
        if let Some(mut child) = guard.take() {
            let start = std::time::Instant::now();
            let mut exited = false;
            while start.elapsed() < timeout {
                match child.try_wait() {
                    Ok(Some(_)) => {
                        exited = true;
                        break;
                    }
                    Ok(None) => std::thread::sleep(Duration::from_millis(50)),
                    Err(_) => break,
                }
            }

            // Last-resort fallback ONLY after graceful timeout expires.
            if !exited {
                let _ = child.kill();
                let kill_start = std::time::Instant::now();
                while kill_start.elapsed() < CORE_FORCE_KILL_WAIT {
                    if let Ok(Some(_)) = child.try_wait() {
                        exited = true;
                        break;
                    }
                    std::thread::sleep(Duration::from_millis(50));
                }
            }

            if !exited {
                // Put child handle back so we don't leak tracking; report failure.
                *guard = Some(child);
                return Err(
                    "Core Engine failed to terminate even after graceful timeout and fallback kill."
                        .to_string(),
                );
            }
        }
    }

    // 3. Independent Core process case (core_child was None): wait on OS process handle by PID.
    if !has_managed_child {
        if let Some(pid) = ack_pid {
            let mut exited = wait_for_pid_exit(pid, timeout);
            if !exited {
                // Last-resort fallback ONLY after timeout.
                exited = force_terminate_pid_and_wait(pid, CORE_FORCE_KILL_WAIT);
            }
            if !exited {
                return Err(format!(
                    "Independent Core Engine (PID {pid}) could not be confirmed terminated."
                ));
            }
        }
    }

    // 4. Final confirmation: IPC pipe must no longer be accepting connections.
    if !wait_for_pipe_closed(Duration::from_secs(2)) {
        return Err("Core Engine IPC pipe is still active; Core shutdown could not be confirmed.".to_string());
    }

    Ok(())
}

fn stop_core_and_exit(app: &AppHandle) {
    let app_clone = app.clone();
    std::thread::spawn(move || {
        let _ = stop_core_gracefully(&app_clone, CORE_SHUTDOWN_TIMEOUT);
        app_clone.exit(0);
    });
}

fn show_main_window(app: &AppHandle) {
    if let Some(win) = app.get_webview_window("main") {
        let _ = win.show();
        let _ = win.unminimize();
        let _ = win.set_focus();
    }
}

#[tauri::command]
fn core_ipc_command(
    state: State<'_, AppState>,
    command: String,
    payload: Value,
) -> Result<Value, String> {
    state.ipc.send_command(&command, payload)
}

#[tauri::command]
async fn pick_game_executable() -> Result<Option<String>, String> {
    tauri::async_runtime::spawn_blocking(open_exe_file_dialog)
        .await
        .map_err(|e| format!("Failed to open file dialog: {e}"))
}

#[tauri::command]
async fn export_profile_json_file(
    default_filename: String,
    json_content: String,
) -> Result<Option<String>, String> {
    tauri::async_runtime::spawn_blocking(move || {
        let Some(path) = save_json_file_dialog(&default_filename) else {
            return Ok(None);
        };
        std::fs::write(&path, json_content.as_bytes())
            .map_err(|e| format!("Không thể ghi file JSON: {e}"))?;
        Ok(Some(path))
    })
    .await
    .map_err(|e| format!("Export task failed: {e}"))?
}

#[tauri::command]
async fn import_profile_json_file() -> Result<Option<String>, String> {
    tauri::async_runtime::spawn_blocking(move || {
        let Some(path) = open_json_file_dialog() else {
            return Ok(None);
        };
        let meta = std::fs::metadata(&path).map_err(|e| format!("Không thể đọc file: {e}"))?;
        if meta.len() > 512 * 1024 {
            return Err("File JSON vượt quá giới hạn 512 KB.".to_string());
        }
        let text = std::fs::read_to_string(&path)
            .map_err(|e| format!("Không thể đọc nội dung JSON: {e}"))?;
        Ok(Some(text))
    })
    .await
    .map_err(|e| format!("Import task failed: {e}"))?
}

#[tauri::command]
fn open_external_url(url: String) -> Result<(), String> {
    if !url.starts_with("https://") {
        return Err("Only https:// URLs are allowed.".to_string());
    }
    Command::new("cmd")
        .args(["/C", "start", "", &url])
        .creation_flags(CREATE_NO_WINDOW)
        .spawn()
        .map_err(|e| format!("Failed to open browser: {e}"))?;
    Ok(())
}

#[tauri::command]
fn hide_to_tray(app: AppHandle) -> Result<(), String> {
    if let Some(win) = app.get_webview_window("main") {
        win.hide().map_err(|e| format!("Failed to hide window: {e}"))?;
    }
    Ok(())
}

#[tauri::command]
fn quit_app(app: AppHandle) {
    // Hide window immediately for snappy UX, then gracefully stop Core & exit on worker thread
    // so we never block or deadlock the Win32/WebView2 main event loop.
    if let Some(win) = app.get_webview_window("main") {
        let _ = win.hide();
    }
    stop_core_and_exit(&app);
}

#[tauri::command]
fn get_app_version(app: AppHandle) -> String {
    app.package_info().version.to_string()
}

#[tauri::command]
async fn check_for_updates(
    app: AppHandle,
    state: State<'_, AppState>,
) -> Result<UpdateCheckResult, String> {
    let current = app.package_info().version.to_string();
    let updater = state.updater.clone();
    tauri::async_runtime::spawn_blocking(move || updater.check_for_updates(&current))
        .await
        .map_err(|e| format!("Update check task failed: {e}"))?
}

#[tauri::command]
async fn download_and_verify_update(
    app: AppHandle,
    state: State<'_, AppState>,
    session_id: String,
) -> Result<VerifiedUpdateSummary, String> {
    let updater = state.updater.clone();
    let app_clone = app.clone();
    tauri::async_runtime::spawn_blocking(move || updater.download_and_verify(&app_clone, &session_id))
        .await
        .map_err(|e| format!("Download task failed: {e}"))?
}

#[tauri::command]
fn cancel_update(state: State<'_, AppState>) {
    state.updater.cancel_active();
}

#[tauri::command]
fn install_verified_update(
    app: AppHandle,
    state: State<'_, AppState>,
    session_id: String,
) -> Result<(), String> {
    // 1. Re-verify SHA-256 of the downloaded installer before touching app lifecycle
    let (installer_path, session_dir, expected_version) =
        state.updater.prepare_verified_install(&session_id)?;

    // 2. Gracefully shut down Core Engine (IPC shutdown ACK + confirmed process termination).
    // If Core shutdown cannot be confirmed, do NOT start the installer.
    stop_core_gracefully(&app, CORE_SHUTDOWN_TIMEOUT)?;

    // 3. Launch detached helper waiting on our PID via Wait-Process (zero fixed-sleep race)
    state
        .updater
        .launch_install_helper(&session_id, &installer_path, &session_dir, &expected_version)?;

    // 4. Exit Tauri shell cleanly so helper's Wait-Process unblocks and starts NSIS
    app.exit(0);
    Ok(())
}

#[tauri::command]
fn get_post_update_verification(
    app: AppHandle,
    state: State<'_, AppState>,
) -> PostUpdateVerification {
    let running = app.package_info().version.to_string();
    state.updater.consume_post_update_verification(&running)
}

fn main() {
    let Some(_single_instance_guard) = acquire_single_instance() else {
        return;
    };

    let ipc = NamedPipeClient::new();

    // Launch openmapper-core.exe silently (no CMD window) if no engine is currently listening.
    let child = if !NamedPipeClient::wait_for_pipe(Duration::from_millis(200)) {
        locate_core_binary().and_then(|bin| {
            Command::new(bin)
                .creation_flags(CREATE_NO_WINDOW)
                .spawn()
                .ok()
        })
    } else {
        None
    };

    if child.is_some() {
        let _ = NamedPipeClient::wait_for_pipe(Duration::from_secs(3));
    }

    let state = AppState {
        ipc,
        updater: UpdaterManager::new(),
        core_child: Mutex::new(child),
    };

    tauri::Builder::default()
        .manage(state)
        .setup(|app| {
            NamedPipeClient::spawn_event_listener(app.handle().clone());

            // Build Windows System Tray icon & menu (Unikey-style background mode)
            let open_item = MenuItem::with_id(app, "tray_open", "Mở OpenMapper", true, None::<&str>)?;
            let stop_item = MenuItem::with_id(app, "tray_estop", "Dừng (Nhả phím)", true, None::<&str>)?;
            let quit_item = MenuItem::with_id(app, "tray_quit", "Thoát hoàn toàn", true, None::<&str>)?;
            let menu = Menu::with_items(app, &[&open_item, &stop_item, &quit_item])?;

            let mut tray_builder = TrayIconBuilder::with_id("openmapper-tray")
                .tooltip("OpenMapper — Đang chạy nền")
                .menu(&menu)
                .show_menu_on_left_click(false)
                .on_menu_event(|app, event| match event.id.as_ref() {
                    "tray_open" => show_main_window(app),
                    "tray_estop" => {
                        if let Some(st) = app.try_state::<AppState>() {
                            let _ = st.ipc.send_command("emergency_stop", json!({}));
                        }
                    }
                    "tray_quit" => stop_core_and_exit(app),
                    _ => {}
                })
                .on_tray_icon_event(|tray, event| {
                    if let TrayIconEvent::Click {
                        button: MouseButton::Left,
                        button_state: MouseButtonState::Up,
                        ..
                    } = event
                    {
                        show_main_window(tray.app_handle());
                    }
                });

            if let Some(icon) = app.default_window_icon() {
                if let Some(win) = app.get_webview_window("main") {
                    let _ = win.set_icon(icon.clone());
                }
                tray_builder = tray_builder.icon(icon.clone());
            }
            let _ = tray_builder.build(app)?;

            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            core_ipc_command,
            pick_game_executable,
            export_profile_json_file,
            import_profile_json_file,
            open_external_url,
            hide_to_tray,
            quit_app,
            get_app_version,
            check_for_updates,
            download_and_verify_update,
            cancel_update,
            install_verified_update,
            get_post_update_verification
        ])
        .on_window_event(|window, event| {
            if let WindowEvent::CloseRequested { api, .. } = event {
                // Delegate close decision to UI (ask first time, or follow saved tray/quit setting)
                api.prevent_close();
                if window.app_handle().emit("openmapper://close_requested", json!({})).is_err() {
                    stop_core_and_exit(window.app_handle());
                }
            }
        })
        .run(tauri::generate_context!())
        .expect("error while running OpenMapper desktop shell");
}

#[cfg(test)]
mod shutdown_tests {
    use super::*;

    #[test]
    fn parse_shutdown_ack_validates_ack_and_pid() {
        let valid = json!({
            "shutdown_ack": true,
            "pid": 12345,
            "outputs_released": true,
            "loops_stopped": true,
            "resources_released": true
        });
        assert_eq!(parse_shutdown_ack(&valid).unwrap(), 12345);

        let false_ack = json!({ "shutdown_ack": false, "pid": 12345 });
        assert!(parse_shutdown_ack(&false_ack).is_err());

        let missing_pid = json!({ "shutdown_ack": true });
        assert!(parse_shutdown_ack(&missing_pid).is_err());

        let zero_pid = json!({ "shutdown_ack": true, "pid": 0 });
        assert!(parse_shutdown_ack(&zero_pid).is_err());
    }
}
