<script setup lang="ts">
import { withBase } from 'vitepress'

const guideHref = `${__DOCS_GUIDE_BASE__}index.html`
const appHref = `${__DOCS_APP_URL__}login.html`
const firstRunHref = withBase('/FIRST_RUN.html')
const deploymentHref = withBase('/DEPLOYMENT.html')
const configurationHref = withBase('/CONFIGURATION.html')
</script>

<template>
  <section class="dcms-entries" aria-label="Start here">
    <div class="dcms-entry dcms-entry-use">
      <h2>Using DCMS</h2>
      <p>
        Member guide: plain-language, step-by-step help for every screen, with
        screenshots that follow your theme and short demo videos.
      </p>
      <p class="dcms-entry-links">
        <a :href="guideHref" target="_blank" rel="noopener">Open the member guide</a>
      </p>
    </div>
    <div class="dcms-entry dcms-entry-admin">
      <h2>Administering DCMS</h2>
      <p>
        Staff sign in to the DCMS app. Administrators, evaluators, and auditors
        open <strong>Admin</strong>; other staff roles use their matching screens.
        The staff Admin guide opens only from the Admin page inside the signed-in
        app and is not published on this site.
      </p>
      <p class="dcms-entry-links">
        <a :href="appHref" target="_blank" rel="noopener">Sign in to DCMS</a>
      </p>
    </div>
    <div class="dcms-entry dcms-entry-run">
      <h2>Running DCMS</h2>
      <p>
        Install a release, bootstrap the first administrator, configure PostgreSQL
        18 or SQLite 3, deploy behind TLS, upgrade, and back up.
      </p>
      <p class="dcms-entry-links">
        <a :href="firstRunHref">First run</a>
        <a :href="deploymentHref">Server deployment</a>
        <a :href="configurationHref">Configuration</a>
      </p>
    </div>
  </section>
</template>
