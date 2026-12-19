import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { defineConfig } from 'vitepress'

const base = process.env.DOCS_BASE || '/'
const basePrefix = base === '/' ? '' : base.replace(/\/$/, '')
const vueDir = fileURLToPath(new URL('../node_modules/vue', import.meta.url)).replace(/\\/g, '/')
const openApiFile = fileURLToPath(new URL('../../docs/api/openapi.yaml', import.meta.url))

const repositoryDocTargets: Record<string, string> = {
  CONTRIBUTING: 'development/DEVELOPMENT',
  IMPLEMENTATION_STATUS: 'development/KNOWN_LIMITATIONS',
  PRIVACY: 'privacy/DATA_PROTECTION',
  SECURITY: 'security/THREAT_MODEL',
  SECURITY_STATUS: 'security/THREAT_MODEL',
  TEST_RESULTS: 'development/KNOWN_LIMITATIONS',
}

function copyOpenApiDocument() {
  let outDir = ''
  return {
    name: 'dcms-openapi-document',
    configResolved(config) {
      outDir = config.build.outDir
    },
    configureServer(server) {
      server.middlewares.use((request, response, next) => {
        const pathname = request.url?.split('?')[0] ?? ''
        const localPath = basePrefix && pathname.startsWith(basePrefix)
          ? pathname.slice(basePrefix.length)
          : pathname
        const repositoryDoc = localPath.replace(/^\//, '').replace(/\.html$/, '')
        if (repositoryDocTargets[repositoryDoc]) {
          response.statusCode = 302
          response.setHeader('Location', `${basePrefix}/${repositoryDocTargets[repositoryDoc]}`)
          response.end()
          return
        }
        if (localPath !== '/api/openapi.yaml') {
          next()
          return
        }
        response.setHeader('Content-Type', 'application/yaml; charset=utf-8')
        response.end(fs.readFileSync(openApiFile))
      })
    },
    closeBundle() {
      if (!outDir || !fs.existsSync(openApiFile)) return
      const target = path.join(outDir, 'api/openapi.yaml')
      fs.mkdirSync(path.dirname(target), { recursive: true })
      fs.copyFileSync(openApiFile, target)
    },
  }
}

export default defineConfig({
  title: 'DCMS',
  description:
    'Documentation for the DevCoin Monetary System: a self-hostable, double-entry accounting and governance system for a small educational economy.',
  lang: 'en-US',
  base,
  srcDir: '../docs',
  outDir: './.vitepress/dist',
  cacheDir: './.vitepress/cache',
  cleanUrls: false,
  appearance: false,
  lastUpdated: false,
  ignoreDeadLinks: true,
  head: [['meta', { name: 'color-scheme', content: 'light' }]],
  markdown: {
    theme: 'github-light',
  },
  transformHtml(code) {
    return code.replace(
      /href="(?:\.\/)?\.\.\/\.\.\/([A-Z_]+)\.html(#[^"]*)?"/g,
      (match, name: string, hash = '') => {
        const target = repositoryDocTargets[name]
        if (!target) return match
        return `href="${basePrefix}/${target}.html${hash}"`
      },
    )
  },
  vite: {
    plugins: [copyOpenApiDocument()],
    resolve: {
      alias: [
        {
          find: /^vue\/server-renderer$/,
          replacement: `${vueDir}/server-renderer/index.mjs`,
        },
        {
          find: /^vue$/,
          replacement: `${vueDir}/dist/vue.runtime.esm-bundler.js`,
        },
      ],
    },
    server: {
      fs: {
        allow: ['..'],
      },
    },
  },
  themeConfig: {
    siteTitle: 'DCMS',
    nav: [
      { text: 'Overview', link: '/' },
      { text: 'First Run', link: '/FIRST_RUN' },
      {
        text: 'Domain',
        items: [
          { text: 'Membership', link: '/MEMBER_LIFECYCLE' },
          { text: 'Architecture', link: '/architecture/ARCHITECTURE' },
          { text: 'Economic Model', link: '/economics/ECONOMIC_MODEL' },
          {
            text: 'Monetary Constitution',
            link: '/economics/MONETARY_CONSTITUTION',
          },
          { text: 'Governance', link: '/governance/GOVERNANCE' },
          { text: 'Defences', link: '/DEFENCES' },
          { text: 'Verification', link: '/VERIFICATION' },
          { text: 'Community objectives', link: '/COMMUNITY' },
          { text: 'Content proposals', link: '/CONTENT_PROPOSALS' },
          { text: 'Sanctions', link: '/SANCTIONS' },
        ],
      },
      {
        text: 'Systems',
        items: [
          { text: 'Archive and XP', link: '/ARCHIVE' },
          { text: 'Build Lab', link: '/BUILD_LAB' },
          { text: 'Atlas', link: '/ATLAS' },
          { text: 'Profiles and mastery', link: '/PROFILES' },
          { text: 'Evidence', link: '/EVIDENCE' },
          { text: 'Treasury', link: '/TREASURY' },
          { text: 'Printing', link: '/PRINTING' },
          { text: 'Services', link: '/SERVICES' },
          { text: 'AI subsidy', link: '/AI_SUBSIDY' },
        ],
      },
      {
        text: 'Operations',
        items: [
          { text: 'Security', link: '/security/THREAT_MODEL' },
          { text: 'Data protection', link: '/privacy/DATA_PROTECTION' },
          { text: 'Legal safeguards', link: '/compliance/LEGAL_SAFEGUARDS' },
          { text: 'Classroom mode', link: '/classroom/CLASSROOM_MODE' },
          { text: 'Configuration', link: '/CONFIGURATION' },
          { text: 'Server deployment', link: '/DEPLOYMENT' },
          { text: 'API', link: '/API' },
        ],
      },
      {
        text: 'Development',
        items: [
          { text: 'Development', link: '/development/DEVELOPMENT' },
          { text: 'Decisions', link: '/development/DECISIONS' },
          {
            text: 'Known Limitations',
            link: '/development/KNOWN_LIMITATIONS',
          },
          { text: 'Gap Closure', link: '/development/GAP_CLOSURE' },
          { text: 'Next Steps', link: '/development/NEXT_STEPS' },
          { text: 'Source checkout', link: '/development/SOURCE_CHECKOUT' },
          {
            text: 'Build and release',
            link: 'https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md',
          },
        ],
      },
    ],
    sidebar: [
      { text: 'Overview', link: '/' },
      { text: 'First Run', link: '/FIRST_RUN' },
      { text: 'Membership', link: '/MEMBER_LIFECYCLE' },
      { text: 'Architecture', link: '/architecture/ARCHITECTURE' },
      {
        text: 'Economics',
        collapsed: false,
        items: [
          { text: 'Economic Model', link: '/economics/ECONOMIC_MODEL' },
          {
            text: 'Monetary Constitution',
            link: '/economics/MONETARY_CONSTITUTION',
          },
        ],
      },
      { text: 'Governance', link: '/governance/GOVERNANCE' },
      { text: 'Defences', link: '/DEFENCES' },
      { text: 'Verification', link: '/VERIFICATION' },
      { text: 'Archive and XP', link: '/ARCHIVE' },
      { text: 'Build Lab', link: '/BUILD_LAB' },
      { text: 'Atlas', link: '/ATLAS' },
      { text: 'Community objectives', link: '/COMMUNITY' },
      { text: 'Content proposals', link: '/CONTENT_PROPOSALS' },
      { text: 'Profiles and mastery', link: '/PROFILES' },
      { text: 'Evidence', link: '/EVIDENCE' },
      { text: 'Treasury', link: '/TREASURY' },
      { text: 'Printing', link: '/PRINTING' },
      { text: 'Services', link: '/SERVICES' },
      { text: 'Sanctions', link: '/SANCTIONS' },
      { text: 'AI subsidy', link: '/AI_SUBSIDY' },
      {
        text: 'Security',
        collapsed: false,
        items: [{ text: 'Threat Model', link: '/security/THREAT_MODEL' }],
      },
      {
        text: 'Privacy',
        collapsed: false,
        items: [
          { text: 'Data Protection', link: '/privacy/DATA_PROTECTION' },
        ],
      },
      { text: 'Compliance', link: '/compliance/LEGAL_SAFEGUARDS' },
      { text: 'Classroom Mode', link: '/classroom/CLASSROOM_MODE' },
      { text: 'Configuration', link: '/CONFIGURATION' },
      { text: 'Server deployment', link: '/DEPLOYMENT' },
      { text: 'API', link: '/API' },
      {
        text: 'Development',
        collapsed: false,
        items: [
          { text: 'Development', link: '/development/DEVELOPMENT' },
          { text: 'Decisions', link: '/development/DECISIONS' },
          {
            text: 'Known Limitations',
            link: '/development/KNOWN_LIMITATIONS',
          },
          { text: 'Gap Closure', link: '/development/GAP_CLOSURE' },
          { text: 'Next Steps', link: '/development/NEXT_STEPS' },
          { text: 'Source checkout', link: '/development/SOURCE_CHECKOUT' },
          {
            text: 'Build and release',
            link: 'https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md',
          },
        ],
      },
    ],
    search: {
      provider: 'local',
    },
    outline: {
      level: [2, 3],
      label: 'On this page',
    },
    docFooter: {
      prev: true,
      next: true,
    },
    footer: {
      message: 'Apache-2.0. Implementation status is documented, not certified.',
      copyright: 'DCMS contributors',
    },
  },
})
