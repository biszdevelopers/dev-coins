<script setup lang="ts">
import { computed } from 'vue'
import { screenshots, type ScreenshotName } from './screenshots'

const props = withDefaults(
  defineProps<{
    name: ScreenshotName
    showCaption?: boolean
    colorScheme?: 'light' | 'dark'
  }>(),
  {
    showCaption: true,
    colorScheme: 'light',
  },
)

const shot = computed(() => screenshots[props.name])
const source = computed(() =>
  props.colorScheme === 'dark' ? shot.value.darkSrc : shot.value.src,
)
const alt = computed(
  () =>
    shot.value.alt +
    (props.colorScheme === 'dark' ? ' in dark mode' : ' in light mode'),
)
const width = computed(() =>
  props.colorScheme === 'dark' && shot.value.darkWidth
    ? shot.value.darkWidth
    : shot.value.width,
)
const height = computed(() =>
  props.colorScheme === 'dark' && shot.value.darkHeight
    ? shot.value.darkHeight
    : shot.value.height,
)
</script>

<template>
  <figure class="dcms-shot" :data-scheme="colorScheme">
    <a :href="source" target="_blank" rel="noopener">
      <img
        :src="source"
        :alt="alt"
        :width="width"
        :height="height"
        loading="lazy"
        decoding="async"
      />
    </a>
    <figcaption v-if="showCaption">
      <strong>{{ shot.title }}</strong>
      <span> &mdash; {{ shot.caption }}</span>
    </figcaption>
  </figure>
</template>
