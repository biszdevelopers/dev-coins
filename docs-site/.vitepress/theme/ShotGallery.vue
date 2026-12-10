<script setup lang="ts">
import Shot from './Shot.vue'

const names = [
  'dashboard',
  'login',
  'profile',
  'wallet',
  'archive',
  'buildlab',
  'buildlabSession',
  'atlas',
  'evidence',
  'treasury',
  'printing',
  'services',
  'subsidy',
  'markets',
  'governance',
  'assets',
  'analytics',
  'notifications',
  'security',
  'admin',
] as const
</script>

<template>
  <div class="dcms-gallery">
    <Shot v-for="name in names" :key="name" :name="name" />
  </div>
</template>
