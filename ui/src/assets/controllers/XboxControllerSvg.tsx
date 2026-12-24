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

const BUTTON_SHORT_LABEL: Partial<Record<ButtonId, string>> = {
  BTN_SOUTH: 'A',
  BTN_EAST: 'B',
  BTN_WEST: 'X',
  BTN_NORTH: 'Y',
  BTN_LB: 'LB',
  BTN_RB: 'RB',
  BTN_LT: 'LT',
  BTN_RT: 'RT',
  BTN_L3: 'L3',
  BTN_R3: 'R3',
  BTN_START: 'MENU',
  BTN_SELECT: 'VIEW',
  BTN_GUIDE: 'XBOX',
  DPAD_UP: 'D-UP',
  DPAD_DOWN: 'D-DOWN',
  DPAD_LEFT: 'D-LEFT',
  DPAD_RIGHT: 'D-RIGHT',
};

const CALLOUT_ANCHORS: Partial<Record<ButtonId, { x: number; y: number }>> = {
  BTN_SOUTH: { x: 468, y: 212 },
  BTN_EAST: { x: 506, y: 176 },
  BTN_WEST: { x: 430, y: 176 },
  BTN_NORTH: { x: 468, y: 140 },
  BTN_LB: { x: 185, y: 78 },
  BTN_RB: { x: 455, y: 78 },
  BTN_L3: { x: 186, y: 176 },
  BTN_R3: { x: 392, y: 248 },
  DPAD_UP: { x: 248, y: 224 },
  DPAD_DOWN: { x: 248, y: 274 },
  DPAD_LEFT: { x: 222, y: 249 },
  DPAD_RIGHT: { x: 274, y: 249 },
};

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
  const isPressed = (id: ButtonId) => pressedButtons.has(id);
  const isSelected = (id: ButtonId) => selectedButton === id;
  const isMapped = (id: ButtonId) => mappedButtons.has(id);

  const ringStroke = (id: ButtonId, defaultStroke = '#38bdf8') => {
    if (isPressed(id)) return '#34d399';
    if (isSelected(id)) return '#22d3ee';
    if (isMapped(id)) return defaultStroke;
    return '#334155';
  };

  const ringFilter = (id: ButtonId) => {
    if (isPressed(id)) return 'url(#glowEmerald)';
    if (isSelected(id) || isMapped(id)) return 'url(#glowCyan)';
    return undefined;
  };

  const activeCalloutBtn: ButtonId | null =
    Array.from(pressedButtons).find((b) => CALLOUT_ANCHORS[b]) ?? null;
  const calloutAnchor = activeCalloutBtn ? CALLOUT_ANCHORS[activeCalloutBtn] : null;

  const cls = 'cursor-pointer transition-all duration-75';

  return (
    <svg viewBox="0 0 680 430" className="w-full max-w-[660px] select-none">
      <defs>
        {/* Matte obsidian 3D body gradient */}
        <linearGradient id="bodyGrad" x1="0%" y1="0%" x2="0%" y2="100%">
          <stop offset="0%" stopColor="#262c38" />
          <stop offset="35%" stopColor="#171c25" />
          <stop offset="100%" stopColor="#0d1118" />
        </linearGradient>

        <radialGradient id="bodyHighlight" cx="50%" cy="22%" r="60%">
          <stop offset="0%" stopColor="#3b4559" stopOpacity="0.45" />
          <stop offset="100%" stopColor="#0f131b" stopOpacity="0" />
        </radialGradient>

        <radialGradient id="stickWell" cx="50%" cy="50%" r="50%">
          <stop offset="0%" stopColor="#07090e" />
          <stop offset="80%" stopColor="#111622" />
          <stop offset="100%" stopColor="#1e293b" />
        </radialGradient>

        <radialGradient id="stickCap" cx="35%" cy="30%" r="70%">
          <stop offset="0%" stopColor="#2d3646" />
          <stop offset="60%" stopColor="#151922" />
          <stop offset="100%" stopColor="#0b0e14" />
        </radialGradient>

        <radialGradient id="faceBtnGrad" cx="35%" cy="30%" r="70%">
          <stop offset="0%" stopColor="#2a3242" />
          <stop offset="100%" stopColor="#0e121a" />
        </radialGradient>

        <filter id="glowCyan" x="-40%" y="-40%" width="180%" height="180%">
          <feGaussianBlur stdDeviation="3.5" result="blur" />
          <feMerge>
            <feMergeNode in="blur" />
            <feMergeNode in="SourceGraphic" />
          </feMerge>
        </filter>

        <filter id="glowEmerald" x="-60%" y="-60%" width="220%" height="220%">
          <feGaussianBlur stdDeviation="6" result="blur" />
          <feMerge>
            <feMergeNode in="blur" />
            <feMergeNode in="SourceGraphic" />
          </feMerge>
        </filter>

        <filter id="dropShadow" x="-15%" y="-15%" width="130%" height="140%">
          <feDropShadow dx="0" dy="18" stdDeviation="16" floodColor="#000000" floodOpacity="0.7" />
        </filter>
      </defs>

      {/* Subtle triggers (LT / RT) */}
      <g onClick={() => onSelect('BTN_LT')} className={cls} data-control="BTN_LT">
        <path
          d="M148 56 Q182 36 226 48 L220 68 Q180 60 144 74 Z"
          fill="#111621"
          stroke={ringStroke('BTN_LT')}
          strokeWidth={isPressed('BTN_LT') || isSelected('BTN_LT') ? 2.5 : 1.5}
          filter={ringFilter('BTN_LT')}
        />
        {leftTrigger > 0.02 && (
          <rect
            x="150"
            y="42"
            width={70 * Math.min(1, leftTrigger)}
            height="6"
            rx="3"
            fill="#34d399"
            filter="url(#glowEmerald)"
          />
        )}
      </g>
      <g onClick={() => onSelect('BTN_RT')} className={cls} data-control="BTN_RT">
        <path
          d="M454 48 Q498 36 532 56 L536 74 Q500 60 460 68 Z"
          fill="#111621"
          stroke={ringStroke('BTN_RT')}
          strokeWidth={isPressed('BTN_RT') || isSelected('BTN_RT') ? 2.5 : 1.5}
          filter={ringFilter('BTN_RT')}
        />
        {rightTrigger > 0.02 && (
          <rect
            x={530 - 70 * Math.min(1, rightTrigger)}
            y="42"
            width={70 * Math.min(1, rightTrigger)}
            height="6"
            rx="3"
            fill="#34d399"
            filter="url(#glowEmerald)"
          />
        )}
      </g>

      {/* Glowing Rim-Lit Bumpers (LB / RB) */}
      <g onClick={() => onSelect('BTN_LB')} className={cls} data-control="BTN_LB">
        <path
          d="M126 104 C138 72 178 58 234 66 L228 84 C180 78 148 88 134 114 Z"
          fill="#161d29"
          stroke={ringStroke('BTN_LB', '#38bdf8')}
          strokeWidth={isPressed('BTN_LB') ? 3 : 2.2}
          filter={ringFilter('BTN_LB') ?? 'url(#glowCyan)'}
        />
      </g>
      <g onClick={() => onSelect('BTN_RB')} className={cls} data-control="BTN_RB">
        <path
          d="M446 66 C502 58 542 72 554 104 L546 114 C532 88 500 78 452 84 Z"
          fill="#161d29"
          stroke={ringStroke('BTN_RB', '#38bdf8')}
          strokeWidth={isPressed('BTN_RB') ? 3 : 2.2}
          filter={ringFilter('BTN_RB') ?? 'url(#glowCyan)'}
        />
      </g>

      {/* Main Sculpted Xbox Controller Body */}
      <g filter="url(#dropShadow)">
        <path
          d="M174 82 C230 70 450 70 506 82 C558 94 590 154 600 248 C608 326 574 396 534 396 C496 396 468 326 420 302 L260 302 C212 326 184 396 146 396 C106 396 72 326 80 248 C90 154 122 94 174 82 Z"
          fill="url(#bodyGrad)"
          stroke="#2d3748"
          strokeWidth="1.5"
        />
        <path
          d="M174 82 C230 70 450 70 506 82 C558 94 590 154 600 248 C608 326 574 396 534 396 C496 396 468 326 420 302 L260 302 C212 326 184 396 146 396 C106 396 72 326 80 248 C90 154 122 94 174 82 Z"
          fill="url(#bodyHighlight)"
        />
      </g>

      {/* Glowing Xbox Guide Button */}
      <g onClick={() => onSelect('BTN_GUIDE')} className={cls} data-control="BTN_GUIDE">
        <circle
          cx="340"
          cy="128"
          r="21"
          fill={isPressed('BTN_GUIDE') ? '#34d399' : '#e2e8f0'}
          stroke={isPressed('BTN_GUIDE') ? '#a7f3d0' : '#94a3b8'}
          strokeWidth="2"
          filter={isPressed('BTN_GUIDE') ? 'url(#glowEmerald)' : undefined}
        />
        <path
          d="M328 117 Q340 126 352 117 M328 139 Q340 128 352 139"
          stroke="#0f172a"
          strokeWidth="3.2"
          strokeLinecap="round"
          fill="none"
        />
      </g>

      {/* View (Select), Share/Capture, Menu (Start) */}
      <g onClick={() => onSelect('BTN_SELECT')} className={cls} data-control="BTN_SELECT">
        <circle
          cx="296"
          cy="176"
          r="11"
          fill={isPressed('BTN_SELECT') ? '#34d399' : '#181f2c'}
          stroke={ringStroke('BTN_SELECT')}
          strokeWidth="1.5"
          filter={ringFilter('BTN_SELECT')}
        />
        <rect x="291" y="172" width="6" height="5" rx="1" fill="none" stroke="#94a3b8" strokeWidth="1.1" />
        <rect x="294" y="175" width="6" height="5" rx="1" fill="#181f2c" stroke="#94a3b8" strokeWidth="1.1" />
      </g>
      <g onClick={() => onSelect('BTN_CAPTURE')} className={cls} data-control="BTN_CAPTURE">
        <rect
          x="328"
          y="196"
          width="24"
          height="13"
          rx="4"
          fill={isPressed('BTN_CAPTURE') ? '#34d399' : '#181f2c'}
          stroke={ringStroke('BTN_CAPTURE')}
          strokeWidth="1.3"
        />
      </g>
      <g onClick={() => onSelect('BTN_START')} className={cls} data-control="BTN_START">
        <circle
          cx="384"
          cy="176"
          r="11"
          fill={isPressed('BTN_START') ? '#34d399' : '#181f2c'}
          stroke={ringStroke('BTN_START')}
          strokeWidth="1.5"
          filter={ringFilter('BTN_START')}
        />
        <line x1="379" y1="173" x2="389" y2="173" stroke="#94a3b8" strokeWidth="1.3" />
        <line x1="379" y1="176" x2="389" y2="176" stroke="#94a3b8" strokeWidth="1.3" />
        <line x1="379" y1="179" x2="389" y2="179" stroke="#94a3b8" strokeWidth="1.3" />
      </g>

      {/* Left Analog Stick (L3) with Cyan Rim Glow */}
      <g onClick={() => onSelect('BTN_L3')} className={cls} data-control="BTN_L3">
        <circle
          cx="186"
          cy="176"
          r="38"
          fill="url(#stickWell)"
          stroke={ringStroke('BTN_L3', '#38bdf8')}
          strokeWidth={isPressed('BTN_L3') ? 3 : 2.2}
          filter={ringFilter('BTN_L3') ?? 'url(#glowCyan)'}
        />
        <circle
          cx={186 + leftStick.x * 15}
          cy={176 - leftStick.y * 15}
          r="25"
          fill="url(#stickCap)"
          stroke="#475569"
          strokeWidth="1.5"
        />
        <circle
          cx={186 + leftStick.x * 15}
          cy={176 - leftStick.y * 15}
          r="17"
          fill="none"
          stroke="#1e293b"
          strokeWidth="1.5"
        />
      </g>

      {/* Sculpted D-Pad with Cyan Outline */}
      <g>
        <circle cx="248" cy="249" r="36" fill="#0d1118" stroke="#1e293b" strokeWidth="1.5" />
        <rect
          onClick={() => onSelect('DPAD_UP')}
          className={cls}
          x="236"
          y="214"
          width="24"
          height="24"
          rx="4"
          fill={isPressed('DPAD_UP') ? '#34d399' : '#18202c'}
          stroke={ringStroke('DPAD_UP', '#38bdf8')}
          strokeWidth="1.8"
          filter={ringFilter('DPAD_UP') ?? 'url(#glowCyan)'}
        />
        <rect
          onClick={() => onSelect('DPAD_DOWN')}
          className={cls}
          x="236"
          y="260"
          width="24"
          height="24"
          rx="4"
          fill={isPressed('DPAD_DOWN') ? '#34d399' : '#18202c'}
          stroke={ringStroke('DPAD_DOWN', '#38bdf8')}
          strokeWidth="1.8"
          filter={ringFilter('DPAD_DOWN') ?? 'url(#glowCyan)'}
        />
        <rect
          onClick={() => onSelect('DPAD_LEFT')}
          className={cls}
          x="213"
          y="237"
          width="24"
          height="24"
          rx="4"
          fill={isPressed('DPAD_LEFT') ? '#34d399' : '#18202c'}
          stroke={ringStroke('DPAD_LEFT', '#38bdf8')}
          strokeWidth="1.8"
          filter={ringFilter('DPAD_LEFT') ?? 'url(#glowCyan)'}
        />
        <rect
          onClick={() => onSelect('DPAD_RIGHT')}
          className={cls}
          x="259"
          y="237"
          width="24"
          height="24"
          rx="4"
          fill={isPressed('DPAD_RIGHT') ? '#34d399' : '#18202c'}
          stroke={ringStroke('DPAD_RIGHT', '#38bdf8')}
          strokeWidth="1.8"
          filter={ringFilter('DPAD_RIGHT') ?? 'url(#glowCyan)'}
        />
        <rect x="236" y="237" width="24" height="24" fill="#18202c" />
      </g>

      {/* Right Analog Stick (R3) with Cyan Rim Glow */}
      <g onClick={() => onSelect('BTN_R3')} className={cls} data-control="BTN_R3">
        <circle
          cx="392"
          cy="248"
          r="35"
          fill="url(#stickWell)"
          stroke={ringStroke('BTN_R3', '#38bdf8')}
          strokeWidth={isPressed('BTN_R3') ? 3 : 2.2}
          filter={ringFilter('BTN_R3') ?? 'url(#glowCyan)'}
        />
        <circle
          cx={392 + rightStick.x * 14}
          cy={248 - rightStick.y * 14}
          r="23"
          fill="url(#stickCap)"
          stroke="#475569"
          strokeWidth="1.5"
        />
        <circle
          cx={392 + rightStick.x * 14}
          cy={248 - rightStick.y * 14}
          r="15"
          fill="none"
          stroke="#1e293b"
          strokeWidth="1.5"
        />
      </g>

      {/* Face Buttons (Y, X, B, A) */}
      {(
        [
          { id: 'BTN_NORTH' as ButtonId, cx: 468, cy: 140, label: 'Y', color: '#fbbf24' },
          { id: 'BTN_WEST' as ButtonId, cx: 430, cy: 176, label: 'X', color: '#60a5fa' },
          { id: 'BTN_EAST' as ButtonId, cx: 506, cy: 176, label: 'B', color: '#fb7185' },
          { id: 'BTN_SOUTH' as ButtonId, cx: 468, cy: 212, label: 'A', color: '#34d399' },
        ] as const
      ).map(({ id, cx, cy, label, color }) => {
        const pressed = isPressed(id);
        const selected = isSelected(id);
        return (
          <g
            key={id}
            onClick={() => onSelect(id)}
            className={cls}
            filter={pressed ? 'url(#glowEmerald)' : selected ? 'url(#glowCyan)' : undefined}
            data-control={id}
          >
            {pressed && (
              <circle cx={cx} cy={cy} r="24" fill="#34d399" opacity="0.22" />
            )}
            <circle
              cx={cx}
              cy={cy}
              r="18"
              fill={pressed ? '#10b981' : 'url(#faceBtnGrad)'}
              stroke={pressed ? '#a7f3d0' : selected ? '#22d3ee' : isMapped(id) ? '#38bdf8' : '#334155'}
              strokeWidth={pressed ? 2.8 : selected ? 2.4 : 1.6}
            />
            <text
              x={cx}
              y={cy + 5.5}
              textAnchor="middle"
              fill={pressed ? '#ecfdf5' : color}
              fontSize="15"
              fontWeight="700"
            >
              {label}
            </text>
          </g>
        );
      })}

      {/* Floating Callout Pointer Tag for Live Pressed Button */}
      {activeCalloutBtn && calloutAnchor && (
        <g pointerEvents="none">
          <line
            x1={calloutAnchor.x + 14}
            y1={calloutAnchor.y + 14}
            x2={514}
            y2={274}
            stroke="#34d399"
            strokeWidth="1.6"
            opacity="0.9"
          />
          <rect
            x="498"
            y="260"
            width="166"
            height="28"
            rx="7"
            fill="#06281e"
            stroke="#34d399"
            strokeWidth="1.4"
            filter="url(#glowEmerald)"
          />
          <text x="581" y="278" textAnchor="middle" fill="#a7f3d0" fontSize="11.5" fontWeight="600">
            {`${BUTTON_SHORT_LABEL[activeCalloutBtn] ?? ''} (${activeCalloutBtn}) • Pressed`}
          </text>
        </g>
      )}
    </svg>
  );
};
