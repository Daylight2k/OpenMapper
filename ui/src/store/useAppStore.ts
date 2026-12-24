import { create } from 'zustand';
import type {
  ButtonId,
  ControllerFamily,
  DeviceInfo,
  EngineStatus,
  FallbackPolicy,
  GameEntry,
  LiveInputState,
  Profile,
  ProfileSummary,
} from '../types/ipc';
import * as ipc from '../services/ipcClient';

export type NavPage =
  | 'dashboard'
  | 'controllers'
  | 'mapping'
  | 'games'
  | 'tester'
  | 'calibration'
  | 'profiles'
  | 'settings';

export function createDefaultLocalProfile(): Profile {
  return {
    schema_version: 1,
    id: 'desktop-default',
    name: 'Desktop Default (Keyboard & Mouse)',
    game_executables: [],
    controller_family: 'Xbox',
    output: { mode: 'keyboard_mouse', virtual_type: 'None' },
    default_layer_id: 'main',
    layers: [
      {
        id: 'main',
        name: 'Main Layer',
        mappings: [
          {
            input: 'BTN_SOUTH',
            activators: [
              {
                trigger_type: 'SinglePress',
                hold_time_ms: 300,
                double_press_window_ms: 300,
                turbo_interval_ms: 80,
                action: { type: 'Key', code: 'Space' },
              },
            ],
          },
          {
            input: 'BTN_EAST',
            activators: [
              {
                trigger_type: 'SinglePress',
                hold_time_ms: 300,
                double_press_window_ms: 300,
                turbo_interval_ms: 80,
                action: { type: 'Key', code: 'Escape' },
              },
            ],
          },
          {
            input: 'BTN_RB',
            activators: [
              {
                trigger_type: 'SinglePress',
                hold_time_ms: 300,
                double_press_window_ms: 300,
                turbo_interval_ms: 80,
                action: { type: 'MouseButton', button: 'Left' },
              },
            ],
          },
          {
            input: 'BTN_LB',
            activators: [
              {
                trigger_type: 'SinglePress',
                hold_time_ms: 300,
                double_press_window_ms: 300,
                turbo_interval_ms: 80,
                action: { type: 'MouseButton', button: 'Right' },
              },
            ],
          },
        ],
        sticks: {
          LEFT_STICK: {
            inner_deadzone: 0.08,
            outer_deadzone: 0.98,
            sensitivity_x: 1,
            sensitivity_y: 1,
            invert_x: false,
            invert_y: false,
            swap_axes: false,
            curve_type: 'Linear',
            bezier_x1: 0.25,
            bezier_y1: 0.25,
            bezier_x2: 0.75,
            bezier_y2: 0.75,
            output_mode: 'None',
            mouse_speed: 10,
          },
          RIGHT_STICK: {
            inner_deadzone: 0.1,
            outer_deadzone: 0.98,
            sensitivity_x: 1,
            sensitivity_y: 1,
            invert_x: false,
            invert_y: false,
            swap_axes: false,
            curve_type: 'Linear',
            bezier_x1: 0.25,
            bezier_y1: 0.25,
            bezier_x2: 0.75,
            bezier_y2: 0.75,
            output_mode: 'Mouse',
            mouse_speed: 10,
          },
        },
        triggers: {
          LEFT_TRIGGER: { inner_deadzone: 0.05, outer_deadzone: 0.98, digital_threshold: 0.5 },
          RIGHT_TRIGGER: { inner_deadzone: 0.05, outer_deadzone: 0.98, digital_threshold: 0.5 },
        },
      },
    ],
  };
}

interface AppState {
  page: NavPage;
  engineConnected: boolean;
  engineError: string | null;
  engineStatus: EngineStatus | null;
  devices: DeviceInfo[];
  selectedDeviceId: string | null;
  liveInput: LiveInputState | null;
  livePreviewEnabled: boolean;
  profiles: ProfileSummary[];
  games: GameEntry[];
  fallbackPolicy: FallbackPolicy;
  autoSwitchEnabled: boolean;
  editingProfile: Profile;
  appliedProfileSnapshot: string;
  selectedButton: ButtonId | null;
  previewFamily: ControllerFamily;
  toast: { type: 'ok' | 'err'; text: string } | null;

  setPage: (p: NavPage) => void;
  setSelectedButton: (b: ButtonId | null) => void;
  setPreviewFamily: (f: ControllerFamily) => void;
  setEditingProfile: (p: Profile) => void;
  setLiveInput: (s: LiveInputState) => void;
  setDevices: (d: DeviceInfo[]) => void;
  setEngineStatus: (s: EngineStatus) => void;
  clearToast: () => void;

  refreshAll: () => Promise<void>;
  selectDevice: (deviceId: string | null) => Promise<void>;
  toggleLivePreview: (enabled: boolean) => Promise<void>;
  applyEditingProfile: () => Promise<void>;
  triggerEmergencyStop: () => Promise<void>;
  toggleRemapping: (enabled: boolean) => Promise<void>;
  loadProfileForEdit: (id: string) => Promise<void>;
  deleteProfileById: (id: string) => Promise<void>;
  scanGames: () => Promise<void>;
  addManualGame: (title: string, exePath: string) => Promise<void>;
  assignProfileToGame: (gameId: string, profileId: string) => Promise<void>;
  removeGameById: (gameId: string) => Promise<void>;
  updateFallbackPolicy: (policy: FallbackPolicy) => Promise<void>;
  toggleAutoSwitch: (enabled: boolean) => Promise<void>;
  triggerRumbleTest: (deviceId: string) => Promise<void>;
}

export const useAppStore = create<AppState>((set, get) => ({
  page: 'dashboard',
  engineConnected: false,
  engineError: null,
  engineStatus: null,
  devices: [],
  selectedDeviceId: null,
  liveInput: null,
  livePreviewEnabled: false,
  profiles: [],
  games: [],
  fallbackPolicy: 'desktop_profile',
  autoSwitchEnabled: true,
  editingProfile: createDefaultLocalProfile(),
  appliedProfileSnapshot: JSON.stringify(createDefaultLocalProfile()),
  selectedButton: 'BTN_SOUTH',
  previewFamily: 'Xbox',
  toast: null,

  setPage: (page) => set({ page }),
  setSelectedButton: (selectedButton) => set({ selectedButton }),
  setPreviewFamily: (previewFamily) => set({ previewFamily }),
  setEditingProfile: (editingProfile) => set({ editingProfile }),
  setLiveInput: (liveInput) => set({ liveInput }),
  setDevices: (devices) => {
    const prev = get().selectedDeviceId;
    const stillExists = prev && devices.some((d) => d.id === prev);
    const nextId = stillExists ? prev : prev === '' ? '' : devices[0]?.id ?? null;
    const activeDev = devices.find((d) => d.id === nextId) ?? devices[0];
    set((st) => ({
      devices,
      selectedDeviceId: nextId,
      previewFamily: activeDev?.family === 'DualSense' || activeDev?.family === 'DualShock4' ? 'DualSense' : activeDev ? 'Xbox' : st.previewFamily,
    }));
    if (nextId && nextId !== prev) {
      void ipc.setSelectedDevice(nextId).catch(() => {});
    }
  },
  setEngineStatus: (engineStatus) => set({ engineStatus, engineConnected: true, engineError: null }),
  clearToast: () => set({ toast: null }),

  refreshAll: async () => {
    try {
      const [status, devices, profiles, active, gamesRes] = await Promise.all([
        ipc.getEngineStatus(),
        ipc.getConnectedDevices(),
        ipc.listProfiles(),
        ipc.getActiveProfile(),
        ipc.listGames(),
      ]);
      const resolvedProfile = active ?? get().editingProfile;
      const engineSelected = status.selected_device_id || null;
      const nextDeviceId = engineSelected ?? (devices[0]?.id ?? null);
      const activeDev = devices.find((d) => d.id === nextDeviceId) ?? devices[0];
      // If Core started in Auto ("") mode and we default UI to the first device, lock Core to match immediately.
      if (!engineSelected && nextDeviceId) {
        void ipc.setSelectedDevice(nextDeviceId).catch(() => {});
      }
      set({
        engineConnected: true,
        engineError: null,
        engineStatus: status,
        devices,
        selectedDeviceId: nextDeviceId,
        previewFamily: activeDev?.family === 'DualSense' || activeDev?.family === 'DualShock4' ? 'DualSense' : 'Xbox',
        profiles,
        games: gamesRes.games ?? [],
        fallbackPolicy: gamesRes.fallback_policy ?? 'desktop_profile',
        autoSwitchEnabled: gamesRes.auto_switch_enabled ?? true,
        editingProfile: resolvedProfile,
        appliedProfileSnapshot: JSON.stringify(resolvedProfile),
        livePreviewEnabled: status.live_preview_enabled,
      });
    } catch (err) {
      set({
        engineConnected: false,
        engineError: err instanceof Error ? err.message : String(err),
      });
    }
  },

  selectDevice: async (deviceId) => {
    const normalized = deviceId ?? '';
    const dev = get().devices.find((d) => d.id === normalized);
    set((st) => ({
      selectedDeviceId: normalized,
      liveInput: null,
      previewFamily: dev
        ? dev.family === 'DualSense' || dev.family === 'DualShock4'
          ? 'DualSense'
          : 'Xbox'
        : st.previewFamily,
    }));
    try {
      await ipc.setSelectedDevice(normalized);
    } catch {
      // ignore in browser preview
    }
  },

  toggleLivePreview: async (enabled) => {
    set({ livePreviewEnabled: enabled });
    try {
      await ipc.setLivePreview(enabled);
    } catch {
      // Keep local toggle state if disconnected
    }
  },

  applyEditingProfile: async () => {
    const profile = get().editingProfile;
    try {
      await ipc.applyProfile(profile);
      const profiles = await ipc.listProfiles();
      const status = await ipc.getEngineStatus();
      set({
        profiles,
        engineStatus: status,
        appliedProfileSnapshot: JSON.stringify(profile),
        toast: { type: 'ok', text: `Applied "${profile.name}" with hot reload.` },
      });
    } catch (err) {
      set({
        toast: {
          type: 'err',
          text: err instanceof Error ? err.message : 'Failed to apply profile.',
        },
      });
    }
  },

  triggerEmergencyStop: async () => {
    try {
      await ipc.emergencyStop();
      const status = await ipc.getEngineStatus();
      set({
        engineStatus: status,
        toast: { type: 'ok', text: 'Emergency Stop executed — all owned outputs released.' },
      });
    } catch (err) {
      set({
        toast: {
          type: 'err',
          text: err instanceof Error ? err.message : 'Emergency stop failed.',
        },
      });
    }
  },

  toggleRemapping: async (enabled) => {
    try {
      await ipc.setRemappingEnabled(enabled);
      const status = await ipc.getEngineStatus();
      set({ engineStatus: status });
    } catch {
      // ignore
    }
  },

  loadProfileForEdit: async (id) => {
    try {
      const p = await ipc.getProfile(id);
      set({
        editingProfile: p,
        appliedProfileSnapshot: JSON.stringify(p),
        page: 'mapping',
      });
    } catch (err) {
      set({
        toast: { type: 'err', text: err instanceof Error ? err.message : 'Failed to load profile.' },
      });
    }
  },

  deleteProfileById: async (id) => {
    try {
      await ipc.deleteProfile(id);
      const profiles = await ipc.listProfiles();
      set({ profiles, toast: { type: 'ok', text: `Deleted profile "${id}".` } });
    } catch (err) {
      set({
        toast: { type: 'err', text: err instanceof Error ? err.message : 'Failed to delete profile.' },
      });
    }
  },

  scanGames: async () => {
    try {
      const games = await ipc.scanInstalledGames();
      set({ games, toast: { type: 'ok', text: `Scanned launchers: ${games.length} game(s) in library.` } });
    } catch (err) {
      set({ toast: { type: 'err', text: err instanceof Error ? err.message : 'Game scan failed.' } });
    }
  },

  addManualGame: async (title, exePath) => {
    try {
      await ipc.addGame(title, exePath);
      const res = await ipc.listGames();
      set({ games: res.games, toast: { type: 'ok', text: `Added "${title || exePath}".` } });
    } catch (err) {
      set({ toast: { type: 'err', text: err instanceof Error ? err.message : 'Failed to add game.' } });
    }
  },

  assignProfileToGame: async (gameId, profileId) => {
    try {
      await ipc.assignGameProfile(gameId, profileId);
      const res = await ipc.listGames();
      set({ games: res.games, toast: { type: 'ok', text: 'Updated per-game profile assignment.' } });
    } catch (err) {
      set({ toast: { type: 'err', text: err instanceof Error ? err.message : 'Assignment failed.' } });
    }
  },

  removeGameById: async (gameId) => {
    try {
      await ipc.deleteGame(gameId);
      const res = await ipc.listGames();
      set({ games: res.games, toast: { type: 'ok', text: 'Removed game from library.' } });
    } catch (err) {
      set({ toast: { type: 'err', text: err instanceof Error ? err.message : 'Delete failed.' } });
    }
  },

  updateFallbackPolicy: async (policy) => {
    set({ fallbackPolicy: policy });
    try {
      await ipc.setFallbackPolicy(policy);
    } catch {
      // ignore
    }
  },

  toggleAutoSwitch: async (enabled) => {
    set({ autoSwitchEnabled: enabled });
    try {
      await ipc.setAutoSwitchEnabled(enabled);
    } catch {
      // ignore
    }
  },

  triggerRumbleTest: async (deviceId) => {
    try {
      await ipc.testRumble(deviceId, 0.7, 0.7, 300);
      set({ toast: { type: 'ok', text: `Sent 300ms rumble pulse to ${deviceId}.` } });
    } catch (err) {
      set({ toast: { type: 'err', text: err instanceof Error ? err.message : 'Rumble test failed.' } });
    }
  },
}));
