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

export const DualSenseControllerSvg: React.FC<ControllerSvgProps> = ({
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
      {/* L2 / R2 Triggers */}
      <g onClick={() => onSelect('BTN_LT')} className={cls} data-control="BTN_LT">
        <rect x="112" y="24" width="84" height="28" rx="8" fill={fillFor('BTN_LT')} stroke={strokeFor('BTN_LT')} strokeWidth="2" />
        <rect x="114" y="26" width={80 * Math.max(0, Math.min(1, leftTrigger))} height="24" rx="6" fill="#10b981" opacity="0.55" />
        <text x="154" y="43" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">L2</text>
      </g>
      <g onClick={() => onSelect('BTN_RT')} className={cls} data-control="BTN_RT">
        <rect x="444" y="24" width="84" height="28" rx="8" fill={fillFor('BTN_RT')} stroke={strokeFor('BTN_RT')} strokeWidth="2" />
        <rect x="446" y="26" width={80 * Math.max(0, Math.min(1, rightTrigger))} height="24" rx="6" fill="#10b981" opacity="0.55" />
        <text x="486" y="43" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">R2</text>
      </g>

      {/* L1 / R1 Bumpers */}
      <g onClick={() => onSelect('BTN_LB')} className={cls} data-control="BTN_LB">
        <rect x="108" y="60" width="96" height="24" rx="10" fill={fillFor('BTN_LB')} stroke={strokeFor('BTN_LB')} strokeWidth="2" />
        <text x="156" y="76" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">L1</text>
      </g>
      <g onClick={() => onSelect('BTN_RB')} className={cls} data-control="BTN_RB">
        <rect x="436" y="60" width="96" height="24" rx="10" fill={fillFor('BTN_RB')} stroke={strokeFor('BTN_RB')} strokeWidth="2" />
        <text x="484" y="76" textAnchor="middle" fill="#e2e8f0" fontSize="12" fontWeight="600">R1</text>
      </g>

      {/* DualSense Body */}
      <path
        d="M140 90 L500 90 C556 96 592 170 598 270 C602 340 568 394 532 394 C498 394 466 320 430 296 L210 296 C174 320 142 394 108 394 C72 394 38 340 42 270 C48 170 84 96 140 90 Z"
        fill="#141924"
        stroke="#334155"
        strokeWidth="2.5"
      />

      {/* Touchpad */}
      <g onClick={() => onSelect('BTN_TOUCHPAD')} className={cls} data-control="BTN_TOUCHPAD">
        <path
          d="M236 96 L404 96 L392 184 L248 184 Z"
          fill={fillFor('BTN_TOUCHPAD', '#0f172a')}
          stroke={strokeFor('BTN_TOUCHPAD')}
          strokeWidth="2"
        />
        <text x="320" y="145" textAnchor="middle" fill="#64748b" fontSize="11" fontWeight="600">TOUCHPAD</text>
      </g>

      {/* Create & Options */}
      <g onClick={() => onSelect('BTN_SELECT')} className={cls} data-control="BTN_SELECT">
        <rect x="206" y="114" width="14" height="26" rx="6" fill={fillFor('BTN_SELECT')} stroke={strokeFor('BTN_SELECT')} strokeWidth="1.5" />
      </g>
      <g onClick={() => onSelect('BTN_START')} className={cls} data-control="BTN_START">
        <rect x="420" y="114" width="14" height="26" rx="6" fill={fillFor('BTN_START')} stroke={strokeFor('BTN_START')} strokeWidth="1.5" />
      </g>

      {/* PS & Mute */}
      <g onClick={() => onSelect('BTN_GUIDE')} className={cls} data-control="BTN_GUIDE">
        <circle cx="320" cy="242" r="14" fill={fillFor('BTN_GUIDE', '#0f172a')} stroke={strokeFor('BTN_GUIDE')} strokeWidth="2" />
        <text x="320" y="246" textAnchor="middle" fill="#e2e8f0" fontSize="10" fontWeight="700">PS</text>
      </g>
      <g onClick={() => onSelect('BTN_CAPTURE')} className={cls} data-control="BTN_CAPTURE">
        <rect x="308" y="268" width="24" height="10" rx="4" fill={fillFor('BTN_CAPTURE')} stroke={strokeFor('BTN_CAPTURE')} strokeWidth="1.5" />
      </g>

      {/* D-Pad (Left Upper) */}
      <g>
        <rect onClick={() => onSelect('DPAD_UP')} className={cls} x="142" y="138" width="22" height="24" rx="4" fill={fillFor('DPAD_UP')} stroke={strokeFor('DPAD_UP')} strokeWidth="1.5" />
        <rect onClick={() => onSelect('DPAD_DOWN')} className={cls} x="142" y="186" width="22" height="24" rx="4" fill={fillFor('DPAD_DOWN')} stroke={strokeFor('DPAD_DOWN')} strokeWidth="1.5" />
        <rect onClick={() => onSelect('DPAD_LEFT')} className={cls} x="116" y="162" width="24" height="22" rx="4" fill={fillFor('DPAD_LEFT')} stroke={strokeFor('DPAD_LEFT')} strokeWidth="1.5" />
        <rect onClick={() => onSelect('DPAD_RIGHT')} className={cls} x="166" y="162" width="24" height="22" rx="4" fill={fillFor('DPAD_RIGHT')} stroke={strokeFor('DPAD_RIGHT')} strokeWidth="1.5" />
      </g>

      {/* Symmetrical Sticks (L3 / R3) */}
      <g onClick={() => onSelect('BTN_L3')} className={cls} data-control="BTN_L3">
        <circle cx="240" cy="248" r="34" fill="#0b0f17" stroke="#334155" strokeWidth="2" />
        <circle
          cx={240 + leftStick.x * 15}
          cy={248 - leftStick.y * 15}
          r="21"
          fill={fillFor('BTN_L3', '#1e293b')}
          stroke={strokeFor('BTN_L3')}
          strokeWidth="2"
        />
        <text x={240 + leftStick.x * 15} y={252 - leftStick.y * 15} textAnchor="middle" fill="#94a3b8" fontSize="11" fontWeight="600">L3</text>
      </g>
      <g onClick={() => onSelect('BTN_R3')} className={cls} data-control="BTN_R3">
        <circle cx="400" cy="248" r="34" fill="#0b0f17" stroke="#334155" strokeWidth="2" />
        <circle
          cx={400 + rightStick.x * 15}
          cy={248 - rightStick.y * 15}
          r="21"
          fill={fillFor('BTN_R3', '#1e293b')}
          stroke={strokeFor('BTN_R3')}
          strokeWidth="2"
        />
        <text x={400 + rightStick.x * 15} y={252 - rightStick.y * 15} textAnchor="middle" fill="#94a3b8" fontSize="11" fontWeight="600">R3</text>
      </g>

      {/* PlayStation Face Buttons */}
      <g onClick={() => onSelect('BTN_NORTH')} className={cls} style={{ filter: filterFor('BTN_NORTH') }} data-control="BTN_NORTH">
        <circle cx="484" cy="140" r="18" fill={fillFor('BTN_NORTH')} stroke={strokeFor('BTN_NORTH')} strokeWidth="2.5" />
        <text x="484" y="145" textAnchor="middle" fill={pressedButtons.has('BTN_NORTH') ? '#022c22' : '#34d399'} fontSize="14" fontWeight="700">△</text>
      </g>
      <g onClick={() => onSelect('BTN_WEST')} className={cls} style={{ filter: filterFor('BTN_WEST') }} data-control="BTN_WEST">
        <circle cx="446" cy="176" r="18" fill={fillFor('BTN_WEST')} stroke={strokeFor('BTN_WEST')} strokeWidth="2.5" />
        <text x="446" y="181" textAnchor="middle" fill={pressedButtons.has('BTN_WEST') ? '#022c22' : '#f472b6'} fontSize="14" fontWeight="700">□</text>
      </g>
      <g onClick={() => onSelect('BTN_EAST')} className={cls} style={{ filter: filterFor('BTN_EAST') }} data-control="BTN_EAST">
        <circle cx="522" cy="176" r="18" fill={fillFor('BTN_EAST')} stroke={strokeFor('BTN_EAST')} strokeWidth="2.5" />
        <text x="522" y="181" textAnchor="middle" fill={pressedButtons.has('BTN_EAST') ? '#022c22' : '#fb7185'} fontSize="14" fontWeight="700">○</text>
      </g>
      <g onClick={() => onSelect('BTN_SOUTH')} className={cls} style={{ filter: filterFor('BTN_SOUTH') }} data-control="BTN_SOUTH">
        <circle cx="484" cy="212" r="18" fill={fillFor('BTN_SOUTH')} stroke={strokeFor('BTN_SOUTH')} strokeWidth="2.5" />
        <text x="484" y="217" textAnchor="middle" fill={pressedButtons.has('BTN_SOUTH') ? '#022c22' : '#60a5fa'} fontSize="14" fontWeight="700">✕</text>
      </g>
    </svg>
  );
};
