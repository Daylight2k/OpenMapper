import React, { useEffect, useMemo, useState } from 'react';
import { Check, Eye, EyeOff, FolderKanban, Share2, Sparkles } from 'lucide-react';
import { DualSenseControllerSvg } from '../../assets/controllers/DualSenseControllerSvg';
import { XboxControllerSvg } from '../../assets/controllers/XboxControllerSvg';
import { AiMappingModal } from '../../components/AiMappingModal';
import { ShareProfileModal } from '../../components/ShareProfileModal';
import { useAppStore } from '../../store/useAppStore';
import type { ActivatorType, ButtonId, MappingAction, MouseButtonId } from '../../types/ipc';

const KEY_OPTIONS = [
  'Space', 'W', 'A', 'S', 'D', 'E', 'F', 'R', 'Q', 'C', 'V', '1', '2', '3', '4',
  'Escape', 'Enter', 'Tab', 'LShift', 'LCtrl', 'LAlt', 'Up', 'Down', 'Left', 'Right',
];

const MOUSE_BUTTONS: MouseButtonId[] = ['Left', 'Right', 'Middle', 'X1', 'X2'];
const ACTIVATORS: ActivatorType[] = ['SinglePress', 'Hold', 'LongPress', 'DoublePress', 'Toggle', 'Turbo'];

export const MappingStudioPage: React.FC = () => {
  const {
    editingProfile,
    appliedProfileSnapshot,
    setEditingProfile,
    profiles,
    engineStatus,
    loadProfileForEdit,
    selectedButton,
    setSelectedButton,
    previewFamily,
    setPreviewFamily,
    liveInput,
    livePreviewEnabled,
    toggleLivePreview,
    applyEditingProfile,
  } = useAppStore();

  const mainLayer = editingProfile.layers[0];
  const [aiModalOpen, setAiModalOpen] = useState(false);
  const [shareModalOpen, setShareModalOpen] = useState(false);
  const isAppliedInEngine = engineStatus?.active_profile_id === editingProfile.id;
  const hasUnsavedChanges = useMemo(
    () => JSON.stringify(editingProfile) !== appliedProfileSnapshot,
    [editingProfile, appliedProfileSnapshot]
  );

  // Auto-enable 60Hz live preview while Mapping Studio is open (Spec §12.4).
  useEffect(() => {
    toggleLivePreview(true);
    return () => {
      toggleLivePreview(false);
    };
  }, [toggleLivePreview]);

  const pressedButtons = useMemo(
    () => new Set<ButtonId>(liveInput?.pressed_buttons ?? []),
    [liveInput]
  );

  const mappedButtons = useMemo(
    () => new Set<ButtonId>(mainLayer.mappings.map((m) => m.input)),
    [mainLayer]
  );

  const currentMapping = mainLayer.mappings.find((m) => m.input === selectedButton);
  const currentActivator = currentMapping?.activators[0];

  const updateSelectedMapping = (action: MappingAction, triggerType?: ActivatorType) => {
    if (!selectedButton) return;
    const next = structuredClone(editingProfile);
    const layer = next.layers[0];
    const idx = layer.mappings.findIndex((m) => m.input === selectedButton);

    if (action.type === 'None') {
      if (idx >= 0) layer.mappings.splice(idx, 1);
    } else {
      const act = {
        trigger_type: triggerType ?? currentActivator?.trigger_type ?? 'SinglePress',
        hold_time_ms: currentActivator?.hold_time_ms ?? 300,
        double_press_window_ms: currentActivator?.double_press_window_ms ?? 300,
        turbo_interval_ms: currentActivator?.turbo_interval_ms ?? 80,
        action,
      };
      if (idx >= 0) {
        layer.mappings[idx].activators = [act];
      } else {
        layer.mappings.push({ input: selectedButton, activators: [act] });
      }
    }
    setEditingProfile(next);
  };

  return (
    <div className="flex h-full flex-col gap-5">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <div className="flex flex-wrap items-center gap-2.5">
            <h1 className="text-2xl font-bold tracking-tight text-white">Mapping Studio</h1>
            <span
              className={`rounded-full px-2.5 py-0.5 text-[11px] font-medium ${
                hasUnsavedChanges
                  ? 'bg-amber-500/15 text-amber-300'
                  : isAppliedInEngine
                    ? 'bg-emerald-500/15 text-emerald-300'
                    : 'bg-slate-800 text-slate-300'
              }`}
            >
              {hasUnsavedChanges
                ? 'Unsaved Changes'
                : isAppliedInEngine
                  ? 'Active in Core'
                  : 'Saved Profile'}
            </span>
          </div>
          <p className="mt-0.5 text-sm text-slate-400">
            Click any control on the controller to bind keyboard keys, mouse buttons, and activators.
          </p>
        </div>

        <div className="flex flex-wrap items-center gap-2">
          {/* Active Profile Switcher */}
          <div className="flex items-center gap-1.5 rounded-lg border border-slate-700 bg-obsidian-900 px-2.5 py-1.5">
            <FolderKanban className="h-3.5 w-3.5 text-cyan-400" />
            <span className="text-[11px] text-slate-400">Profile:</span>
            <select
              value={editingProfile.id}
              onChange={(e) => loadProfileForEdit(e.target.value)}
              className="max-w-[200px] bg-transparent text-xs font-semibold text-white focus:outline-none"
              title="Switch profile in Mapping Studio"
            >
              {!profiles.some((p) => p.id === editingProfile.id) && (
                <option value={editingProfile.id} className="bg-obsidian-900 text-white">
                  {editingProfile.name}
                </option>
              )}
              {profiles.map((p) => (
                <option key={p.id} value={p.id} className="bg-obsidian-900 text-white">
                  {p.name}
                </option>
              ))}
            </select>
          </div>
          <div className="flex rounded-lg border border-slate-800 bg-obsidian-900 p-0.5 text-xs">
            <button
              onClick={() => setPreviewFamily('Xbox')}
              className={`rounded-md px-3 py-1.5 font-medium ${
                previewFamily === 'Xbox' ? 'bg-cyan-500/20 text-cyan-300' : 'text-slate-400 hover:text-white'
              }`}
            >
              Xbox
            </button>
            <button
              onClick={() => setPreviewFamily('DualSense')}
              className={`rounded-md px-3 py-1.5 font-medium ${
                previewFamily === 'DualSense' ? 'bg-cyan-500/20 text-cyan-300' : 'text-slate-400 hover:text-white'
              }`}
            >
              DualSense
            </button>
          </div>

          <button
            onClick={() => toggleLivePreview(!livePreviewEnabled)}
            className={`inline-flex items-center gap-1.5 rounded-lg border px-3 py-2 text-xs font-medium ${
              livePreviewEnabled
                ? 'border-emerald-500/50 bg-emerald-500/15 text-emerald-300'
                : 'border-slate-700 bg-obsidian-800 text-slate-300'
            }`}
          >
            {livePreviewEnabled ? <Eye className="h-3.5 w-3.5" /> : <EyeOff className="h-3.5 w-3.5" />}
            Live Highlight
          </button>

          <button
            onClick={() => setShareModalOpen(true)}
            className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-obsidian-800 px-3 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50 hover:text-white"
          >
            <Share2 className="h-3.5 w-3.5" />
            Share / Import
          </button>

          <button
            onClick={() => setAiModalOpen(true)}
            className="inline-flex items-center gap-1.5 rounded-lg border border-cyan-500/40 bg-cyan-500/15 px-3 py-2 text-xs font-semibold text-cyan-300 hover:bg-cyan-500/25"
          >
            <Sparkles className="h-3.5 w-3.5" />
            AI Suggest
          </button>

          {hasUnsavedChanges && (
            <button
              onClick={() => applyEditingProfile()}
              className="inline-flex items-center gap-1.5 rounded-lg bg-cyan-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400"
            >
              <Check className="h-4 w-4" />
              Apply (Hot Reload)
            </button>
          )}
        </div>
      </div>

      <div className="grid flex-1 grid-cols-1 gap-5 lg:grid-cols-3">
        {/* Interactive Controller Canvas */}
        <div className="flex flex-col items-center justify-center rounded-xl border border-slate-800 bg-obsidian-900 p-6 lg:col-span-2">
          {previewFamily === 'DualSense' ? (
            <DualSenseControllerSvg
              selectedButton={selectedButton}
              pressedButtons={pressedButtons}
              mappedButtons={mappedButtons}
              leftStick={liveInput?.left_stick}
              rightStick={liveInput?.right_stick}
              leftTrigger={liveInput?.left_trigger}
              rightTrigger={liveInput?.right_trigger}
              onSelect={setSelectedButton}
            />
          ) : (
            <XboxControllerSvg
              selectedButton={selectedButton}
              pressedButtons={pressedButtons}
              mappedButtons={mappedButtons}
              leftStick={liveInput?.left_stick}
              rightStick={liveInput?.right_stick}
              leftTrigger={liveInput?.left_trigger}
              rightTrigger={liveInput?.right_trigger}
              onSelect={setSelectedButton}
            />
          )}
          <div className="mt-4 flex flex-wrap items-center justify-center gap-5 text-[11px] text-slate-400">
            <span className="flex items-center gap-1.5">
              <span className="h-2.5 w-2.5 rounded-full bg-cyan-400" /> Selected
            </span>
            <span className="flex items-center gap-1.5">
              <span className="h-2.5 w-2.5 rounded-full bg-cyan-900 ring-1 ring-cyan-400" /> Mapped
            </span>
            <span className="flex items-center gap-1.5">
              <span className="h-2.5 w-2.5 rounded-full bg-emerald-400 shadow-[0_0_8px_#34d399]" /> Live Pressed
            </span>
          </div>

          <div className="mt-3 flex min-h-7 flex-wrap items-center justify-center gap-1.5">
            {pressedButtons.size > 0 ? (
              Array.from(pressedButtons).map((btn) => (
                <button
                  key={btn}
                  onClick={() => setSelectedButton(btn)}
                  className="rounded-md border border-emerald-400/50 bg-emerald-500/20 px-2 py-0.5 font-mono text-[11px] font-semibold text-emerald-300"
                  title="Click to map this button"
                >
                  {btn}
                </button>
              ))
            ) : (
              <span className="text-[11px] text-slate-500">
                Press any button on your controller to highlight it live
              </span>
            )}
          </div>
        </div>

        {/* Mapping Inspector */}
        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-5">
          <div className="text-xs uppercase tracking-wider text-slate-400">Selected Control</div>
          <div className="mt-1 text-lg font-bold text-cyan-300">{selectedButton ?? 'None'}</div>

          {selectedButton && (
            <div className="mt-5 space-y-4">
              <div>
                <label className="block text-xs font-medium text-slate-400">Output Type</label>
                <select
                  value={currentActivator?.action.type ?? 'None'}
                  onChange={(e) => {
                    const v = e.target.value;
                    if (v === 'None') updateSelectedMapping({ type: 'None' });
                    else if (v === 'Key') updateSelectedMapping({ type: 'Key', code: 'Space' });
                    else if (v === 'MouseButton') updateSelectedMapping({ type: 'MouseButton', button: 'Left' });
                  }}
                  className="mt-1.5 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-slate-100"
                >
                  <option value="None">Unmapped</option>
                  <option value="Key">Keyboard Key</option>
                  <option value="MouseButton">Mouse Button</option>
                </select>
              </div>

              {currentActivator?.action.type === 'Key' && (
                <div>
                  <label className="block text-xs font-medium text-slate-400">Keyboard Key</label>
                  <select
                    value={currentActivator.action.code}
                    onChange={(e) => updateSelectedMapping({ type: 'Key', code: e.target.value })}
                    className="mt-1.5 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-slate-100"
                  >
                    {KEY_OPTIONS.map((k) => (
                      <option key={k} value={k}>
                        {k}
                      </option>
                    ))}
                  </select>
                </div>
              )}

              {currentActivator?.action.type === 'MouseButton' && (
                <div>
                  <label className="block text-xs font-medium text-slate-400">Mouse Button</label>
                  <select
                    value={currentActivator.action.button}
                    onChange={(e) =>
                      updateSelectedMapping({ type: 'MouseButton', button: e.target.value as MouseButtonId })
                    }
                    className="mt-1.5 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-slate-100"
                  >
                    {MOUSE_BUTTONS.map((mb) => (
                      <option key={mb} value={mb}>
                        {mb} Click
                      </option>
                    ))}
                  </select>
                </div>
              )}

              {currentActivator && (
                <div>
                  <label className="block text-xs font-medium text-slate-400">Activator</label>
                  <select
                    value={currentActivator.trigger_type}
                    onChange={(e) =>
                      updateSelectedMapping(currentActivator.action, e.target.value as ActivatorType)
                    }
                    className="mt-1.5 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-3 py-2 text-xs text-slate-100"
                  >
                    {ACTIVATORS.map((a) => (
                      <option key={a} value={a}>
                        {a}
                      </option>
                    ))}
                  </select>
                </div>
              )}

              <div className="border-t border-slate-800 pt-4">
                <div className="text-xs font-medium text-slate-400">Active Mappings ({mainLayer.mappings.length})</div>
                <div className="mt-2 max-h-44 space-y-1.5 overflow-y-auto pr-1">
                  {mainLayer.mappings.map((m) => {
                    const a = m.activators[0];
                    const desc =
                      a?.action.type === 'Key'
                        ? `Key: ${a.action.code}`
                        : a?.action.type === 'MouseButton'
                          ? `Mouse: ${a.action.button}`
                          : a?.action.type ?? 'None';
                    return (
                      <button
                        key={m.input}
                        onClick={() => setSelectedButton(m.input)}
                        className={`flex w-full items-center justify-between rounded-md px-2.5 py-1.5 text-left text-xs ${
                          selectedButton === m.input
                            ? 'bg-cyan-500/15 text-cyan-200'
                            : 'bg-obsidian-950/60 text-slate-300 hover:bg-obsidian-800'
                        }`}
                      >
                        <span className="font-mono text-[11px]">{m.input}</span>
                        <span className="text-slate-400">{desc}</span>
                      </button>
                    );
                  })}
                </div>
              </div>
            </div>
          )}
        </div>
      </div>
      <AiMappingModal
        open={aiModalOpen}
        initialGameTitle={
          editingProfile.id === 'desktop-default'
            ? ''
            : editingProfile.name.replace(/\s*\(AI Setup\)$/i, '')
        }
        executable={editingProfile.game_executables[0]}
        onClose={() => setAiModalOpen(false)}
      />
      <ShareProfileModal
        open={shareModalOpen}
        onClose={() => setShareModalOpen(false)}
      />
    </div>
  );
};
