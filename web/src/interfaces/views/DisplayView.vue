<script setup lang="ts">
import { SettingsCard, SwitchField } from "../components";
import { useApp } from "../composables/use-app";
import { useSetting } from "../composables/use-setting";

const { i18n } = useApp();
const wantWidget = useSetting("wantWidget");
const trayWhenEmpty = useSetting("trayWhenEmpty");
const stacked = useSetting("stacked");
const widgetBackground = useSetting("widgetBackground");
const ringStyle = useSetting("ringStyle");
const showPercentSign = useSetting("showPercentSign");
const brandColors = useSetting("brandColors");
const connectionIcons = useSetting("connectionIcons");
const deviceDivider = useSetting("deviceDivider");
const showTooltip = useSetting("showTooltip");
</script>

<template>
  <div>
    <SettingsCard :title="i18n.t('section.taskbar')">
      <SwitchField v-model="wantWidget" :label="i18n.t('setting.wantWidget')" />
      <SwitchField v-model="trayWhenEmpty" :label="i18n.t('setting.trayWhenEmpty')" />
      <SwitchField v-model="stacked" :label="i18n.t('setting.stacked')" />
      <SwitchField v-model="widgetBackground" :label="i18n.t('setting.widgetBackground')" />
    </SettingsCard>
    <SettingsCard :title="i18n.t('section.appearance')">
      <SwitchField v-model="ringStyle" :label="i18n.t('setting.ringStyle')" />
      <SwitchField v-model="showPercentSign" :label="i18n.t('setting.showPercentSign')" />
      <SwitchField v-model="brandColors" :label="i18n.t('setting.brandColors')" />
      <SwitchField v-model="connectionIcons" :label="i18n.t('setting.connectionIcons')" />
      <SwitchField v-model="deviceDivider" :label="i18n.t('setting.deviceDivider')" />
      <SwitchField v-model="showTooltip" :label="i18n.t('setting.showTooltip')" />
    </SettingsCard>
  </div>
</template>
