<script setup lang="ts">
import { computed } from "vue";
import { SliderRange, SliderRoot, SliderThumb, SliderTrack } from "reka-ui";

const model = defineModel<number>({ required: true });
const props = withDefaults(
  defineProps<{
    label: string;
    min: number;
    max: number;
    step?: number;
    suffix?: string;
    defaultValue?: number | null;
  }>(),
  { step: 1, suffix: "", defaultValue: null },
);

const tick = computed(() => {
  const value = props.defaultValue;
  const span = props.max - props.min;
  if (value === null || span <= 0) return null;
  const percent = Math.max(0, Math.min(100, ((value - props.min) / span) * 100));
  return String(percent) + "%";
});

const value = computed<number[]>({
  get: () => [model.value],
  set: (next) => {
    const first = next[0];
    if (first !== undefined) model.value = first;
  },
});
</script>

<template>
  <div
    class="flex min-h-14 items-center gap-3 border-b border-line/60 py-2 last:border-b-0 hover:bg-[var(--hub-hover)]"
    :style="{ padding: `calc(var(--hub-space) * 0.5rem) calc(var(--hub-space) * 1rem)` }"
  >
    <div class="w-28 shrink-0 text-[0.875rem] sm:w-36">{{ label }}</div>
    <SliderRoot
      v-model="value"
      :min="props.min"
      :max="props.max"
      :step="props.step"
      class="relative flex h-6 flex-1 touch-none select-none items-center"
      :aria-label="label"
    >
      <SliderTrack
        class="relative h-1.5 w-full grow rounded-full bg-[var(--hub-border)] shadow-[inset_0_0_0_1px_var(--hub-press)]"
      >
        <SliderRange class="absolute h-full rounded-full bg-accent" />
        <span
          v-if="tick"
          class="absolute top-1/2 z-0 h-3 w-0.5 -translate-x-1/2 -translate-y-1/2 rounded-full bg-fg/45"
          :style="{ left: tick }"
        />
      </SliderTrack>
      <SliderThumb
        class="block size-4 rounded-full bg-accent shadow-sm outline-none ring-2 ring-transparent focus-visible:ring-accent/40"
      />
    </SliderRoot>
    <output class="w-14 shrink-0 text-right text-[0.8125rem] font-medium tabular-nums">
      {{ model }}{{ props.suffix }}
    </output>
  </div>
</template>
