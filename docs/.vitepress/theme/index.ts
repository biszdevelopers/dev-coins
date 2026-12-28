import DefaultTheme from 'vitepress/theme-without-fonts'
import DocsEntryPoints from './DocsEntryPoints.vue'
import Layout from './Layout.vue'
import Shot from './Shot.vue'
import ShotGallery from './ShotGallery.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  Layout,
  enhanceApp({ app }) {
    app.component('Shot', Shot)
    app.component('ShotGallery', ShotGallery)
    app.component('DocsEntryPoints', DocsEntryPoints)
  },
}
