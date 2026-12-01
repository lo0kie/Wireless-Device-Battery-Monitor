import {
  resolvedMode,
  themeVariables,
  THEME_WIRE_KEYS,
  themeWireValue,
  type ThemeKey,
  type ThemeSettings,
} from "../domain/theme";
import {
  coerceSetting,
  LOW_BATTERY_THRESHOLD,
  TEXT_DEFAULTS,
  type AppSettings,
  type SettingKey,
} from "../domain/settings";
import type { HistoryData } from "../domain/dialog";
import type { DeviceSnapshot } from "../domain/device";
import type { AppState, BootPayload, HostBridge, PageId, ThemeRenderer } from "./ports";

export type ResizeEdge =
  "left" | "right" | "top" | "bottom" | "top-left" | "top-right" | "bottom-left" | "bottom-right";

export type CommandName =
  | `resize-${ResizeEdge}`
  | "refresh"
  | "autostart"
  | "update"
  | "autoUpdate"
  | "addLanguage"
  | "openHome"
  | "close"
  | "drag";

export type DeviceAction = "toggle" | "left" | "right" | "rename" | "resetName" | "history" | "alert";

const DEFAULT_SETTINGS: AppSettings = {
  recordHistory: true,
  chargeLimit: 0,
  pollSeconds: 60,
  wantWidget: true,
  trayWhenEmpty: false,
  stacked: false,
  widgetBackground: false,
  ringStyle: false,
  showPercentSign: true,
  brandColors: false,
  connectionIcons: false,
  deviceDivider: false,
  showTooltip: true,
  beforeApps: false,
  makeRoom: true,
  taskbarOffset: 0,
  verticalPlace: 0,
  monitorChoice: 0,
  hideLastKnown: false,
  showInactive: false,
  dimInactive: true,
  tsFace: "",
  tsSize: TEXT_DEFAULTS.tsSize,
  tsWeight: 400,
  tsIconSize: TEXT_DEFAULTS.tsIconSize,
  tsIconGap: TEXT_DEFAULTS.tsIconGap,
  tsItemGap: TEXT_DEFAULTS.tsItemGap,
  tsDividerGap: TEXT_DEFAULTS.tsDividerGap,
  tsLetterSpacing: TEXT_DEFAULTS.tsLetterSpacing,
  language: "auto",
  autostart: false,
  autoUpdate: false,
  lowThreshold: LOW_BATTERY_THRESHOLD,
};

const EMPTY_STATE: AppState = {
  booted: false,
  systemLight: true,
  mode: "light",
  page: "general",
  settings: DEFAULT_SETTINGS,
  theme: { accent: "#0b57d0", spacing: 1.1, fontSize: 16, zoom: 110, mode: "system" },
  devices: [],
  lists: {
    chargeLimits: [],
    pollIntervals: [],
    offsets: [],
    verticalPlaces: [],
    monitors: [],
    languages: [],
    fonts: [],
    weights: [],
    alerts: [],
  },
  app: { version: "", updateLabel: "", updateBusy: false },
  dialog: null,
  history: null,
};

type Listener = () => void;

/**
 * Application service: owns the single immutable state snapshot, translates user intent into
 * host messages, and knows nothing about Vue, WebView2 or the registry.
 */
export class AppController {
  private state: AppState = EMPTY_STATE;
  private readonly listeners = new Set<Listener>();

  public constructor(
    private readonly host: HostBridge,
    private readonly renderer: ThemeRenderer,
  ) {}

  public bootstrap(payload: BootPayload): void {
    const mutable: Record<string, AppSettings[SettingKey]> = { ...DEFAULT_SETTINGS };
    for (const key of Object.keys(DEFAULT_SETTINGS) as SettingKey[]) {
      mutable[key] = coerceSetting(key, payload.settings[key], DEFAULT_SETTINGS[key]);
    }
    const settings = mutable as unknown as AppSettings;
    this.state = {
      ...this.state,
      booted: true,
      systemLight: payload.light,
      settings,
      theme: payload.theme,
      devices: payload.devices,
      lists: payload.lists,
      app: payload.app,
    };
    this.paintTheme();
    this.emit();
  }

  public setSystemLight(light: boolean): void {
    if (this.state.systemLight === light) return;
    this.state = { ...this.state, systemLight: light };
    this.paintTheme();
    this.emit();
  }

  public getState(): Readonly<AppState> {
    return this.state;
  }

  public subscribe(listener: Listener): () => void {
    this.listeners.add(listener);
    return () => {
      this.listeners.delete(listener);
    };
  }

  public setPage(page: PageId): void {
    if (this.state.page === page) return;
    this.state = { ...this.state, page };
    this.emit();
  }

  /** Optimistic local update followed by one native command. */
  public setSetting<K extends SettingKey>(key: K, value: AppSettings[K]): void {
    const settings = { ...this.state.settings, [key]: value };
    this.state = { ...this.state, settings };
    this.host.post(`set:${key}=${String(value)}`);
    this.emit();
  }

  public setTheme<K extends ThemeKey>(key: K, value: ThemeSettings[K]): void {
    const theme = { ...this.state.theme, [key]: value };
    this.state = { ...this.state, theme };
    this.host.post(`set:${THEME_WIRE_KEYS[key]}=${themeWireValue(key, value)}`);
    this.paintTheme();
    this.emit();
  }

  public setThemeMode(mode: ThemeSettings["mode"]): void {
    this.setTheme("mode", mode);
  }

  public command(name: CommandName): void {
    this.host.post(JSON.stringify({ type: "command", name }));
  }

  public deviceAction(key: string, action: DeviceAction, value?: number): void {
    const message: Record<string, string | number> = { type: "device", key, action };
    if (value !== undefined) message["value"] = value;
    this.host.post(JSON.stringify(message));
  }

  public openRename(key: string, name: string): void {
    this.state = { ...this.state, dialog: { kind: "rename", key, name } };
    this.emit();
  }

  public openHistory(key: string, name: string, days = 7): void {
    this.state = { ...this.state, dialog: { kind: "history", key, name }, history: null };
    this.host.post(JSON.stringify({ type: "history", key, days }));
    this.emit();
  }

  public requestHistory(key: string, days: number): void {
    this.host.post(JSON.stringify({ type: "history", key, days }));
  }

  public closeDialog(): void {
    this.state = { ...this.state, dialog: null };
    this.emit();
  }

  public renameDevice(key: string, name: string): void {
    this.host.post(JSON.stringify({ type: "rename", key, name }));
    this.closeDialog();
  }

  public pushDevices(devices: readonly DeviceSnapshot[]): void {
    this.state = { ...this.state, devices };
    this.emit();
  }

  public pushHistory(history: HistoryData): void {
    if (this.state.dialog?.kind !== "history" || this.state.dialog.key !== history.key) return;
    this.state = { ...this.state, history };
    this.emit();
  }

  public setUpdateBusy(busy: boolean): void {
    this.state = { ...this.state, app: { ...this.state.app, updateBusy: busy } };
    this.emit();
  }

  private paintTheme(): void {
    const theme = this.state.theme;
    this.renderer.render(
      themeVariables(theme, this.state.systemLight),
      resolvedMode(theme, this.state.systemLight),
    );
  }

  private emit(): void {
    for (const listener of this.listeners) listener();
  }
}
