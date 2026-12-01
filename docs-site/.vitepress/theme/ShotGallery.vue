<script setup lang="ts">
import Shot from './Shot.vue'

const names = [
  'dashboard',
  'login',
  'markets',
  'governance',
  'assets',
  'analytics',
  'security',
  'admin',
] as const
</script>

<template>
  <div class="dcms-gallery">
    <Shot v-for="name in names" :key="name" :name="name" />
  </div>
</template>
