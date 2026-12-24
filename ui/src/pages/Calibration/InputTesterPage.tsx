import React, { useEffect } from 'react';
import { useI18n } from '../../services/i18n';
import { useAppStore } from '../../store/useAppStore';

const StickVisualizer: React.FC<{ label: string; x: number; y: number }> = ({ label, x, y }) => (
  <div className="flex flex-col items-center rounded-xl border border-slate-800 bg-obsidian-900 p-4">
    <div className="text-xs font-semibold text-slate-300">{label}</div>
    <svg viewBox="-110 -110 220 220" className="mt-3 h-40 w-40">
      <circle cx="0" cy="0" r="95" fill="#090b10" stroke="#334155" strokeWidth="2" />
      <line x1="-95" y1="0" x2="95" y2="0" stroke="#1e293b" strokeWidth="1" />
      <line x1="0" y1="-95" x2="0" y2="95" stroke="#1e293b" strokeWidth="1" />
      <circle cx={x * 85} cy={-y * 85} r="10" fill="#22d3ee" />
    </svg>
    <div className="mt-2 font-mono text-xs text-slate-400">
      X: {x.toFixed(3)} · Y: {y.toFixed(3)}
    </div>
  </div>
);

export const InputTesterPage: React.FC = () => {
  const { t } = useI18n();
  const { liveInput, livePreviewEnabled, toggleLivePreview, engineStatus } = useAppStore();

  useEffect(() => {
    toggleLivePreview(true);
    return () => {
      toggleLivePreview(false);
    };
  }, [toggleLivePreview]);

  const ls = liveInput?.left_stick ?? { x: 0, y: 0 };
  const rs = liveInput?.right_stick ?? { x: 0, y: 0 };
  const lt = liveInput?.left_trigger ?? 0;
  const rt = liveInput?.right_trigger ?? 0;

  return (
    <div className="space-y-6">
      <div className="flex items-center justify-between">
        <div>
          <h1 className="text-2xl font-bold tracking-tight text-white">{t('tester.title')}</h1>
          <p className="text-sm text-slate-400">{t('tester.subtitle')}</p>
        </div>
        <span
          className={`rounded-full px-3 py-1 text-xs font-medium ${
            livePreviewEnabled ? 'bg-emerald-500/15 text-emerald-300' : 'bg-slate-800 text-slate-400'
          }`}
        >
          {livePreviewEnabled ? t('tester.liveActive') : t('tester.streamPaused')}
        </span>
      </div>

      <div className="grid grid-cols-1 gap-4 md:grid-cols-2 lg:grid-cols-4">
        <StickVisualizer label={t('tester.leftStick')} x={ls.x} y={ls.y} />
        <StickVisualizer label={t('tester.rightStick')} x={rs.x} y={rs.y} />

        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-4">
          <div className="text-xs font-semibold text-slate-300">{t('tester.triggers')}</div>
          <div className="mt-5 space-y-4">
            <div>
              <div className="flex justify-between text-xs text-slate-400">
                <span>{t('tester.leftTrigger')}</span>
                <span className="font-mono">{lt.toFixed(2)}</span>
              </div>
              <div className="mt-1.5 h-3 overflow-hidden rounded-full bg-obsidian-950">
                <div className="h-full bg-cyan-400 transition-all duration-75" style={{ width: `${lt * 100}%` }} />
              </div>
            </div>
            <div>
              <div className="flex justify-between text-xs text-slate-400">
                <span>{t('tester.rightTrigger')}</span>
                <span className="font-mono">{rt.toFixed(2)}</span>
              </div>
              <div className="mt-1.5 h-3 overflow-hidden rounded-full bg-obsidian-950">
                <div className="h-full bg-emerald-400 transition-all duration-75" style={{ width: `${rt * 100}%` }} />
              </div>
            </div>
          </div>
        </div>

        <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-4">
          <div className="text-xs font-semibold text-slate-300">{t('tester.diagnostics')}</div>
          <dl className="mt-4 space-y-2 text-xs">
            <div className="flex justify-between">
              <dt className="text-slate-400">{t('tester.reportRate')}</dt>
              <dd className="font-mono text-white">{(engineStatus?.metrics.report_rate_hz ?? 0).toFixed(1)} Hz</dd>
            </div>
            <div className="flex justify-between">
              <dt className="text-slate-400">{t('tester.avgProcess')}</dt>
              <dd className="font-mono text-white">{(engineStatus?.metrics.avg_processing_us ?? 0).toFixed(1)} µs</dd>
            </div>
            <div className="flex justify-between">
              <dt className="text-slate-400">{t('tester.maxProcess')}</dt>
              <dd className="font-mono text-white">{(engineStatus?.metrics.max_processing_us ?? 0).toFixed(1)} µs</dd>
            </div>
            <div className="flex justify-between">
              <dt className="text-slate-400">{t('tester.missedCycles')}</dt>
              <dd className="font-mono text-white">{engineStatus?.metrics.missed_cycles ?? 0}</dd>
            </div>
          </dl>
        </div>
      </div>

      <div className="rounded-xl border border-slate-800 bg-obsidian-900 p-5">
        <div className="text-xs font-semibold text-slate-300">{t('tester.pressedButtons')}</div>
        <div className="mt-3 flex min-h-10 flex-wrap gap-2">
          {(liveInput?.pressed_buttons ?? []).length === 0 ? (
            <span className="text-xs text-slate-500">{t('tester.pressHint')}</span>
          ) : (
            liveInput?.pressed_buttons.map((b) => (
              <span
                key={b}
                className="rounded-md bg-emerald-500/20 px-2.5 py-1 font-mono text-xs font-semibold text-emerald-300"
              >
                {b}
              </span>
            ))
          )}
        </div>
      </div>
    </div>
  );
};
