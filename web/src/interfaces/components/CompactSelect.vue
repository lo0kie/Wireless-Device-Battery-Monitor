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
defineProps<{ options: readonly SelectOption[]; label: string }>();
</script>

<template>
  <SelectRoot v-model="model">
    <SelectTrigger
      class="flex h-8 items-center gap-1 rounded-lg border border-line bg-surface px-2 text-[0.75rem] text-muted transition-colors hover:bg-[var(--hub-hover)] data-[state=open]:border-accent"
      :aria-label="label"
      :title="label"
    >
      <SelectValue class="max-w-24 truncate" />
      <AppIcon name="chevron-down" :size="13" />
    </SelectTrigger>
    <SelectPortal>
      <SelectContent
        position="popper"
        align="start"
        :side-offset="4"
        :collision-padding="8"
        class="z-50 max-h-64 min-w-28 overflow-hidden rounded-xl border border-line bg-surface shadow-[var(--hub-shadow)]"
      >
        <SelectViewport class="panel-scroll max-h-64 p-1">
          <SelectItem
            v-for="option in options"
            :key="option.value"
            :value="option.value"
            class="flex h-8 cursor-default items-center justify-between gap-6 rounded-lg px-2 pr-1.5 text-[0.75rem] outline-none data-[highlighted]:bg-[var(--hub-hover)] data-[state=checked]:text-accent"
          >
            <SelectItemText class="truncate">{{ option.label }}</SelectItemText>
            <SelectItemIndicator><AppIcon name="check" :size="14" /></SelectItemIndicator>
          </SelectItem>
        </SelectViewport>
      </SelectContent>
    </SelectPortal>
  </SelectRoot>
</template>
