<script setup lang="ts">
import { SwitchRoot, SwitchThumb } from "reka-ui";

const model = defineModel<boolean>({ required: true });
defineProps<{ label: string; hint?: string }>();
</script>

<template>
  <div
    class="flex min-h-14 items-center gap-4 border-b border-line/60 px-4 py-2 last:border-b-0 hover:bg-[var(--hub-hover)]"
    :style="{ padding: `calc(var(--hub-space) * 0.5rem) calc(var(--hub-space) * 1rem)` }"
  >
    <div class="min-w-0 flex-1">
      <div class="text-[0.875rem]">{{ label }}</div>
      <div v-if="hint" class="mt-0.5 text-[0.75rem] text-muted">{{ hint }}</div>
    </div>
    <SwitchRoot
      v-model="model"
      class="relative h-8 w-[3.25rem] shrink-0 cursor-pointer rounded-full border-2 border-line bg-surface3 transition-colors data-[state=checked]:border-accent data-[state=checked]:bg-accent"
      :aria-label="label"
    >
      <SwitchThumb
        class="block size-5 translate-x-1 rounded-full bg-muted shadow-sm transition-transform will-change-transform data-[state=checked]:translate-x-6 data-[state=checked]:bg-accent-fg"
      />
    </SwitchRoot>
  </div>
</template>
