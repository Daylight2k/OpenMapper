import React, { useState } from 'react';
import { FolderOpen, FolderSearch, Gamepad2, Sparkles, Trash2, X } from 'lucide-react';
import { AiMappingModal } from '../../components/AiMappingModal';
import { useI18n } from '../../services/i18n';
import { pickGameExecutable } from '../../services/ipcClient';
import { useAppStore } from '../../store/useAppStore';
import type { FallbackPolicy, GameEntry } from '../../types/ipc';

function suggestGameTitleFromExe(exePath: string): string {
  const file = exePath.split(/[\\/]/).pop() ?? '';
  const stem = file.replace(/\.exe$/i, '').replace(/[_-]+/g, ' ').trim();
  if (!stem) return '';
  return stem
    .split(/\s+/)
    .map((w) => w.charAt(0).toUpperCase() + w.slice(1))
    .join(' ');
}

export const GameLibraryPage: React.FC = () => {
  const { t } = useI18n();
  const {
    games,
    profiles,
    fallbackPolicy,
    autoSwitchEnabled,
    scanGames,
    addManualGame,
    assignProfileToGame,
    removeGameById,
    updateFallbackPolicy,
    toggleAutoSwitch,
  } = useAppStore();

  const [pendingExePath, setPendingExePath] = useState<string | null>(null);
  const [pendingTitle, setPendingTitle] = useState('');
  const [aiTargetGame, setAiTargetGame] = useState<GameEntry | null>(null);

  const handleBrowseExe = async () => {
    const selected = await pickGameExecutable();
    if (!selected) return;
    setPendingExePath(selected);
    setPendingTitle(suggestGameTitleFromExe(selected));
  };

  const handleConfirmAdd = async (e: React.FormEvent) => {
    e.preventDefault();
    if (!pendingExePath) return;
    await addManualGame(pendingTitle.trim(), pendingExePath);
    setPendingExePath(null);
    setPendingTitle('');
  };

  return (
    <div className="space-y-6">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">{t('games.title')}</h1>
          <p className="text-sm text-slate-400">{t('games.subtitle')}</p>
        </div>

        <div className="flex flex-wrap items-center gap-2">
          <label className="inline-flex cursor-pointer items-center gap-2 rounded-lg border border-slate-700 bg-obsidian-900 px-3 py-2 text-xs text-slate-200">
            <input
              type="checkbox"
              checked={autoSwitchEnabled}
              onChange={(e) => void toggleAutoSwitch(e.target.checked)}
              className="h-3.5 w-3.5 accent-cyan-400"
            />
            <span>{t('games.autoSwitch')}</span>
          </label>

          <select
            value={fallbackPolicy}
            onChange={(e) => updateFallbackPolicy(e.target.value as FallbackPolicy)}
            className="rounded-lg border border-slate-700 bg-obsidian-900 px-3 py-2 text-xs text-slate-200"
          >
            <option value="desktop_profile">{t('games.fallbackDesktop')}</option>
            <option value="keep_last">{t('games.fallbackKeep')}</option>
          </select>

          <button
            onClick={handleBrowseExe}
            className="inline-flex items-center gap-1.5 rounded-lg border border-cyan-500/40 bg-cyan-500/15 px-3.5 py-2 text-xs font-semibold text-cyan-300 hover:bg-cyan-500/25"
          >
            <FolderOpen className="h-4 w-4" />
            {t('games.addExe')}
          </button>

          <button
            onClick={() => scanGames()}
            className="inline-flex items-center gap-1.5 rounded-lg bg-cyan-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400"
          >
            <FolderSearch className="h-4 w-4" />
            {t('games.scan')}
          </button>
        </div>
      </div>

      {/* 3:4 Portrait Cover Grid */}
      {games.length === 0 ? (
        <div className="rounded-xl border border-dashed border-slate-800 bg-obsidian-900/60 p-10 text-center text-xs text-slate-400">
          {t('games.empty')}
        </div>
      ) : (
        <div className="grid grid-cols-2 gap-4 sm:grid-cols-3 lg:grid-cols-4 xl:grid-cols-5">
          {games.map((g) => {
            const hasCover = Boolean(g.cover_data_url);
            const isExtractedIcon = Boolean(g.cover_data_url?.startsWith('data:image/bmp'));
            const initials = g.title
              .split(/\s+/)
              .slice(0, 2)
              .map((w) => w[0]?.toUpperCase() ?? '')
              .join('');

            return (
              <div
                key={g.id}
                className="group relative flex flex-col overflow-hidden rounded-xl border border-slate-800 bg-obsidian-900 shadow-lg transition-transform duration-150 hover:-translate-y-0.5 hover:border-cyan-500/50"
              >
                {/* 3:4 Cover Art Container */}
                <div className="relative aspect-[3/4] w-full overflow-hidden bg-gradient-to-br from-slate-900 via-obsidian-850 to-slate-950">
                  {hasCover ? (
                    isExtractedIcon ? (
                      <>
                        <img
                          src={g.cover_data_url}
                          alt=""
                          aria-hidden
                          className="h-full w-full scale-150 object-cover opacity-25 blur-xl"
                        />
                        <div className="absolute inset-0 flex items-center justify-center p-6">
                          <img
                            src={g.cover_data_url}
                            alt={g.title}
                            className="h-20 w-20 rounded-xl object-contain drop-shadow-2xl"
                          />
                        </div>
                      </>
                    ) : (
                      <img
                        src={g.cover_data_url}
                        alt={g.title}
                        className="h-full w-full object-cover transition-transform duration-300 group-hover:scale-105"
                      />
                    )
                  ) : (
                    <div className="flex h-full w-full flex-col items-center justify-center gap-2 p-4 text-center">
                      <div className="flex h-16 w-16 items-center justify-center rounded-2xl border border-slate-700/60 bg-obsidian-800/80 text-xl font-bold text-cyan-400">
                        {initials || <Gamepad2 className="h-7 w-7" />}
                      </div>
                      <span className="line-clamp-2 text-xs font-medium text-slate-400">{g.title}</span>
                    </div>
                  )}

                  {/* Top overlay badges */}
                  <div className="absolute inset-x-2 top-2 flex items-center justify-between">
                    <span className="rounded-md bg-obsidian-950/80 px-2 py-0.5 text-[10px] font-semibold uppercase tracking-wide text-cyan-300 backdrop-blur-sm">
                      {g.platform}
                    </span>
                    <button
                      onClick={() => removeGameById(g.id)}
                      className="rounded-md bg-obsidian-950/80 p-1 text-slate-400 opacity-0 backdrop-blur-sm transition-opacity hover:bg-rose-500/80 hover:text-white group-hover:opacity-100"
                      title="Remove game"
                    >
                      <Trash2 className="h-3.5 w-3.5" />
                    </button>
                  </div>

                  {/* Bottom gradient title */}
                  <div className="absolute inset-x-0 bottom-0 bg-gradient-to-t from-obsidian-950 via-obsidian-950/85 to-transparent p-3 pt-10">
                    <div className="truncate text-sm font-bold text-white" title={g.title}>
                      {g.title}
                    </div>
                    <div
                      className="mt-0.5 truncate font-mono text-[10px] text-slate-400"
                      title={g.executables.join(', ')}
                    >
                      {g.executables[0] ?? 'No .exe detected'}
                    </div>
                  </div>
                </div>

                {/* Profile Assignment & AI Footer */}
                <div className="space-y-1.5 border-t border-slate-800/80 bg-obsidian-950/60 p-2.5">
                  <select
                    value={g.assigned_profile_id}
                    onChange={(e) => assignProfileToGame(g.id, e.target.value)}
                    className="w-full rounded-md border border-slate-700/80 bg-obsidian-900 px-2 py-1.5 text-[11px] text-slate-200 focus:border-cyan-500 focus:outline-none"
                    title="Assigned Profile"
                  >
                    <option value="">Default Profile</option>
                    {profiles.map((p) => (
                      <option key={p.id} value={p.id}>
                        {p.name}
                      </option>
                    ))}
                  </select>
                  <button
                    onClick={() => setAiTargetGame(g)}
                    className="inline-flex w-full items-center justify-center gap-1.5 rounded-md border border-cyan-500/30 bg-cyan-500/10 px-2 py-1 text-[11px] font-medium text-cyan-300 hover:bg-cyan-500/20"
                  >
                    <Sparkles className="h-3 w-3" />
                    AI Suggest Mapping
                  </button>
                </div>
              </div>
            );
          })}
        </div>
      )}

      {/* Name Game Modal (appears after picking an .exe from Windows Explorer) */}
      {pendingExePath && (
        <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/70 p-4 backdrop-blur-sm">
          <form
            onSubmit={handleConfirmAdd}
            className="w-full max-w-md overflow-hidden rounded-2xl border border-slate-700/80 bg-obsidian-900 shadow-2xl"
          >
            <div className="flex items-center justify-between border-b border-slate-800 px-5 py-4">
              <div className="flex items-center gap-2 text-sm font-bold text-white">
                <FolderOpen className="h-4 w-4 text-cyan-400" />
                Enter Game Name
              </div>
              <button
                type="button"
                onClick={() => setPendingExePath(null)}
                className="rounded-lg p-1 text-slate-400 hover:bg-obsidian-800 hover:text-white"
              >
                <X className="h-4 w-4" />
              </button>
            </div>

            <div className="space-y-4 p-5">
              <div>
                <div className="text-[11px] font-medium text-slate-400">Selected Executable</div>
                <div
                  className="mt-1 truncate rounded-lg border border-slate-800 bg-obsidian-950 px-3 py-2 font-mono text-[11px] text-cyan-300"
                  title={pendingExePath}
                >
                  {pendingExePath}
                </div>
              </div>

              <div>
                <label className="text-xs font-medium text-slate-300">Game Name</label>
                <input
                  autoFocus
                  value={pendingTitle}
                  onChange={(e) => setPendingTitle(e.target.value)}
                  placeholder="Enter display name for this game..."
                  className="mt-1.5 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-white placeholder:text-slate-500 focus:border-cyan-500 focus:outline-none"
                />
              </div>
            </div>

            <div className="flex justify-end gap-2 border-t border-slate-800 px-5 py-3">
              <button
                type="button"
                onClick={() => setPendingExePath(null)}
                className="rounded-lg border border-slate-700 px-3.5 py-2 text-xs font-medium text-slate-300 hover:bg-obsidian-800"
              >
                Cancel
              </button>
              <button
                type="submit"
                disabled={!pendingTitle.trim()}
                className="rounded-lg bg-cyan-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400 disabled:opacity-40"
              >
                Add to Library
              </button>
            </div>
          </form>
        </div>
      )}

      {aiTargetGame && (
        <AiMappingModal
          open={true}
          initialGameTitle={aiTargetGame.title}
          gameId={aiTargetGame.id}
          executable={aiTargetGame.executables[0]}
          onClose={() => setAiTargetGame(null)}
        />
      )}
    </div>
  );
};
