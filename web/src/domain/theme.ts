/** Theme value object: every visual parameter the panel can change at runtime. */

export type ThemeMode = "light" | "dark" | "system";
export type ResolvedMode = "light" | "dark";

export interface ThemeSettings {
  accent: string;
  /** Spacing scale multiplier, 0.8 .. 1.4. */
  spacing: number;
  /** Root font size in CSS pixels. */
  fontSize: number;
  /** Whole-window zoom in percent. */
  zoom: number;
  mode: ThemeMode;
}

export const DEFAULT_THEME: ThemeSettings = {
  accent: "#0b57d0",
  spacing: 1.1,
  fontSize: 16,
  zoom: 110,
  mode: "system",
};

export const ACCENT_PRESETS: readonly { name: string; value: string }[] = [
  { name: "blue", value: "#0b57d0" },
  { name: "purple", value: "#7b5cc6" },
  { name: "teal", value: "#0f7b78" },
  { name: "green", value: "#2f7d32" },
  { name: "orange", value: "#c25c1f" },
  { name: "rose", value: "#b8385b" },
];

export type ThemeKey = keyof ThemeSettings;

export const THEME_WIRE_KEYS: Readonly<Record<ThemeKey, string>> = {
  accent: "themeAccent",
  spacing: "themeSpacing",
  fontSize: "themeFontSize",
  zoom: "themeZoom",
  mode: "themeMode",
};

/**
 * Native stores spacing in hundredths (1.1 -> 110) and mode as 0/1/2. Sending the UI strings
 * ("dark", "system") made _wtoi parse them as 0, silently saving "light".
 */
export function themeWireValue<K extends ThemeKey>(key: K, value: ThemeSettings[K]): string {
  if (key === "spacing") return String(Math.round(Number(value) * 100));
  if (key === "mode") {
    const mode = value as ThemeMode;
    return String(mode === "light" ? 0 : mode === "dark" ? 1 : 2);
  }
  return String(value);
}

export function resolvedMode(theme: ThemeSettings, systemLight: boolean): ResolvedMode {
  if (theme.mode === "light") return "light";
  if (theme.mode === "dark") return "dark";
  return systemLight ? "light" : "dark";
}

interface Rgb {
  r: number;
  g: number;
  b: number;
}

function rgb(hex: string): Rgb {
  const value = /^#?([0-9a-f]{6})$/iu.exec(hex)?.[1] ?? "0b57d0";
  return {
    r: Number.parseInt(value.slice(0, 2), 16),
    g: Number.parseInt(value.slice(2, 4), 16),
    b: Number.parseInt(value.slice(4, 6), 16),
  };
}

function css(color: Rgb): string {
  return `rgb(${String(color.r)} ${String(color.g)} ${String(color.b)})`;
}

function mix(a: Rgb, b: Rgb, weight: number): Rgb {
  return {
    r: Math.round(a.r * (1 - weight) + b.r * weight),
    g: Math.round(a.g * (1 - weight) + b.g * weight),
    b: Math.round(a.b * (1 - weight) + b.b * weight),
  };
}

function readableText(color: Rgb): string {
  const luminance = (0.299 * color.r + 0.587 * color.g + 0.114 * color.b) / 255;
  return luminance > 0.6 ? "#101014" : "#ffffff";
}

/** Pure mapping from the theme value object to CSS custom properties. */
export function themeVariables(theme: ThemeSettings, systemLight: boolean): Readonly<Record<string, string>> {
  const mode = resolvedMode(theme, systemLight);
  const light = mode === "light";
  const accent = rgb(theme.accent);
  const ink = light ? { r: 27, g: 27, b: 31 } : rgb("e6e1e6");
  // Light surfaces stay neutral grey: the earlier Material purple tint made the segmented
  // controls and cards look tinted even when the accent colour was blue.
  const canvas = light ? rgb("f8f8fa") : rgb("131316");
  const secondary = light ? rgb("f0f0f3") : rgb("1f1f25");

  return {
    "--hub-accent": css(accent),
    "--hub-accent-hover": css(mix(accent, canvas, 0.12)),
    "--hub-accent-soft": css(mix(accent, canvas, light ? 0.88 : 0.78)),
    "--hub-accent-fg": readableText(accent),
    "--hub-surface": css(canvas),
    "--hub-surface-2": css(secondary),
    "--hub-surface-3": css(mix(secondary, canvas, 0.5)),
    "--hub-fg": css(ink),
    "--hub-muted": css(mix(ink, canvas, 0.43)),
    "--hub-border": css(mix(ink, canvas, light ? 0.86 : 0.8)),
    "--hub-hover": light ? "rgba(27,27,31,.06)" : "rgba(230,225,230,.08)",
    "--hub-press": light ? "rgba(27,27,31,.11)" : "rgba(230,225,230,.13)",
    "--hub-shadow": light ? "0 8px 28px rgba(30,24,45,.12)" : "0 10px 32px rgba(0,0,0,.45)",
    "--hub-space": theme.spacing.toFixed(2),
    "--hub-font-size": `${String(theme.fontSize)}px`,
    "--hub-zoom": (theme.zoom / 100).toFixed(2),
  };
}
