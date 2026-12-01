<script setup lang="ts">
import { AppIcon, DeviceCard, SettingsCard, SwitchField } from "../components";
import { useApp } from "../composables/use-app";
import { useSetting } from "../composables/use-setting";

const { state, i18n } = useApp();
const hideLastKnown = useSetting("hideLastKnown");
const showInactive = useSetting("showInactive");
const dimInactive = useSetting("dimInactive");
</script>

<template>
  <div>
    <h1 class="mb-5 text-xl font-semibold">{{ i18n.t("nav.devices") }}</h1>
    <SettingsCard :title="i18n.t('section.inactive')">
      <SwitchField v-model="hideLastKnown" :label="i18n.t('setting.hideLastKnown')" />
      <SwitchField v-model="showInactive" :label="i18n.t('setting.showInactive')" />
      <SwitchField v-model="dimInactive" :label="i18n.t('setting.dimInactive')" />
    </SettingsCard>
    <SettingsCard :title="i18n.t('section.deviceList')">
      <div v-if="state.devices.length === 0" class="flex items-center gap-3 px-4 py-6 text-muted">
        <AppIcon name="battery" :size="20" />
        <span>{{ i18n.t("device.empty") }}</span>
      </div>
      <DeviceCard v-for="device in state.devices" :key="device.key" :device="device" />
    </SettingsCard>
  </div>
</template>
