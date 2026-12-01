/** Dialogs that used to be separate native windows now live inside the settings window. */
export type AppDialog =
  | { readonly kind: "rename"; readonly key: string; readonly name: string }
  | { readonly kind: "history"; readonly key: string; readonly name: string };

export interface HistoryPoint {
  readonly time: number;
  readonly percent: number;
  readonly charging: boolean;
}

export interface HistoryData {
  readonly key: string;
  readonly days: number;
  readonly points: readonly HistoryPoint[];
}
