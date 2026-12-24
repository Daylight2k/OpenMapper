import React from 'react';
import type { ButtonId } from '../../types/ipc';

interface ControllerSvgProps {
  selectedButton: ButtonId | null;
  pressedButtons: Set<ButtonId>;
  mappedButtons: Set<ButtonId>;
  leftStick?: { x: number; y: number };
  rightStick?: { x: number; y: number };
  leftTrigger?: number;
  rightTrigger?: number;
  onSelect: (btn: ButtonId) => void;
}

export const XboxControllerSvg: React.FC<ControllerSvgProps> = ({
  selectedButton,
  pressedButtons,
  mappedButtons,
  leftStick = { x: 0, y: 0 },
  rightStick = { x: 0, y: 0 },
  leftTrigger = 0,
  rightTrigger = 0,
  onSelect,
}) => {
  const fillFor = (id: ButtonId, base = '#1f2937') => {
    if (pressedButtons.has(id)) return '#34d399';
    if (selectedButton === id) return '#22d3ee';
    if (mappedButtons.has(id)) return '#164e63';
    return base;
  };

  const strokeFor = (id: ButtonId) => {
    if (pressedButtons.has(id)) return '#a7f3d0';
    if (selectedButton === id) return '#67e8f9';
    if (mappedButtons.has(id)) return '#22d3ee';
    return '#475569';
  };

  const filterFor = (id: ButtonId) =>
    pressedButtons.has(id) ? 'drop-shadow(0 0 10px rgba(52, 211, 153, 0.95))' : undefined;

  const cls = 'cursor-pointer transition-colors duration-75 hover:brightness-125';

  return (
    <svg viewBox="0 0 640 420" className="w-full max-w-2xl select-none drop-shadow-2xl">
      {/* Triggers (LT / RT) */}
      <g onClick={() => onSelect('BTN_LT')} className={cls} data-control="BTN_LT">
        <rect x="120" y="24" width="84" height="28" rx="8" fill={fillFor('BTN_LT')} stroke={strokeFor('BTN_LT')} strokeWidth="2" />
        <rect x="122" y="26" width={80 * Math.max(0, Math.min(1, leftTrigger))} height="24" rx="6" fill="#10b981" opacity="0.55" />
        <text x="162" y="43" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">LT</text>
      </g>
      <g onClick={() => onSelect('BTN_RT')} className={cls} data-control="BTN_RT">
        <rect x="436" y="24" width="84" height="28" rx="8" fill={fillFor('BTN_RT')} stroke={strokeFor('BTN_RT')} strokeWidth="2" />
        <rect x="438" y="26" width={80 * Math.max(0, Math.min(1, rightTrigger))} height="24" rx="6" fill="#10b981" opacity="0.55" />
        <text x="478" y="43" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">RT</text>
      </g>

      {/* Bumpers (LB / RB) */}
      <g onClick={() => onSelect('BTN_LB')} className={cls} data-control="BTN_LB">
        <path d="M115 62 Q165 50 220 62 L216 84 Q165 76 112 88 Z" fill={fillFor('BTN_LB')} stroke={strokeFor('BTN_LB')} strokeWidth="2" />
        <text x="166" y="76" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">LB</text>
      </g>
      <g onClick={() => onSelect('BTN_RB')} className={cls} data-control="BTN_RB">
        <path d="M420 62 Q475 50 525 62 L528 88 Q475 76 424 84 Z" fill={fillFor('BTN_RB')} stroke={strokeFor('BTN_RB')} strokeWidth="2" />
        <text x="474" y="76" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">RB</text>
      </g>

      {/* Main Controller Body */}
      <path
        d="M150 88 C210 78 430 78 490 88 C550 98 590 165 595 255 C600 330 562 392 522 392 C484 392 456 322 410 302 L230 302 C184 322 156 392 118 392 C78 392 40 330 45 255 C50 165 90 98 150 88 Z"
        fill="#141924"
        stroke="#334155"
        strokeWidth="2.5"
      />

      {/* Xbox Guide Button */}
      <g onClick={() => onSelect('BTN_GUIDE')} className={cls} data-control="BTN_GUIDE">
        <circle cx="320" cy="136" r="22" fill={fillFor('BTN_GUIDE', '#0f172a')} stroke={strokeFor('BTN_GUIDE')} strokeWidth="2.5" />
        <text x="320" y="141" textAnchor="middle" fill="#e2e8f0" fontSize="13" fontWeight="700">X</text>
      </g>

      {/* View (Select) & Menu (Start) */}
      <g onClick={() => onSelect('BTN_SELECT')} className={cls} data-control="BTN_SELECT">
        <circle cx="268" cy="176" r="13" fill={fillFor('BTN_SELECT')} stroke={strokeFor('BTN_SELECT')} strokeWidth="2" />
        <text x="268" y="180" textAnchor="middle" fill="#cbd5e1" fontSize="9">VIEW</text>
      </g>
      <g onClick={() => onSelect('BTN_START')} className={cls} data-control="BTN_START">
        <circle cx="372" cy="176" r="13" fill={fillFor('BTN_START')} stroke={strokeFor('BTN_START')} strokeWidth="2" />
        <text x="372" y="180" textAnchor="middle" fill="#cbd5e1" fontSize="9">MENU</text>
      </g>

      {/* Left Stick (L3) */}
      <g onClick={() => onSelect('BTN_L3')} className={cls} data-control="BTN_L3">
        <circle cx="176" cy="178" r="36" fill="#0b0f17" stroke="#334155" strokeWidth="2" />
        <circle
          cx={176 + leftStick.x * 16}
          cy={178 - leftStick.y * 16}
          r="22"
          fill={fillFor('BTN_L3', '#1e293b')}
          stroke={strokeFor('BTN_L3')}
          strokeWidth="2"
        />
        <text x={176 + leftStick.x * 16} y={182 - leftStick.y * 16} textAnchor="middle" fill="#94a3b8" fontSize="11" fontWeight="600">L3</text>
      </g>

      {/* D-Pad */}
      <g>
        <rect onClick={() => onSelect('DPAD_UP')} className={cls} x="224" y="218" width="24" height="26" rx="4" fill={fillFor('DPAD_UP')} stroke={strokeFor('DPAD_UP')} strokeWidth="1.5" />
        <rect onClick={() => onSelect('DPAD_DOWN')} className={cls} x="224" y="268" width="24" height="26" rx="4" fill={fillFor('DPAD_DOWN')} stroke={strokeFor('DPAD_DOWN')} strokeWidth="1.5" />
        <rect onClick={() => onSelect('DPAD_LEFT')} className={cls} x="198" y="244" width="26" height="24" rx="4" fill={fillFor('DPAD_LEFT')} stroke={strokeFor('DPAD_LEFT')} strokeWidth="1.5" />
        <rect onClick={() => onSelect('DPAD_RIGHT')} className={cls} x="248" y="244" width="26" height="24" rx="4" fill={fillFor('DPAD_RIGHT')} stroke={strokeFor('DPAD_RIGHT')} strokeWidth="1.5" />
        <rect x="224" y="244" width="24" height="24" fill="#1e293b" />
      </g>

      {/* Right Stick (R3) */}
      <g onClick={() => onSelect('BTN_R3')} className={cls} data-control="BTN_R3">
        <circle cx="404" cy="252" r="36" fill="#0b0f17" stroke="#334155" strokeWidth="2" />
        <circle
          cx={404 + rightStick.x * 16}
          cy={252 - rightStick.y * 16}
          r="22"
          fill={fillFor('BTN_R3', '#1e293b')}
          stroke={strokeFor('BTN_R3')}
          strokeWidth="2"
        />
        <text x={404 + rightStick.x * 16} y={256 - rightStick.y * 16} textAnchor="middle" fill="#94a3b8" fontSize="11" fontWeight="600">R3</text>
      </g>

      {/* Face Buttons (A / B / X / Y) */}
      <g onClick={() => onSelect('BTN_NORTH')} className={cls} style={{ filter: filterFor('BTN_NORTH') }} data-control="BTN_NORTH">
        <circle cx="474" cy="144" r="18" fill={fillFor('BTN_NORTH')} stroke={strokeFor('BTN_NORTH')} strokeWidth="2.5" />
        <text x="474" y="149" textAnchor="middle" fill={pressedButtons.has('BTN_NORTH') ? '#022c22' : '#fbbf24'} fontSize="14" fontWeight="700">Y</text>
      </g>
      <g onClick={() => onSelect('BTN_WEST')} className={cls} style={{ filter: filterFor('BTN_WEST') }} data-control="BTN_WEST">
        <circle cx="436" cy="180" r="18" fill={fillFor('BTN_WEST')} stroke={strokeFor('BTN_WEST')} strokeWidth="2.5" />
        <text x="436" y="185" textAnchor="middle" fill={pressedButtons.has('BTN_WEST') ? '#022c22' : '#60a5fa'} fontSize="14" fontWeight="700">X</text>
      </g>
      <g onClick={() => onSelect('BTN_EAST')} className={cls} style={{ filter: filterFor('BTN_EAST') }} data-control="BTN_EAST">
        <circle cx="512" cy="180" r="18" fill={fillFor('BTN_EAST')} stroke={strokeFor('BTN_EAST')} strokeWidth="2.5" />
        <text x="512" y="185" textAnchor="middle" fill={pressedButtons.has('BTN_EAST') ? '#022c22' : '#fb7185'} fontSize="14" fontWeight="700">B</text>
      </g>
      <g onClick={() => onSelect('BTN_SOUTH')} className={cls} style={{ filter: filterFor('BTN_SOUTH') }} data-control="BTN_SOUTH">
        <circle cx="474" cy="216" r="18" fill={fillFor('BTN_SOUTH')} stroke={strokeFor('BTN_SOUTH')} strokeWidth="2.5" />
        <text x="474" y="221" textAnchor="middle" fill={pressedButtons.has('BTN_SOUTH') ? '#022c22' : '#34d399'} fontSize="14" fontWeight="700">A</text>
      </g>
    </svg>
  );
};
