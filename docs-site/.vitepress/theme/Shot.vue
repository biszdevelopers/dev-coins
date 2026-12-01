<script setup lang="ts">
import { screenshots, type ScreenshotName } from './screenshots'

withDefaults(
  defineProps<{
    name: ScreenshotName
    showCaption?: boolean
  }>(),
  {
    showCaption: true,
  },
)
</script>

<template>
  <figure class="dcms-shot">
    <a :href="screenshots[name].src" target="_blank" rel="noopener">
      <img
        :src="screenshots[name].src"
        :alt="screenshots[name].alt"
        :width="screenshots[name].width"
        :height="screenshots[name].height"
        loading="lazy"
        decoding="async"
      />
    </a>
    <figcaption v-if="showCaption">
      <strong>{{ screenshots[name].title }}</strong>
      <span> &mdash; {{ screenshots[name].caption }}</span>
    </figcaption>
  </figure>
</template>
