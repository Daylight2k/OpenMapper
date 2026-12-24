export interface UpdateCheckResult {
  session_id: string;
  current_version: string;
  latest_version: string;
  tag_name: string;
  has_update: boolean;
  release_url: string;
  release_notes: string;
  installer_name: string | null;
  installer_size_bytes: number | null;
  has_checksum_manifest: boolean;
}

export interface UpdateProgressEvent {
  session_id: string;
  stage:
    | 'checking'
    | 'downloading'
    | 'verifying'
    | 'ready_to_install'
    | 'waiting_shutdown'
    | 'installing'
    | 'completed'
    | 'failed'
    | 'cancelled';
  downloaded_bytes: number;
  total_bytes: number | null;
  percent: number | null;
  message: string;
}

export interface VerifiedUpdateSummary {
  session_id: string;
  tag_name: string;
  latest_version: string;
  installer_name: string;
  sha256: string;
  verified: boolean;
}

export interface PostUpdateVerification {
  status: 'none' | 'verified' | 'mismatch' | 'cancelled' | 'failed';
  expected_version: string;
  running_version: string;
  exit_code: number | null;
  message: string;
}

const isTauri = () => typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;

export async function getCurrentAppVersion(): Promise<string> {
  if (!isTauri()) return 'dev';
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<string>('get_app_version');
}

export async function checkForUpdates(): Promise<UpdateCheckResult> {
  if (!isTauri()) {
    throw new Error('Native updater requires the desktop application.');
  }
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<UpdateCheckResult>('check_for_updates');
}

export async function downloadAndVerifyUpdate(sessionId: string): Promise<VerifiedUpdateSummary> {
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<VerifiedUpdateSummary>('download_and_verify_update', { sessionId });
}

export async function cancelUpdate(): Promise<void> {
  if (!isTauri()) return;
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('cancel_update');
}

export async function installVerifiedUpdate(sessionId: string): Promise<void> {
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('install_verified_update', { sessionId });
}

export async function getPostUpdateVerification(): Promise<PostUpdateVerification | null> {
  if (!isTauri()) return null;
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<PostUpdateVerification>('get_post_update_verification');
}

export async function subscribeUpdateProgress(
  onProgress: (ev: UpdateProgressEvent) => void
): Promise<() => void> {
  if (!isTauri()) return () => {};
  const { listen } = await import('@tauri-apps/api/event');
  return listen<UpdateProgressEvent>('openmapper://update_progress', (e) => onProgress(e.payload));
}
