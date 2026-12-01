<script setup lang="ts">
import { computed } from "vue";
import { ICONS } from "../../infrastructure/icons";

const props = withDefaults(defineProps<{ name: string; size?: number }>(), { size: 20 });
const icon = computed(() => ICONS[props.name] ?? ICONS["circle-dot"]);
</script>

<template>
  <svg
    v-if="icon"
    :width="props.size"
    :height="props.size"
    viewBox="0 0 24 24"
    fill="none"
    stroke="currentColor"
    stroke-linecap="round"
    stroke-linejoin="round"
    aria-hidden="true"
    class="shrink-0"
    v-html="icon.body"
  />
</template>
