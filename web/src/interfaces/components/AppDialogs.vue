<script setup lang="ts">
import { computed, ref, watch } from "vue";
import {
  DialogClose,
  DialogContent,
  DialogDescription,
  DialogOverlay,
  DialogPortal,
  DialogRoot,
  DialogTitle,
} from "reka-ui";
import { useApp } from "../composables/use-app";
import AppIcon from "./AppIcon.vue";

const { controller, state, i18n } = useApp();
const dialog = computed(() => state.value.dialog);
const open = computed({
  get: () => dialog.value !== null,
  set: (value: boolean) => {
    if (!value) controller.closeDialog();
  },
});

const name = ref("");
watch(
  () => state.value.dialog,
  (value) => {
    if (value?.kind === "rename") name.value = value.name;
  },
  { immediate: true },
);

function saveName(): void {
  const current = dialog.value;
  if (current?.kind !== "rename") return;
  const trimmed = name.value.trim();
  if (!trimmed) return;
  controller.renameDevice(current.key, trimmed);
}

const points = computed(() => state.value.history?.points ?? []);
const stats = computed(() => {
  const list = points.value;
  if (list.length === 0) return null;
  let lowest = 100;
  let highest = 0;
  for (const point of list) {
    lowest = Math.min(lowest, point.percent);
    highest = Math.max(highest, point.percent);
  }
  return {
    latest: list[list.length - 1]?.percent ?? 0,
    lowest,
    highest,
    count: list.length,
  };
});
const chartPath = computed(() => {
  const list = points.value;
  if (list.length < 2) return "";
  const first = list[0];
  const last = list[list.length - 1];
  if (!first || !last) return "";
  const span = Math.max(1, last.time - first.time);
  return list
    .map((point, index) => {
      const x = ((point.time - first.time) / span) * 100;
      return `${index === 0 ? "M" : "L"} ${x.toFixed(2)} ${(100 - point.percent).toFixed(2)}`;
    })
    .join(" ");
});

function requestDays(days: number): void {
  const current = dialog.value;
  if (current?.kind !== "history") return;
  controller.requestHistory(current.key, days);
}
</script>

<template>
  <DialogRoot v-model:open="open">
    <DialogPortal>
      <DialogOverlay class="fixed inset-0 z-40 bg-black/35 backdrop-blur-[1px]" />
      <DialogContent
        class="fixed top-1/2 left-1/2 z-50 w-[min(32rem,calc(100vw-3rem))] -translate-x-1/2 -translate-y-1/2 rounded-2xl border border-line bg-surface p-5 shadow-[var(--hub-shadow)] outline-none"
      >
        <template v-if="dialog?.kind === 'rename'">
          <DialogTitle class="text-base font-semibold">{{ i18n.t("dialog.rename") }}</DialogTitle>
          <DialogDescription class="mt-1 text-[0.8125rem] text-muted">{{ dialog.name }}</DialogDescription>
          <label class="mt-4 block text-[0.8125rem] text-muted" for="rename-input">
            {{ i18n.t("dialog.name") }}
          </label>
          <input
            id="rename-input"
            v-model="name"
            class="mt-1 h-10 w-full rounded-lg border border-line bg-surface2 px-3 text-[0.875rem] outline-none focus:border-accent"
            maxlength="64"
            @keydown.enter="saveName"
          />
          <div class="mt-5 flex justify-end gap-2">
            <DialogClose as-child>
              <button
                type="button"
                class="rounded-lg border border-line px-3 py-1.5 text-[0.8125rem] text-muted hover:bg-[var(--hub-hover)]"
              >
                {{ i18n.t("common.cancel") }}
              </button>
            </DialogClose>
            <button
              type="button"
              class="rounded-lg bg-accent px-3 py-1.5 text-[0.8125rem] text-accent-fg"
              @click="saveName"
            >
              {{ i18n.t("common.save") }}
            </button>
          </div>
        </template>

        <template v-else-if="dialog?.kind === 'history'">
          <div class="flex items-center justify-between gap-4">
            <div>
              <DialogTitle class="text-base font-semibold">{{ i18n.t("dialog.history") }}</DialogTitle>
              <DialogDescription class="mt-1 text-[0.8125rem] text-muted">{{ dialog.name }}</DialogDescription>
            </div>
            <DialogClose as-child>
              <button
                type="button"
                class="grid size-8 place-items-center rounded-lg text-muted hover:bg-[var(--hub-hover)]"
                :aria-label="i18n.t('common.close')"
              >
                <AppIcon name="x" :size="16" />
              </button>
            </DialogClose>
          </div>

          <div class="mt-4 flex gap-1">
            <button
              v-for="days in [1, 7, 30]"
              :key="days"
              type="button"
              class="rounded-lg px-2.5 py-1 text-[0.75rem]"
              :class="
                state.history?.days === days ? 'bg-accent text-accent-fg' : 'bg-surface2 text-muted hover:text-fg'
              "
              @click="requestDays(days)"
            >
              {{ i18n.t(days === 1 ? "dialog.day1" : days === 7 ? "dialog.day7" : "dialog.day30") }}
            </button>
          </div>

          <div v-if="stats" class="mt-4">
            <svg viewBox="0 0 100 100" preserveAspectRatio="none" class="h-40 w-full rounded-lg bg-surface2">
              <path
                :d="chartPath"
                fill="none"
                stroke="var(--hub-accent)"
                stroke-width="1.5"
                vector-effect="non-scaling-stroke"
              />
            </svg>
            <div class="mt-3 grid grid-cols-4 gap-2 text-center text-[0.75rem]">
              <div>
                <div class="text-muted">{{ i18n.t("dialog.latest") }}</div>
                <div class="font-semibold">{{ stats.latest }}%</div>
              </div>
              <div>
                <div class="text-muted">{{ i18n.t("dialog.lowest") }}</div>
                <div class="font-semibold">{{ stats.lowest }}%</div>
              </div>
              <div>
                <div class="text-muted">{{ i18n.t("dialog.highest") }}</div>
                <div class="font-semibold">{{ stats.highest }}%</div>
              </div>
              <div>
                <div class="text-muted">{{ i18n.t("dialog.readings") }}</div>
                <div class="font-semibold">{{ stats.count }}</div>
              </div>
            </div>
          </div>
          <div v-else class="mt-4 rounded-lg bg-surface2 px-3 py-8 text-center text-[0.8125rem] text-muted">
            {{ i18n.t("dialog.noData") }}
          </div>
        </template>
      </DialogContent>
    </DialogPortal>
  </DialogRoot>
</template>
