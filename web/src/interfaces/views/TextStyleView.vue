<script setup lang="ts">
import { TEXT_DEFAULTS } from "../../domain/settings";
import { SelectField, SettingsCard, SliderField } from "../components";
import { useApp } from "../composables/use-app";
import { useNumericSetting, useSetting } from "../composables/use-setting";

const { state, i18n } = useApp();
const face = useSetting("tsFace");
const weight = useNumericSetting("tsWeight");
const size = useSetting("tsSize");
const iconSize = useSetting("tsIconSize");
const iconGap = useSetting("tsIconGap");
const itemGap = useSetting("tsItemGap");
const dividerGap = useSetting("tsDividerGap");
const letterSpacing = useSetting("tsLetterSpacing");
</script>

<template>
  <div>
    <SettingsCard :title="i18n.t('section.font')">
      <SelectField v-model="face" :label="i18n.t('text.fontFamily')" :options="state.lists.fonts" />
      <SelectField v-model="weight" :label="i18n.t('text.weight')" :options="state.lists.weights" />
      <SliderField
        v-model="size"
        :label="i18n.t('text.size')"
        :min="9"
        :max="24"
        :default-value="TEXT_DEFAULTS.tsSize"
        suffix="px"
      />
    </SettingsCard>
    <SettingsCard :title="i18n.t('section.layout')">
      <SliderField
        v-model="iconSize"
        :label="i18n.t('text.iconSize')"
        :min="10"
        :max="28"
        :default-value="TEXT_DEFAULTS.tsIconSize"
        suffix="px"
      />
      <SliderField
        v-model="iconGap"
        :label="i18n.t('text.iconGap')"
        :min="0"
        :max="24"
        :step="0.5"
        :default-value="TEXT_DEFAULTS.tsIconGap"
      />
      <SliderField
        v-model="itemGap"
        :label="i18n.t('text.itemGap')"
        :min="2"
        :max="60"
        :step="0.5"
        :default-value="TEXT_DEFAULTS.tsItemGap"
      />
      <SliderField
        v-model="dividerGap"
        :label="i18n.t('text.dividerGap')"
        :min="0"
        :max="24"
        :step="0.5"
        :default-value="TEXT_DEFAULTS.tsDividerGap"
      />
      <SliderField
        v-model="letterSpacing"
        :label="i18n.t('text.letterSpacing')"
        :min="-2"
        :max="12"
        :step="0.5"
        :default-value="TEXT_DEFAULTS.tsLetterSpacing"
      />
    </SettingsCard>
  </div>
</template>
