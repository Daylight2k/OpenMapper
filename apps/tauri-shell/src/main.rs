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

fn stop_core_gracefully(app: &AppHandle) -> Result<(), String> {
    if let Some(st) = app.try_state::<AppState>() {
        // 1. Tell Core Engine to release all owned keys/mouse outputs immediately
        let _ = st.ipc.send_command("emergency_stop", json!({}));

        // 2. Terminate managed core child and wait up to 5 seconds for real process exit
        if let Ok(mut guard) = st.core_child.lock() {
            if let Some(mut c) = guard.take() {
                let _ = c.kill();
                let start = std::time::Instant::now();
                loop {
                    match c.try_wait() {
                        Ok(Some(_)) => break,
                        Ok(None) if start.elapsed() < Duration::from_secs(5) => {
                            std::thread::sleep(Duration::from_millis(50));
                        }
                        _ => {
                            return Err("Core Engine did not exit cleanly within shutdown timeout.".to_string());
                        }
                    }
                }
            }
        }
    }
    Ok(())
}

fn stop_core_and_exit(app: &AppHandle) {
    let _ = stop_core_gracefully(app);
    app.exit(0);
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
fn hide_to_tray(app: AppHandle) {
    if let Some(win) = app.get_webview_window("main") {
        let _ = win.hide();
    }
}

#[tauri::command]
fn quit_app(app: AppHandle) {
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

    // 2. Gracefully stop Core Engine and wait for actual process termination (handshake)
    stop_core_gracefully(&app)?;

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
                let _ = window.emit("openmapper://close_requested", json!({}));
            }
        })
        .run(tauri::generate_context!())
        .expect("error while running OpenMapper desktop shell");
}
