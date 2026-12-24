import React from 'react';
import { Battery, Bluetooth, Cable, CheckCircle2, Gamepad2, RefreshCw, Sliders, Activity, Vibrate } from 'lucide-react';
import { DualSenseControllerSvg } from '../../assets/controllers/DualSenseControllerSvg';
import { XboxControllerSvg } from '../../assets/controllers/XboxControllerSvg';
import { useI18n } from '../../services/i18n';
import { useAppStore } from '../../store/useAppStore';
import type { ButtonId } from '../../types/ipc';

const EMPTY_SET = new Set<ButtonId>();
const NOOP = () => {};

export const ControllersPage: React.FC = () => {
  const { t } = useI18n();
  const { devices, selectedDeviceId, refreshAll, selectDevice, setPage, triggerRumbleTest } = useAppStore();

  return (
    <div className="space-y-6">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">{t('controllers.title')}</h1>
          <p className="text-sm text-slate-400">{t('controllers.subtitle')}</p>
        </div>
        <button
          onClick={() => refreshAll()}
          className="inline-flex items-center gap-2 rounded-lg border border-slate-700 bg-obsidian-800 px-3.5 py-2 text-xs font-medium text-slate-200 transition-colors hover:border-cyan-500/50 hover:text-white"
        >
          <RefreshCw className="h-3.5 w-3.5" />
          {t('controllers.rescan')}
        </button>
      </div>

      {devices.length === 0 ? (
        <div className="rounded-2xl border border-dashed border-slate-800 bg-obsidian-900/60 p-12 text-center">
          <Gamepad2 className="mx-auto h-12 w-12 text-slate-600" />
          <div className="mt-3 text-sm font-semibold text-slate-300">{t('controllers.emptyTitle')}</div>
          <p className="mt-1 text-xs text-slate-500">{t('controllers.emptyDesc')}</p>
        </div>
      ) : (
        <div className="grid grid-cols-1 gap-5 lg:grid-cols-2">
          {devices.map((dev) => {
            const isSelected = selectedDeviceId === dev.id;
            const isPlayStation = dev.family === 'DualSense' || dev.family === 'DualShock4';
            const isBluetooth = dev.connection_mode === 'Bluetooth';

            const caps: [string, boolean][] = [
              [t('controllers.capAnalogTriggers'), dev.capabilities.analog_triggers],
              [t('controllers.capRumble'), dev.capabilities.has_rumble],
              [t('controllers.capGyro'), dev.capabilities.has_gyro],
              [t('controllers.capTouchpad'), dev.capabilities.has_touchpad],
              [t('controllers.capLed'), dev.capabilities.has_led],
              [t('controllers.capAdaptive'), dev.capabilities.has_adaptive_triggers],
            ];

            return (
              <div
                key={dev.id}
                onClick={() => void selectDevice(dev.id)}
                className={`group cursor-pointer overflow-hidden rounded-2xl border transition-all duration-200 ${
                  isSelected
                    ? 'border-cyan-500/70 bg-[#0d1320] shadow-[0_0_28px_rgba(34,211,238,0.14)]'
                    : 'border-slate-800/90 bg-obsidian-900 hover:border-slate-700 hover:bg-[#0e1422]'
                }`}
              >
                {/* Visual Controller Showcase Header */}
                <div className="relative flex h-48 items-center justify-center overflow-hidden border-b border-slate-800/80 bg-[radial-gradient(circle_at_50%_42%,rgba(34,211,238,0.14),rgba(8,11,17,0.96)_72%)] px-6 py-4">
                  {/* Top-left connection + backend pill */}
                  <div className="absolute left-3.5 top-3.5 flex items-center gap-1.5">
                    <span className="inline-flex items-center gap-1 rounded-full border border-slate-700/80 bg-[#0b101a]/90 px-2.5 py-0.5 text-[11px] font-medium text-slate-200 backdrop-blur-sm">
                      {isBluetooth ? (
                        <Bluetooth className="h-3 w-3 text-sky-400" />
                      ) : (
                        <Cable className="h-3 w-3 text-cyan-400" />
                      )}
                      {dev.connection_mode}
                    </span>
                    <span className="rounded-full border border-slate-800 bg-[#0b101a]/80 px-2 py-0.5 font-mono text-[10px] text-slate-400">
                      {dev.backend}
                    </span>
                  </div>

                  {/* Top-right status + battery */}
                  <div className="absolute right-3.5 top-3.5 flex items-center gap-1.5">
                    {dev.battery_percent !== null && (
                      <span className="inline-flex items-center gap-1 rounded-full border border-emerald-500/30 bg-emerald-500/10 px-2 py-0.5 text-[11px] font-semibold text-emerald-300">
                        <Battery className="h-3 w-3" />
                        {dev.battery_percent}%
                      </span>
                    )}
                    <span
                      className={`inline-flex items-center gap-1 rounded-full px-2.5 py-0.5 text-[11px] font-semibold ${
                        isSelected
                          ? 'border border-cyan-400/50 bg-cyan-500/20 text-cyan-200'
                          : 'border border-emerald-500/30 bg-emerald-500/15 text-emerald-300'
                      }`}
                    >
                      {isSelected && <CheckCircle2 className="h-3 w-3 text-cyan-300" />}
                      {isSelected ? t('mapping.active') : t('controllers.physical')}
                    </span>
                  </div>

                  {/* Controller Illustration */}
                  <div className="pointer-events-none w-56 transition-transform duration-300 group-hover:scale-105">
                    {isPlayStation ? (
                      <DualSenseControllerSvg
                        selectedButton={null}
                        pressedButtons={EMPTY_SET}
                        mappedButtons={EMPTY_SET}
                        onSelect={NOOP}
                      />
                    ) : (
                      <XboxControllerSvg
                        selectedButton={null}
                        pressedButtons={EMPTY_SET}
                        mappedButtons={EMPTY_SET}
                        onSelect={NOOP}
                      />
                    )}
                  </div>
                </div>

                {/* Card Body */}
                <div className="space-y-4 p-5">
                  <div className="flex items-baseline justify-between gap-2">
                    <div className="truncate text-base font-bold text-white">{dev.name}</div>
                    <span className="shrink-0 rounded-md border border-slate-800 bg-[#090d16] px-2 py-0.5 font-mono text-[11px] text-slate-400">
                      {dev.id}
                    </span>
                  </div>

                  {/* Hardware Capabilities */}
                  <div className="flex flex-wrap gap-1.5">
                    {caps.map(([label, supported]) => (
                      <span
                        key={label}
                        className={`rounded-md border px-2 py-0.5 text-[11px] font-medium ${
                          supported
                            ? 'border-cyan-500/30 bg-cyan-500/10 text-cyan-200'
                            : 'border-slate-800/80 bg-slate-900/50 text-slate-600'
                        }`}
                      >
                        {label}
                      </span>
                    ))}
                  </div>

                  {/* Action Bar */}
                  <div className="flex flex-wrap items-center gap-2 border-t border-slate-800/80 pt-3.5">
                    <button
                      onClick={(e) => {
                        e.stopPropagation();
                        void selectDevice(dev.id);
                        setPage('mapping');
                      }}
                      className="inline-flex flex-1 items-center justify-center gap-1.5 rounded-lg bg-gradient-to-r from-cyan-400 to-sky-400 px-3.5 py-2 text-xs font-bold text-slate-950 transition-all hover:brightness-110"
                    >
                      <Sliders className="h-3.5 w-3.5" />
                      {t('controllers.editMappings')}
                    </button>
                    <button
                      onClick={(e) => {
                        e.stopPropagation();
                        void selectDevice(dev.id);
                        setPage('tester');
                      }}
                      className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-[#121826] px-3.5 py-2 text-xs font-medium text-slate-200 transition-colors hover:border-cyan-500/50 hover:text-white"
                    >
                      <Activity className="h-3.5 w-3.5 text-cyan-400" />
                      {t('controllers.openTester')}
                    </button>
                    {dev.capabilities.has_rumble && (
                      <button
                        onClick={(e) => {
                          e.stopPropagation();
                          void triggerRumbleTest(dev.id);
                        }}
                        title={t('calibration.testRumble')}
                        className="inline-flex items-center justify-center rounded-lg border border-emerald-500/35 bg-emerald-500/10 p-2 text-emerald-300 transition-colors hover:bg-emerald-500/20"
                      >
                        <Vibrate className="h-4 w-4" />
                      </button>
                    )}
                  </div>
                </div>
              </div>
            );
          })}
        </div>
      )}
    </div>
  );
};
