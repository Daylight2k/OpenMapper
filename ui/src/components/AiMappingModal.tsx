import React, { useEffect, useState } from 'react';
import { Check, ClipboardPaste, Copy, ExternalLink, Loader2, Sparkles, X } from 'lucide-react';
import {
  type AiMappingSuggestion,
  buildGeminiWebPrompt,
  loadAiConfig,
  parseAiJsonSuggestion,
  requestAiMappingSuggestion,
} from '../services/aiMappingAdvisor';
import { openExternalUrl } from '../services/ipcClient';
import { useAppStore } from '../store/useAppStore';

interface AiMappingModalProps {
  open: boolean;
  initialGameTitle?: string;
  gameId?: string;
  executable?: string;
  onClose: () => void;
}

function isPlaceholderTitle(t: string): boolean {
  const lower = t.trim().toLowerCase();
  return !lower || lower.startsWith('desktop default');
}

export const AiMappingModal: React.FC<AiMappingModalProps> = ({
  open,
  initialGameTitle = '',
  gameId,
  executable,
  onClose,
}) => {
  const {
    games,
    previewFamily,
    setEditingProfile,
    applyEditingProfile,
    assignProfileToGame,
    setPage,
  } = useAppStore();

  const cfg = loadAiConfig();
  const [mode, setMode] = useState<'gemini_web' | 'auto'>(
    cfg.provider === 'offline' ? 'gemini_web' : 'auto'
  );
  const [selectedGameId, setSelectedGameId] = useState<string>(gameId ?? '');
  const [selectedExe, setSelectedExe] = useState<string | undefined>(executable);
  const [gameTitle, setGameTitle] = useState(isPlaceholderTitle(initialGameTitle) ? '' : initialGameTitle);
  const [notes, setNotes] = useState('');
  const [pastedJson, setPastedJson] = useState('');
  const [copiedNotice, setCopiedNotice] = useState(false);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [result, setResult] = useState<AiMappingSuggestion | null>(null);

  // Sync state cleanly every time the modal opens for a new game/profile
  useEffect(() => {
    if (!open) return;
    setSelectedGameId(gameId ?? '');
    setSelectedExe(executable);
    setGameTitle(isPlaceholderTitle(initialGameTitle) ? '' : initialGameTitle);
    setPastedJson('');
    setResult(null);
    setError(null);
    setCopiedNotice(false);
  }, [open, initialGameTitle, gameId, executable]);

  if (!open) return null;

  const hasValidGameName = gameTitle.trim().length >= 2 && !isPlaceholderTitle(gameTitle);

  const handlePickLibraryGame = (id: string) => {
    setSelectedGameId(id);
    const found = games.find((g) => g.id === id);
    if (found) {
      setGameTitle(found.title);
      setSelectedExe(found.executables[0]);
      setError(null);
    } else {
      setSelectedExe(undefined);
    }
  };

  const handleCopyAndOpenGemini = async () => {
    const clean = gameTitle.trim();
    if (!hasValidGameName) {
      setError('Vui lòng chọn game trong thư viện hoặc nhập đúng tên game trước khi mở Gemini.');
      return;
    }
    setError(null);
    const prompt = buildGeminiWebPrompt(clean, previewFamily, notes.trim(), selectedExe);
    try {
      await navigator.clipboard.writeText(prompt);
      setCopiedNotice(true);
      setTimeout(() => setCopiedNotice(false), 4000);
    } catch {
      // ignore clipboard error, still open browser
    }
    await openExternalUrl('https://gemini.google.com/app');
  };

  const handleParseText = (text: string) => {
    setPastedJson(text);
    setError(null);
    if (!text.trim()) {
      setResult(null);
      return;
    }
    try {
      const suggestion = parseAiJsonSuggestion({
        rawText: text,
        gameTitle: gameTitle.trim() || 'Custom Game',
        executable: selectedExe,
        family: previewFamily,
      });
      setResult(suggestion);
    } catch (err) {
      setResult(null);
      setError(err instanceof Error ? err.message : String(err));
    }
  };

  const handlePasteFromClipboard = async () => {
    try {
      const text = await navigator.clipboard.readText();
      handleParseText(text);
    } catch {
      setError('Không đọc được clipboard tự động. Bạn hãy bấm Ctrl+V vào ô bên dưới.');
    }
  };

  const handleAutoGenerate = async () => {
    const clean = gameTitle.trim();
    if (!hasValidGameName) {
      setError('Vui lòng nhập tên game thật trước khi tạo mapping.');
      return;
    }
    setLoading(true);
    setError(null);
    try {
      const suggestion = await requestAiMappingSuggestion({
        gameTitle: clean,
        executable: selectedExe,
        family: previewFamily,
        notes: notes.trim(),
      });
      setResult(suggestion);
    } catch (err) {
      setError(err instanceof Error ? err.message : String(err));
    } finally {
      setLoading(false);
    }
  };

  const handleApply = async () => {
    if (!result) return;
    setEditingProfile(result.profile);
    await applyEditingProfile();
    if (selectedGameId) {
      await assignProfileToGame(selectedGameId, result.profile.id);
    }
    setPage('mapping');
    onClose();
  };

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/70 p-4 backdrop-blur-sm">
      <div className="flex max-h-[90vh] w-full max-w-2xl flex-col overflow-hidden rounded-2xl border border-slate-700/80 bg-obsidian-900 shadow-2xl">
        {/* Header */}
        <div className="flex items-center justify-between border-b border-slate-800 px-5 py-4">
          <div className="flex items-center gap-2.5">
            <div className="flex h-8 w-8 items-center justify-center rounded-lg bg-cyan-500/20 text-cyan-300">
              <Sparkles className="h-4 w-4" />
            </div>
            <div>
              <h2 className="text-sm font-bold text-white">AI Mapping Advisor</h2>
              <p className="text-[11px] text-slate-400">
                Gợi ý và tự động setup mapping tay cầm theo đúng phím PC của từng game
              </p>
            </div>
          </div>
          <button
            onClick={onClose}
            className="rounded-lg p-1.5 text-slate-400 hover:bg-obsidian-800 hover:text-white"
          >
            <X className="h-4 w-4" />
          </button>
        </div>

        {/* Mode Switch */}
        <div className="flex gap-1 border-b border-slate-800 bg-obsidian-950/60 px-5 py-2.5 text-xs">
          <button
            onClick={() => {
              setMode('gemini_web');
              setError(null);
            }}
            className={`rounded-lg px-3 py-1.5 font-semibold transition-colors ${
              mode === 'gemini_web'
                ? 'bg-cyan-500/20 text-cyan-300'
                : 'text-slate-400 hover:text-slate-200'
            }`}
          >
            Gemini trên trình duyệt (Miễn phí, không cần API Key)
          </button>
          <button
            onClick={() => {
              setMode('auto');
              setError(null);
            }}
            className={`rounded-lg px-3 py-1.5 font-semibold transition-colors ${
              mode === 'auto'
                ? 'bg-cyan-500/20 text-cyan-300'
                : 'text-slate-400 hover:text-slate-200'
            }`}
          >
            Tự động (API Key / Offline Preset)
          </button>
        </div>

        {/* Body */}
        <div className="flex-1 space-y-4 overflow-y-auto p-5">
          {games.length > 0 && (
            <div>
              <label className="text-xs font-medium text-slate-400">Chọn nhanh game từ Game Library</label>
              <select
                value={selectedGameId}
                onChange={(e) => handlePickLibraryGame(e.target.value)}
                className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-white"
              >
                <option value="">-- Hoặc tự nhập tên game bên dưới --</option>
                {games.map((g) => (
                  <option key={g.id} value={g.id}>
                    {g.title} ({g.executables[0] ?? g.platform})
                  </option>
                ))}
              </select>
            </div>
          )}

          <div className="grid grid-cols-1 gap-3 sm:grid-cols-2">
            <div>
              <label className="text-xs font-medium text-slate-300">
                Tên Game <span className="text-rose-400">*</span>
              </label>
              <input
                value={gameTitle}
                onChange={(e) => setGameTitle(e.target.value)}
                placeholder="Nhập tên game thật (VD: Valorant, Elden Ring, CS2...)"
                className={`mt-1 w-full rounded-lg border bg-obsidian-950 px-3 py-2 text-xs text-white placeholder:text-slate-500 focus:outline-none ${
                  hasValidGameName ? 'border-slate-700 focus:border-cyan-500' : 'border-amber-500/60 focus:border-amber-400'
                }`}
              />
            </div>
            <div>
              <label className="text-xs font-medium text-slate-400">Ghi chú phong cách chơi (tuỳ chọn)</label>
              <input
                value={notes}
                onChange={(e) => setNotes(e.target.value)}
                placeholder="VD: FPS bắn nhanh, ưu tiên né bằng B..."
                className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-white placeholder:text-slate-500"
              />
            </div>
          </div>

          {mode === 'gemini_web' ? (
            <div className="space-y-3 rounded-xl border border-slate-800 bg-obsidian-950/60 p-4">
              <div className="flex flex-wrap items-center justify-between gap-2">
                <div className="text-xs text-slate-300">
                  <span className="font-semibold text-cyan-300">Bước 1:</span>{' '}
                  {hasValidGameName ? (
                    <>
                      Copy prompt tra cứu phím cho <span className="font-bold text-white">&quot;{gameTitle.trim()}&quot;</span> và mở Gemini Web.
                    </>
                  ) : (
                    <span className="text-amber-300">Nhập tên game ở ô trên trước khi copy prompt.</span>
                  )}
                </div>
                <button
                  onClick={handleCopyAndOpenGemini}
                  disabled={!hasValidGameName}
                  className="inline-flex items-center gap-1.5 rounded-lg bg-cyan-500 px-3.5 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400 disabled:opacity-40"
                >
                  {copiedNotice ? <Copy className="h-3.5 w-3.5" /> : <ExternalLink className="h-3.5 w-3.5" />}
                  {copiedNotice ? 'Đã copy Prompt & mở Gemini!' : 'Copy Prompt & Mở Gemini Web'}
                </button>
              </div>

              <div className="border-t border-slate-800 pt-3">
                <div className="flex items-center justify-between">
                  <label className="text-xs text-slate-300">
                    <span className="font-semibold text-emerald-300">Bước 2:</span> Copy câu trả lời JSON từ Gemini rồi dán vào đây:
                  </label>
                  <button
                    onClick={handlePasteFromClipboard}
                    className="inline-flex items-center gap-1 rounded-md border border-emerald-500/40 bg-emerald-500/15 px-2.5 py-1 text-[11px] font-medium text-emerald-300 hover:bg-emerald-500/25"
                  >
                    <ClipboardPaste className="h-3.5 w-3.5" />
                    Dán từ Clipboard
                  </button>
                </div>
                <textarea
                  rows={4}
                  value={pastedJson}
                  onChange={(e) => handleParseText(e.target.value)}
                  placeholder='Dán nguyên câu trả lời JSON từ Gemini Web vào đây...'
                  className="mt-2 w-full rounded-lg border border-slate-700 bg-obsidian-950 p-2.5 font-mono text-[11px] text-slate-200 placeholder:text-slate-600 focus:border-cyan-500 focus:outline-none"
                />
              </div>
            </div>
          ) : (
            <button
              onClick={handleAutoGenerate}
              disabled={loading || !hasValidGameName}
              className="inline-flex w-full items-center justify-center gap-2 rounded-lg bg-cyan-500 px-4 py-2.5 text-xs font-semibold text-slate-950 hover:bg-cyan-400 disabled:opacity-50"
            >
              {loading ? <Loader2 className="h-4 w-4 animate-spin" /> : <Sparkles className="h-4 w-4" />}
              {loading
                ? 'Đang tạo layout tối ưu...'
                : cfg.provider === 'offline'
                  ? 'Tạo nhanh bằng Offline Smart Preset'
                  : `Gọi API (${cfg.model})`}
            </button>
          )}

          {error && (
            <div className="rounded-lg border border-rose-500/40 bg-rose-500/10 p-3 text-xs text-rose-300">
              {error}
            </div>
          )}

          {result && (
            <div className="space-y-4 rounded-xl border border-slate-800 bg-obsidian-950/70 p-4">
              <div className="flex flex-wrap items-center justify-between gap-2">
                <div>
                  <div className="text-sm font-bold text-white">{result.profile.name}</div>
                  <div className="text-[11px] text-cyan-300">
                    {result.genre} · Nguồn: {result.source}
                  </div>
                </div>
                <span className="rounded-full bg-emerald-500/15 px-2.5 py-0.5 text-[11px] font-medium text-emerald-300">
                  {result.profile.layers[0].mappings.length} nút hợp lệ
                </span>
              </div>

              <p className="text-xs leading-relaxed text-slate-300">{result.summary}</p>

              {result.tips.length > 0 && (
                <ul className="list-disc space-y-1 pl-4 text-[11px] text-slate-400">
                  {result.tips.map((t, i) => (
                    <li key={i}>{t}</li>
                  ))}
                </ul>
              )}

              <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-3">
                {result.profile.layers[0].mappings.map((m) => {
                  const act = m.activators[0]?.action;
                  const label =
                    act?.type === 'Key'
                      ? `Key: ${act.code}`
                      : act?.type === 'MouseButton'
                        ? `Mouse: ${act.button}`
                        : 'None';
                  return (
                    <div
                      key={m.input}
                      className="flex items-center justify-between rounded-md border border-slate-800 bg-obsidian-900 px-2.5 py-1.5 text-[11px]"
                    >
                      <span className="font-mono text-cyan-300">{m.input}</span>
                      <span className="font-medium text-slate-200">{label}</span>
                    </div>
                  );
                })}
              </div>
            </div>
          )}
        </div>

        {/* Footer */}
        <div className="flex items-center justify-end gap-2 border-t border-slate-800 px-5 py-3">
          <button
            onClick={onClose}
            className="rounded-lg border border-slate-700 px-3.5 py-2 text-xs font-medium text-slate-300 hover:bg-obsidian-800"
          >
            Đóng
          </button>
          <button
            onClick={handleApply}
            disabled={!result}
            className="inline-flex items-center gap-1.5 rounded-lg bg-emerald-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-emerald-400 disabled:opacity-40"
          >
            <Check className="h-4 w-4" />
            {selectedGameId ? 'Áp dụng & Gán cho Game' : 'Áp dụng vào Mapping Studio'}
          </button>
        </div>
      </div>
    </div>
  );
};
