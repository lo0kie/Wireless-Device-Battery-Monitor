/** Settings aggregate. Field names are the wire keys shared with the native host. */

/** Factory values shown as ticks on the sliders, so "reset to default" is visible. */
export const TEXT_DEFAULTS = {
  tsSize: 13,
  tsIconSize: 16,
  tsIconGap: 5,
  tsItemGap: 14,
  tsDividerGap: 8,
  tsLetterSpacing: 0,
} as const;

export interface SelectOption {
  value: string;
  label: string;
}

export interface AppSettings {
  recordHistory: boolean;
  chargeLimit: number;
  pollSeconds: number;
  wantWidget: boolean;
  trayWhenEmpty: boolean;
  stacked: boolean;
  widgetBackground: boolean;
  ringStyle: boolean;
  showPercentSign: boolean;
  brandColors: boolean;
  connectionIcons: boolean;
  deviceDivider: boolean;
  showTooltip: boolean;
  beforeApps: boolean;
  makeRoom: boolean;
  taskbarOffset: number;
  verticalPlace: number;
  monitorChoice: number;
  hideLastKnown: boolean;
  showInactive: boolean;
  dimInactive: boolean;
  tsFace: string;
  tsSize: number;
  tsWeight: number;
  tsIconSize: number;
  tsIconGap: number;
  tsItemGap: number;
  tsDividerGap: number;
  tsLetterSpacing: number;
  language: string;
  autostart: boolean;
  autoUpdate: boolean;
  lowThreshold: number;
}

export type SettingKey = keyof AppSettings;
export type SettingValue = AppSettings[SettingKey];

export const LOW_BATTERY_THRESHOLD = 15;

/** Convert a wire value from the host into the declared field type. */
export function coerceSetting<K extends SettingKey>(
  _key: K,
  raw: unknown,
  fallback: AppSettings[K],
): AppSettings[K] {
  if (typeof fallback === "boolean") {
    return (typeof raw === "boolean" ? raw : raw === "1" || raw === "true") as AppSettings[K];
  }
  if (typeof fallback === "number") {
    const parsed = typeof raw === "number" ? raw : Number(raw);
    return (Number.isFinite(parsed) ? parsed : fallback) as AppSettings[K];
  }
  return (typeof raw === "string" ? raw : fallback) as AppSettings[K];
}
