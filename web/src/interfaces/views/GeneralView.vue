<script setup lang="ts">
import { computed } from "vue";
import type { CommandName } from "../../application/app-controller";
import { AppIcon, SelectField, SettingsCard, SwitchField } from "../components";
import { useApp } from "../composables/use-app";
import { useNumericSetting, useSetting } from "../composables/use-setting";

const { state, controller, i18n } = useApp();
const language = useSetting("language");
const recordHistory = useSetting("recordHistory");
const chargeLimit = useNumericSetting("chargeLimit");
const pollSeconds = useNumericSetting("pollSeconds");
const autostart = useSetting("autostart");
const autoUpdate = useSetting("autoUpdate");

const languageOptions = computed(() => [
  { value: "auto", label: i18n.t("common.auto") },
  ...state.value.lists.languages,
]);

interface ActionItem {
  name: CommandName;
  icon: string;
  label: string;
}

const actions = computed<ActionItem[]>(() => [
  { name: "refresh", icon: "refresh-cw", label: i18n.t("action.refresh") },
  { name: "update", icon: "arrow-up-right", label: state.value.app.updateLabel || i18n.t("action.update") },
  { name: "addLanguage", icon: "languages", label: i18n.t("action.addLanguage") },
]);
</script>

<template>
  <div>
    <h1 class="mb-5 text-xl font-semibold">{{ i18n.t("nav.general") }}</h1>
    <SettingsCard :title="i18n.t('section.battery')">
      <SwitchField
        v-model="recordHistory"
        :label="i18n.t('setting.recordHistory')"
        :hint="i18n.t('setting.recordHistory.hint')"
      />
      <SelectField v-model="chargeLimit" :label="i18n.t('setting.chargeLimit')" :options="state.lists.chargeLimits" />
      <SelectField v-model="pollSeconds" :label="i18n.t('setting.pollSeconds')" :options="state.lists.pollIntervals" />
    </SettingsCard>

    <SettingsCard :title="i18n.t('section.actions')">
      <SelectField v-model="language" :label="i18n.t('setting.language')" :options="languageOptions" />
      <SwitchField v-model="autostart" :label="i18n.t('action.autostart')" />
      <SwitchField v-model="autoUpdate" :label="i18n.t('action.autoUpdate')" />
      <div class="flex flex-wrap gap-2 p-4">
        <button
          v-for="action in actions"
          :key="action.name"
          type="button"
          class="flex items-center gap-2 rounded-lg border border-line bg-surface px-3 py-2 text-[0.8125rem] transition-colors hover:bg-[var(--hub-hover)] disabled:opacity-50"
          :disabled="action.name === 'update' && state.app.updateBusy"
          @click="controller.command(action.name)"
        >
          <AppIcon :name="action.icon" :size="15" />
          {{ action.label }}
        </button>
      </div>
    </SettingsCard>
  </div>
</template>
