import React, { useMemo, useState } from 'react';
import { Check, ClipboardPaste, Copy, Download, FileText, Share2, Upload, X } from 'lucide-react';
import { exportProfileJsonFile, importProfileJsonFile } from '../services/ipcClient';
import {
  decodeShareInput,
  encodeShareCode,
  formatReadableSummary,
} from '../services/profileShare';
import { useAppStore } from '../store/useAppStore';
import type { Profile } from '../types/ipc';

interface ShareProfileModalProps {
  open: boolean;
  initialTab?: 'share' | 'import';
  onClose: () => void;
}

export const ShareProfileModal: React.FC<ShareProfileModalProps> = ({
  open,
  initialTab = 'share',
  onClose,
}) => {
  const { editingProfile, setEditingProfile, applyEditingProfile, setPage } = useAppStore();

  const [tab, setTab] = useState<'share' | 'import'>(initialTab);
  const [copiedType, setCopiedType] = useState<'code' | 'summary' | 'json' | null>(null);
  const [exportError, setExportError] = useState<string | null>(null);
  const [importText, setImportText] = useState('');
  const [importError, setImportError] = useState<string | null>(null);
  const [previewProfile, setPreviewProfile] = useState<Profile | null>(null);

  const shareCode = useMemo(() => encodeShareCode(editingProfile), [editingProfile]);

  if (!open) return null;

  const copyText = async (text: string, which: 'code' | 'summary') => {
    try {
      await navigator.clipboard.writeText(text);
      setCopiedType(which);
      setTimeout(() => setCopiedType(null), 2500);
    } catch {
      // ignore
    }
  };

  const handleExportJson = async () => {
    setExportError(null);
    try {
      const saved = await exportProfileJsonFile(
        `${editingProfile.id}.openmapper.json`,
        JSON.stringify(editingProfile, null, 2)
      );
      if (saved) {
        setCopiedType('json');
        setTimeout(() => setCopiedType(null), 2500);
      }
    } catch (err) {
      setExportError(err instanceof Error ? err.message : String(err));
    }
  };

  const handleImportJsonFile = async () => {
    setImportError(null);
    try {
      const content = await importProfileJsonFile();
      if (content) {
        handleImportChange(content);
      }
    } catch (err) {
      setImportError(err instanceof Error ? err.message : String(err));
    }
  };

  const handleImportChange = (val: string) => {
    setImportText(val);
    setImportError(null);
    if (!val.trim()) {
      setPreviewProfile(null);
      return;
    }
    try {
      const decoded = decodeShareInput(val);
      setPreviewProfile(decoded);
    } catch (err) {
      setPreviewProfile(null);
      setImportError(err instanceof Error ? err.message : String(err));
    }
  };

  const handlePasteClipboard = async () => {
    try {
      const txt = await navigator.clipboard.readText();
      handleImportChange(txt);
    } catch {
      setImportError('Không đọc được clipboard tự động. Bạn hãy dán (Ctrl+V) vào ô bên dưới.');
    }
  };

  const handleConfirmImport = async () => {
    if (!previewProfile) return;
    setEditingProfile(previewProfile);
    await applyEditingProfile();
    setPage('mapping');
    onClose();
  };

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/70 p-4 backdrop-blur-sm">
      <div className="flex max-h-[88vh] w-full max-w-xl flex-col overflow-hidden rounded-2xl border border-slate-700/80 bg-obsidian-900 shadow-2xl">
        {/* Header */}
        <div className="flex items-center justify-between border-b border-slate-800 px-5 py-4">
          <div className="flex items-center gap-2.5">
            <div className="flex h-8 w-8 items-center justify-center rounded-lg bg-cyan-500/20 text-cyan-300">
              <Share2 className="h-4 w-4" />
            </div>
            <div>
              <h2 className="text-sm font-bold text-white">Share &amp; Import Mapping</h2>
              <p className="text-[11px] text-slate-400">
                Chia sẻ nhanh qua mã <span className="font-mono text-cyan-300">OM2:...</span> (Discord/Messenger) hoặc file JSON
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

        {/* Tabs */}
        <div className="flex gap-1 border-b border-slate-800 bg-obsidian-950/60 px-5 py-2.5 text-xs">
          <button
            onClick={() => setTab('share')}
            className={`inline-flex items-center gap-1.5 rounded-lg px-3 py-1.5 font-semibold ${
              tab === 'share' ? 'bg-cyan-500/20 text-cyan-300' : 'text-slate-400 hover:text-white'
            }`}
          >
            <Upload className="h-3.5 w-3.5" />
            Chia sẻ / Xuất Profile
          </button>
          <button
            onClick={() => setTab('import')}
            className={`inline-flex items-center gap-1.5 rounded-lg px-3 py-1.5 font-semibold ${
              tab === 'import' ? 'bg-cyan-500/20 text-cyan-300' : 'text-slate-400 hover:text-white'
            }`}
          >
            <Download className="h-3.5 w-3.5" />
            Nhận / Nhập Profile
          </button>
        </div>

        {/* Body */}
        <div className="flex-1 space-y-4 overflow-y-auto p-5">
          {tab === 'share' ? (
            <>
              <div className="rounded-xl border border-slate-800 bg-obsidian-950/70 p-3.5">
                <div className="text-xs font-semibold text-white">{editingProfile.name}</div>
                <div className="mt-0.5 text-[11px] text-slate-400">
                  {editingProfile.controller_family} · {editingProfile.layers[0]?.mappings.length ?? 0} nút đã map
                </div>
              </div>

              <div>
                <label className="text-xs font-medium text-slate-400">Mã chia sẻ OpenMapper (OM2 Share Code)</label>
                <textarea
                  readOnly
                  rows={3}
                  value={shareCode}
                  className="mt-1.5 w-full rounded-lg border border-slate-700 bg-obsidian-950 p-2.5 font-mono text-[11px] text-cyan-300 focus:outline-none"
                />
              </div>

              <div className="flex flex-wrap gap-2">
                <button
                  onClick={() => copyText(shareCode, 'code')}
                  className="inline-flex flex-1 items-center justify-center gap-1.5 rounded-lg bg-cyan-500 px-3.5 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400"
                >
                  {copiedType === 'code' ? <Check className="h-4 w-4" /> : <Copy className="h-4 w-4" />}
                  {copiedType === 'code' ? 'Đã copy mã OM2!' : 'Copy Share Code'}
                </button>
                <button
                  onClick={() => copyText(formatReadableSummary(editingProfile), 'summary')}
                  className="inline-flex items-center justify-center gap-1.5 rounded-lg border border-slate-700 bg-obsidian-800 px-3.5 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50"
                >
                  {copiedType === 'summary' ? <Check className="h-3.5 w-3.5 text-emerald-400" /> : <FileText className="h-3.5 w-3.5" />}
                  {copiedType === 'summary' ? 'Đã copy bảng phím!' : 'Copy Bảng Phím'}
                </button>
                <button
                  onClick={handleExportJson}
                  className="inline-flex items-center justify-center gap-1.5 rounded-lg border border-slate-700 bg-obsidian-800 px-3.5 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50"
                >
                  {copiedType === 'json' ? <Check className="h-3.5 w-3.5 text-emerald-400" /> : <Upload className="h-3.5 w-3.5" />}
                  {copiedType === 'json' ? 'Đã xuất .JSON!' : 'Xuất file .JSON'}
                </button>
              </div>
              {exportError && (
                <div className="rounded-lg border border-rose-500/40 bg-rose-500/10 p-2.5 text-xs text-rose-300">
                  {exportError}
                </div>
              )}
            </>
          ) : (
            <>
              <div>
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <label className="text-xs font-medium text-slate-300">
                    Dán mã <span className="font-mono text-cyan-300">OM2:...</span> hoặc chọn file JSON:
                  </label>
                  <div className="flex items-center gap-1.5">
                    <button
                      onClick={handleImportJsonFile}
                      className="inline-flex items-center gap-1 rounded-md border border-cyan-500/40 bg-cyan-500/15 px-2.5 py-1 text-[11px] font-medium text-cyan-200 hover:bg-cyan-500/25"
                    >
                      <Download className="h-3.5 w-3.5" />
                      Nhập từ file .JSON
                    </button>
                    <button
                      onClick={handlePasteClipboard}
                      className="inline-flex items-center gap-1 rounded-md border border-emerald-500/40 bg-emerald-500/15 px-2.5 py-1 text-[11px] font-medium text-emerald-300 hover:bg-emerald-500/25"
                    >
                      <ClipboardPaste className="h-3.5 w-3.5" />
                      Dán Clipboard
                    </button>
                  </div>
                </div>
                <textarea
                  rows={4}
                  value={importText}
                  onChange={(e) => handleImportChange(e.target.value)}
                  placeholder="OM2:eyJzY2hlbWFfdmVyc2lvbiI6MS..."
                  className="mt-2 w-full rounded-lg border border-slate-700 bg-obsidian-950 p-2.5 font-mono text-[11px] text-slate-200 placeholder:text-slate-600 focus:border-cyan-500 focus:outline-none"
                />
              </div>

              {importError && (
                <div className="rounded-lg border border-rose-500/40 bg-rose-500/10 p-3 text-xs text-rose-300">
                  {importError}
                </div>
              )}

              {previewProfile && (
                <div className="space-y-3 rounded-xl border border-emerald-500/30 bg-obsidian-950/80 p-4">
                  <div className="flex items-center justify-between">
                    <div>
                      <div className="text-sm font-bold text-white">{previewProfile.name}</div>
                      <div className="text-[11px] text-slate-400">
                        ID: {previewProfile.id} · {previewProfile.controller_family}
                      </div>
                    </div>
                    <span className="rounded-full bg-emerald-500/15 px-2.5 py-0.5 text-[11px] font-medium text-emerald-300">
                      {previewProfile.layers[0]?.mappings.length ?? 0} nút hợp lệ
                    </span>
                  </div>
                  <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-3">
                    {(previewProfile.layers[0]?.mappings ?? []).slice(0, 12).map((m) => {
                      const act = m.activators[0]?.action;
                      const label =
                        act?.type === 'Key'
                          ? `Key: ${act.code}`
                          : act?.type === 'MouseButton'
                            ? `Mouse: ${act.button}`
                            : act?.type ?? 'None';
                      return (
                        <div
                          key={m.input}
                          className="flex items-center justify-between rounded bg-obsidian-900 px-2 py-1 text-[11px]"
                        >
                          <span className="font-mono text-cyan-300">{m.input}</span>
                          <span className="text-slate-200">{label}</span>
                        </div>
                      );
                    })}
                  </div>
                </div>
              )}
            </>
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
          {tab === 'import' && (
            <button
              onClick={handleConfirmImport}
              disabled={!previewProfile}
              className="inline-flex items-center gap-1.5 rounded-lg bg-emerald-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-emerald-400 disabled:opacity-40"
            >
              <Check className="h-4 w-4" />
              Import &amp; Áp dụng
            </button>
          )}
        </div>
      </div>
    </div>
  );
};
