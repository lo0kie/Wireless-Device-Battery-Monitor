<script setup lang="ts">
defineProps<{ title?: string }>();
</script>

<template>
  <section class="mb-5">
    <h2 v-if="title" class="mb-2 px-1 text-[0.75rem] font-semibold tracking-wide text-muted uppercase">
      {{ title }}
    </h2>
    <div
      class="overflow-hidden rounded-xl border border-line bg-surface2"
      :style="{ borderRadius: 'calc(var(--hub-space) * 0.75rem)' }"
    >
      <slot />
    </div>
  </section>
</template>
