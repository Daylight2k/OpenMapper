import React from 'react';
import {
  Activity,
  ArrowUpRight,
  Cpu,
  FolderKanban,
  Gamepad2,
  Library,
  RefreshCw,
  ShieldCheck,
  Sliders,
} from 'lucide-react';
import { DualSenseControllerSvg } from '../../assets/controllers/DualSenseControllerSvg';
import { XboxControllerSvg } from '../../assets/controllers/XboxControllerSvg';
import { useI18n } from '../../services/i18n';
import { useAppStore } from '../../store/useAppStore';
import type { ButtonId } from '../../types/ipc';

const EMPTY_SET = new Set<ButtonId>();
const NOOP = () => {};

export const DashboardPage: React.FC = () => {
  const { t } = useI18n();
  const {
    engineConnected,
    engineError,
    engineStatus,
    devices,
    selectedDeviceId,
    selectDevice,
    games,
    profiles,
    setPage,
    refreshAll,
  } = useAppStore();

  const activeDevice = devices.find((d) => d.id === selectedDeviceId) ?? devices[0] ?? null;
  const isPlayStation = activeDevice?.family === 'DualSense' || activeDevice?.family === 'DualShock4';

  return (
    <div className="space-y-6">
      {/* Header */}
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">{t('dashboard.title')}</h1>
          <p className="text-sm text-slate-400">{t('dashboard.subtitle')}</p>
        </div>
        <button
          onClick={() => refreshAll()}
          className="inline-flex items-center gap-2 rounded-lg border border-slate-700 bg-obsidian-800 px-3.5 py-2 text-xs font-medium text-slate-200 transition-colors hover:border-cyan-500/50 hover:text-white"
        >
          <RefreshCw className="h-3.5 w-3.5" />
          {t('dashboard.refresh')}
        </button>
      </div>

      {!engineConnected && (
        <div className="rounded-xl border border-amber-500/30 bg-amber-500/10 p-4 text-sm text-amber-200">
          <div className="font-semibold">{t('dashboard.offlineTitle')}</div>
          <p className="mt-1 text-xs text-amber-200/80">
            {engineError ?? t('dashboard.offlineDesc')}
          </p>
        </div>
      )}

      {/* Hero Active Controller & Profile Showcase */}
      <div className="relative overflow-hidden rounded-2xl border border-slate-800/90 bg-[radial-gradient(circle_at_78%_48%,rgba(34,211,238,0.15),rgba(11,15,24,0.98)_65%)] p-6">
        <div className="flex flex-col items-start justify-between gap-6 lg:flex-row lg:items-center">
          <div className="max-w-xl space-y-4">
            <div className="flex flex-wrap items-center gap-2">
              <span
                className={`inline-flex items-center gap-1.5 rounded-full border px-2.5 py-0.5 text-[11px] font-semibold ${
                  engineConnected && engineStatus?.remapping_enabled
                    ? 'border-emerald-500/40 bg-emerald-500/15 text-emerald-300'
                    : 'border-amber-500/40 bg-amber-500/15 text-amber-300'
                }`}
              >
                <span
                  className={`h-1.5 w-1.5 rounded-full ${
                    engineConnected && engineStatus?.remapping_enabled ? 'bg-emerald-400' : 'bg-amber-400'
                  }`}
                />
                {engineConnected
                  ? engineStatus?.remapping_enabled
                    ? t('dashboard.active')
                    : t('dashboard.paused')
                  : t('dashboard.offline')}
              </span>
              {activeDevice && (
                <span className="rounded-full border border-cyan-500/30 bg-cyan-500/10 px-2.5 py-0.5 font-mono text-[11px] text-cyan-200">
                  {activeDevice.name} [{activeDevice.id}]
                </span>
              )}
            </div>

            <div>
              <div className="text-xs font-medium uppercase tracking-wider text-slate-400">
                {t('dashboard.activeProfile')}
              </div>
              <div className="mt-1 text-2xl font-extrabold tracking-tight text-white">
                {engineStatus?.active_profile_name || 'Desktop Default'}
              </div>
              <div className="mt-1 flex flex-wrap items-center gap-3 text-xs text-slate-400">
                <span>
                  {t('dashboard.layer')}:{' '}
                  <span className="font-semibold text-cyan-300">{engineStatus?.active_layer_id || 'main'}</span>
                </span>
                {engineStatus && (
                  <>
                    <span>•</span>
                    <span className="font-mono">
                      {engineStatus.metrics.avg_processing_us.toFixed(1)} µs ·{' '}
                      {engineStatus.metrics.report_rate_hz.toFixed(0)} Hz
                    </span>
                  </>
                )}
              </div>
            </div>

            {/* Quick device switcher pills when multiple controllers are plugged in */}
            {devices.length > 1 && (
              <div className="flex flex-wrap items-center gap-1.5">
                {devices.map((d) => {
                  const sel = d.id === activeDevice?.id;
                  return (
                    <button
                      key={d.id}
                      onClick={() => void selectDevice(d.id)}
                      className={`rounded-lg border px-2.5 py-1 text-[11px] font-medium transition-colors ${
                        sel
                          ? 'border-cyan-400/60 bg-cyan-500/20 text-cyan-200'
                          : 'border-slate-700/80 bg-[#0d1320] text-slate-400 hover:border-slate-600 hover:text-slate-200'
                      }`}
                    >
                      {d.name} <span className="font-mono text-[10px] opacity-75">[{d.id}]</span>
                    </button>
                  );
                })}
              </div>
            )}

            <div className="flex flex-wrap gap-2.5 pt-1">
              <button
                onClick={() => setPage('mapping')}
                className="inline-flex items-center gap-2 rounded-lg bg-gradient-to-r from-cyan-400 to-sky-400 px-4 py-2 text-xs font-bold text-slate-950 shadow-[0_0_20px_rgba(34,211,238,0.28)] transition-all hover:brightness-110"
              >
                <Sliders className="h-3.5 w-3.5" />
                {t('dashboard.openMapping')}
              </button>
              <button
                onClick={() => setPage('controllers')}
                className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-[#121826] px-3.5 py-2 text-xs font-semibold text-slate-200 transition-colors hover:border-cyan-500/50 hover:text-white"
              >
                <Gamepad2 className="h-3.5 w-3.5 text-cyan-400" />
                {t('nav.controllers')} ({devices.length})
              </button>
              <button
                onClick={() => setPage('tester')}
                className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-[#121826] px-3.5 py-2 text-xs font-semibold text-slate-200 transition-colors hover:border-cyan-500/50 hover:text-white"
              >
                <Activity className="h-3.5 w-3.5 text-emerald-400" />
                {t('dashboard.launchTester')}
              </button>
            </div>
          </div>

          {/* Clickable Controller Visual -> opens Controllers view */}
          <button
            type="button"
            onClick={() => setPage('controllers')}
            className="group relative flex w-full max-w-[260px] shrink-0 items-center justify-center rounded-xl p-2 transition-transform duration-300 hover:scale-105 lg:w-64"
            title={t('nav.controllers')}
          >
            <div className="pointer-events-none w-full">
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
          </button>
        </div>
      </div>

      {/* Interactive Metric Cards (every card navigates to its corresponding view) */}
      <div className="grid grid-cols-1 gap-4 md:grid-cols-2 xl:grid-cols-4">
        {/* Connected Controllers -> ControllersPage */}
        <button
          type="button"
          onClick={() => setPage('controllers')}
          className="group flex flex-col justify-between rounded-xl border border-slate-800 bg-obsidian-900 p-4 text-left transition-all hover:-translate-y-0.5 hover:border-cyan-500/60 hover:bg-[#0e1524]"
        >
          <div className="flex w-full items-center justify-between text-xs text-slate-400">
            <span className="inline-flex items-center gap-1.5 font-medium">
              <Gamepad2 className="h-4 w-4 text-cyan-400" />
              {t('dashboard.connectedControllers')}
            </span>
            <ArrowUpRight className="h-4 w-4 text-slate-600 transition-colors group-hover:text-cyan-400" />
          </div>
          <div className="mt-3 text-2xl font-extrabold text-white">{devices.length}</div>
          <div className="mt-1 truncate text-xs text-slate-400">
            {activeDevice
              ? `${activeDevice.name} (${activeDevice.connection_mode})`
              : t('dashboard.noDevice')}
          </div>
        </button>

        {/* Active Profile -> ProfilesPage */}
        <button
          type="button"
          onClick={() => setPage('profiles')}
          className="group flex flex-col justify-between rounded-xl border border-slate-800 bg-obsidian-900 p-4 text-left transition-all hover:-translate-y-0.5 hover:border-cyan-500/60 hover:bg-[#0e1524]"
        >
          <div className="flex w-full items-center justify-between text-xs text-slate-400">
            <span className="inline-flex items-center gap-1.5 font-medium">
              <FolderKanban className="h-4 w-4 text-sky-400" />
              {t('nav.profiles')}
            </span>
            <ArrowUpRight className="h-4 w-4 text-slate-600 transition-colors group-hover:text-cyan-400" />
          </div>
          <div className="mt-3 text-2xl font-extrabold text-white">{profiles.length || 1}</div>
          <div className="mt-1 truncate text-xs text-slate-400">
            {engineStatus?.active_profile_name || 'Desktop Default'}
          </div>
        </button>

        {/* Engine Status -> InputTesterPage */}
        <button
          type="button"
          onClick={() => setPage('tester')}
          className="group flex flex-col justify-between rounded-xl border border-slate-800 bg-obsidian-900 p-4 text-left transition-all hover:-translate-y-0.5 hover:border-emerald-500/60 hover:bg-[#0e1524]"
        >
          <div className="flex w-full items-center justify-between text-xs text-slate-400">
            <span className="inline-flex items-center gap-1.5 font-medium">
              <Activity className="h-4 w-4 text-emerald-400" />
              {t('dashboard.engineStatus')}
            </span>
            <ArrowUpRight className="h-4 w-4 text-slate-600 transition-colors group-hover:text-emerald-400" />
          </div>
          <div className="mt-3 text-xl font-extrabold text-white">
            {engineConnected
              ? engineStatus?.remapping_enabled
                ? t('dashboard.active')
                : t('dashboard.paused')
              : t('dashboard.offline')}
          </div>
          <div className="mt-1 font-mono text-xs text-slate-400">
            {engineStatus
              ? `${engineStatus.metrics.avg_processing_us.toFixed(1)} µs · ${engineStatus.metrics.report_rate_hz.toFixed(0)} Hz`
              : t('dashboard.waitingIpc')}
          </div>
        </button>

        {/* Virtual Backend & Games -> GameLibraryPage / Settings */}
        <button
          type="button"
          onClick={() => setPage('games')}
          className="group flex flex-col justify-between rounded-xl border border-slate-800 bg-obsidian-900 p-4 text-left transition-all hover:-translate-y-0.5 hover:border-amber-500/60 hover:bg-[#0e1524]"
        >
          <div className="flex w-full items-center justify-between text-xs text-slate-400">
            <span className="inline-flex items-center gap-1.5 font-medium">
              <Library className="h-4 w-4 text-amber-400" />
              {t('nav.games')}
            </span>
            <ArrowUpRight className="h-4 w-4 text-slate-600 transition-colors group-hover:text-amber-400" />
          </div>
          <div className="mt-3 text-2xl font-extrabold text-white">{games.length}</div>
          <div className="mt-1 truncate text-xs text-slate-400">
            {engineStatus?.virtual_backend_available
              ? engineStatus.virtual_backend_name
              : t('dashboard.kbmOnly')}
          </div>
        </button>
      </div>

      {/* Bottom Row: Virtual Backend Status + Safety Card */}
      <div className="grid grid-cols-1 gap-4 lg:grid-cols-2">
        <button
          type="button"
          onClick={() => setPage('settings')}
          className="group rounded-xl border border-slate-800 bg-obsidian-900 p-5 text-left transition-all hover:border-cyan-500/50 hover:bg-[#0e1524]"
        >
          <div className="flex items-center justify-between">
            <div className="flex items-center gap-2 text-sm font-semibold text-white">
              <Cpu className="h-4 w-4 text-amber-400" />
              {t('dashboard.virtualBackend')}
            </div>
            <span
              className={`rounded-full px-2.5 py-0.5 text-[11px] font-semibold ${
                engineStatus?.virtual_backend_available
                  ? 'bg-emerald-500/15 text-emerald-300'
                  : 'bg-slate-800 text-slate-300'
              }`}
            >
              {engineStatus?.virtual_backend_available ? t('dashboard.ready') : t('dashboard.kbmOnly')}
            </span>
          </div>
          <p className="mt-2 text-xs leading-relaxed text-slate-400">
            {engineStatus?.virtual_backend_status || engineStatus?.virtual_backend_name || 'ViGEmBus (Xbox 360)'}
          </p>
        </button>

        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-5">
          <div className="flex items-center gap-2 text-sm font-semibold text-white">
            <ShieldCheck className="h-4 w-4 text-emerald-400" />
            {t('dashboard.safetyTitle')}
          </div>
          <p className="mt-2 text-xs leading-relaxed text-slate-400">{t('dashboard.safetyDesc')}</p>
        </div>
      </div>
    </div>
  );
};
