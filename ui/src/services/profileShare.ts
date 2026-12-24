import type { Profile } from '../types/ipc';

const SHARE_PREFIX = 'OM2:';

function utf8ToBase64Url(str: string): string {
  const bytes = new TextEncoder().encode(str);
  let bin = '';
  bytes.forEach((b) => {
    bin += String.fromCharCode(b);
  });
  return btoa(bin).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/g, '');
}

function base64UrlToUtf8(b64url: string): string {
  const padded = b64url.replace(/-/g, '+').replace(/_/g, '/') + '==='.slice((b64url.length + 3) % 4);
  const bin = atob(padded);
  const bytes = Uint8Array.from(bin, (c) => c.charCodeAt(0));
  return new TextDecoder().decode(bytes);
}

export function encodeShareCode(profile: Profile): string {
  const json = JSON.stringify(profile);
  return `${SHARE_PREFIX}${utf8ToBase64Url(json)}`;
}

export function decodeShareInput(rawInput: string): Profile {
  const trimmed = rawInput.trim();
  if (!trimmed) {
    throw new Error('Vui lòng dán mã chia sẻ OM2:... hoặc JSON profile.');
  }

  let jsonText = trimmed;
  if (trimmed.startsWith(SHARE_PREFIX)) {
    try {
      jsonText = base64UrlToUtf8(trimmed.slice(SHARE_PREFIX.length).replace(/\s+/g, ''));
    } catch {
      throw new Error('Mã chia sẻ OM2 bị hỏng hoặc không đúng định dạng.');
    }
  }

  let parsed: unknown;
  try {
    parsed = JSON.parse(jsonText);
  } catch {
    throw new Error('Dữ liệu không phải mã OM2 hoặc JSON hợp lệ.');
  }

  const p = parsed as Partial<Profile>;
  if (p.schema_version !== 1 || typeof p.id !== 'string' || !p.id.trim() || typeof p.name !== 'string' || !Array.isArray(p.layers) || p.layers.length === 0) {
    throw new Error('Profile không đúng định dạng OpenMapper Schema v1.');
  }

  // Ensure safe ID characters for ProfileStore persistence
  const safeId = p.id.replace(/[^a-zA-Z0-9_-]+/g, '-').slice(0, 64) || `shared-${Date.now()}`;
  return {
    ...(p as Profile),
    id: safeId,
  };
}

export function formatReadableSummary(profile: Profile): string {
  const layer = profile.layers[0];
  const lines: string[] = [
    `🎮 ${profile.name} (${profile.controller_family}) — OpenMapper 2.0`,
    `----------------------------------------`,
  ];
  for (const m of layer?.mappings ?? []) {
    const a = m.activators[0];
    const act = a?.action;
    const target =
      act?.type === 'Key'
        ? `Key [${act.code}]`
        : act?.type === 'MouseButton'
          ? `Mouse [${act.button}]`
          : act?.type === 'VirtualButton'
            ? `Virtual [${act.button}]`
            : act?.type ?? 'None';
    const trig = a?.trigger_type && a.trigger_type !== 'SinglePress' ? ` (${a.trigger_type})` : '';
    lines.push(`• ${m.input} → ${target}${trig}`);
  }
  lines.push('');
  lines.push(`Share Code: ${encodeShareCode(profile)}`);
  return lines.join('\n');
}
