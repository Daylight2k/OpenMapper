export type CloseBehavior = 'ask' | 'tray' | 'quit';

const KEY = 'openmapper_close_behavior_v1';

export function loadCloseBehavior(): CloseBehavior {
  try {
    const val = localStorage.getItem(KEY);
    if (val === 'tray' || val === 'quit' || val === 'ask') return val;
  } catch {
    // ignore
  }
  return 'ask';
}

export function saveCloseBehavior(behavior: CloseBehavior): void {
  localStorage.setItem(KEY, behavior);
}
