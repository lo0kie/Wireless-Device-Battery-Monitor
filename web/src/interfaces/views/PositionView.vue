<script setup lang="ts">
import { computed } from "vue";
import { SelectField, SettingsCard, SwitchField } from "../components";
import { useApp } from "../composables/use-app";
import { useNumericSetting, useSetting } from "../composables/use-setting";

const { state, controller, i18n } = useApp();
const beforeApps = computed<string>({
  get: () => (state.value.settings.beforeApps ? "1" : "0"),
  set: (value) => {
    controller.setSetting("beforeApps", value === "1");
  },
});
const offset = useNumericSetting("taskbarOffset");
const verticalPlace = useNumericSetting("verticalPlace");
const monitorChoice = useNumericSetting("monitorChoice");
const makeRoom = useSetting("makeRoom");

const beforeAppsOptions = computed(() => [
  { value: "0", label: i18n.t("position.leftEnd") },
  { value: "1", label: i18n.t("position.beforeApps") },
]);
</script>

<template>
  <div>
    <SettingsCard :title="i18n.t('section.position')">
      <SelectField v-model="beforeApps" :label="i18n.t('setting.beforeApps')" :options="beforeAppsOptions" />
      <SelectField v-model="offset" :label="i18n.t('setting.taskbarOffset')" :options="state.lists.offsets" />
      <SwitchField v-model="makeRoom" :label="i18n.t('setting.makeRoom')" />
    </SettingsCard>
    <SettingsCard :title="i18n.t('section.vertical')">
      <SelectField
        v-model="verticalPlace"
        :label="i18n.t('setting.verticalPlace')"
        :options="state.lists.verticalPlaces"
      />
    </SettingsCard>
    <SettingsCard :title="i18n.t('section.monitor')">
      <SelectField v-model="monitorChoice" :label="i18n.t('setting.monitorChoice')" :options="state.lists.monitors" />
    </SettingsCard>
  </div>
</template>
