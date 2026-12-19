<script setup lang="ts">
import { ref } from 'vue'
import Shot from './Shot.vue'
import type { ScreenshotName } from './screenshots'

const scheme = ref<'light' | 'dark'>('light')

const groups: Array<{ title: string; names: ScreenshotName[] }> = [
  {
    title: 'Sign-in',
    names: ['login', 'loginExpired'],
  },
  {
    title: 'Member workspace',
    names: [
      'dashboard',
      'profile',
      'bounties',
      'wallet',
      'archive',
      'buildlab',
      'buildlabSession',
      'atlas',
      'evidence',
      'subsidy',
      'markets',
      'treasury',
      'printing',
      'services',
      'governance',
      'assets',
      'analytics',
      'notifications',
      'security',
    ],
  },
  {
    title: 'Archive tabs',
    names: [
      'archiveBinder',
      'archiveCatalog',
      'archiveMarket',
      'archiveScratch',
      'archiveAchievements',
    ],
  },
  {
    title: 'Build Lab tabs',
    names: ['buildlabSessions', 'buildlabDeck', 'buildlabAuthor'],
  },
  {
    title: 'Treasury tabs',
    names: [
      'treasuryOrders',
      'treasuryRequests',
      'treasuryBudget',
      'treasuryProcurement',
      'treasuryManage',
    ],
  },
  {
    title: 'Printing tabs',
    names: ['printingOrders', 'printingManage'],
  },
  {
    title: 'Administration control plane',
    names: [
      'admin',
      'adminFeatures',
      'adminMembers',
      'adminSettings',
      'adminAudit',
    ],
  },
]
</script>

<template>
  <div class="dcms-gallery-controls" role="group" aria-label="Screenshot color scheme">
    <button
      type="button"
      :aria-pressed="scheme === 'light'"
      :class="{ active: scheme === 'light' }"
      @click="scheme = 'light'"
    >
      Light mode screenshots
    </button>
    <button
      type="button"
      :aria-pressed="scheme === 'dark'"
      :class="{ active: scheme === 'dark' }"
      @click="scheme = 'dark'"
    >
      Dark mode screenshots
    </button>
  </div>
  <section
    v-for="group in groups"
    :key="group.title"
    class="dcms-gallery-group"
  >
    <h3>{{ group.title }}</h3>
    <div class="dcms-gallery" :data-scheme="scheme">
      <Shot
        v-for="name in group.names"
        :key="name"
        :name="name"
        :color-scheme="scheme"
      />
    </div>
  </section>
</template>
