import React, { useEffect, useMemo, useState } from 'react';
import { Check, Gamepad2, Keyboard, Mouse, Share2, Sparkles } from 'lucide-react';
import { DualSenseControllerSvg } from '../../assets/controllers/DualSenseControllerSvg';
import { XboxControllerSvg } from '../../assets/controllers/XboxControllerSvg';
import { AiMappingModal } from '../../components/AiMappingModal';
import { ShareProfileModal } from '../../components/ShareProfileModal';
import { useI18n } from '../../services/i18n';
import { useAppStore } from '../../store/useAppStore';
import type { ActivatorType, ButtonId, MappingAction, MouseButtonId, StickOutputMode } from '../../types/ipc';

const KEY_OPTIONS = [
  'Space', 'W', 'A', 'S', 'D', 'E', 'F', 'R', 'Q', 'C', 'V', '1', '2', '3', '4',
  'Escape', 'Enter', 'Tab', 'LShift', 'LCtrl', 'LAlt', 'Up', 'Down', 'Left', 'Right',
];

const MOUSE_BUTTONS: MouseButtonId[] = ['Left', 'Right', 'Middle', 'X1', 'X2'];
const ACTIVATORS: ActivatorType[] = ['SinglePress', 'Hold', 'LongPress', 'DoublePress', 'Toggle', 'Turbo'];

function browserKeyToOpenMapperKey(e: React.KeyboardEvent): string | null {
  if (e.code === 'Space') return 'Space';
  if (e.code === 'ShiftLeft') return 'LShift';
  if (e.code === 'ShiftRight') return 'RShift';
  if (e.code === 'ControlLeft') return 'LCtrl';
  if (e.code === 'ControlRight') return 'RCtrl';
  if (e.code === 'AltLeft') return 'LAlt';
  if (e.code === 'AltRight') return 'RAlt';
  if (e.code === 'Escape') return 'Escape';
  if (e.code === 'Enter') return 'Enter';
  if (e.code === 'Tab') return 'Tab';
  if (e.code === 'Backspace') return 'Backspace';
  if (e.code === 'ArrowUp') return 'Up';
  if (e.code === 'ArrowDown') return 'Down';
  if (e.code === 'ArrowLeft') return 'Left';
  if (e.code === 'ArrowRight') return 'Right';
  if (/^Key[A-Z]$/.test(e.code)) return e.code.slice(3);
  if (/^Digit[0-9]$/.test(e.code)) return e.code.slice(5);
  if (/^F([1-9]|1[0-2])$/.test(e.code)) return e.code;
  return null;
}

export const MappingStudioPage: React.FC = () => {
  const { t } = useI18n();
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
    toggleLivePreview,
    applyEditingProfile,
    devices,
    selectedDeviceId,
    selectDevice,
    triggerRumbleTest,
  } = useAppStore();

  const mainLayer = editingProfile.layers[0];
  const [aiModalOpen, setAiModalOpen] = useState(false);
  const [shareModalOpen, setShareModalOpen] = useState(false);
  const [capturingKey, setCapturingKey] = useState(false);
  const [hapticEnabled, setHapticEnabled] = useState(true);

  const isAppliedInEngine = engineStatus?.active_profile_id === editingProfile.id;
  const hasUnsavedChanges = useMemo(
    () => JSON.stringify(editingProfile) !== appliedProfileSnapshot,
    [editingProfile, appliedProfileSnapshot]
  );

  // Auto-enable 60Hz live preview while Mapping Studio is open
  useEffect(() => {
    toggleLivePreview(true);
    return () => {
      toggleLivePreview(false);
    };
  }, [toggleLivePreview]);

  const activeDevice = useMemo(
    () => devices.find((d) => d.id === selectedDeviceId) ?? null,
    [devices, selectedDeviceId]
  );

  const filteredLiveInput = useMemo(() => {
    if (!liveInput) return null;
    if (selectedDeviceId && selectedDeviceId !== '' && liveInput.device_id !== selectedDeviceId) {
      return null;
    }
    return liveInput;
  }, [liveInput, selectedDeviceId]);

  const pressedButtons = useMemo(
    () => new Set<ButtonId>(filteredLiveInput?.pressed_buttons ?? []),
    [filteredLiveInput]
  );

  const mappedButtons = useMemo(
    () => new Set<ButtonId>(mainLayer.mappings.map((m) => m.input)),
    [mainLayer]
  );

  const currentMapping = mainLayer.mappings.find((m) => m.input === selectedButton);
  const currentActivator = currentMapping?.activators[0];
  const isSelectedPressed = selectedButton ? pressedButtons.has(selectedButton) : false;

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

  const handleKeyCapture = (e: React.KeyboardEvent<HTMLInputElement>) => {
    e.preventDefault();
    const mapped = browserKeyToOpenMapperKey(e);
    if (mapped) {
      updateSelectedMapping({ type: 'Key', code: mapped });
      setCapturingKey(false);
    }
  };

  const rightStickCurve = mainLayer.sticks.RIGHT_STICK.curve_type;

  const updateStickMapping = (
    stickKey: 'LEFT_STICK' | 'RIGHT_STICK',
    patch: Partial<{
      output_mode: StickOutputMode;
      mouse_speed: number;
      key_up: string;
      key_down: string;
      key_left: string;
      key_right: string;
      haptic_feedback: boolean;
      haptic_strength: number;
    }>
  ) => {
    const next = structuredClone(editingProfile);
    const stick = next.layers[0].sticks[stickKey];
    Object.assign(stick, patch);
    if (patch.output_mode === 'Keyboard') {
      stick.key_up = stick.key_up || 'W';
      stick.key_down = stick.key_down || 'S';
      stick.key_left = stick.key_left || 'A';
      stick.key_right = stick.key_right || 'D';
      stick.key_threshold = stick.key_threshold ?? 0.35;
    }
    setEditingProfile(next);
  };

  return (
    <div className="-m-6 flex h-[calc(100%+3rem)] overflow-hidden bg-[#080b11]">
      {/* Center Studio Area */}
      <div className="flex flex-1 flex-col overflow-hidden">
        {/* Top Studio Header */}
        <div className="flex flex-wrap items-center justify-between gap-3 border-b border-slate-800/80 bg-[#0b0f17] px-6 py-4">
          <div>
            <div className="flex items-center gap-2.5">
              <h1 className="text-xl font-bold tracking-tight text-white">{t('mapping.title')}</h1>
              <span
                className={`rounded-full px-2.5 py-0.5 text-[10px] font-semibold uppercase tracking-wide ${
                  hasUnsavedChanges
                    ? 'bg-amber-500/15 text-amber-300'
                    : isAppliedInEngine
                      ? 'bg-emerald-500/15 text-emerald-300'
                      : 'bg-slate-800 text-slate-400'
                }`}
              >
                {hasUnsavedChanges
                  ? t('mapping.unsaved')
                  : isAppliedInEngine
                    ? t('mapping.active')
                    : t('mapping.saved')}
              </span>
            </div>
            <div className="mt-0.5 flex flex-wrap items-center gap-2 text-xs text-slate-400">
              <span>
                {t('mapping.activeProfile')}: <span className="text-slate-200">{editingProfile.name}</span>
              </span>
              <span className="text-slate-700">•</span>
              <span className="inline-flex items-center gap-1">
                <Gamepad2 className="h-3.5 w-3.5 text-cyan-400" />
                {activeDevice ? (
                  <span className="text-cyan-300">
                    {activeDevice.name} <span className="font-mono text-[10px] text-slate-400">[{activeDevice.id}]</span>
                  </span>
                ) : (
                  <span className="text-slate-300">
                    Auto ({devices.length} device{devices.length === 1 ? '' : 's'})
                  </span>
                )}
              </span>
            </div>
          </div>

          <div className="flex flex-wrap items-center gap-2">
            {/* Device Switcher Dropdown */}
            <select
              value={selectedDeviceId ?? ''}
              onChange={(e) => selectDevice(e.target.value)}
              className="max-w-[230px] rounded-lg border border-cyan-500/40 bg-[#121824] px-3 py-2 text-xs font-medium text-cyan-100 focus:border-cyan-400 focus:outline-none"
              title="Select Controller Device for Testing & Mapping"
            >
              <option value="">{t('mapping.autoAll')}</option>
              {devices.map((d) => (
                <option key={d.id} value={d.id}>
                  {d.name} [{d.id}]
                </option>
              ))}
            </select>

            {/* Profile Switcher Dropdown */}
            <select
              value={editingProfile.id}
              onChange={(e) => loadProfileForEdit(e.target.value)}
              className="max-w-[210px] rounded-lg border border-slate-700/90 bg-[#121824] px-3 py-2 text-xs font-medium text-slate-100 focus:border-cyan-500 focus:outline-none"
              title="Switch Profile"
            >
              {!profiles.some((p) => p.id === editingProfile.id) && (
                <option value={editingProfile.id}>{editingProfile.name}</option>
              )}
              {profiles.map((p) => (
                <option key={p.id} value={p.id}>
                  {p.name}
                </option>
              ))}
            </select>

            <button
              onClick={() => setShareModalOpen(true)}
              className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700/90 bg-[#121824] px-3.5 py-2 text-xs font-medium text-slate-200 hover:border-cyan-500/50 hover:text-white"
            >
              <Share2 className="h-3.5 w-3.5" />
              {t('mapping.shareImport')}
            </button>

            <button
              onClick={() => setAiModalOpen(true)}
              className="inline-flex items-center gap-1.5 rounded-lg bg-gradient-to-r from-cyan-400 to-sky-400 px-3.5 py-2 text-xs font-bold text-slate-950 shadow-[0_0_16px_rgba(34,211,238,0.35)] hover:brightness-110"
            >
              <Sparkles className="h-3.5 w-3.5" />
              {t('mapping.aiSuggest')}
            </button>

            {hasUnsavedChanges && (
              <button
                onClick={() => applyEditingProfile()}
                className="inline-flex items-center gap-1.5 rounded-lg bg-emerald-500 px-3.5 py-2 text-xs font-bold text-slate-950 shadow-[0_0_16px_rgba(16,185,129,0.35)] hover:bg-emerald-400"
              >
                <Check className="h-4 w-4" />
                {t('mapping.apply')}
              </button>
            )}
          </div>
        </div>

        {/* Technical Grid + Concentric Radar Controller Canvas */}
        <div
          className="relative flex flex-1 flex-col items-center justify-center overflow-hidden p-6"
          style={{
            backgroundImage:
              'linear-gradient(to right, rgba(30, 41, 59, 0.22) 1px, transparent 1px), linear-gradient(to bottom, rgba(30, 41, 59, 0.22) 1px, transparent 1px)',
            backgroundSize: '36px 36px',
          }}
        >
          {/* Concentric Radar Rings */}
          <svg
            viewBox="0 0 800 500"
            className="pointer-events-none absolute inset-0 h-full w-full opacity-35"
            preserveAspectRatio="xMidYMid slice"
          >
            <circle cx="400" cy="250" r="145" fill="none" stroke="#1e293b" strokeWidth="1" />
            <circle cx="400" cy="250" r="225" fill="none" stroke="#1e293b" strokeWidth="1" />
            <circle cx="400" cy="250" r="305" fill="none" stroke="#1e293b" strokeWidth="1" />
          </svg>

          {/* Interactive Controller SVG */}
          <div className="relative z-10 flex w-full items-center justify-center">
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
          </div>

          {/* Bottom-left Controller Visual Switcher */}
          <div className="absolute bottom-4 left-5 z-10 flex rounded-lg border border-slate-800 bg-[#0d121c]/90 p-0.5 text-[11px] backdrop-blur-sm">
            <button
              onClick={() => setPreviewFamily('Xbox')}
              className={`rounded-md px-2.5 py-1 font-medium ${
                previewFamily === 'Xbox' ? 'bg-cyan-500/20 text-cyan-300' : 'text-slate-400 hover:text-white'
              }`}
            >
              Xbox
            </button>
            <button
              onClick={() => setPreviewFamily('DualSense')}
              className={`rounded-md px-2.5 py-1 font-medium ${
                previewFamily === 'DualSense' ? 'bg-cyan-500/20 text-cyan-300' : 'text-slate-400 hover:text-white'
              }`}
            >
              DualSense
            </button>
          </div>
        </div>
      </div>

      {/* Fixed Right Inspector Panel */}
      <aside className="flex w-80 flex-col border-l border-slate-800/80 bg-[#0c1018]">
        {/* Selected Control Header */}
        <div className="border-b border-slate-800/80 px-5 py-4">
          <div className="text-sm font-bold tracking-tight text-white">
            Selected Control: <span className="font-mono text-cyan-300">{selectedButton ?? 'None'}</span>
          </div>
          <div className="mt-2">
            <span
              className={`inline-flex items-center gap-1.5 rounded-full px-2.5 py-0.5 text-[10px] font-bold uppercase tracking-wider ${
                isSelectedPressed
                  ? 'border border-emerald-500/40 bg-emerald-500/15 text-emerald-300'
                  : 'border border-slate-800 bg-slate-900 text-slate-500'
              }`}
            >
              <span
                className={`h-1.5 w-1.5 rounded-full ${
                  isSelectedPressed ? 'bg-emerald-400 shadow-[0_0_6px_#34d399]' : 'bg-slate-600'
                }`}
              />
              {isSelectedPressed ? 'ACTIVE PRESS' : 'IDLE'}
            </span>
          </div>
        </div>

        {/* Controls Form */}
        <div className="flex-1 space-y-4 overflow-y-auto px-5 py-4">
          {selectedButton && (
            <>
              <div>
                <label className="text-[11px] font-medium text-slate-400">Output Type</label>
                <div className="relative mt-1.5">
                  <select
                    value={currentActivator?.action.type ?? 'None'}
                    onChange={(e) => {
                      const v = e.target.value;
                      if (v === 'None') updateSelectedMapping({ type: 'None' });
                      else if (v === 'Key') updateSelectedMapping({ type: 'Key', code: 'Space' });
                      else if (v === 'MouseButton') updateSelectedMapping({ type: 'MouseButton', button: 'Left' });
                    }}
                    className="w-full rounded-lg border border-slate-700/80 bg-[#121824] px-3 py-2 text-xs font-medium text-slate-100 focus:border-cyan-500 focus:outline-none"
                  >
                    <option value="None">Unmapped</option>
                    <option value="Key">Keyboard Key</option>
                    <option value="MouseButton">Mouse Button</option>
                  </select>
                </div>
              </div>

              {currentActivator?.action.type === 'Key' && (
                <div>
                  <div className="flex items-center justify-between">
                    <label className="text-[11px] font-medium text-slate-400">Key</label>
                    <Keyboard className="h-3.5 w-3.5 text-slate-500" />
                  </div>
                  <input
                    readOnly
                    value={capturingKey ? 'Press any key...' : currentActivator.action.code}
                    onFocus={() => setCapturingKey(true)}
                    onBlur={() => setCapturingKey(false)}
                    onKeyDown={handleKeyCapture}
                    className={`mt-1.5 w-full cursor-pointer rounded-lg border px-3 py-2 text-xs font-semibold focus:outline-none ${
                      capturingKey
                        ? 'border-cyan-400 bg-cyan-500/10 text-cyan-300'
                        : 'border-slate-700/80 bg-[#121824] text-white hover:border-slate-600'
                    }`}
                  />
                  <div className="mt-1.5 flex items-center justify-between text-[11px] text-slate-500">
                    <span>Click box &amp; press any key...</span>
                    <select
                      value={KEY_OPTIONS.includes(currentActivator.action.code) ? currentActivator.action.code : ''}
                      onChange={(e) => e.target.value && updateSelectedMapping({ type: 'Key', code: e.target.value })}
                      className="rounded border border-slate-800 bg-[#0d121c] px-1.5 py-0.5 text-[10px] text-slate-400"
                    >
                      <option value="">Pick...</option>
                      {KEY_OPTIONS.map((k) => (
                        <option key={k} value={k}>
                          {k}
                        </option>
                      ))}
                    </select>
                  </div>
                </div>
              )}

              {currentActivator?.action.type === 'MouseButton' && (
                <div>
                  <div className="flex items-center justify-between">
                    <label className="text-[11px] font-medium text-slate-400">Mouse Button</label>
                    <Mouse className="h-3.5 w-3.5 text-slate-500" />
                  </div>
                  <select
                    value={currentActivator.action.button}
                    onChange={(e) =>
                      updateSelectedMapping({ type: 'MouseButton', button: e.target.value as MouseButtonId })
                    }
                    className="mt-1.5 w-full rounded-lg border border-slate-700/80 bg-[#121824] px-3 py-2 text-xs text-slate-100"
                  >
                    {MOUSE_BUTTONS.map((mb) => (
                      <option key={mb} value={mb}>
                        Mouse Click ({mb})
                      </option>
                    ))}
                  </select>
                </div>
              )}

              {currentActivator && (
                <div>
                  <label className="text-[11px] font-medium text-slate-400">Activator</label>
                  <select
                    value={currentActivator.trigger_type}
                    onChange={(e) =>
                      updateSelectedMapping(currentActivator.action, e.target.value as ActivatorType)
                    }
                    className="mt-1.5 w-full rounded-lg border border-slate-700/80 bg-[#121824] px-3 py-2 text-xs text-slate-100"
                  >
                    {ACTIVATORS.map((a) => (
                      <option key={a} value={a}>
                        {a}
                      </option>
                    ))}
                  </select>
                </div>
              )}

              {/* Mini Response Curve & Haptic Row */}
              <div className="grid grid-cols-2 gap-3 border-t border-slate-800/80 pt-4">
                <div>
                  <div className="text-[11px] font-medium text-slate-400">Response Curve</div>
                  <div className="mt-1.5 flex items-center gap-2">
                    <svg viewBox="0 0 48 32" className="h-8 w-12 rounded border border-slate-700/80 bg-[#090d14]">
                      <path
                        d={
                          rightStickCurve === 'Smooth'
                            ? 'M 2 30 C 18 30, 30 2, 46 2'
                            : rightStickCurve === 'Aggressive'
                              ? 'M 2 30 Q 10 4, 46 2'
                              : 'M 2 30 L 46 2'
                        }
                        fill="none"
                        stroke="#38bdf8"
                        strokeWidth="2"
                      />
                    </svg>
                    <span className="rounded border border-slate-700/80 bg-[#121824] px-2 py-1 text-[10px] font-medium text-slate-300">
                      {rightStickCurve}
                    </span>
                  </div>
                </div>

                <div>
                  <div className="text-[11px] font-medium text-slate-400">Haptic Feedback</div>
                  <div className="mt-2 flex items-center gap-2">
                    <button
                      type="button"
                      onClick={() => {
                        const next = !hapticEnabled;
                        setHapticEnabled(next);
                        const targetDev = activeDevice ?? devices[0];
                        if (next && targetDev?.capabilities.has_rumble) {
                          triggerRumbleTest(targetDev.id);
                        }
                      }}
                      className={`relative inline-flex h-5 w-9 items-center rounded-full transition-colors ${
                        hapticEnabled ? 'bg-cyan-500' : 'bg-slate-700'
                      }`}
                    >
                      <span
                        className={`inline-block h-3.5 w-3.5 transform rounded-full bg-white transition-transform ${
                          hapticEnabled ? 'translate-x-4' : 'translate-x-1'
                        }`}
                      />
                    </button>
                    <span className="text-[11px] font-semibold text-slate-300">
                      {hapticEnabled ? 'ON' : 'OFF'}
                    </span>
                  </div>
                </div>
              </div>

              {/* Analog Sticks (LS / RS) Mapping */}
              <div className="space-y-3 border-t border-slate-800/80 pt-4">
                <div className="text-xs font-semibold text-slate-200">{t('mapping.sticksTitle')}</div>
                {(['LEFT_STICK', 'RIGHT_STICK'] as const).map((stickKey) => {
                  const stick = mainLayer.sticks[stickKey];
                  const label = stickKey === 'LEFT_STICK' ? t('mapping.leftStick') : t('mapping.rightStick');
                  return (
                    <div key={stickKey} className="rounded-lg border border-slate-800 bg-[#0f1420] p-2.5 space-y-2">
                      <div className="flex items-center justify-between gap-2">
                        <span className="text-[11px] font-semibold text-slate-300">{label}</span>
                        <select
                          value={stick.output_mode}
                          onChange={(e) =>
                            updateStickMapping(stickKey, { output_mode: e.target.value as StickOutputMode })
                          }
                          className="rounded-md border border-slate-700 bg-[#0b0f18] px-2 py-1 text-[11px] text-slate-200 focus:border-cyan-500 focus:outline-none"
                        >
                          <option value="None">{t('mapping.stickOff')}</option>
                          <option value="Keyboard">{t('mapping.stickKeyboard')}</option>
                          <option value="Mouse">{t('mapping.stickMouse')}</option>
                          <option value="VirtualStick">{t('mapping.stickVirtual')}</option>
                        </select>
                      </div>

                      {stick.output_mode === 'Keyboard' && (
                        <div className="flex items-center justify-between gap-1.5 text-[10px] text-slate-400">
                          <span className="font-mono text-cyan-300">
                            {stick.key_up || 'W'}/{stick.key_left || 'A'}/{stick.key_down || 'S'}/{stick.key_right || 'D'}
                          </span>
                          <div className="flex gap-1">
                            <button
                              type="button"
                              onClick={() =>
                                updateStickMapping(stickKey, {
                                  key_up: 'W',
                                  key_down: 'S',
                                  key_left: 'A',
                                  key_right: 'D',
                                })
                              }
                              className="rounded border border-slate-700 bg-slate-800/80 px-1.5 py-0.5 text-slate-200 hover:border-cyan-500/60"
                            >
                              WASD
                            </button>
                            <button
                              type="button"
                              onClick={() =>
                                updateStickMapping(stickKey, {
                                  key_up: 'Up',
                                  key_down: 'Down',
                                  key_left: 'Left',
                                  key_right: 'Right',
                                })
                              }
                              className="rounded border border-slate-700 bg-slate-800/80 px-1.5 py-0.5 text-slate-200 hover:border-cyan-500/60"
                            >
                              Arrows
                            </button>
                          </div>
                        </div>
                      )}

                      {stick.output_mode === 'Mouse' && (
                        <div className="flex items-center gap-2 text-[10px] text-slate-400">
                          <span>{t('mapping.speed')}</span>
                          <input
                            type="range"
                            min={1}
                            max={30}
                            step={1}
                            value={stick.mouse_speed}
                            onChange={(e) =>
                              updateStickMapping(stickKey, { mouse_speed: Number(e.target.value) })
                            }
                            className="h-1 flex-1 accent-cyan-500"
                          />
                          <span className="w-6 text-right font-mono text-slate-200">{stick.mouse_speed}</span>
                        </div>
                      )}

                      {stickKey === 'RIGHT_STICK' && (
                        <div className="space-y-1.5 border-t border-slate-800/70 pt-2">
                          <label className="flex cursor-pointer items-center justify-between text-[10px] text-slate-300">
                            <span>{t('mapping.hapticGlide')}</span>
                            <input
                              type="checkbox"
                              checked={Boolean(stick.haptic_feedback)}
                              onChange={(e) =>
                                updateStickMapping(stickKey, {
                                  haptic_feedback: e.target.checked,
                                  haptic_strength: stick.haptic_strength ?? 0.25,
                                })
                              }
                              className="h-3.5 w-3.5 accent-cyan-500"
                            />
                          </label>
                          {stick.haptic_feedback && (
                            <div className="flex items-center gap-2 text-[10px] text-slate-400">
                              <span>{t('mapping.rumble')}</span>
                              <input
                                type="range"
                                min={5}
                                max={100}
                                step={5}
                                value={Math.round((stick.haptic_strength ?? 0.25) * 100)}
                                onChange={(e) =>
                                  updateStickMapping(stickKey, {
                                    haptic_strength: Number(e.target.value) / 100,
                                  })
                                }
                                className="h-1 flex-1 accent-cyan-500"
                              />
                              <span className="w-8 text-right font-mono text-slate-200">
                                {Math.round((stick.haptic_strength ?? 0.25) * 100)}%
                              </span>
                            </div>
                          )}
                        </div>
                      )}
                    </div>
                  );
                })}
              </div>

              {/* Mapped Controls Pill List */}
              <div className="border-t border-slate-800/80 pt-4">
                <div className="text-xs font-semibold text-slate-200">{t('mapping.mappedControls')}</div>
                <div className="mt-2.5 space-y-1.5">
                  {mainLayer.mappings.map((m) => {
                    const a = m.activators[0];
                    const desc =
                      a?.action.type === 'Key'
                        ? a.action.code
                        : a?.action.type === 'MouseButton'
                          ? `Mouse Click (${a.action.button})`
                          : a?.action.type ?? 'None';
                    const live = pressedButtons.has(m.input);
                    const sel = selectedButton === m.input;

                    return (
                      <button
                        key={m.input}
                        onClick={() => setSelectedButton(m.input)}
                        className="flex w-full items-center gap-2 rounded-lg py-0.5 text-left transition-colors hover:brightness-125"
                      >
                        <span
                          className={`rounded-md border px-2 py-0.5 font-mono text-[11px] font-semibold ${
                            live
                              ? 'border-emerald-500/60 bg-emerald-500/20 text-emerald-300'
                              : sel
                                ? 'border-cyan-500/50 bg-cyan-500/15 text-cyan-300'
                                : 'border-slate-700/80 bg-[#121824] text-slate-300'
                          }`}
                        >
                          {m.input}
                        </span>
                        <span className="text-[11px] text-slate-500">→</span>
                        <span
                          className={`truncate rounded-md border px-2 py-0.5 text-[11px] font-medium ${
                            live
                              ? 'border-emerald-500/50 bg-emerald-500/15 text-emerald-200'
                              : 'border-slate-800 bg-[#141a26] text-slate-200'
                          }`}
                        >
                          {desc}
                        </span>
                      </button>
                    );
                  })}
                </div>
              </div>
            </>
          )}
        </div>
      </aside>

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
