import React, { useEffect, useState } from 'react';
import { Check, Download, Globe, Loader2, RefreshCw, Sparkles } from 'lucide-react';
import {
  type AiAdvisorConfig,
  type AiProvider,
  loadAiConfig,
  saveAiConfig,
} from '../../services/aiMappingAdvisor';
import {
  type CloseBehavior,
  loadCloseBehavior,
  saveCloseBehavior,
} from '../../services/closeBehavior';
import { LANGUAGE_OPTIONS, type LanguageCode, useI18n } from '../../services/i18n';
import {
  checkGitHubUpdate,
  downloadAndInstallUpdate,
  getCurrentAppVersion,
  type UpdateInfo,
} from '../../services/updater';
import { useAppStore } from '../../store/useAppStore';

export const SettingsPage: React.FC = () => {
  const { engineStatus, toggleRemapping } = useAppStore();
  const { lang, setLang, t } = useI18n();
  const [aiCfg, setAiCfg] = useState<AiAdvisorConfig>(() => loadAiConfig());
  const [closeBehavior, setCloseBehavior] = useState<CloseBehavior>(() => loadCloseBehavior());
  const [savedNotice, setSavedNotice] = useState(false);

  const [currentVersion, setCurrentVersion] = useState('1.0.5');
  const [checkingUpdate, setCheckingUpdate] = useState(false);
  const [installingUpdate, setInstallingUpdate] = useState(false);
  const [updateInfo, setUpdateInfo] = useState<UpdateInfo | null>(null);
  const [updateError, setUpdateError] = useState<string | null>(null);

  useEffect(() => {
    getCurrentAppVersion().then(setCurrentVersion);
  }, []);

  const handleCheckUpdate = async () => {
    setCheckingUpdate(true);
    setUpdateError(null);
    try {
      const info = await checkGitHubUpdate();
      setUpdateInfo(info);
    } catch (err) {
      setUpdateError(err instanceof Error ? err.message : String(err));
    } finally {
      setCheckingUpdate(false);
    }
  };

  const handleInstallUpdate = async () => {
    if (!updateInfo?.installerUrl || !updateInfo.installerName) return;
    setInstallingUpdate(true);
    setUpdateError(null);
    try {
      await downloadAndInstallUpdate(updateInfo.installerUrl, updateInfo.installerName);
    } catch (err) {
      setUpdateError(err instanceof Error ? err.message : String(err));
      setInstallingUpdate(false);
    }
  };

  const handleSaveAi = () => {
    saveAiConfig(aiCfg);
    setSavedNotice(true);
    setTimeout(() => setSavedNotice(false), 2500);
  };

  return (
    <div className="space-y-6">
      <div>
        <h1 className="text-2xl font-bold tracking-tight text-white">{t('settings.title')}</h1>
        <p className="text-sm text-slate-400">{t('settings.subtitle')}</p>
      </div>

      {/* Software Updates (GitHub Releases) */}
      <div className="space-y-4 rounded-xl border border-slate-800 bg-obsidian-900 p-5">
        <div className="flex flex-wrap items-center justify-between gap-3">
          <div>
            <div className="text-sm font-semibold text-white">{t('update.title')}</div>
            <div className="text-xs text-slate-400">{t('update.desc')}</div>
            <div className="mt-1 font-mono text-[11px] text-cyan-300">
              {t('update.current')}: v{currentVersion}
            </div>
          </div>
          <button
            onClick={handleCheckUpdate}
            disabled={checkingUpdate || installingUpdate}
            className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-obsidian-800 px-3.5 py-2 text-xs font-semibold text-slate-200 hover:border-cyan-500/50 hover:text-white disabled:opacity-50"
          >
            {checkingUpdate ? <Loader2 className="h-3.5 w-3.5 animate-spin" /> : <RefreshCw className="h-3.5 w-3.5" />}
            {checkingUpdate ? t('update.checking') : t('update.checkBtn')}
          </button>
        </div>

        {updateError && (
          <div className="rounded-lg border border-rose-500/40 bg-rose-500/10 p-3 text-xs text-rose-300">
            {updateError}
          </div>
        )}

        {updateInfo && !updateInfo.hasUpdate && (
          <div className="rounded-lg border border-emerald-500/30 bg-emerald-500/10 px-3.5 py-2.5 text-xs text-emerald-300">
            {t('update.upToDate')} (v{updateInfo.latestVersion})
          </div>
        )}

        {updateInfo && updateInfo.hasUpdate && (
          <div className="space-y-3 rounded-xl border border-cyan-500/40 bg-cyan-500/10 p-4">
            <div className="flex flex-wrap items-center justify-between gap-2">
              <div>
                <div className="text-sm font-bold text-white">
                  {t('update.available')}: <span className="text-cyan-300">v{updateInfo.latestVersion}</span>
                </div>
                {updateInfo.installerName && (
                  <div className="font-mono text-[11px] text-slate-300">
                    {updateInfo.installerName} ({(updateInfo.installerSizeBytes / (1024 * 1024)).toFixed(1)} MB)
                  </div>
                )}
              </div>
              {updateInfo.installerUrl && (
                <button
                  onClick={handleInstallUpdate}
                  disabled={installingUpdate}
                  className="inline-flex items-center gap-1.5 rounded-lg bg-cyan-500 px-4 py-2 text-xs font-bold text-slate-950 hover:bg-cyan-400 disabled:opacity-50"
                >
                  {installingUpdate ? <Loader2 className="h-4 w-4 animate-spin" /> : <Download className="h-4 w-4" />}
                  {installingUpdate ? t('update.downloading') : t('update.installBtn')}
                </button>
              )}
            </div>
          </div>
        )}
      </div>

      {/* General & Language Settings */}
      <div className="space-y-4 rounded-xl border border-slate-800 bg-obsidian-900 p-5">
        <div className="flex flex-wrap items-center justify-between gap-3">
          <div className="flex items-center gap-2.5">
            <Globe className="h-4 w-4 text-cyan-400" />
            <div>
              <div className="text-sm font-semibold text-white">{t('settings.languageTitle')}</div>
              <div className="text-xs text-slate-400">{t('settings.languageDesc')}</div>
            </div>
          </div>
          <select
            value={lang}
            onChange={(e) => setLang(e.target.value as LanguageCode)}
            className="rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-slate-100"
          >
            {LANGUAGE_OPTIONS.map((opt) => (
              <option key={opt.code} value={opt.code}>
                {opt.label}
              </option>
            ))}
          </select>
        </div>

        <div className="flex flex-wrap items-center justify-between gap-3 border-t border-slate-800 pt-4">
          <div>
            <div className="text-sm font-semibold text-white">{t('settings.closeTitle')}</div>
            <div className="text-xs text-slate-400">{t('settings.closeDesc')}</div>
          </div>
          <select
            value={closeBehavior}
            onChange={(e) => {
              const v = e.target.value as CloseBehavior;
              setCloseBehavior(v);
              saveCloseBehavior(v);
            }}
            className="rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-slate-100"
          >
            <option value="ask">{t('settings.closeAsk')}</option>
            <option value="tray">{t('settings.closeTray')}</option>
            <option value="quit">{t('settings.closeQuit')}</option>
          </select>
        </div>

        <div className="flex items-center justify-between border-t border-slate-800 pt-4">
          <div>
            <div className="text-sm font-semibold text-white">{t('settings.remappingTitle')}</div>
            <div className="text-xs text-slate-400">{t('settings.remappingDesc')}</div>
          </div>
          <input
            type="checkbox"
            checked={engineStatus?.remapping_enabled ?? true}
            onChange={(e) => toggleRemapping(e.target.checked)}
            className="h-4 w-4 accent-cyan-400"
          />
        </div>

        <div className="border-t border-slate-800 pt-4">
          <div className="text-sm font-semibold text-white">{t('settings.dataDirTitle')}</div>
          <div className="mt-1 font-mono text-xs text-emerald-300">
            {engineStatus?.data_dir || '%APPDATA%\\OpenMapper (C:\\Users\\<User>\\AppData\\Roaming\\OpenMapper)'}
          </div>
          <div className="mt-1 text-xs text-slate-500">{t('settings.dataDirDesc')}</div>
        </div>
      </div>

      {/* AI Mapping Advisor Config */}
      <div className="space-y-4 rounded-xl border border-slate-800 bg-obsidian-900 p-5">
        <div className="flex items-center gap-2 text-sm font-semibold text-white">
          <Sparkles className="h-4 w-4 text-cyan-400" />
          {t('settings.aiTitle')}
        </div>
        <p className="text-xs text-slate-400">{t('settings.aiDesc')}</p>

        <div className="grid grid-cols-1 gap-4 md:grid-cols-2">
          <div>
            <label className="text-xs font-medium text-slate-400">AI Provider</label>
            <select
              value={aiCfg.provider}
              onChange={(e) => {
                const provider = e.target.value as AiProvider;
                setAiCfg((prev) => ({
                  ...prev,
                  provider,
                  model:
                    provider === 'gemini'
                      ? 'gemini-2.5-flash'
                      : provider === 'openai_compatible'
                        ? 'gpt-4o-mini'
                        : prev.model,
                }));
              }}
              className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-slate-100"
            >
              <option value="offline">Offline Smart Presets / Gemini Web</option>
              <option value="gemini">Google Gemini API (Supports Web Search)</option>
              <option value="openai_compatible">OpenAI-Compatible / Local Ollama</option>
            </select>
          </div>

          {aiCfg.provider !== 'offline' && (
            <div>
              <label className="text-xs font-medium text-slate-400">Model</label>
              <input
                value={aiCfg.model}
                onChange={(e) => setAiCfg({ ...aiCfg, model: e.target.value })}
                placeholder="gemini-2.5-flash / gpt-4o-mini / llama3.1"
                className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-white"
              />
            </div>
          )}

          {aiCfg.provider !== 'offline' && (
            <div>
              <label className="text-xs font-medium text-slate-400">API Key</label>
              <input
                type="password"
                value={aiCfg.apiKey}
                onChange={(e) => setAiCfg({ ...aiCfg, apiKey: e.target.value })}
                placeholder="Paste your Gemini or OpenAI API key..."
                className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-white"
              />
            </div>
          )}

          {aiCfg.provider === 'openai_compatible' && (
            <div>
              <label className="text-xs font-medium text-slate-400">Base URL</label>
              <input
                value={aiCfg.baseUrl}
                onChange={(e) => setAiCfg({ ...aiCfg, baseUrl: e.target.value })}
                placeholder="https://api.openai.com/v1 or http://localhost:11434/v1"
                className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-white"
              />
            </div>
          )}
        </div>

        {aiCfg.provider === 'gemini' && (
          <label className="flex items-center gap-2 text-xs text-slate-300">
            <input
              type="checkbox"
              checked={aiCfg.enableWebSearch}
              onChange={(e) => setAiCfg({ ...aiCfg, enableWebSearch: e.target.checked })}
              className="h-4 w-4 accent-cyan-400"
            />
            Enable Google Search Grounding
          </label>
        )}

        <div className="flex items-center gap-3">
          <button
            onClick={handleSaveAi}
            className="inline-flex items-center gap-1.5 rounded-lg bg-cyan-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400"
          >
            <Check className="h-4 w-4" />
            {t('settings.saveAi')}
          </button>
          {savedNotice && <span className="text-xs text-emerald-400">{t('settings.saved')}</span>}
        </div>
      </div>

      {/* Engine Diagnostics Info */}
      <div className="space-y-4 rounded-xl border border-slate-800 bg-obsidian-900 p-5">
        <div>
          <div className="text-sm font-semibold text-white">IPC Endpoint</div>
          <div className="mt-1 font-mono text-xs text-cyan-300">
            \\.\pipe\openmapper_ipc_v1 &amp; \\.\pipe\openmapper_events_v1 (Protocol v1)
          </div>
        </div>

        <div className="border-t border-slate-800 pt-4">
          <div className="text-sm font-semibold text-white">Virtual Controller Backend</div>
          <div className="mt-1 text-xs text-slate-300">
            {engineStatus?.virtual_backend_name ?? 'None (VHF Phase 5 Pending)'}
          </div>
          <div className="mt-1 text-xs text-slate-500">
            {engineStatus?.virtual_backend_status ??
              'ViGEmBus is intentionally excluded. Windows Virtual HID Framework (VHF) UMDF2 backend is planned for Phase 5.'}
          </div>
        </div>
      </div>
    </div>
  );
};
