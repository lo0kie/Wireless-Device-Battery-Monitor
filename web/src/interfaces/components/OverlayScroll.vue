<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref } from "vue";

// Overlay scrollbar: the native bar is hidden, and a thin thumb floats above the content only
// while the area is hovered or dragged. It never takes part in layout, so the content width does
// not jump when a page becomes scrollable.
const scroller = ref<HTMLElement | null>(null);
const hovered = ref(false);
const dragging = ref(false);
const viewport = ref(0);
const total = ref(0);
const top = ref(0);

const scrollbarMargin = 6;
const trackHeight = computed(() => Math.max(0, viewport.value - scrollbarMargin * 2));
const thumbHeight = computed(() => {
  const ratio = viewport.value / Math.max(total.value, 1);
  return Math.min(trackHeight.value, Math.max(24, ratio * trackHeight.value));
});
const thumbTravel = computed(() => Math.max(0, trackHeight.value - thumbHeight.value));
const thumbTop = computed(() => {
  const range = total.value - viewport.value;
  return scrollbarMargin + (range > 0 ? (top.value / range) * thumbTravel.value : 0);
});
const visible = computed(() => total.value > viewport.value + 1 && (hovered.value || dragging.value));

function update(): void {
  const element = scroller.value;
  if (!element) return;
  viewport.value = element.clientHeight;
  total.value = element.scrollHeight;
  top.value = element.scrollTop;
}

let observer: ResizeObserver | undefined;
let contentObserver: MutationObserver | undefined;
let scheduled = 0;

function scheduleUpdate(): void {
  if (scheduled) return;
  scheduled = requestAnimationFrame(() => {
    scheduled = 0;
    update();
  });
}

onMounted(() => {
  update();
  if (scroller.value) {
    observer = new ResizeObserver(scheduleUpdate);
    observer.observe(scroller.value);
    // Watching only the scroller box misses page/component swaps inside it, which used to leave a
    // stale scrollHeight and show a thumb even when the new page had nothing to scroll.
    contentObserver = new MutationObserver(scheduleUpdate);
    contentObserver.observe(scroller.value, { childList: true, subtree: true, characterData: true });
  }
  window.addEventListener("resize", scheduleUpdate);
});

onBeforeUnmount(() => {
  observer?.disconnect();
  contentObserver?.disconnect();
  if (scheduled) cancelAnimationFrame(scheduled);
  window.removeEventListener("resize", scheduleUpdate);
});

function onPointerDown(event: PointerEvent): void {
  const element = scroller.value;
  if (!element) return;
  const thumb = event.currentTarget as HTMLElement;
  dragging.value = true;
  const startY = event.clientY;
  const startTop = element.scrollTop;
  thumb.setPointerCapture(event.pointerId);

  const move = (moveEvent: PointerEvent): void => {
    const range = total.value - viewport.value;
    const travel = Math.max(1, thumbTravel.value);
    element.scrollTop = startTop + ((moveEvent.clientY - startY) / travel) * range;
  };
  const end = (): void => {
    dragging.value = false;
    if (thumb.hasPointerCapture(event.pointerId)) thumb.releasePointerCapture(event.pointerId);
    thumb.removeEventListener("pointermove", move);
    thumb.removeEventListener("pointerup", end);
    thumb.removeEventListener("pointercancel", end);
  };
  thumb.addEventListener("pointermove", move);
  thumb.addEventListener("pointerup", end);
  thumb.addEventListener("pointercancel", end);
}
</script>

<template>
  <div class="relative min-h-0" @mouseenter="hovered = true" @mouseleave="hovered = false">
    <div ref="scroller" class="overlay-scroll-body h-full w-full overflow-y-auto" @scroll="update">
      <slot />
    </div>
    <div
      v-if="visible"
      class="absolute right-2 z-10 w-1.5 cursor-grab rounded-full bg-[var(--hub-border)] transition-opacity duration-150 active:cursor-grabbing"
      :class="dragging ? 'opacity-100' : 'opacity-70'"
      :style="{ top: `${thumbTop}px`, height: `${thumbHeight}px` }"
      role="scrollbar"
      :aria-valuenow="Math.round(top)"
      :aria-valuemax="Math.round(Math.max(0, total - viewport))"
      aria-orientation="vertical"
      @pointerdown="onPointerDown"
    />
  </div>
</template>
