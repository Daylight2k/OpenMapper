use serde_json::{json, Value};
use std::fs::{File, OpenOptions};
use std::io::{Read, Write};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;
use tauri::{AppHandle, Emitter};

pub const PIPE_NAME: &str = r"\\.\pipe\openmapper_ipc_v1";
pub const EVENT_PIPE_NAME: &str = r"\\.\pipe\openmapper_events_v1";
const PROTOCOL_VERSION: u32 = 1;
const MAX_FRAME_BYTES: usize = 1024 * 1024;

pub struct NamedPipeClient {
    pipe: Mutex<Option<File>>,
    next_id: AtomicU64,
}

impl NamedPipeClient {
    pub fn new() -> Arc<Self> {
        Arc::new(Self {
            pipe: Mutex::new(None),
            next_id: AtomicU64::new(1),
        })
    }

    fn ensure_connected(&self) -> Result<(), String> {
        let mut guard = self.pipe.lock().map_err(|_| "IPC mutex poisoned".to_string())?;
        if guard.is_some() {
            return Ok(());
        }
        let file = OpenOptions::new()
            .read(true)
            .write(true)
            .open(PIPE_NAME)
            .map_err(|e| format!("Failed to connect to Core Engine pipe ({PIPE_NAME}): {e}"))?;
        *guard = Some(file);
        Ok(())
    }

    fn write_frame(file: &mut File, payload: &[u8]) -> Result<(), String> {
        let len = payload.len() as u32;
        file.write_all(&len.to_le_bytes())
            .and_then(|_| file.write_all(payload))
            .and_then(|_| file.flush())
            .map_err(|e| format!("IPC write failed: {e}"))
    }

    fn read_frame(file: &mut File) -> Result<Value, String> {
        let mut hdr = [0u8; 4];
        file.read_exact(&mut hdr)
            .map_err(|e| format!("IPC read header failed: {e}"))?;
        let len = u32::from_le_bytes(hdr) as usize;
        if len == 0 || len > MAX_FRAME_BYTES {
            return Err(format!("Invalid IPC frame length: {len}"));
        }
        let mut buf = vec![0u8; len];
        file.read_exact(&mut buf)
            .map_err(|e| format!("IPC read body failed: {e}"))?;
        serde_json::from_slice(&buf).map_err(|e| format!("Invalid IPC JSON: {e}"))
    }

    pub fn send_command(&self, command: &str, payload: Value) -> Result<Value, String> {
        self.ensure_connected()?;

        let req_id = format!("req-{}", self.next_id.fetch_add(1, Ordering::Relaxed));
        let envelope = json!({
            "protocol_version": PROTOCOL_VERSION,
            "type": "request",
            "id": req_id,
            "command": command,
            "payload": payload,
        });
        let bytes = serde_json::to_vec(&envelope).map_err(|e| e.to_string())?;

        let mut guard = self.pipe.lock().map_err(|_| "IPC mutex poisoned".to_string())?;
        let file = guard.as_mut().ok_or_else(|| "IPC pipe not connected".to_string())?;

        if let Err(e) = Self::write_frame(file, &bytes) {
            *guard = None;
            return Err(e);
        }

        match Self::read_frame(file) {
            Ok(msg) => {
                let ok = msg.get("ok").and_then(Value::as_bool).unwrap_or(false);
                if ok {
                    Ok(msg.get("payload").cloned().unwrap_or(Value::Null))
                } else {
                    let err = msg
                        .get("error")
                        .and_then(Value::as_str)
                        .unwrap_or("Core Engine returned an error");
                    Err(err.to_string())
                }
            }
            Err(e) => {
                *guard = None;
                Err(e)
            }
        }
    }

    // Background thread subscribed to \\.\pipe\openmapper_events_v1 for 60Hz live preview & status events.
    pub fn spawn_event_listener(app: AppHandle) {
        std::thread::spawn(move || loop {
            match OpenOptions::new().read(true).open(EVENT_PIPE_NAME) {
                Ok(mut file) => {
                    while let Ok(msg) = Self::read_frame(&mut file) {
                        if msg.get("type").and_then(Value::as_str) == Some("event") {
                            if let Some(ev_name) = msg.get("event").and_then(Value::as_str) {
                                let ev_payload = msg.get("payload").cloned().unwrap_or(Value::Null);
                                let _ = app.emit(&format!("openmapper://{ev_name}"), ev_payload);
                            }
                        }
                    }
                }
                Err(_) => {
                    std::thread::sleep(Duration::from_millis(500));
                }
            }
        });
    }

    pub fn disconnect(&self) {
        if let Ok(mut guard) = self.pipe.lock() {
            *guard = None;
        }
    }

    pub fn is_pipe_available() -> bool {
        OpenOptions::new().read(true).write(true).open(PIPE_NAME).is_ok()
    }

    pub fn wait_for_pipe(timeout: Duration) -> bool {
        let start = std::time::Instant::now();
        while start.elapsed() < timeout {
            if Self::is_pipe_available() {
                return true;
            }
            std::thread::sleep(Duration::from_millis(100));
        }
        false
    }
}
