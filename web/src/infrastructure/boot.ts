import type { BootPayload } from "../application/ports";

/** Reads the boot snapshot injected into index.html by the native host. */
export function readBoot(): BootPayload {
  const element = document.getElementById("batteryhub-boot");
  const raw = element instanceof HTMLScriptElement ? element.textContent.trim() : "";
  if (!raw || raw === "__BOOT_JSON__") {
    // Browser preview without the host: keep a valid, empty snapshot instead of crashing.
    return {
      schema: 2,
      light: true,
      rtl: false,
      locale: "zh-CN",
      settings: {} as BootPayload["settings"],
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
      app: { version: "dev", updateLabel: "", updateBusy: false },
    };
  }
  const parsed: unknown = JSON.parse(raw);
  if (typeof parsed !== "object" || parsed === null) throw new Error("Invalid boot payload");
  return parsed as BootPayload;
}
