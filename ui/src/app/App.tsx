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
    engineStatus,
    devices,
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

  const primaryDevice = devices[0];

  return (
    <div className="flex h-screen w-screen flex-col overflow-hidden bg-[#080b11] text-slate-100">
      <div className="flex flex-1 overflow-hidden">
        {/* Left Sidebar */}
        <aside className="flex w-56 flex-col border-r border-slate-800/80 bg-[#0b0f17]">
          <div className="border-b border-slate-800/80 px-4 py-4">
            <div className="flex items-center gap-2.5">
              <div className="flex h-8 w-8 items-center justify-center rounded-lg bg-cyan-500/15 text-cyan-400">
                <Gamepad2 className="h-5 w-5" />
              </div>
              <div className="text-base font-bold tracking-tight text-white">OpenMapper</div>
            </div>

            {/* Live Connected Controller Pill */}
            <div className="mt-3 flex items-center gap-1.5 rounded-full border border-slate-800 bg-[#101622] px-2.5 py-1 text-[11px]">
              <span
                className={`h-2 w-2 shrink-0 rounded-full ${
                  primaryDevice ? 'bg-emerald-400 shadow-[0_0_6px_#34d399]' : 'bg-amber-400'
                }`}
              />
              <span className="truncate text-slate-300">
                {primaryDevice ? `${primaryDevice.family} • Connected` : 'No Controller'}
              </span>
            </div>
          </div>

          <nav className="flex-1 space-y-0.5 py-3">
            {NAV_ITEMS.map(({ id, label, icon: Icon }) => {
              const active = page === id;
              return (
                <button
                  key={id}
                  onClick={() => setPage(id)}
                  className={`flex w-full items-center gap-3 border-l-2 px-4 py-2.5 text-xs font-medium transition-colors ${
                    active
                      ? 'border-cyan-400 bg-gradient-to-r from-cyan-500/15 to-transparent text-cyan-300'
                      : 'border-transparent text-slate-400 hover:bg-slate-800/40 hover:text-slate-100'
                  }`}
                >
                  <Icon className={`h-4 w-4 ${active ? 'text-cyan-400' : 'text-slate-500'}`} />
                  {label}
                </button>
              );
            })}
          </nav>

          <div className="border-t border-slate-800/80 p-3">
            <button
              onClick={() => triggerEmergencyStop()}
              className="flex w-full items-center justify-center gap-2 rounded-lg border border-rose-500/40 bg-rose-500/10 px-3 py-2 text-xs font-semibold text-rose-300 hover:bg-rose-500/20"
            >
              <OctagonAlert className="h-4 w-4" />
              Emergency Stop
            </button>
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
              className={`fixed bottom-10 right-5 z-50 rounded-lg border px-4 py-2.5 text-xs font-medium shadow-xl ${
                toast.type === 'ok'
                  ? 'border-emerald-500/40 bg-[#101622] text-emerald-300'
                  : 'border-rose-500/40 bg-[#101622] text-rose-300'
              }`}
            >
              {toast.text}
            </div>
          )}
        </main>
      </div>

      {/* Bottom Native Status Bar */}
      <footer className="flex h-7 items-center justify-between border-t border-slate-800/80 bg-[#090c12] px-4 text-[11px] text-slate-400">
        <div className="flex items-center gap-3 truncate">
          <span>
            Connected:{' '}
            <span className="text-slate-200">
              {primaryDevice ? `${primaryDevice.name} (${primaryDevice.backend})` : 'None'}
            </span>
          </span>
          {primaryDevice?.battery_percent !== null && primaryDevice?.battery_percent !== undefined && (
            <span>• Battery: {primaryDevice.battery_percent}%</span>
          )}
          <span>• Polling: {Math.round(engineStatus?.metrics.report_rate_hz ?? 0)}Hz</span>
          <span>• Profile: {engineStatus?.active_profile_name || 'Desktop Default'}</span>
        </div>
        <div className="flex items-center gap-2 shrink-0">
          <span className={`h-1.5 w-1.5 rounded-full ${engineConnected ? 'bg-emerald-400' : 'bg-amber-400'}`} />
          <span>{engineConnected ? 'Core Online' : 'Core Offline'}</span>
          <span>• v1.0</span>
        </div>
      </footer>
    </div>
  );
};
