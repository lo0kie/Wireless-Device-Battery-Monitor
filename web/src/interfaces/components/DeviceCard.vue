<script setup lang="ts">
import { computed } from "vue";
import type { DeviceAction } from "../../application/app-controller";
import { deviceState, kindIcon, levelText, type DeviceSnapshot } from "../../domain/device";
import { useApp } from "../composables/use-app";
import AppIcon from "./AppIcon.vue";
import CompactSelect from "./CompactSelect.vue";

const props = defineProps<{ device: DeviceSnapshot }>();
const { controller, state, i18n } = useApp();

interface RowAction {
  id: DeviceAction;
  icon: string;
  label: string;
  disabled?: boolean;
}

const actions = computed<RowAction[]>(() => [
  {
    id: "toggle",
    icon: props.device.hidden ? "eye-off" : "eye",
    label: i18n.t(props.device.hidden ? "device.show" : "device.hide"),
  },
  { id: "left", icon: "chevron-up", label: i18n.t("device.up"), disabled: !props.device.canLeft },
  { id: "right", icon: "chevron-down", label: i18n.t("device.down"), disabled: !props.device.canRight },
  { id: "rename", icon: "type", label: i18n.t("device.rename") },
  { id: "resetName", icon: "rotate-ccw", label: i18n.t("device.resetName") },
  { id: "history", icon: "history", label: i18n.t("device.history") },
]);

const status = computed(() => {
  const key = `device.state.${deviceState(props.device, state.value.settings.lowThreshold)}`;
  return i18n.t(key as Parameters<typeof i18n.t>[0]);
});
const alert = computed<string>({
  get: () => String(props.device.alert),
  set: (value) => {
    controller.deviceAction(props.device.key, "alert", Number(value) || 0);
  },
});
const alertOptions = computed(() => [
  { value: "0", label: i18n.t("device.alertOff") },
  { value: "-1", label: i18n.t("device.alertDefault") },
  ...state.value.lists.alerts,
]);

function handleAction(action: DeviceAction): void {
  if (action === "rename") controller.openRename(props.device.key, props.device.displayName);
  else if (action === "history") controller.openHistory(props.device.key, props.device.displayName);
  else controller.deviceAction(props.device.key, action);
}

const percent = computed(() => levelText(props.device));
const batteryIcon = computed(() => {
  if (props.device.charging) return "battery-charging";
  if (props.device.percent >= 0 && props.device.percent <= state.value.settings.lowThreshold) return "battery-low";
  return "battery";
});
</script>

<template>
  <div
    class="flex flex-wrap items-center gap-3 border-b border-line/60 px-4 py-3 last:border-b-0 hover:bg-[var(--hub-hover)]"
    :style="{ padding: `calc(var(--hub-space) * 0.75rem) calc(var(--hub-space) * 1rem)` }"
  >
    <div
      class="grid size-9 shrink-0 place-items-center rounded-lg bg-accent-soft text-accent"
      :style="{ width: 'calc(var(--hub-space) * 2.25rem)', height: 'calc(var(--hub-space) * 2.25rem)' }"
    >
      <AppIcon :name="kindIcon(device.kind)" :size="19" />
    </div>
    <div class="min-w-32 flex-1">
      <div class="flex items-center gap-2">
        <span class="truncate text-[0.875rem] font-medium">{{ device.displayName }}</span>
      </div>
      <div class="mt-0.5 truncate text-[0.75rem] text-muted">{{ device.via }} - {{ status }}</div>
    </div>
    <div class="flex w-16 shrink-0 items-center justify-start gap-1 text-accent">
      <AppIcon :name="batteryIcon" :size="17" class="shrink-0" />
      <span class="w-9 shrink-0 text-left text-[0.8125rem] font-semibold tabular-nums">{{ percent }}</span>
    </div>
    <div class="flex w-full items-center gap-1 sm:w-auto">
      <button
        v-for="action in actions"
        :key="action.id"
        type="button"
        class="grid size-8 place-items-center rounded-lg text-muted transition-colors hover:bg-[var(--hub-hover)] hover:text-fg disabled:pointer-events-none disabled:opacity-35"
        :title="action.label"
        :aria-label="action.label"
        :disabled="action.disabled ?? false"
        @click="handleAction(action.id)"
      >
        <AppIcon :name="action.icon" :size="16" />
      </button>
      <CompactSelect v-model="alert" :label="i18n.t('device.alert')" :options="alertOptions" />
    </div>
  </div>
</template>
