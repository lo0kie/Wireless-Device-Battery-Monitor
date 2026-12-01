<script setup lang="ts">
import { computed, type Component } from "vue";
import type { ResizeEdge } from "../application/app-controller";
import type { PageId } from "../application/ports";
import { AppDialogs, AppIcon, CompactSelect, OverlayScroll } from "./components";
import { useApp } from "./composables/use-app";
import AboutView from "./views/AboutView.vue";
import AppearanceView from "./views/AppearanceView.vue";
import DevicesView from "./views/DevicesView.vue";
import GeneralView from "./views/GeneralView.vue";
import PositionView from "./views/PositionView.vue";

const { controller, state, i18n } = useApp();

const pages: readonly {
  id: PageId;
  icon: string;
  key: "nav.general" | "nav.appearance" | "nav.position" | "nav.devices" | "nav.about";
  sub: "nav.general.sub" | "nav.appearance.sub" | "nav.position.sub" | "nav.devices.sub" | "nav.about.sub";
}[] = [
  { id: "general", icon: "settings-2", key: "nav.general", sub: "nav.general.sub" },
  { id: "appearance", icon: "palette", key: "nav.appearance", sub: "nav.appearance.sub" },
  { id: "position", icon: "map-pin", key: "nav.position", sub: "nav.position.sub" },
  { id: "devices", icon: "monitor-smartphone", key: "nav.devices", sub: "nav.devices.sub" },
  { id: "about", icon: "info", key: "nav.about", sub: "nav.about.sub" },
];

const views: Record<PageId, Component> = {
  general: GeneralView as Component,
  appearance: AppearanceView as Component,
  position: PositionView as Component,
  devices: DevicesView as Component,
  about: AboutView as Component,
};

const current = computed<Component>(() => views[state.value.page]);
const themeMode = computed<string>({
  get: () => state.value.theme.mode,
  set: (value) => {
    controller.setTheme("mode", value as "system" | "light" | "dark");
  },
});
const themeModes = computed(() => [
  { value: "system", label: i18n.t("theme.mode.system") },
  { value: "light", label: i18n.t("theme.mode.light") },
  { value: "dark", label: i18n.t("theme.mode.dark") },
]);

// The native window is borderless and WM_NCHITTEST reports every pixel as client area, so the
// WebView title bar has to ask the host to start a caption drag. Buttons keep their own clicks.
function startDrag(event: MouseEvent): void {
  if (event.button !== 0) return;
  if ((event.target as HTMLElement).closest("button")) return;
  controller.command("drag");
}

const resizeEdges: readonly ResizeEdge[] = [
  "left",
  "right",
  "top",
  "bottom",
  "top-left",
  "top-right",
  "bottom-left",
  "bottom-right",
];
const resizeHandleClass: Record<ResizeEdge, string> = {
  left: "top-0 left-0 h-full w-1 cursor-ew-resize",
  right: "top-0 right-0 h-full w-1 cursor-ew-resize",
  top: "top-0 left-0 h-1 w-full cursor-ns-resize",
  bottom: "bottom-0 left-0 h-1 w-full cursor-ns-resize",
  "top-left": "top-0 left-0 size-3 cursor-nwse-resize",
  "top-right": "top-0 right-0 size-3 cursor-nesw-resize",
  "bottom-left": "bottom-0 left-0 size-3 cursor-nesw-resize",
  "bottom-right": "bottom-0 right-0 size-3 cursor-nwse-resize",
};

function startResize(event: MouseEvent, edge: ResizeEdge): void {
  if (event.button !== 0) return;
  event.preventDefault();
  controller.command(`resize-${edge}`);
}
</script>

<template>
  <div class="relative flex h-full flex-col bg-surface text-fg">
    <header
      class="flex h-16 shrink-0 cursor-move select-none items-center gap-3 border-b border-line px-3 py-2 sm:px-5"
      :style="{
        height: 'calc(var(--hub-space) * 4rem)',
        padding: `calc(var(--hub-space) * 0.5rem) calc(var(--hub-space) * 1.25rem)`,
      }"
      @mousedown="startDrag"
    >
      <div class="grid size-8 place-items-center rounded-lg bg-accent text-accent-fg">
        <AppIcon name="battery-charging" :size="19" />
      </div>
      <div class="min-w-0">
        <div class="truncate text-[0.9375rem] font-semibold leading-tight">{{ i18n.t("app.name") }}</div>
        <div class="hidden truncate text-[0.6875rem] text-muted sm:block">{{ i18n.t("app.subtitle") }}</div>
      </div>
      <div class="flex-1" />
      <CompactSelect v-model="themeMode" :label="i18n.t('theme.mode')" :options="themeModes" />
      <button
        type="button"
        class="grid size-9 place-items-center rounded-lg text-muted transition-colors hover:bg-[#b3261e] hover:text-white"
        :title="i18n.t('window.close')"
        :aria-label="i18n.t('window.close')"
        @click="controller.command('close')"
      >
        <AppIcon name="x" :size="17" />
      </button>
    </header>

    <div class="flex min-h-0 flex-1">
      <nav
        class="hide-scrollbar flex w-16 shrink-0 flex-col gap-1 overflow-y-auto border-r border-line p-2 sm:w-56 md:w-64 lg:w-72"
        :style="{ padding: 'calc(var(--hub-space) * 0.5rem)' }"
        :aria-label="i18n.t('nav.general')"
      >
        <button
          v-for="page in pages"
          :key="page.id"
          type="button"
          class="flex h-11 shrink-0 items-center justify-start gap-3 rounded-lg px-2 text-left text-[0.8125rem] transition-colors sm:h-14 sm:px-3"
          :class="
            state.page === page.id
              ? 'bg-accent-soft font-medium text-accent'
              : 'text-muted hover:bg-[var(--hub-hover)] hover:text-fg'
          "
          :title="i18n.t(page.key)"
          :aria-current="state.page === page.id ? 'page' : undefined"
          @click="controller.setPage(page.id)"
        >
          <AppIcon :name="page.icon" :size="19" class="shrink-0" />
          <span class="hidden min-w-0 sm:block">
            <span class="block truncate font-medium">{{ i18n.t(page.key) }}</span>
            <span class="block truncate text-[0.6875rem] opacity-70">{{ i18n.t(page.sub) }}</span>
          </span>
        </button>
      </nav>

      <OverlayScroll class="min-w-0 flex-1">
        <div class="mx-auto w-full max-w-2xl px-4 py-4 sm:px-6 sm:py-6 lg:max-w-4xl lg:px-8">
          <KeepAlive>
            <component :is="current" />
          </KeepAlive>
        </div>
      </OverlayScroll>
    </div>
    <div
      v-for="edge in resizeEdges"
      :key="edge"
      class="absolute z-30"
      :class="resizeHandleClass[edge]"
      @mousedown="startResize($event, edge)"
    />
    <AppDialogs />
  </div>
</template>
