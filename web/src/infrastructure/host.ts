import type { HostBridge, ThemeRenderer } from "../application/ports";
import type { ResolvedMode } from "../domain/theme";

interface WebViewMessenger {
  postMessage(message: string): void;
  addEventListener(type: "message", listener: (event: MessageEvent<string>) => void): void;
}

declare global {
  interface Window {
    chrome?: { webview?: WebViewMessenger };
  }
}

/** WebView2 adapter. Outside WebView2 (browser preview) posting is a harmless no-op. */
/** Host-to-page messages (device snapshots, page navigation). */
export function listenHostMessages(handler: (message: string) => void): void {
  const webview = window.chrome?.webview;
  if (!webview) return;
  webview.addEventListener("message", (event) => {
    if (typeof event.data === "string") handler(event.data);
  });
}

export class WebViewHost implements HostBridge, ThemeRenderer {
  public post(message: string): void {
    window.chrome?.webview?.postMessage(message);
  }

  public render(variables: Readonly<Record<string, string>>, mode: ResolvedMode): void {
    const root = document.documentElement;
    for (const [name, value] of Object.entries(variables)) root.style.setProperty(name, value);
    root.dataset["theme"] = mode;
  }
}
