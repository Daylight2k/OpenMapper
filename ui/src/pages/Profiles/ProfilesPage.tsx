import React, { useState } from 'react';
import { Download, Plus, Share2, Trash2, Upload } from 'lucide-react';
import { ShareProfileModal } from '../../components/ShareProfileModal';
import { createDefaultLocalProfile, useAppStore } from '../../store/useAppStore';

export const ProfilesPage: React.FC = () => {
  const {
    profiles,
    editingProfile,
    setEditingProfile,
    loadProfileForEdit,
    deleteProfileById,
    applyEditingProfile,
    setPage,
  } = useAppStore();
  const [newName, setNewName] = useState('');
  const [shareOpen, setShareOpen] = useState(false);

  const handleCreate = () => {
    const clean = newName.trim();
    if (!clean) return;
    const p = createDefaultLocalProfile();
    p.id = clean.toLowerCase().replace(/[^a-z0-9_-]+/g, '-').slice(0, 64) || `profile-${Date.now()}`;
    p.name = clean;
    setEditingProfile(p);
    setNewName('');
    setPage('mapping');
  };

  const handleExport = () => {
    const blob = new Blob([JSON.stringify(editingProfile, null, 2)], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `${editingProfile.id}.json`;
    a.click();
    URL.revokeObjectURL(url);
  };

  const handleImport = (e: React.ChangeEvent<HTMLInputElement>) => {
    const file = e.target.files?.[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = () => {
      try {
        const parsed = JSON.parse(String(reader.result));
        if (parsed.schema_version === 1 && parsed.id && parsed.layers) {
          setEditingProfile(parsed);
          applyEditingProfile();
        }
      } catch {
        // invalid json
      }
    };
    reader.readAsText(file);
  };

  return (
    <div className="space-y-6">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">Profiles</h1>
          <p className="text-sm text-slate-400">
            Local JSON profiles (schema v1). Export, import, edit, and hot-reload without restarting the engine.
          </p>
        </div>
        <div className="flex gap-2">
          <button
            onClick={() => setShareOpen(true)}
            className="inline-flex items-center gap-1.5 rounded-lg border border-cyan-500/40 bg-cyan-500/15 px-3 py-2 text-xs font-semibold text-cyan-300 hover:bg-cyan-500/25"
          >
            <Share2 className="h-3.5 w-3.5" />
            Share / Import Code
          </button>
          <button
            onClick={handleExport}
            className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-obsidian-800 px-3 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50"
          >
            <Download className="h-3.5 w-3.5" />
            Export Active
          </button>
          <label className="inline-flex cursor-pointer items-center gap-1.5 rounded-lg border border-slate-700 bg-obsidian-800 px-3 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50">
            <Upload className="h-3.5 w-3.5" />
            Import JSON
            <input type="file" accept=".json" onChange={handleImport} className="hidden" />
          </label>
        </div>
      </div>

      <div className="flex gap-2">
        <input
          value={newName}
          onChange={(e) => setNewName(e.target.value)}
          placeholder="New profile name (e.g. Cyberpunk 2077 - KBM)"
          className="flex-1 rounded-lg border border-slate-800 bg-obsidian-900 px-3.5 py-2 text-xs text-white placeholder:text-slate-500"
        />
        <button
          onClick={handleCreate}
          className="inline-flex items-center gap-1.5 rounded-lg bg-cyan-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400"
        >
          <Plus className="h-4 w-4" />
          Create Profile
        </button>
      </div>

      <div className="grid grid-cols-1 gap-3 md:grid-cols-2">
        {profiles.length === 0 ? (
          <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-5 text-xs text-slate-400">
            Editing local profile: <span className="font-semibold text-white">{editingProfile.name}</span>.
            Connect the Core Engine to persist and list saved profiles from disk.
          </div>
        ) : (
          profiles.map((p) => (
            <div
              key={p.id}
              className="flex items-center justify-between rounded-xl border border-slate-800 bg-obsidian-900 p-4"
            >
              <div>
                <div className="text-sm font-semibold text-white">{p.name}</div>
                <div className="mt-1 text-xs text-slate-400">
                  {p.controller_family} · {p.layer_count} layer(s) · {p.mapping_count} mapping(s)
                </div>
              </div>
              <div className="flex items-center gap-2">
                <button
                  onClick={() => loadProfileForEdit(p.id)}
                  className="rounded-lg bg-cyan-500/15 px-3 py-1.5 text-xs font-medium text-cyan-300 hover:bg-cyan-500/25"
                >
                  Edit
                </button>
                {p.id !== 'desktop-default' && (
                  <button
                    onClick={() => deleteProfileById(p.id)}
                    className="rounded-lg p-1.5 text-slate-400 hover:bg-rose-500/15 hover:text-rose-400"
                    title="Delete profile"
                  >
                    <Trash2 className="h-4 w-4" />
                  </button>
                )}
              </div>
            </div>
          ))
        )}
      </div>
      <ShareProfileModal open={shareOpen} onClose={() => setShareOpen(false)} />
    </div>
  );
};
