import React, { useEffect, useState } from 'react';
import {
  Activity,
  FolderKanban,
  Gamepad2,
  Gauge,
  LayoutDashboard,
  Library,
  Minimize2,
  OctagonAlert,
  Play,
  Power,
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
import { loadCloseBehavior, saveCloseBehavior } from '../services/closeBehavior';
import { useI18n } from '../services/i18n';
import { hideToTray, quitApp, subscribeCoreEvents } from '../services/ipcClient';
import {
  checkForUpdates,
  getCurrentAppVersion,
  getPostUpdateVerification,
  type UpdateCheckResult,
} from '../services/updater';
import { type NavPage, useAppStore } from '../store/useAppStore';

const NAV_ITEMS: { id: NavPage; labelKey: string; icon: React.ComponentType<{ className?: string }> }[] = [
  { id: 'dashboard', labelKey: 'nav.dashboard', icon: LayoutDashboard },
  { id: 'controllers', labelKey: 'nav.controllers', icon: Gamepad2 },
  { id: 'mapping', labelKey: 'nav.mapping', icon: Sliders },
  { id: 'games', labelKey: 'nav.games', icon: Library },
  { id: 'tester', labelKey: 'nav.tester', icon: Activity },
  { id: 'calibration', labelKey: 'nav.calibration', icon: Gauge },
  { id: 'profiles', labelKey: 'nav.profiles', icon: FolderKanban },
  { id: 'settings', labelKey: 'nav.settings', icon: Settings },
];

export const App: React.FC = () => {
  const { t } = useI18n();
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
    toggleRemapping,
    toast,
    clearToast,
  } = useAppStore();

  const [closePromptOpen, setClosePromptOpen] = useState(false);
  const [rememberCloseChoice, setRememberCloseChoice] = useState(true);
  const [appVersion, setAppVersion] = useState('...');
  const [availableUpdate, setAvailableUpdate] = useState<UpdateCheckResult | null>(null);
  const [postUpdateNotice, setPostUpdateNotice] = useState<{ type: 'ok' | 'err'; text: string } | null>(null);

  useEffect(() => {
    getCurrentAppVersion().then(setAppVersion);
    getPostUpdateVerification()
      .then((res) => {
        if (res && res.status !== 'none') {
          setPostUpdateNotice({
            type: res.status === 'verified' ? 'ok' : 'err',
            text: res.message,
          });
          setTimeout(() => setPostUpdateNotice(null), 6000);
        }
      })
      .catch(() => {});
    checkForUpdates()
      .then((info) => {
        if (info.has_update) setAvailableUpdate(info);
      })
      .catch(() => {
        // Offline or rate-limited; ignore silently on startup
      });
  }, []);

  useEffect(() => {
    refreshAll();
    let cancelled = false;
    let cleanup = () => {};
    subscribeCoreEvents({
      onLiveInput: setLiveInput,
      onDevicesChanged: setDevices,
      onEngineStatusChanged: setEngineStatus,
      onCloseRequested: () => {
        const pref = loadCloseBehavior();
        if (pref === 'tray') {
          void hideToTray();
        } else if (pref === 'quit') {
          void quitApp();
        } else {
          setRememberCloseChoice(true);
          setClosePromptOpen(true);
        }
      },
    }).then((fn) => {
      if (cancelled) {
        fn();
      } else {
        cleanup = fn;
      }
    });
    return () => {
      cancelled = true;
      cleanup();
    };
  }, [refreshAll, setLiveInput, setDevices, setEngineStatus]);

  const handleCloseDecision = (choice: 'tray' | 'quit') => {
    if (rememberCloseChoice) {
      saveCloseBehavior(choice);
    }
    setClosePromptOpen(false);
    if (choice === 'tray') {
      hideToTray();
    } else {
      quitApp();
    }
  };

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
                {primaryDevice ? `${primaryDevice.family} • ${t('status.connected')}` : t('status.noController')}
              </span>
            </div>
          </div>

          <nav className="flex-1 space-y-0.5 py-3">
            {NAV_ITEMS.map(({ id, labelKey, icon: Icon }) => {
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
                  {t(labelKey)}
                </button>
              );
            })}
          </nav>

          <div className="border-t border-slate-800/80 p-3">
            {engineStatus?.remapping_enabled === false ? (
              <button
                onClick={() => toggleRemapping(true)}
                className="flex w-full items-center justify-center gap-2 rounded-lg border border-emerald-500/50 bg-emerald-500/15 px-3 py-2 text-xs font-semibold text-emerald-300 shadow-[0_0_12px_rgba(16,185,129,0.2)] hover:bg-emerald-500/25"
              >
                <Play className="h-4 w-4" />
                {t('nav.startMapping')}
              </button>
            ) : (
              <button
                onClick={() => triggerEmergencyStop()}
                className="flex w-full items-center justify-center gap-2 rounded-lg border border-rose-500/40 bg-rose-500/10 px-3 py-2 text-xs font-semibold text-rose-300 hover:bg-rose-500/20"
              >
                <OctagonAlert className="h-4 w-4" />
                {t('nav.emergencyStop')}
              </button>
            )}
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

          {(toast || postUpdateNotice) && (
            <div
              className={`fixed bottom-10 right-5 z-50 rounded-lg border px-4 py-2.5 text-xs font-medium shadow-xl ${
                (toast ?? postUpdateNotice)?.type === 'ok'
                  ? 'border-emerald-500/40 bg-[#101622] text-emerald-300'
                  : 'border-rose-500/40 bg-[#101622] text-rose-300'
              }`}
            >
              {(toast ?? postUpdateNotice)?.text}
            </div>
          )}
        </main>
      </div>

      {/* First-Time Close Behavior Dialog (System Tray) */}
      {closePromptOpen && (
        <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/75 p-4 backdrop-blur-sm">
          <div className="w-full max-w-md overflow-hidden rounded-2xl border border-slate-700/80 bg-[#0d121c] shadow-2xl">
            <div className="border-b border-slate-800 px-5 py-4">
              <h2 className="text-sm font-bold text-white">{t('close.title')}</h2>
              <p className="mt-1 text-xs text-slate-400">{t('close.subtitle')}</p>
            </div>

            <div className="space-y-3 p-5">
              <button
                onClick={() => handleCloseDecision('tray')}
                className="flex w-full items-center gap-3 rounded-xl border border-cyan-500/40 bg-cyan-500/15 px-4 py-3 text-left transition-colors hover:bg-cyan-500/25"
              >
                <Minimize2 className="h-5 w-5 shrink-0 text-cyan-300" />
                <div>
                  <div className="text-xs font-bold text-cyan-200">{t('close.trayTitle')}</div>
                  <div className="text-[11px] text-slate-400">{t('close.trayDesc')}</div>
                </div>
              </button>

              <button
                onClick={() => handleCloseDecision('quit')}
                className="flex w-full items-center gap-3 rounded-xl border border-slate-700/80 bg-[#121824] px-4 py-3 text-left transition-colors hover:border-rose-500/50 hover:bg-rose-500/10"
              >
                <Power className="h-5 w-5 shrink-0 text-rose-400" />
                <div>
                  <div className="text-xs font-bold text-slate-200">{t('close.quitTitle')}</div>
                  <div className="text-[11px] text-slate-400">{t('close.quitDesc')}</div>
                </div>
              </button>

              <label className="flex items-center gap-2 pt-1 text-xs text-slate-300">
                <input
                  type="checkbox"
                  checked={rememberCloseChoice}
                  onChange={(e) => setRememberCloseChoice(e.target.checked)}
                  className="h-4 w-4 accent-cyan-400"
                />
                {t('close.remember')}
              </label>
            </div>

            <div className="flex justify-end border-t border-slate-800 px-5 py-3">
              <button
                onClick={() => setClosePromptOpen(false)}
                className="rounded-lg border border-slate-700 px-3.5 py-1.5 text-xs font-medium text-slate-300 hover:bg-slate-800"
              >
                {t('close.cancel')}
              </button>
            </div>
          </div>
        </div>
      )}

      {/* Bottom Native Status Bar */}
      <footer className="flex h-7 items-center justify-between border-t border-slate-800/80 bg-[#090c12] px-4 text-[11px] text-slate-400">
        <div className="flex items-center gap-3 truncate">
          <span>
            {t('status.connected')}:{' '}
            <span className="text-slate-200">
              {primaryDevice ? `${primaryDevice.name} (${primaryDevice.backend})` : t('status.none')}
            </span>
          </span>
          {primaryDevice?.battery_percent !== null && primaryDevice?.battery_percent !== undefined && (
            <span>• Battery: {primaryDevice.battery_percent}%</span>
          )}
          <span>• {t('status.polling')}: {Math.round(engineStatus?.metrics.report_rate_hz ?? 0)}Hz</span>
          <span>• {t('status.profile')}: {engineStatus?.active_profile_name || 'Desktop Default'}</span>
        </div>
        <div className="flex items-center gap-2 shrink-0">
          {availableUpdate && (
            <button
              onClick={() => setPage('settings')}
              className="rounded-full border border-cyan-500/40 bg-cyan-500/15 px-2 py-0.5 text-[10px] font-semibold text-cyan-300 hover:bg-cyan-500/25"
            >
              {t('update.badge')}: v{availableUpdate.latest_version}
            </button>
          )}
          <span className={`h-1.5 w-1.5 rounded-full ${engineConnected ? 'bg-emerald-400' : 'bg-amber-400'}`} />
          <span>{engineConnected ? t('status.coreOnline') : t('status.coreOffline')}</span>
          <span>• v{appVersion}</span>
        </div>
      </footer>
    </div>
  );
};
