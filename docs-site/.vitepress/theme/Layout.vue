<script setup lang="ts">
import { computed } from 'vue'
import { useData } from 'vitepress'
import DefaultTheme from 'vitepress/theme-without-fonts'
import Shot from './Shot.vue'
import type { ScreenshotName } from './screenshots'

const { Layout } = DefaultTheme

const pageShots: Record<string, ScreenshotName[]> = {
  'architecture/ARCHITECTURE.md': ['dashboard'],
  'economics/ECONOMIC_MODEL.md': ['markets', 'assets', 'analytics'],
  'governance/GOVERNANCE.md': ['governance'],
  'security/THREAT_MODEL.md': ['security'],
  'classroom/CLASSROOM_MODE.md': ['login'],
  'compliance/LEGAL_SAFEGUARDS.md': ['admin'],
}

const { page } = useData()
const shots = computed(() => pageShots[page.value.relativePath] ?? [])
</script>

<template>
  <Layout>
    <template #home-hero-actions-after>
      <div class="dcms-statusline">
        <span>Apache-2.0</span>
        <span>C++17 + PostgreSQL</span>
        <span>Self-hosted</span>
        <span>Verified baseline 2026-12-01</span>
      </div>
    </template>
    <template #doc-after>
      <section v-if="shots.length" class="dcms-page-shot">
        <h2>Interface reference</h2>
        <Shot v-for="name in shots" :key="name" :name="name" />
      </section>
    </template>
  </Layout>
</template>
