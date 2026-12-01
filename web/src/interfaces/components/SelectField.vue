<script setup lang="ts">
import {
  SelectContent,
  SelectItem,
  SelectItemIndicator,
  SelectItemText,
  SelectPortal,
  SelectRoot,
  SelectTrigger,
  SelectValue,
  SelectViewport,
} from "reka-ui";
import type { SelectOption } from "../../domain/settings";
import AppIcon from "./AppIcon.vue";

const model = defineModel<string>({ required: true });
defineProps<{ label: string; options: readonly SelectOption[] }>();
</script>

<template>
  <div
    class="flex min-h-14 items-center gap-4 border-b border-line/60 px-4 py-2 last:border-b-0 hover:bg-[var(--hub-hover)]"
    :style="{ padding: `calc(var(--hub-space) * 0.5rem) calc(var(--hub-space) * 1rem)` }"
  >
    <div class="min-w-0 flex-1 text-[0.875rem]">{{ label }}</div>
    <SelectRoot v-model="model">
      <SelectTrigger
        class="flex h-9 min-w-32 max-w-56 items-center gap-2 rounded-lg border border-line bg-surface px-3 text-[0.8125rem] transition-colors hover:bg-[var(--hub-hover)] data-[state=open]:border-accent"
        :aria-label="label"
      >
        <SelectValue class="min-w-0 flex-1 truncate text-left" />
        <AppIcon name="chevron-down" :size="14" />
      </SelectTrigger>
      <SelectPortal>
        <SelectContent
          position="popper"
          align="start"
          :side-offset="4"
          :collision-padding="8"
          class="z-50 max-h-72 min-w-32 overflow-hidden rounded-xl border border-line bg-surface shadow-[var(--hub-shadow)]"
        >
          <SelectViewport class="panel-scroll max-h-72 p-1">
            <SelectItem
              v-for="option in options"
              :key="option.value"
              :value="option.value"
              class="flex h-9 cursor-default items-center justify-between gap-6 rounded-lg px-3 pr-2 text-[0.8125rem] outline-none data-[highlighted]:bg-[var(--hub-hover)] data-[state=checked]:text-accent"
            >
              <SelectItemText class="truncate">{{ option.label }}</SelectItemText>
              <SelectItemIndicator><AppIcon name="check" :size="15" /></SelectItemIndicator>
            </SelectItem>
          </SelectViewport>
        </SelectContent>
      </SelectPortal>
    </SelectRoot>
  </div>
</template>
