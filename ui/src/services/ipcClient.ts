import type {
  DeviceInfo,
  EngineStatus,
  FallbackPolicy,
  GameEntry,
  LiveInputState,
  Profile,
  ProfileSummary,
} from '../types/ipc';

type UnlistenFn = () => void;

const isTauri = () => typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;

async function tauriInvoke<T>(command: string, payload: Record<string, unknown> = {}): Promise<T> {
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<T>('core_ipc_command', { command, payload });
}

export async function getEngineStatus(): Promise<EngineStatus> {
  if (!isTauri()) {
    throw new Error('Core Engine IPC unavailable in browser preview mode. Launch via Tauri shell.');
  }
  return tauriInvoke<EngineStatus>('get_engine_status');
}

export async function getConnectedDevices(): Promise<DeviceInfo[]> {
  if (!isTauri()) return [];
  const res = await tauriInvoke<{ devices: DeviceInfo[] }>('get_connected_devices');
  return res.devices ?? [];
}

export async function listProfiles(): Promise<ProfileSummary[]> {
  if (!isTauri()) return [];
  const res = await tauriInvoke<{ profiles: ProfileSummary[] }>('list_profiles');
  return res.profiles ?? [];
}

export async function getProfile(profileId: string): Promise<Profile> {
  return tauriInvoke<Profile>('get_profile', { profile_id: profileId });
}

export async function saveProfile(profile: Profile): Promise<{ profile_id: string; warnings: string[] }> {
  return tauriInvoke('save_profile', { profile });
}

export async function deleteProfile(profileId: string): Promise<{ deleted: boolean }> {
  return tauriInvoke('delete_profile', { profile_id: profileId });
}

export async function applyProfile(profile: Profile): Promise<{ applied: boolean; profile_id: string; warnings: string[] }> {
  return tauriInvoke('apply_profile', { profile });
}

export async function getActiveProfile(): Promise<Profile | null> {
  if (!isTauri()) return null;
  const res = await tauriInvoke<{ profile: Profile | null }>('get_active_profile');
  return res.profile ?? null;
}

export async function setLivePreview(enabled: boolean): Promise<{ enabled: boolean }> {
  if (!isTauri()) return { enabled };
  return tauriInvoke('set_live_preview', { enabled });
}

export async function setSelectedDevice(deviceId: string): Promise<{ selected_device_id: string }> {
  if (!isTauri()) return { selected_device_id: deviceId };
  return tauriInvoke('set_selected_device', { device_id: deviceId });
}

export async function setRemappingEnabled(enabled: boolean): Promise<{ remapping_enabled: boolean }> {
  if (!isTauri()) return { remapping_enabled: enabled };
  return tauriInvoke('set_remapping_enabled', { enabled });
}

export async function emergencyStop(): Promise<{ stopped: boolean }> {
  if (!isTauri()) return { stopped: true };
  return tauriInvoke('emergency_stop');
}

export async function testRumble(deviceId: string, leftMotor = 0.6, rightMotor = 0.6, durationMs = 300): Promise<void> {
  if (!isTauri()) return;
  await tauriInvoke('test_rumble', {
    device_id: deviceId,
    left_motor: leftMotor,
    right_motor: rightMotor,
    duration_ms: durationMs,
  });
}

export async function listGames(): Promise<{
  games: GameEntry[];
  fallback_policy: FallbackPolicy;
  auto_switch_enabled?: boolean;
}> {
  if (!isTauri()) return { games: [], fallback_policy: 'desktop_profile', auto_switch_enabled: true };
  return tauriInvoke('list_games');
}

export async function setAutoSwitchEnabled(enabled: boolean): Promise<{ auto_switch_enabled: boolean }> {
  if (!isTauri()) return { auto_switch_enabled: enabled };
  return tauriInvoke('set_auto_switch_enabled', { enabled });
}

export async function addGameExecutable(gameId: string, executablePath: string): Promise<void> {
  await tauriInvoke('add_game_executable', { game_id: gameId, executable_path: executablePath });
}

export async function setGamePriority(gameId: string, priority: number): Promise<void> {
  await tauriInvoke('set_game_priority', { game_id: gameId, priority });
}

export async function scanInstalledGames(): Promise<GameEntry[]> {
  if (!isTauri()) return [];
  const res = await tauriInvoke<{ games: GameEntry[] }>('scan_installed_games');
  return res.games ?? [];
}

export async function addGame(title: string, executablePath: string): Promise<GameEntry> {
  return tauriInvoke('add_game', { title, executable_path: executablePath });
}

export async function pickGameExecutable(): Promise<string | null> {
  if (!isTauri()) return null;
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<string | null>('pick_game_executable');
}

export async function exportProfileJsonFile(defaultFilename: string, jsonContent: string): Promise<string | null> {
  if (!isTauri()) {
    const blob = new Blob([jsonContent], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = defaultFilename;
    a.click();
    URL.revokeObjectURL(url);
    return defaultFilename;
  }
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<string | null>('export_profile_json_file', {
    defaultFilename,
    jsonContent,
  });
}

export async function importProfileJsonFile(): Promise<string | null> {
  if (!isTauri()) return null;
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<string | null>('import_profile_json_file');
}

export async function openExternalUrl(url: string): Promise<void> {
  if (!isTauri()) {
    window.open(url, '_blank', 'noopener,noreferrer');
    return;
  }
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('open_external_url', { url });
}

export async function hideToTray(): Promise<void> {
  if (!isTauri()) return;
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('hide_to_tray');
}

export async function quitApp(): Promise<void> {
  if (!isTauri()) return;
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('quit_app');
}

export async function assignGameProfile(gameId: string, profileId: string): Promise<void> {
  await tauriInvoke('assign_game_profile', { game_id: gameId, profile_id: profileId });
}

export async function deleteGame(gameId: string): Promise<void> {
  await tauriInvoke('delete_game', { game_id: gameId });
}

export async function setFallbackPolicy(policy: FallbackPolicy): Promise<void> {
  if (!isTauri()) return;
  await tauriInvoke('set_fallback_policy', { policy });
}

export async function subscribeCoreEvents(handlers: {
  onLiveInput?: (state: LiveInputState) => void;
  onDevicesChanged?: (devices: DeviceInfo[]) => void;
  onEngineStatusChanged?: (status: EngineStatus) => void;
  onCloseRequested?: () => void;
}): Promise<UnlistenFn> {
  if (!isTauri()) return () => {};
  const { listen } = await import('@tauri-apps/api/event');
  const unlisteners: UnlistenFn[] = [];

  if (handlers.onLiveInput) {
    unlisteners.push(
      await listen<LiveInputState>('openmapper://live_input_state', (e) => handlers.onLiveInput?.(e.payload))
    );
  }
  if (handlers.onDevicesChanged) {
    unlisteners.push(
      await listen<{ devices: DeviceInfo[] }>('openmapper://device_list_changed', (e) =>
        handlers.onDevicesChanged?.(e.payload.devices ?? [])
      )
    );
  }
  if (handlers.onEngineStatusChanged) {
    unlisteners.push(
      await listen<EngineStatus>('openmapper://engine_status_changed', (e) =>
        handlers.onEngineStatusChanged?.(e.payload)
      )
    );
  }
  if (handlers.onCloseRequested) {
    unlisteners.push(
      await listen('openmapper://close_requested', () => handlers.onCloseRequested?.())
    );
  }

  return () => {
    unlisteners.forEach((fn) => fn());
  };
}
