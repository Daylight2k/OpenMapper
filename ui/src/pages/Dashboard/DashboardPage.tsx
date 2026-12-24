import React from 'react';
import { Activity, Cpu, Gamepad2, ShieldAlert, Zap } from 'lucide-react';
import { useAppStore } from '../../store/useAppStore';

export const DashboardPage: React.FC = () => {
  const { engineConnected, engineError, engineStatus, devices, setPage, refreshAll } = useAppStore();

  return (
    <div className="space-y-6">
      <div className="flex items-center justify-between">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">Dashboard</h1>
          <p className="text-sm text-slate-400">
            Real-time overview of connected controllers, active profile, and C++20 Core Engine status.
          </p>
        </div>
        <button
          onClick={() => refreshAll()}
          className="rounded-lg border border-slate-700 bg-obsidian-800 px-3.5 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50 hover:text-white"
        >
          Refresh Status
        </button>
      </div>

      {!engineConnected && (
        <div className="rounded-xl border border-amber-500/30 bg-amber-500/10 p-4 text-sm text-amber-200">
          <div className="font-semibold">Core Engine Not Connected</div>
          <p className="mt-1 text-xs text-amber-200/80">
            {engineError ?? 'Start OpenMapper via the Tauri desktop shell or launch openmapper-core.exe.'}
          </p>
        </div>
      )}

      <div className="grid grid-cols-1 gap-4 md:grid-cols-2 xl:grid-cols-4">
        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-4">
          <div className="flex items-center justify-between text-xs text-slate-400">
            <span>Engine Status</span>
            <Activity className="h-4 w-4 text-emerald-400" />
          </div>
          <div className="mt-2 text-xl font-bold text-white">
            {engineConnected ? (engineStatus?.remapping_enabled ? 'Active' : 'Paused') : 'Offline'}
          </div>
          <div className="mt-1 text-xs text-slate-400">
            {engineStatus
              ? `Avg ${engineStatus.metrics.avg_processing_us.toFixed(1)} µs · ${engineStatus.metrics.report_rate_hz.toFixed(0)} Hz`
              : 'Waiting for Named Pipe IPC'}
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-4">
          <div className="flex items-center justify-between text-xs text-slate-400">
            <span>Connected Controllers</span>
            <Gamepad2 className="h-4 w-4 text-cyan-400" />
          </div>
          <div className="mt-2 text-xl font-bold text-white">{devices.length}</div>
          <div className="mt-1 text-xs text-slate-400">
            {devices[0] ? `${devices[0].name} (${devices[0].connection_mode})` : 'No physical device detected'}
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-4">
          <div className="flex items-center justify-between text-xs text-slate-400">
            <span>Active Profile</span>
            <Zap className="h-4 w-4 text-cyan-400" />
          </div>
          <div className="mt-2 truncate text-lg font-bold text-white">
            {engineStatus?.active_profile_name || 'Desktop Default'}
          </div>
          <div className="mt-1 text-xs text-slate-400">
            Layer: <span className="text-cyan-300">{engineStatus?.active_layer_id || 'main'}</span>
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-4">
          <div className="flex items-center justify-between text-xs text-slate-400">
            <span>Virtual Backend</span>
            <Cpu className="h-4 w-4 text-amber-400" />
          </div>
          <div className="mt-2 text-base font-bold text-white">
            {engineStatus?.virtual_backend_available ? 'Ready' : 'Keyboard / Mouse Only'}
          </div>
          <div className="mt-1 text-xs text-slate-400">
            {engineStatus?.virtual_backend_name || 'VHF Phase 5 Pending (No ViGEmBus)'}
          </div>
        </div>
      </div>

      <div className="grid grid-cols-1 gap-4 lg:grid-cols-2">
        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-5">
          <h2 className="text-sm font-semibold text-white">Quick Actions</h2>
          <div className="mt-4 flex flex-wrap gap-3">
            <button
              onClick={() => setPage('mapping')}
              className="rounded-lg bg-cyan-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400"
            >
              Open Mapping Studio
            </button>
            <button
              onClick={() => setPage('tester')}
              className="rounded-lg border border-slate-700 bg-obsidian-800 px-4 py-2 text-xs font-semibold text-slate-200 hover:border-cyan-500/50"
            >
              Launch Input Tester
            </button>
            <button
              onClick={() => setPage('profiles')}
              className="rounded-lg border border-slate-700 bg-obsidian-800 px-4 py-2 text-xs font-semibold text-slate-200 hover:border-cyan-500/50"
            >
              Manage Profiles
            </button>
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-5">
          <div className="flex items-center gap-2 text-sm font-semibold text-white">
            <ShieldAlert className="h-4 w-4 text-emerald-400" />
            Safety & Output Ownership
          </div>
          <p className="mt-2 text-xs leading-relaxed text-slate-400">
            OpenMapper tracks every keyboard key and mouse button it holds. Profile switches, controller
            disconnects, shutdown, and Emergency Stop immediately release all owned outputs without
            affecting unrelated applications.
          </p>
        </div>
      </div>
    </div>
  );
};
