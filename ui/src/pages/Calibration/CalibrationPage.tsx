import React from 'react';
import { Check, Vibrate } from 'lucide-react';
import { useI18n } from '../../services/i18n';
import { useAppStore } from '../../store/useAppStore';
import type { ResponseCurveType, StickOutputMode } from '../../types/ipc';

function evalCurve(t: number, type: ResponseCurveType): number {
  const u = Math.max(0, Math.min(1, t));
  if (type === 'Aggressive') return Math.pow(u, 0.65);
  if (type === 'Smooth') return u * u * (3 - 2 * u);
  return u;
}

const CurvePreview: React.FC<{ curve: ResponseCurveType; inner: number; outer: number }> = ({
  curve,
  inner,
  outer,
}) => {
  const pts: string[] = [];
  for (let i = 0; i <= 40; i++) {
    const x = i / 40;
    let y = 0;
    if (x > inner) {
      const norm = Math.max(0, Math.min(1, (x - inner) / Math.max(0.01, outer - inner)));
      y = evalCurve(norm, curve);
    }
    pts.push(`${(x * 200).toFixed(1)},${(200 - y * 200).toFixed(1)}`);
  }

  return (
    <svg viewBox="0 0 200 200" className="h-44 w-44 rounded-lg border border-slate-800 bg-obsidian-950">
      <line x1="0" y1="200" x2="200" y2="0" stroke="#1e293b" strokeDasharray="4 4" />
      <rect x="0" y="0" width={inner * 200} height="200" fill="#f43f5e" opacity="0.12" />
      <rect x={outer * 200} y="0" width={(1 - outer) * 200} height="200" fill="#f59e0b" opacity="0.12" />
      <polyline fill="none" stroke="#22d3ee" strokeWidth="2.5" points={pts.join(' ')} />
    </svg>
  );
};

export const CalibrationPage: React.FC = () => {
  const { t } = useI18n();
  const { editingProfile, setEditingProfile, applyEditingProfile, devices, selectedDeviceId, triggerRumbleTest } = useAppStore();
  const layer = editingProfile.layers[0];
  const activeDevice = devices.find((d) => d.id === selectedDeviceId) ?? devices[0];

  const updateStick = (side: 'LEFT_STICK' | 'RIGHT_STICK', patch: Partial<typeof layer.sticks.LEFT_STICK>) => {
    const next = structuredClone(editingProfile);
    next.layers[0].sticks[side] = { ...next.layers[0].sticks[side], ...patch };
    setEditingProfile(next);
  };

  return (
    <div className="space-y-6">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">{t('calibration.title')}</h1>
          <p className="text-sm text-slate-400">{t('calibration.subtitle')}</p>
        </div>

        <div className="flex gap-2">
          {activeDevice?.capabilities.has_rumble && (
            <button
              onClick={() => triggerRumbleTest(activeDevice.id)}
              className="inline-flex items-center gap-1.5 rounded-lg border border-emerald-500/40 bg-emerald-500/15 px-3.5 py-2 text-xs font-semibold text-emerald-300 hover:bg-emerald-500/25"
            >
              <Vibrate className="h-4 w-4" />
              {t('calibration.testRumble')} ({activeDevice.name})
            </button>
          )}
          <button
            onClick={() => applyEditingProfile()}
            className="inline-flex items-center gap-1.5 rounded-lg bg-cyan-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-cyan-400"
          >
            <Check className="h-4 w-4" />
            {t('calibration.apply')}
          </button>
        </div>
      </div>

      <div className="grid grid-cols-1 gap-5 lg:grid-cols-2">
        {(['LEFT_STICK', 'RIGHT_STICK'] as const).map((side) => {
          const st = layer.sticks[side];
          return (
            <div key={side} className="rounded-xl border border-slate-800 bg-obsidian-900 p-5">
              <div className="text-sm font-semibold text-white">
                {side === 'LEFT_STICK' ? t('calibration.leftStick') : t('calibration.rightStick')}
              </div>

              <div className="mt-4 flex flex-col gap-5 sm:flex-row">
                <CurvePreview curve={st.curve_type} inner={st.inner_deadzone} outer={st.outer_deadzone} />

                <div className="flex-1 space-y-3 text-xs">
                  <div>
                    <label className="text-slate-400">{t('calibration.outputMode')}</label>
                    <select
                      value={st.output_mode}
                      onChange={(e) => updateStick(side, { output_mode: e.target.value as StickOutputMode })}
                      className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-2.5 py-1.5 text-slate-100"
                    >
                      <option value="None">{t('calibration.disabled')}</option>
                      <option value="Keyboard">{t('calibration.keyboardWasd')}</option>
                      <option value="Mouse">{t('calibration.mouseMovement')}</option>
                      <option value="VirtualStick">{t('calibration.virtualStick')}</option>
                    </select>
                  </div>

                  <div>
                    <label className="text-slate-400">{t('calibration.responseCurve')}</label>
                    <select
                      value={st.curve_type}
                      onChange={(e) => updateStick(side, { curve_type: e.target.value as ResponseCurveType })}
                      className="mt-1 w-full rounded-lg border border-slate-700 bg-obsidian-950 px-2.5 py-1.5 text-slate-100"
                    >
                      <option value="Linear">Linear</option>
                      <option value="Smooth">Smooth (S-Curve)</option>
                      <option value="Aggressive">Aggressive (Fast Center)</option>
                    </select>
                  </div>

                  <div>
                    <div className="flex justify-between text-slate-400">
                      <span>{t('calibration.innerDeadzone')}</span>
                      <span className="font-mono text-cyan-300">{(st.inner_deadzone * 100).toFixed(0)}%</span>
                    </div>
                    <input
                      type="range"
                      min="0"
                      max="0.45"
                      step="0.01"
                      value={st.inner_deadzone}
                      onChange={(e) => updateStick(side, { inner_deadzone: Number(e.target.value) })}
                      className="mt-1 w-full accent-cyan-400"
                    />
                  </div>

                  <div>
                    <div className="flex justify-between text-slate-400">
                      <span>{t('calibration.outerDeadzone')}</span>
                      <span className="font-mono text-cyan-300">{(st.outer_deadzone * 100).toFixed(0)}%</span>
                    </div>
                    <input
                      type="range"
                      min="0.60"
                      max="1.00"
                      step="0.01"
                      value={st.outer_deadzone}
                      onChange={(e) => updateStick(side, { outer_deadzone: Number(e.target.value) })}
                      className="mt-1 w-full accent-cyan-400"
                    />
                  </div>

                  {st.output_mode === 'Mouse' && (
                    <div>
                      <div className="flex justify-between text-slate-400">
                        <span>{t('calibration.mouseSpeed')}</span>
                        <span className="font-mono text-emerald-300">{st.mouse_speed.toFixed(0)} px/tick</span>
                      </div>
                      <input
                        type="range"
                        min="2"
                        max="30"
                        step="1"
                        value={st.mouse_speed}
                        onChange={(e) => updateStick(side, { mouse_speed: Number(e.target.value) })}
                        className="mt-1 w-full accent-emerald-400"
                      />
                    </div>
                  )}
                </div>
              </div>
            </div>
          );
        })}
      </div>
    </div>
  );
};
