import React from 'react';
import { Battery, Cable, Gamepad2, RefreshCw } from 'lucide-react';
import { useAppStore } from '../../store/useAppStore';

export const ControllersPage: React.FC = () => {
  const { devices, refreshAll, setPage } = useAppStore();

  return (
    <div className="space-y-6">
      <div className="flex items-center justify-between">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">Controllers</h1>
          <p className="text-sm text-slate-400">
            Detected physical controllers and their verified hardware capabilities.
          </p>
        </div>
        <button
          onClick={() => refreshAll()}
          className="inline-flex items-center gap-2 rounded-lg border border-slate-700 bg-obsidian-800 px-3.5 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50"
        >
          <RefreshCw className="h-3.5 w-3.5" />
          Rescan Devices
        </button>
      </div>

      {devices.length === 0 ? (
        <div className="rounded-xl border border-dashed border-slate-800 bg-obsidian-900/60 p-10 text-center">
          <Gamepad2 className="mx-auto h-10 w-10 text-slate-600" />
          <div className="mt-3 text-sm font-semibold text-slate-300">No physical controllers detected</div>
          <p className="mt-1 text-xs text-slate-500">
            Connect an Xbox (XInput), DualSense, DualShock 4, or Switch Pro controller via USB or Bluetooth.
          </p>
        </div>
      ) : (
        <div className="grid grid-cols-1 gap-4 lg:grid-cols-2">
          {devices.map((dev) => (
            <div key={dev.id} className="rounded-xl border border-slate-800 bg-obsidian-900 p-5">
              <div className="flex items-start justify-between">
                <div>
                  <div className="text-base font-semibold text-white">{dev.name}</div>
                  <div className="mt-1 flex items-center gap-3 text-xs text-slate-400">
                    <span className="inline-flex items-center gap-1">
                      <Cable className="h-3.5 w-3.5 text-cyan-400" />
                      {dev.connection_mode}
                    </span>
                    <span>Backend: {dev.backend}</span>
                    {dev.battery_percent !== null && (
                      <span className="inline-flex items-center gap-1 text-emerald-400">
                        <Battery className="h-3.5 w-3.5" />
                        {dev.battery_percent}%
                      </span>
                    )}
                  </div>
                </div>
                <span className="rounded-full bg-emerald-500/15 px-2.5 py-0.5 text-[11px] font-medium text-emerald-300">
                  Physical
                </span>
              </div>

              <div className="mt-4 flex flex-wrap gap-1.5">
                {[
                  ['Analog Triggers', dev.capabilities.analog_triggers],
                  ['Rumble', dev.capabilities.has_rumble],
                  ['Gyro', dev.capabilities.has_gyro],
                  ['Touchpad', dev.capabilities.has_touchpad],
                  ['LED', dev.capabilities.has_led],
                  ['Adaptive Triggers', dev.capabilities.has_adaptive_triggers],
                ].map(([label, supported]) => (
                  <span
                    key={String(label)}
                    className={`rounded-md px-2 py-0.5 text-[11px] ${
                      supported
                        ? 'bg-cyan-500/15 text-cyan-300'
                        : 'bg-slate-800/80 text-slate-500 line-through'
                    }`}
                  >
                    {String(label)}
                  </span>
                ))}
              </div>

              <div className="mt-4 flex gap-2">
                <button
                  onClick={() => setPage('tester')}
                  className="rounded-lg bg-cyan-500/15 px-3 py-1.5 text-xs font-medium text-cyan-300 hover:bg-cyan-500/25"
                >
                  Open Input Tester
                </button>
                <button
                  onClick={() => setPage('mapping')}
                  className="rounded-lg border border-slate-700 px-3 py-1.5 text-xs font-medium text-slate-300 hover:border-slate-500"
                >
                  Edit Mappings
                </button>
              </div>
            </div>
          ))}
        </div>
      )}
    </div>
  );
};
