import type { AppDialog, HistoryData } from "../domain/dialog";
import type { DeviceSnapshot } from "../domain/device";
import type { AppSettings, SelectOption } from "../domain/settings";
import type { ResolvedMode, ThemeSettings } from "../domain/theme";

/** Output port: everything that changes native state goes through this boundary. */
export interface HostBridge {
  post(message: string): void;
}

/** Output port: theme variables are applied to the document by an adapter. */
export interface ThemeRenderer {
  render(variables: Readonly<Record<string, string>>, mode: ResolvedMode): void;
}

export interface BootLists {
  chargeLimits: readonly SelectOption[];
  pollIntervals: readonly SelectOption[];
  offsets: readonly SelectOption[];
  verticalPlaces: readonly SelectOption[];
  monitors: readonly SelectOption[];
  languages: readonly SelectOption[];
  fonts: readonly SelectOption[];
  weights: readonly SelectOption[];
  alerts: readonly SelectOption[];
}

export interface BootApp {
  version: string;
  updateLabel: string;
  updateBusy: boolean;
}

/** Snapshot handed over by the native host when the window opens. */
export interface BootPayload {
  schema: number;
  light: boolean;
  rtl: boolean;
  locale: string;
  settings: AppSettings;
  theme: ThemeSettings;
  devices: readonly DeviceSnapshot[];
  lists: BootLists;
  app: BootApp;
}

export type PageId = "general" | "appearance" | "position" | "devices" | "about";

export interface AppState {
  booted: boolean;
  systemLight: boolean;
  mode: ResolvedMode;
  page: PageId;
  settings: AppSettings;
  theme: ThemeSettings;
  devices: readonly DeviceSnapshot[];
  lists: BootLists;
  app: BootApp;
  dialog: AppDialog | null;
  history: HistoryData | null;
}
