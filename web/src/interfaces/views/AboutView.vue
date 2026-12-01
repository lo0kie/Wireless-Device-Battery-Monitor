<script setup lang="ts">
import { AppIcon, SettingsCard } from "../components";
import { useApp } from "../composables/use-app";

const { controller, state, i18n } = useApp();

const actions = [
  { name: "update" as const, icon: "refresh-cw", label: i18n.t("about.update") },
  { name: "addLanguage" as const, icon: "languages", label: i18n.t("about.languageFiles") },
  { name: "openHome" as const, icon: "external-link", label: i18n.t("about.home") },
];
</script>

<template>
  <div>
    <h1 class="mb-5 text-xl font-semibold">{{ i18n.t("nav.about") }}</h1>
    <SettingsCard :title="i18n.t('section.about')">
      <div class="flex flex-wrap items-center gap-4 px-4 py-5">
        <div class="grid size-12 place-items-center rounded-xl bg-accent text-accent-fg">
          <AppIcon name="battery-charging" :size="24" />
        </div>
        <div class="min-w-40 flex-1">
          <div class="text-base font-semibold">{{ i18n.t("app.name") }}</div>
          <div class="text-[0.8125rem] text-muted">{{ i18n.t("about.description") }}</div>
        </div>
        <div class="rounded-lg bg-surface3 px-3 py-1.5 text-[0.75rem] text-muted">
          {{ i18n.t("about.version") }} {{ state.app.version }}
        </div>
      </div>
      <div class="flex items-start gap-3 border-t border-line/60 px-4 py-4 text-[0.8125rem] text-muted">
        <AppIcon name="circle-help" :size="17" />
        <span>{{ i18n.t("about.hint") }}</span>
      </div>
    </SettingsCard>

    <SettingsCard :title="i18n.t('section.actions')">
      <button
        v-for="action in actions"
        :key="action.name"
        type="button"
        class="flex w-full items-center gap-3 border-b border-line/60 px-4 py-3 text-left transition-colors last:border-b-0 hover:bg-[var(--hub-hover)]"
        :style="{ padding: `calc(var(--hub-space) * 0.75rem) calc(var(--hub-space) * 1rem)` }"
        @click="controller.command(action.name)"
      >
        <AppIcon :name="action.icon" :size="17" class="text-accent" />
        <span class="text-[0.875rem]">{{ action.label }}</span>
      </button>
    </SettingsCard>
  </div>
</template>
