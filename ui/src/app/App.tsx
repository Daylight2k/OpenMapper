import React, { useEffect } from 'react';
import {
  Activity,
  FolderKanban,
  Gamepad2,
  Gauge,
  LayoutDashboard,
  Library,
  OctagonAlert,
  Settings,
  Sliders,
} from 'lucide-react';
import { ControllersPage } from '../pages/Controllers/ControllersPage';
import { DashboardPage } from '../pages/Dashboard/DashboardPage';
import { CalibrationPage } from '../pages/Calibration/CalibrationPage';
import { InputTesterPage } from '../pages/Calibration/InputTesterPage';
import { GameLibraryPage } from '../pages/GameLibrary/GameLibraryPage';
import { MappingStudioPage } from '../pages/MappingStudio/MappingStudioPage';
import { ProfilesPage } from '../pages/Profiles/ProfilesPage';
import { SettingsPage } from '../pages/Settings/SettingsPage';
import { subscribeCoreEvents } from '../services/ipcClient';
import { type NavPage, useAppStore } from '../store/useAppStore';

const NAV_ITEMS: { id: NavPage; label: string; icon: React.ComponentType<{ className?: string }> }[] = [
  { id: 'dashboard', label: 'Dashboard', icon: LayoutDashboard },
  { id: 'controllers', label: 'Controllers', icon: Gamepad2 },
  { id: 'mapping', label: 'Mapping Studio', icon: Sliders },
  { id: 'games', label: 'Game Library', icon: Library },
  { id: 'tester', label: 'Input Tester', icon: Activity },
  { id: 'calibration', label: 'Calibration', icon: Gauge },
  { id: 'profiles', label: 'Profiles', icon: FolderKanban },
  { id: 'settings', label: 'Settings', icon: Settings },
];

export const App: React.FC = () => {
  const {
    page,
    setPage,
    engineConnected,
    refreshAll,
    setLiveInput,
    setDevices,
    setEngineStatus,
    triggerEmergencyStop,
    toast,
    clearToast,
  } = useAppStore();

  useEffect(() => {
    refreshAll();
    let cleanup = () => {};
    subscribeCoreEvents({
      onLiveInput: setLiveInput,
      onDevicesChanged: setDevices,
      onEngineStatusChanged: setEngineStatus,
    }).then((fn) => {
      cleanup = fn;
    });
    return () => cleanup();
  }, [refreshAll, setLiveInput, setDevices, setEngineStatus]);

  useEffect(() => {
    if (!toast) return;
    const t = setTimeout(() => clearToast(), 4000);
    return () => clearTimeout(t);
  }, [toast, clearToast]);

  return (
    <div className="flex h-screen w-screen overflow-hidden bg-obsidian-950 text-slate-100">
      {/* Sidebar */}
      <aside className="flex w-56 flex-col border-r border-slate-800/80 bg-obsidian-900">
        <div className="flex items-center gap-2.5 border-b border-slate-800/80 px-5 py-4">
          <div className="flex h-8 w-8 items-center justify-center rounded-lg bg-cyan-500/20 text-cyan-400">
            <Gamepad2 className="h-5 w-5" />
          </div>
          <div>
            <div className="text-sm font-bold tracking-tight text-white">OpenMapper</div>
            <div className="text-[10px] font-medium uppercase tracking-widest text-cyan-400">v2.0 Core</div>
          </div>
        </div>

        <nav className="flex-1 space-y-1 p-3">
          {NAV_ITEMS.map(({ id, label, icon: Icon }) => (
            <button
              key={id}
              onClick={() => setPage(id)}
              className={`flex w-full items-center gap-2.5 rounded-lg px-3 py-2 text-xs font-medium transition-colors ${
                page === id
                  ? 'bg-cyan-500/15 text-cyan-300'
                  : 'text-slate-400 hover:bg-obsidian-800 hover:text-slate-100'
              }`}
            >
              <Icon className="h-4 w-4" />
              {label}
            </button>
          ))}
        </nav>

        <div className="border-t border-slate-800/80 p-3">
          <button
            onClick={() => triggerEmergencyStop()}
            className="flex w-full items-center justify-center gap-2 rounded-lg border border-rose-500/40 bg-rose-500/15 px-3 py-2 text-xs font-semibold text-rose-300 hover:bg-rose-500/25"
          >
            <OctagonAlert className="h-4 w-4" />
            Emergency Stop
          </button>
          <div className="mt-2.5 flex items-center justify-center gap-1.5 text-[11px] text-slate-500">
            <span className={`h-2 w-2 rounded-full ${engineConnected ? 'bg-emerald-400' : 'bg-amber-400'}`} />
            {engineConnected ? 'C++20 Core Online' : 'Core Offline'}
          </div>
        </div>
      </aside>

      {/* Main Content */}
      <main className="relative flex-1 overflow-y-auto p-6">
        {page === 'dashboard' && <DashboardPage />}
        {page === 'controllers' && <ControllersPage />}
        {page === 'mapping' && <MappingStudioPage />}
        {page === 'games' && <GameLibraryPage />}
        {page === 'tester' && <InputTesterPage />}
        {page === 'calibration' && <CalibrationPage />}
        {page === 'profiles' && <ProfilesPage />}
        {page === 'settings' && <SettingsPage />}

        {toast && (
          <div
            className={`fixed bottom-5 right-5 rounded-lg border px-4 py-2.5 text-xs font-medium shadow-xl ${
              toast.type === 'ok'
                ? 'border-emerald-500/40 bg-obsidian-850 text-emerald-300'
                : 'border-rose-500/40 bg-obsidian-850 text-rose-300'
            }`}
          >
            {toast.text}
          </div>
        )}
      </main>
    </div>
  );
};
