import type {
  ActivatorType,
  ButtonId,
  ButtonMapping,
  ControllerFamily,
  MouseButtonId,
  Profile,
  ResponseCurveType,
  StickOutputMode,
} from '../types/ipc';
import { createDefaultLocalProfile } from '../store/useAppStore';

export type AiProvider = 'offline' | 'gemini' | 'openai_compatible';

export interface AiAdvisorConfig {
  provider: AiProvider;
  apiKey: string;
  model: string;
  baseUrl: string; // Used for openai_compatible (e.g. https://api.openai.com/v1 or http://localhost:11434/v1)
  enableWebSearch: boolean; // Gemini Google Search grounding
}

export interface AiMappingSuggestion {
  source: string;
  gameTitle: string;
  genre: string;
  summary: string;
  tips: string[];
  profile: Profile;
}

const STORAGE_KEY = 'openmapper_ai_advisor_config_v1';

export function loadAiConfig(): AiAdvisorConfig {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      return {
        provider: parsed.provider ?? 'offline',
        apiKey: parsed.apiKey ?? '',
        model: parsed.model ?? 'gemini-2.5-flash',
        baseUrl: parsed.baseUrl ?? 'https://api.openai.com/v1',
        enableWebSearch: parsed.enableWebSearch ?? true,
      };
    }
  } catch {
    // ignore
  }
  return {
    provider: 'offline',
    apiKey: '',
    model: 'gemini-2.5-flash',
    baseUrl: 'https://api.openai.com/v1',
    enableWebSearch: true,
  };
}

export function saveAiConfig(cfg: AiAdvisorConfig): void {
  localStorage.setItem(STORAGE_KEY, JSON.stringify(cfg));
}

const VALID_BUTTONS = new Set<ButtonId>([
  'BTN_SOUTH', 'BTN_EAST', 'BTN_WEST', 'BTN_NORTH',
  'BTN_LB', 'BTN_RB', 'BTN_LT', 'BTN_RT',
  'BTN_SELECT', 'BTN_START', 'BTN_GUIDE', 'BTN_L3', 'BTN_R3',
  'DPAD_UP', 'DPAD_DOWN', 'DPAD_LEFT', 'DPAD_RIGHT',
  'BTN_TOUCHPAD', 'BTN_CAPTURE',
]);

const VALID_KEYS = new Set<string>([
  'Space', 'Enter', 'Escape', 'Tab', 'Backspace',
  'LShift', 'RShift', 'LCtrl', 'RCtrl', 'LAlt', 'RAlt',
  'Up', 'Down', 'Left', 'Right', 'Delete', 'Insert', 'Home', 'End', 'PageUp', 'PageDown',
  ...'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'.split(''),
  'F1', 'F2', 'F3', 'F4', 'F5', 'F6', 'F7', 'F8', 'F9', 'F10', 'F11', 'F12',
]);

const VALID_MOUSE = new Set<MouseButtonId>(['Left', 'Right', 'Middle', 'X1', 'X2']);
const VALID_ACTIVATORS = new Set<ActivatorType>(['SinglePress', 'Hold', 'LongPress', 'DoublePress', 'Toggle', 'Turbo']);

function slugifyId(name: string): string {
  const s = name
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .slice(0, 48);
  return `ai-${s || 'game'}`;
}

function sanitizeKeyCode(raw: unknown): string | null {
  if (typeof raw !== 'string') return null;
  const trimmed = raw.trim();
  if (VALID_KEYS.has(trimmed)) return trimmed;
  if (trimmed.length === 1 && VALID_KEYS.has(trimmed.toUpperCase())) return trimmed.toUpperCase();
  const aliases: Record<string, string> = {
    shift: 'LShift',
    ctrl: 'LCtrl',
    control: 'LCtrl',
    alt: 'LAlt',
    esc: 'Escape',
    spacebar: 'Space',
    return: 'Enter',
  };
  return aliases[trimmed.toLowerCase()] ?? null;
}

interface RawAiMappingItem {
  input?: string;
  output_type?: string;
  key?: string;
  mouse_button?: string;
  activator?: string;
}

interface RawAiResponse {
  genre?: string;
  summary?: string;
  tips?: string[];
  right_stick_mode?: string;
  right_stick_curve?: string;
  right_stick_mouse_speed?: number;
  mappings?: RawAiMappingItem[];
}

function buildValidatedProfile(
  gameTitle: string,
  executable: string | undefined,
  family: ControllerFamily,
  raw: RawAiResponse
): Profile {
  const base = createDefaultLocalProfile();
  base.id = slugifyId(gameTitle);
  base.name = `${gameTitle} (AI Setup)`;
  base.controller_family = family;
  base.game_executables = executable ? [executable] : [];

  const sanitizedMappings: ButtonMapping[] = [];
  const seenButtons = new Set<ButtonId>();

  for (const item of raw.mappings ?? []) {
    const input = item.input as ButtonId;
    if (!VALID_BUTTONS.has(input) || seenButtons.has(input)) continue;

    const activator: ActivatorType = VALID_ACTIVATORS.has(item.activator as ActivatorType)
      ? (item.activator as ActivatorType)
      : 'SinglePress';

    if (item.output_type === 'MouseButton' && VALID_MOUSE.has(item.mouse_button as MouseButtonId)) {
      seenButtons.add(input);
      sanitizedMappings.push({
        input,
        activators: [
          {
            trigger_type: activator,
            hold_time_ms: 300,
            double_press_window_ms: 300,
            turbo_interval_ms: 80,
            action: { type: 'MouseButton', button: item.mouse_button as MouseButtonId },
          },
        ],
      });
    } else if (item.output_type === 'Key') {
      const code = sanitizeKeyCode(item.key);
      if (code) {
        seenButtons.add(input);
        sanitizedMappings.push({
          input,
          activators: [
            {
              trigger_type: activator,
              hold_time_ms: 300,
              double_press_window_ms: 300,
              turbo_interval_ms: 80,
              action: { type: 'Key', code },
            },
          ],
        });
      }
    }
  }

  base.layers[0].mappings = sanitizedMappings;

  const rsMode: StickOutputMode = raw.right_stick_mode === 'None' ? 'None' : 'Mouse';
  const rsCurve: ResponseCurveType =
    raw.right_stick_curve === 'Aggressive' || raw.right_stick_curve === 'Smooth'
      ? raw.right_stick_curve
      : 'Linear';
  base.layers[0].sticks.RIGHT_STICK.output_mode = rsMode;
  base.layers[0].sticks.RIGHT_STICK.curve_type = rsCurve;
  if (typeof raw.right_stick_mouse_speed === 'number' && raw.right_stick_mouse_speed >= 2 && raw.right_stick_mouse_speed <= 30) {
    base.layers[0].sticks.RIGHT_STICK.mouse_speed = raw.right_stick_mouse_speed;
  }

  return base;
}

function buildSystemPrompt(gameTitle: string, family: ControllerFamily, notes: string, executable?: string): string {
  const exeHint = executable ? ` (PC executable: ${executable})` : '';
  return `You are an expert PC game controller remapping designer for OpenMapper 2.0.
First, look up the EXACT official default PC Keyboard & Mouse controls for the game: "${gameTitle}"${exeHint}.
Then design the optimal ${family} controller-to-Keyboard/Mouse mapping specifically tailored to "${gameTitle}".
User preferences/notes: ${notes || 'Standard comfortable PC layout'}.

IMPORTANT: Every key binding MUST match the real PC default keybinds of "${gameTitle}" (do not guess generic controls if the game uses specific keys).

Return ONLY valid JSON (no markdown explanation outside JSON) matching this exact structure:
{
  "game": "${gameTitle}",
  "genre": "FPS | Action RPG | MOBA | Sandbox | Racing | Strategy",
  "summary": "Short Vietnamese explanation of why this layout fits ${gameTitle}",
  "tips": ["short tip 1 for ${gameTitle}", "short tip 2"],
  "right_stick_mode": "Mouse",
  "right_stick_curve": "Linear | Smooth | Aggressive",
  "right_stick_mouse_speed": 12,
  "mappings": [
    { "input": "BTN_RT", "output_type": "MouseButton", "mouse_button": "Left", "activator": "SinglePress" },
    { "input": "BTN_SOUTH", "output_type": "Key", "key": "Space", "activator": "SinglePress" }
  ]
}

Allowed "input" values ONLY:
BTN_SOUTH, BTN_EAST, BTN_WEST, BTN_NORTH, BTN_LB, BTN_RB, BTN_LT, BTN_RT, BTN_SELECT, BTN_START, BTN_L3, BTN_R3, DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT.
Allowed "output_type": "Key" or "MouseButton".
Allowed "key": A-Z, 0-9, Space, Enter, Escape, Tab, LShift, LCtrl, LAlt, Up, Down, Left, Right, F1-F12.
Allowed "mouse_button": Left, Right, Middle, X1, X2.
Allowed "activator": SinglePress, Hold, LongPress, DoublePress, Toggle, Turbo.
Map 10-16 essential actions for "${gameTitle}" without duplicate inputs.`;
}

function extractJsonObject(text: string): RawAiResponse {
  const cleaned = text.replace(/```json\s*/gi, '').replace(/```\s*/g, '').trim();
  const start = cleaned.indexOf('{');
  const end = cleaned.lastIndexOf('}');
  if (start === -1 || end === -1 || end <= start) {
    throw new Error('AI response did not contain a valid JSON object.');
  }
  return JSON.parse(cleaned.slice(start, end + 1)) as RawAiResponse;
}

function generateOfflinePreset(
  gameTitle: string,
  executable: string | undefined,
  family: ControllerFamily
): AiMappingSuggestion {
  const q = `${gameTitle} ${executable ?? ''}`.toLowerCase();

  const isFps = /valorant|counter|cs2|csgo|apex|overwatch|cod|warfare|doom|halo|battlefield|pubg|fortnite|cyberpunk|destiny|rainbow|siege|tarkov|delta/.test(q);
  const isRpg = /elden|souls|sekiro|witcher|genshin|wuthering|honkai|skyrim|fallout|monster hunter|black myth|wukong|god of war|hogwarts|diablo|poe|path of exile/.test(q);
  const isSandbox = /minecraft|terraria|palworld|valheim|rust|ark|gta|stardew|roblox/.test(q);

  let raw: RawAiResponse;
  if (isFps) {
    raw = {
      genre: 'FPS / Tactical Shooter',
      summary: `Bố cục chuẩn FPS cho ${gameTitle}: RT bắn, LT ngắm, A nhảy, B ngồi, X nạp đạn, Y đổi vũ khí, Right Stick điều khiển tâm chuột dạng Smooth.`,
      tips: [
        'Bật Right Stick → Mouse (Smooth curve) để giữ tâm ổn định ở trung tâm.',
        'L3 gán LShift (chạy nhanh), R3 gán V/C (cận chiến hoặc ngồi nhanh).',
      ],
      right_stick_mode: 'Mouse',
      right_stick_curve: 'Smooth',
      right_stick_mouse_speed: 13,
      mappings: [
        { input: 'BTN_RT', output_type: 'MouseButton', mouse_button: 'Left', activator: 'SinglePress' },
        { input: 'BTN_LT', output_type: 'MouseButton', mouse_button: 'Right', activator: 'SinglePress' },
        { input: 'BTN_SOUTH', output_type: 'Key', key: 'Space', activator: 'SinglePress' },
        { input: 'BTN_EAST', output_type: 'Key', key: 'LCtrl', activator: 'SinglePress' },
        { input: 'BTN_WEST', output_type: 'Key', key: 'R', activator: 'SinglePress' },
        { input: 'BTN_NORTH', output_type: 'Key', key: 'Q', activator: 'SinglePress' },
        { input: 'BTN_LB', output_type: 'Key', key: 'E', activator: 'SinglePress' },
        { input: 'BTN_RB', output_type: 'Key', key: 'F', activator: 'SinglePress' },
        { input: 'BTN_L3', output_type: 'Key', key: 'LShift', activator: 'SinglePress' },
        { input: 'BTN_R3', output_type: 'Key', key: 'V', activator: 'SinglePress' },
        { input: 'DPAD_UP', output_type: 'Key', key: '1', activator: 'SinglePress' },
        { input: 'DPAD_RIGHT', output_type: 'Key', key: '2', activator: 'SinglePress' },
        { input: 'DPAD_DOWN', output_type: 'Key', key: '3', activator: 'SinglePress' },
        { input: 'DPAD_LEFT', output_type: 'Key', key: '4', activator: 'SinglePress' },
        { input: 'BTN_SELECT', output_type: 'Key', key: 'Tab', activator: 'SinglePress' },
        { input: 'BTN_START', output_type: 'Key', key: 'Escape', activator: 'SinglePress' },
      ],
    };
  } else if (isRpg) {
    raw = {
      genre: 'Action RPG / Adventure',
      summary: `Bố cục Action RPG cho ${gameTitle}: RB/RT đánh thường & kỹ năng, B né/lăn (LShift), A nhảy/tương tác, D-pad dùng vật phẩm/đổi nhân vật.`,
      tips: [
        'Phím B (East) gán LShift để né nhanh; X (West) gán F để tương tác/nhặt đồ.',
        'D-Pad 4 hướng gán phím số 1–4 để chuyển nhanh kỹ năng hoặc bình hồi máu.',
      ],
      right_stick_mode: 'Mouse',
      right_stick_curve: 'Linear',
      right_stick_mouse_speed: 11,
      mappings: [
        { input: 'BTN_RB', output_type: 'MouseButton', mouse_button: 'Left', activator: 'SinglePress' },
        { input: 'BTN_RT', output_type: 'Key', key: 'E', activator: 'SinglePress' },
        { input: 'BTN_LB', output_type: 'MouseButton', mouse_button: 'Right', activator: 'SinglePress' },
        { input: 'BTN_LT', output_type: 'Key', key: 'Q', activator: 'SinglePress' },
        { input: 'BTN_SOUTH', output_type: 'Key', key: 'Space', activator: 'SinglePress' },
        { input: 'BTN_EAST', output_type: 'Key', key: 'LShift', activator: 'SinglePress' },
        { input: 'BTN_WEST', output_type: 'Key', key: 'F', activator: 'SinglePress' },
        { input: 'BTN_NORTH', output_type: 'Key', key: 'R', activator: 'SinglePress' },
        { input: 'BTN_L3', output_type: 'Key', key: 'LCtrl', activator: 'SinglePress' },
        { input: 'BTN_R3', output_type: 'MouseButton', mouse_button: 'Middle', activator: 'SinglePress' },
        { input: 'DPAD_UP', output_type: 'Key', key: '1', activator: 'SinglePress' },
        { input: 'DPAD_RIGHT', output_type: 'Key', key: '2', activator: 'SinglePress' },
        { input: 'DPAD_DOWN', output_type: 'Key', key: '3', activator: 'SinglePress' },
        { input: 'DPAD_LEFT', output_type: 'Key', key: '4', activator: 'SinglePress' },
        { input: 'BTN_SELECT', output_type: 'Key', key: 'M', activator: 'SinglePress' },
        { input: 'BTN_START', output_type: 'Key', key: 'Escape', activator: 'SinglePress' },
      ],
    };
  } else if (isSandbox) {
    raw = {
      genre: 'Sandbox / Survival',
      summary: `Bố cục Sandbox cho ${gameTitle}: RT đào/tấn công (Left Click), LT đặt/dùng (Right Click), Y mở túi đồ (E), A nhảy, B cúi.`,
      tips: [
        'Dùng D-pad để chuyển nhanh ô đồ 1–4; mở Settings thêm API key Gemini để AI tra cứu phím riêng của bản mod.',
      ],
      right_stick_mode: 'Mouse',
      right_stick_curve: 'Linear',
      right_stick_mouse_speed: 11,
      mappings: [
        { input: 'BTN_RT', output_type: 'MouseButton', mouse_button: 'Left', activator: 'SinglePress' },
        { input: 'BTN_LT', output_type: 'MouseButton', mouse_button: 'Right', activator: 'SinglePress' },
        { input: 'BTN_SOUTH', output_type: 'Key', key: 'Space', activator: 'SinglePress' },
        { input: 'BTN_EAST', output_type: 'Key', key: 'LShift', activator: 'SinglePress' },
        { input: 'BTN_NORTH', output_type: 'Key', key: 'E', activator: 'SinglePress' },
        { input: 'BTN_WEST', output_type: 'Key', key: 'Q', activator: 'SinglePress' },
        { input: 'BTN_LB', output_type: 'Key', key: '1', activator: 'SinglePress' },
        { input: 'BTN_RB', output_type: 'Key', key: '2', activator: 'SinglePress' },
        { input: 'BTN_L3', output_type: 'Key', key: 'LCtrl', activator: 'SinglePress' },
        { input: 'BTN_SELECT', output_type: 'Key', key: 'Tab', activator: 'SinglePress' },
        { input: 'BTN_START', output_type: 'Key', key: 'Escape', activator: 'SinglePress' },
      ],
    };
  } else {
    raw = {
      genre: 'General PC Action',
      summary: `Bố cục PC đa dụng cho ${gameTitle}: RT/LT là chuột trái/phải, A nhảy (Space), X tương tác (E), B thoát/ngồi (LCtrl), Start mở Menu (Escape).`,
      tips: [
        'Bạn có thể nhập API Key Gemini (có Google Search) hoặc OpenAI/Ollama trong mục Settings để AI tra cứu phím chính xác của từng game cụ thể.',
      ],
      right_stick_mode: 'Mouse',
      right_stick_curve: 'Linear',
      right_stick_mouse_speed: 11,
      mappings: [
        { input: 'BTN_RT', output_type: 'MouseButton', mouse_button: 'Left', activator: 'SinglePress' },
        { input: 'BTN_LT', output_type: 'MouseButton', mouse_button: 'Right', activator: 'SinglePress' },
        { input: 'BTN_SOUTH', output_type: 'Key', key: 'Space', activator: 'SinglePress' },
        { input: 'BTN_EAST', output_type: 'Key', key: 'LCtrl', activator: 'SinglePress' },
        { input: 'BTN_WEST', output_type: 'Key', key: 'E', activator: 'SinglePress' },
        { input: 'BTN_NORTH', output_type: 'Key', key: 'R', activator: 'SinglePress' },
        { input: 'BTN_LB', output_type: 'Key', key: 'Q', activator: 'SinglePress' },
        { input: 'BTN_RB', output_type: 'Key', key: 'F', activator: 'SinglePress' },
        { input: 'BTN_L3', output_type: 'Key', key: 'LShift', activator: 'SinglePress' },
        { input: 'BTN_SELECT', output_type: 'Key', key: 'Tab', activator: 'SinglePress' },
        { input: 'BTN_START', output_type: 'Key', key: 'Escape', activator: 'SinglePress' },
      ],
    };
  }

  return {
    source: 'Offline Smart Preset',
    gameTitle,
    genre: raw.genre ?? 'General PC',
    summary: raw.summary ?? '',
    tips: raw.tips ?? [],
    profile: buildValidatedProfile(gameTitle, executable, family, raw),
  };
}

export function buildGeminiWebPrompt(
  gameTitle: string,
  family: ControllerFamily,
  notes: string,
  executable?: string
): string {
  return buildSystemPrompt(gameTitle, family, notes, executable);
}

export function parseAiJsonSuggestion(params: {
  rawText: string;
  gameTitle: string;
  executable?: string;
  family: ControllerFamily;
}): AiMappingSuggestion {
  const parsed = extractJsonObject(params.rawText);
  const profile = buildValidatedProfile(params.gameTitle, params.executable, params.family, parsed);
  if (profile.layers[0].mappings.length === 0) {
    throw new Error('Không tìm thấy mapping nút hợp lệ nào trong JSON. Hãy copy đầy đủ khối JSON từ Gemini.');
  }
  return {
    source: 'Gemini Web (Imported)',
    gameTitle: params.gameTitle,
    genre: parsed.genre ?? 'AI Custom',
    summary: parsed.summary ?? `AI-generated mapping for ${params.gameTitle}.`,
    tips: parsed.tips ?? [],
    profile,
  };
}

export async function requestAiMappingSuggestion(params: {
  gameTitle: string;
  executable?: string;
  family: ControllerFamily;
  notes?: string;
}): Promise<AiMappingSuggestion> {
  const cfg = loadAiConfig();
  const prompt = buildSystemPrompt(params.gameTitle, params.family, params.notes ?? '', params.executable);

  if (cfg.provider === 'gemini' && cfg.apiKey.trim()) {
    const model = cfg.model.trim() || 'gemini-2.5-flash';
    const url = `https://generativelanguage.googleapis.com/v1beta/models/${encodeURIComponent(model)}:generateContent?key=${encodeURIComponent(cfg.apiKey.trim())}`;

    const body: Record<string, unknown> = {
      contents: [{ role: 'user', parts: [{ text: prompt }] }],
      generationConfig: { temperature: 0.2 },
    };
    if (cfg.enableWebSearch) {
      body.tools = [{ google_search: {} }];
    }

    const res = await fetch(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
    if (!res.ok) {
      const errText = await res.text();
      throw new Error(`Gemini API error (${res.status}): ${errText.slice(0, 200)}`);
    }
    const data = await res.json();
    const text: string =
      data?.candidates?.[0]?.content?.parts?.map((p: { text?: string }) => p.text ?? '').join('\n') ?? '';
    const parsed = extractJsonObject(text);
    return {
      source: cfg.enableWebSearch ? `Gemini (${model} + Web Search)` : `Gemini (${model})`,
      gameTitle: params.gameTitle,
      genre: parsed.genre ?? 'AI Custom',
      summary: parsed.summary ?? `AI-generated mapping for ${params.gameTitle}.`,
      tips: parsed.tips ?? [],
      profile: buildValidatedProfile(params.gameTitle, params.executable, params.family, parsed),
    };
  }

  if (cfg.provider === 'openai_compatible' && cfg.baseUrl.trim()) {
    const base = cfg.baseUrl.replace(/\/+$/, '');
    const model = cfg.model.trim() || 'gpt-4o-mini';
    const headers: Record<string, string> = { 'Content-Type': 'application/json' };
    if (cfg.apiKey.trim()) {
      headers.Authorization = `Bearer ${cfg.apiKey.trim()}`;
    }

    const res = await fetch(`${base}/chat/completions`, {
      method: 'POST',
      headers,
      body: JSON.stringify({
        model,
        temperature: 0.2,
        messages: [
          { role: 'system', content: 'You output strictly valid JSON for OpenMapper controller profiles.' },
          { role: 'user', content: prompt },
        ],
      }),
    });
    if (!res.ok) {
      const errText = await res.text();
      throw new Error(`AI API error (${res.status}): ${errText.slice(0, 200)}`);
    }
    const data = await res.json();
    const text: string = data?.choices?.[0]?.message?.content ?? '';
    const parsed = extractJsonObject(text);
    return {
      source: `AI (${model})`,
      gameTitle: params.gameTitle,
      genre: parsed.genre ?? 'AI Custom',
      summary: parsed.summary ?? `AI-generated mapping for ${params.gameTitle}.`,
      tips: parsed.tips ?? [],
      profile: buildValidatedProfile(params.gameTitle, params.executable, params.family, parsed),
    };
  }

  // Local-first offline fallback when no API key is configured
  return generateOfflinePreset(params.gameTitle, params.executable, params.family);
}
