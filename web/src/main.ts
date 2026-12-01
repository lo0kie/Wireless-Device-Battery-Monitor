import { createApp, type Component } from "vue";
import { AppController, type CommandName } from "./application/app-controller";
import type { PageId } from "./application/ports";
import type { HistoryPoint } from "./domain/dialog";
import type { DeviceSnapshot } from "./domain/device";
import { readBoot } from "./infrastructure/boot";
import { listenHostMessages, WebViewHost } from "./infrastructure/host";
import { createI18n } from "./infrastructure/i18n";
import App from "./interfaces/App.vue";
import { APP_KEY, I18N_KEY } from "./interfaces/composables/use-app";
import "./interfaces/styles/main.css";

const host = new WebViewHost();
const controller = new AppController(host, host);
const boot = readBoot();

listenHostMessages((raw) => {
  try {
    const message: unknown = JSON.parse(raw);
    if (typeof message !== "object" || message === null) return;
    const body = message as Record<string, unknown>;
    if (body["type"] === "devices" && Array.isArray(body["devices"])) {
      controller.pushDevices(body["devices"] as DeviceSnapshot[]);
    } else if (body["type"] === "page" && typeof body["page"] === "string") {
      controller.setPage(body["page"] as PageId);
    } else if (body["type"] === "command" && typeof body["name"] === "string") {
      controller.command(body["name"] as CommandName);
    } else if (body["type"] === "systemLight" && typeof body["light"] === "boolean") {
      controller.setSystemLight(body["light"]);
    } else if (
      body["type"] === "history" &&
      typeof body["key"] === "string" &&
      Array.isArray(body["points"])
    ) {
      const points: HistoryPoint[] = [];
      for (const rawPoint of body["points"]) {
        if (!Array.isArray(rawPoint) || rawPoint.length !== 3) continue;
        const [time, percent, charging] = rawPoint as unknown[];
        if (typeof time !== "number" || typeof percent !== "number" || typeof charging !== "boolean")
          continue;
        points.push({ time, percent, charging });
      }
      controller.pushHistory({
        key: body["key"],
        days: typeof body["days"] === "number" ? body["days"] : 7,
        points,
      });
    }
  } catch {
    // A malformed host message must never take the window down.
  }
});

controller.bootstrap(boot);

const app = createApp(App as Component);
app.provide(APP_KEY, controller);
app.provide(I18N_KEY, createI18n(boot.locale));
app.mount("#app");
