export interface UpdateInfo {
  currentVersion: string;
  latestVersion: string;
  hasUpdate: boolean;
  releaseUrl: string;
  releaseNotes: string;
  installerUrl: string | null;
  installerName: string | null;
  installerSizeBytes: number;
}

const GITHUB_LATEST_RELEASE_API =
  'https://api.github.com/repos/Daylight2k/OpenMapper/releases/latest';

const isTauri = () => typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;

export async function getCurrentAppVersion(): Promise<string> {
  if (!isTauri()) return '1.0.5';
  try {
    const { invoke } = await import('@tauri-apps/api/core');
    return await invoke<string>('get_app_version');
  } catch {
    return '1.0.5';
  }
}

function parseSemver(v: string): [number, number, number] {
  const clean = v.trim().replace(/^v/i, '').split('-')[0];
  const parts = clean.split('.').map((n) => parseInt(n, 10) || 0);
  return [parts[0] ?? 0, parts[1] ?? 0, parts[2] ?? 0];
}

export function isNewerVersion(latest: string, current: string): boolean {
  const [a0, a1, a2] = parseSemver(latest);
  const [b0, b1, b2] = parseSemver(current);
  if (a0 !== b0) return a0 > b0;
  if (a1 !== b1) return a1 > b1;
  return a2 > b2;
}

export async function checkGitHubUpdate(): Promise<UpdateInfo> {
  const currentVersion = await getCurrentAppVersion();
  const res = await fetch(GITHUB_LATEST_RELEASE_API, {
    headers: { Accept: 'application/vnd.github+json' },
  });
  if (!res.ok) {
    throw new Error(`GitHub API returned ${res.status}`);
  }
  const data = (await res.json()) as {
    tag_name?: string;
    html_url?: string;
    body?: string;
    assets?: { name: string; browser_download_url: string; size: number }[];
  };

  const latestVersion = (data.tag_name ?? currentVersion).replace(/^v/i, '');
  const exeAsset = (data.assets ?? []).find((a) =>
    a.name.toLowerCase().endsWith('-setup.exe') || a.name.toLowerCase().endsWith('.exe')
  );

  return {
    currentVersion,
    latestVersion,
    hasUpdate: isNewerVersion(latestVersion, currentVersion),
    releaseUrl: data.html_url ?? 'https://github.com/Daylight2k/OpenMapper/releases',
    releaseNotes: data.body ?? '',
    installerUrl: exeAsset?.browser_download_url ?? null,
    installerName: exeAsset?.name ?? null,
    installerSizeBytes: exeAsset?.size ?? 0,
  };
}

export async function downloadAndInstallUpdate(url: string, filename: string): Promise<void> {
  if (!isTauri()) {
    window.open(url, '_blank', 'noopener,noreferrer');
    return;
  }
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('download_and_install_update', { url, filename });
}
