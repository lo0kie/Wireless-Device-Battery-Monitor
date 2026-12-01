<script setup lang="ts">
import { computed } from "vue";
import { ACCENT_PRESETS, DEFAULT_THEME, type ThemeMode } from "../../domain/theme";
import { useApp } from "../composables/use-app";
import AppIcon from "./AppIcon.vue";
import SelectField from "./SelectField.vue";
import SettingsCard from "./SettingsCard.vue";
import SliderField from "./SliderField.vue";

const { controller, state, i18n } = useApp();

const mode = computed(() => state.value.theme.mode);
const accent = computed(() => state.value.theme.accent);
const spacing = computed<string>({
  get: () => String(state.value.theme.spacing),
  set: (value) => {
    controller.setTheme("spacing", Number(value));
  },
});
const fontSize = computed({
  get: () => state.value.theme.fontSize,
  set: (value: number) => {
    controller.setTheme("fontSize", value);
  },
});
const zoom = computed({
  get: () => state.value.theme.zoom,
  set: (value: number) => {
    controller.setTheme("zoom", value);
  },
});

const modes: readonly {
  value: ThemeMode;
  icon: string;
  key: "theme.mode.light" | "theme.mode.dark" | "theme.mode.system";
}[] = [
  { value: "light", icon: "sun", key: "theme.mode.light" },
  { value: "dark", icon: "moon", key: "theme.mode.dark" },
  { value: "system", icon: "monitor", key: "theme.mode.system" },
];

const spacingOptions = computed(() => [
  { value: "0.9", label: i18n.t("theme.spacing.compact") },
  { value: "1.1", label: i18n.t("theme.spacing.normal") },
  { value: "1.3", label: i18n.t("theme.spacing.comfortable") },
]);

function chooseAccent(value: string): void {
  controller.setTheme("accent", value);
}
</script>

<template>
  <div>
    <SettingsCard :title="i18n.t('section.theme')">
      <div
        class="flex items-center gap-4 border-b border-line/60 py-2 last:border-b-0 hover:bg-[var(--hub-hover)]"
        :style="{ padding: `calc(var(--hub-space) * 0.5rem) calc(var(--hub-space) * 1rem)` }"
      >
        <div class="min-w-0 flex-1 text-[0.875rem]">{{ i18n.t("theme.mode") }}</div>
        <div class="flex rounded-lg border border-line bg-surface p-0.5">
          <button
            v-for="item in modes"
            :key="item.value"
            type="button"
            class="flex h-8 items-center gap-1.5 rounded-md px-2.5 text-[0.75rem] transition-colors"
            :class="mode === item.value ? 'bg-accent text-accent-fg' : 'text-muted hover:text-fg'"
            :aria-pressed="mode === item.value"
            @click="controller.setThemeMode(item.value)"
          >
            <AppIcon :name="item.icon" :size="14" />
            <span class="hidden sm:inline">{{ i18n.t(item.key) }}</span>
          </button>
        </div>
      </div>

      <div
        class="flex items-center gap-4 border-b border-line/60 py-2 last:border-b-0 hover:bg-[var(--hub-hover)]"
        :style="{ padding: `calc(var(--hub-space) * 0.5rem) calc(var(--hub-space) * 1rem)` }"
      >
        <div class="min-w-0 flex-1 text-[0.875rem]">{{ i18n.t("theme.accent") }}</div>
        <div class="flex items-center gap-2">
          <button
            v-for="preset in ACCENT_PRESETS"
            :key="preset.value"
            type="button"
            class="size-6 rounded-full border-2 transition-transform hover:scale-110"
            :class="accent.toLowerCase() === preset.value ? 'border-fg' : 'border-transparent'"
            :style="{ backgroundColor: preset.value }"
            :title="preset.value"
            :aria-label="`${i18n.t('theme.accent')} ${preset.value}`"
            @click="chooseAccent(preset.value)"
          />
          <label class="relative grid size-7 cursor-pointer place-items-center rounded-full border border-line">
            <AppIcon name="plus" :size="14" />
            <input
              type="color"
              class="absolute inset-0 cursor-pointer opacity-0"
              :aria-label="i18n.t('theme.accentCustom')"
              :value="accent"
              @input="chooseAccent(($event.target as HTMLInputElement).value)"
            />
          </label>
        </div>
      </div>

      <SelectField v-model="spacing" :label="i18n.t('theme.spacing')" :options="spacingOptions" />
      <SliderField
        v-model="fontSize"
        :label="i18n.t('theme.fontSize')"
        :min="12"
        :max="20"
        :default-value="DEFAULT_THEME.fontSize"
        suffix="px"
      />
      <SliderField
        v-model="zoom"
        :label="i18n.t('theme.zoom')"
        :min="80"
        :max="130"
        :step="5"
        :default-value="DEFAULT_THEME.zoom"
        suffix="%"
      />
    </SettingsCard>
  </div>
</template>
