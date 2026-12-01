<script setup lang="ts">
import DisplayView from "./DisplayView.vue";
import TextStyleView from "./TextStyleView.vue";
import ThemeEditor from "../components/ThemeEditor.vue";
import { useApp } from "../composables/use-app";

const { i18n } = useApp();
</script>

<template>
  <div>
    <h1 class="mb-1 text-xl font-semibold">{{ i18n.t("nav.appearance") }}</h1>
    <p class="mb-5 text-[0.8125rem] text-muted">{{ i18n.t("theme.description") }}</p>

    <ThemeEditor />
    <div class="mt-6">
      <DisplayView />
    </div>
    <div class="mt-6">
      <TextStyleView />
    </div>
  </div>
</template>
