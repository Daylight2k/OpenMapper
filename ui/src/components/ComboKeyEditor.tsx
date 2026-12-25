import React, { useMemo, useState } from 'react';
import { ArrowDown, ArrowUp, Clock, Plus, Trash2 } from 'lucide-react';
import { useI18n } from '../services/i18n';
import type { MacroStep } from '../types/ipc';

export interface ComboKeyItem {
  code: string;
  /** Delay in ms before pressing this key (ignored / 0 for the first key). */
  delay_ms: number;
  /** Duration in ms to hold this key down before releasing (default 35ms). */
  hold_ms: number;
}

const MAX_COMBO_KEYS = 32; // 32 keys * 2 steps (KeyDown + KeyUp) = 64 Core kMaxMacroSteps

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

export function comboItemsToMacroSteps(items: ComboKeyItem[]): MacroStep[] {
  const steps: MacroStep[] = [];
  items.slice(0, MAX_COMBO_KEYS).forEach((item, idx) => {
    const code = item.code.trim() || '1';
    const gap = idx === 0 ? 0 : Math.max(0, Math.min(5000, Math.round(item.delay_ms || 0)));
    const hold = Math.max(10, Math.min(2000, Math.round(item.hold_ms || 35)));
    steps.push({ type: 'KeyDown', code, delay_ms: gap });
    steps.push({ type: 'KeyUp', code, delay_ms: hold });
  });
  return steps;
}

export function macroStepsToComboItems(steps: MacroStep[]): ComboKeyItem[] {
  const items: ComboKeyItem[] = [];
  let pendingDelay = 0;

  for (let i = 0; i < steps.length; i++) {
    const step = steps[i];
    if (step.type === 'Delay') {
      pendingDelay += step.delay_ms || 0;
      continue;
    }
    if (step.type === 'KeyDown') {
      const delay_ms = items.length === 0 ? 0 : pendingDelay + (step.delay_ms || 0);
      pendingDelay = 0;
      let hold_ms = 35;
      // Match paired KeyUp right after KeyDown
      if (i + 1 < steps.length && steps[i + 1].type === 'KeyUp' && steps[i + 1].code === step.code) {
        hold_ms = Math.max(10, steps[i + 1].delay_ms || 35);
        i++;
      }
      items.push({ code: step.code || '1', delay_ms, hold_ms });
    }
  }

  return items;
}

export function formatMacroSummary(steps: MacroStep[]): string {
  const items = macroStepsToComboItems(steps);
  if (items.length === 0) return 'Combo';
  const keys = items.map((it) => it.code);
  if (keys.length <= 4) return keys.join(' → ');
  return `${keys.slice(0, 3).join(' → ')} → +${keys.length - 3}`;
}

export const DEFAULT_COMBO_STEPS: MacroStep[] = comboItemsToMacroSteps([
  { code: '1', delay_ms: 0, hold_ms: 35 },
  { code: '2', delay_ms: 80, hold_ms: 35 },
]);

interface ComboKeyEditorProps {
  steps: MacroStep[];
  onChange: (steps: MacroStep[]) => void;
}

export const ComboKeyEditor: React.FC<ComboKeyEditorProps> = ({ steps, onChange }) => {
  const { t } = useI18n();
  const [capturingIdx, setCapturingIdx] = useState<number | null>(null);
  const [defaultGapMs, setDefaultGapMs] = useState<number>(80);

  const items = useMemo(() => {
    const parsed = macroStepsToComboItems(steps);
    return parsed.length > 0
      ? parsed
      : [
          { code: '1', delay_ms: 0, hold_ms: 35 },
          { code: '2', delay_ms: 80, hold_ms: 35 },
        ];
  }, [steps]);

  const commit = (next: ComboKeyItem[]) => {
    onChange(comboItemsToMacroSteps(next));
  };

  const updateItem = (idx: number, patch: Partial<ComboKeyItem>) => {
    const next = items.map((it, i) => (i === idx ? { ...it, ...patch } : it));
    commit(next);
  };

  const addKey = () => {
    if (items.length >= MAX_COMBO_KEYS) return;
    const next = [
      ...items,
      { code: 'E', delay_ms: items.length === 0 ? 0 : defaultGapMs, hold_ms: 35 },
    ];
    commit(next);
    setCapturingIdx(next.length - 1);
  };

  const removeKey = (idx: number) => {
    if (items.length <= 1) return;
    const next = items.filter((_, i) => i !== idx).map((it, i) => (i === 0 ? { ...it, delay_ms: 0 } : it));
    commit(next);
    setCapturingIdx(null);
  };

  const moveKey = (idx: number, dir: -1 | 1) => {
    const target = idx + dir;
    if (target < 0 || target >= items.length) return;
    const next = [...items];
    const tmp = next[idx];
    next[idx] = next[target];
    next[target] = tmp;
    // Ensure first item always has 0ms initial delay, and moved-into-slot-1 gets a valid delay
    const normalized = next.map((it, i) =>
      i === 0
        ? { ...it, delay_ms: 0 }
        : { ...it, delay_ms: it.delay_ms > 0 ? it.delay_ms : defaultGapMs }
    );
    commit(normalized);
  };

  const applyGapToAll = (gapMs: number) => {
    const clamped = Math.max(0, Math.min(5000, Math.round(gapMs || 0)));
    setDefaultGapMs(clamped);
    const next = items.map((it, i) => (i === 0 ? { ...it, delay_ms: 0 } : { ...it, delay_ms: clamped }));
    commit(next);
  };

  return (
    <div className="space-y-2.5 rounded-lg border border-cyan-500/25 bg-[#0b101a] p-2.5">
      {/* Visual Sequence Preview */}
      <div className="flex flex-wrap items-center gap-1 rounded-md border border-slate-800/90 bg-[#080c14] px-2 py-1.5">
        {items.map((it, idx) => (
          <React.Fragment key={idx}>
            {idx > 0 && (
              <span className="font-mono text-[9px] text-slate-500">
                → {it.delay_ms}ms →
              </span>
            )}
            <span className="rounded border border-cyan-500/40 bg-cyan-500/15 px-1.5 py-0.5 font-mono text-[10px] font-bold text-cyan-200">
              {it.code}
            </span>
          </React.Fragment>
        ))}
      </div>

      {/* Step List */}
      <div className="space-y-1.5">
        {items.map((it, idx) => {
          const isCapturing = capturingIdx === idx;
          return (
            <div key={idx} className="space-y-1">
              {/* Inter-key Delay row for steps 2+ */}
              {idx > 0 && (
                <div className="flex items-center gap-1.5 pl-6 text-[10px] text-slate-400">
                  <Clock className="h-2.5 w-2.5 text-slate-500" />
                  <span>{t('mapping.comboDelayMs')}</span>
                  <input
                    type="number"
                    min={0}
                    max={5000}
                    step={10}
                    value={it.delay_ms}
                    onChange={(e) =>
                      updateItem(idx, {
                        delay_ms: Math.max(0, Math.min(5000, Number(e.target.value) || 0)),
                      })
                    }
                    className="w-16 rounded border border-slate-700/80 bg-[#121824] px-1.5 py-0.5 text-right font-mono text-[10px] text-cyan-300 focus:border-cyan-500 focus:outline-none"
                  />
                  <span className="text-[9px] text-slate-500">ms</span>
                </div>
              )}

              {/* Key Row */}
              <div className="flex items-center gap-1.5">
                <span className="w-4 text-center font-mono text-[10px] font-semibold text-slate-500">
                  {idx + 1}
                </span>
                <input
                  readOnly
                  value={isCapturing ? t('mapping.pressAnyKey') : it.code}
                  onFocus={() => setCapturingIdx(idx)}
                  onBlur={() => setCapturingIdx(null)}
                  onKeyDown={(e) => {
                    e.preventDefault();
                    const mapped = browserKeyToOpenMapperKey(e);
                    if (mapped) {
                      updateItem(idx, { code: mapped });
                      setCapturingIdx(null);
                    }
                  }}
                  className={`flex-1 cursor-pointer rounded-md border px-2 py-1 font-mono text-[11px] font-semibold focus:outline-none ${
                    isCapturing
                      ? 'border-cyan-400 bg-cyan-500/15 text-cyan-200'
                      : 'border-slate-700/80 bg-[#121824] text-white'
                  }`}
                />
                <button
                  type="button"
                  disabled={idx === 0}
                  onClick={() => moveKey(idx, -1)}
                  className="rounded p-1 text-slate-500 hover:bg-slate-800 hover:text-slate-200 disabled:opacity-30"
                  title="Move up"
                >
                  <ArrowUp className="h-3 w-3" />
                </button>
                <button
                  type="button"
                  disabled={idx === items.length - 1}
                  onClick={() => moveKey(idx, 1)}
                  className="rounded p-1 text-slate-500 hover:bg-slate-800 hover:text-slate-200 disabled:opacity-30"
                  title="Move down"
                >
                  <ArrowDown className="h-3 w-3" />
                </button>
                <button
                  type="button"
                  disabled={items.length <= 1}
                  onClick={() => removeKey(idx)}
                  className="rounded p-1 text-slate-500 hover:bg-rose-500/15 hover:text-rose-400 disabled:opacity-30"
                  title="Delete key"
                >
                  <Trash2 className="h-3 w-3" />
                </button>
              </div>
            </div>
          );
        })}
      </div>

      {/* Footer: Add Key + Quick Apply All Delay */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-t border-slate-800/80 pt-2">
        <button
          type="button"
          disabled={items.length >= MAX_COMBO_KEYS}
          onClick={addKey}
          className="inline-flex items-center gap-1 rounded-md border border-cyan-500/40 bg-cyan-500/15 px-2 py-1 text-[10px] font-semibold text-cyan-200 hover:bg-cyan-500/25 disabled:opacity-40"
        >
          <Plus className="h-3 w-3" />
          {t('mapping.comboAddKey')}
        </button>

        <div className="flex items-center gap-1 text-[10px] text-slate-400">
          <span>{t('mapping.comboAllDelay')}</span>
          <input
            type="number"
            min={0}
            max={5000}
            step={10}
            value={defaultGapMs}
            onChange={(e) => applyGapToAll(Number(e.target.value) || 0)}
            className="w-14 rounded border border-slate-700/80 bg-[#121824] px-1.5 py-0.5 text-right font-mono text-[10px] text-slate-200 focus:border-cyan-500 focus:outline-none"
          />
          <span className="text-[9px] text-slate-500">ms</span>
        </div>
      </div>
    </div>
  );
};
