import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { defineConfig } from 'vitepress'

const base = process.env.DOCS_BASE || '/'
const basePrefix = base === '/' ? '' : base.replace(/\/$/, '')
const vueDir = fileURLToPath(new URL('../node_modules/vue', import.meta.url)).replace(/\\/g, '/')
const openApiFile = fileURLToPath(new URL('../api/openapi.yaml', import.meta.url))

// Guide links: with a repository base (for example DOCS_BASE=/dev-coins/) the
// hosted guide lives alongside the docs at <base>/guide/. For a generic or
// local build the link is relative (../guide/), unless DOCS_GUIDE_BASE is set.
const guideBaseRaw =
  process.env.DOCS_GUIDE_BASE || (basePrefix ? `${basePrefix}/guide/` : '../guide/')
const guideBase = guideBaseRaw.endsWith('/') ? guideBaseRaw : `${guideBaseRaw}/`
const appUrlRaw = process.env.DOCS_APP_URL || '/'
const appUrl = appUrlRaw.endsWith('/') ? appUrlRaw : `${appUrlRaw}/`

const repositoryDocTargets: Record<string, string> = {
  CONTRIBUTING: 'development/DEVELOPMENT',
  IMPLEMENTATION_STATUS: 'development/KNOWN_LIMITATIONS',
  PRIVACY: 'privacy/DATA_PROTECTION',
  SECURITY: 'security/THREAT_MODEL',
  SECURITY_STATUS: 'security/THREAT_MODEL',
  TEST_RESULTS: 'development/KNOWN_LIMITATIONS',
}

const buildingUrl =
  'https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md'

const repositoryLinkPattern =
  /^(?:\.\.\/)+(BUILDING|CONTRIBUTING|IMPLEMENTATION_STATUS|PRIVACY|SECURITY|SECURITY_STATUS|TEST_RESULTS)\.md(#.*)?$/

// Rewrites links to repository-root Markdown files to the internal docs pages
// that replace them. Runs before VitePress normalises and validates links, so
// default dead-link checking stays enabled for everything else.
function repositoryLinkPlugin(md: any) {
  const previous = md.renderer.rules.link_open
  md.renderer.rules.link_open = function (
    tokens: any[],
    idx: number,
    options: any,
    env: any,
    self: any,
  ) {
    const token = tokens[idx]
    const hrefIndex = token.attrIndex('href')
    if (hrefIndex >= 0) {
      const raw = token.attrs[hrefIndex][1]
      const match = repositoryLinkPattern.exec(raw)
      if (match) {
        if (match[1] === 'BUILDING') {
          token.attrs[hrefIndex][1] = `${buildingUrl}${match[2] || ''}`
        } else {
          const target = repositoryDocTargets[match[1]]
          if (target) token.attrs[hrefIndex][1] = `/${target}.md${match[2] || ''}`
        }
      }
    }
    return previous
      ? previous(tokens, idx, options, env, self)
      : self.renderToken(tokens, idx, options)
  }
}

function copyOpenApiDocument() {
  let outDir = ''
  return {
    name: 'dcms-openapi-document',
    configResolved(config: any) {
      outDir = config.build.outDir
    },
    configureServer(server: any) {
      server.middlewares.use((request: any, response: any, next: any) => {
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

// VPLink/VPButton prefixes the site base to links that start with "/". Express
// absolute sibling targets relative to the docs base so the final URL is not
// double-prefixed (and still works for DOCS_GUIDE_BASE outside the base).
function heroLinkFor(target: string): string {
  if (/^https?:\/\//i.test(target)) return target
  if (!target.startsWith('/')) return target
  const basePath = basePrefix ? `${basePrefix}/` : '/'
  const resolved = new URL(target, `https://docs.local${basePath}`)
  return path.posix.relative(basePath, resolved.pathname)
}

export default defineConfig({
  title: 'DCMS',
  description:
    'Documentation for the DevCoin Monetary System: a self-hostable, double-entry accounting and governance system for a small educational economy.',
  lang: 'en-US',
  base,
  srcExclude: ['README.md'],
  outDir: './.vitepress/dist',
  cacheDir: './.vitepress/cache',
  cleanUrls: false,
  appearance: true,
  metaChunk: true,
  lastUpdated: false,
  head: [['meta', { name: 'color-scheme', content: 'light dark' }]],
  markdown: {
    config(md) {
      repositoryLinkPlugin(md)
    },
  },
  transformPageData(pageData) {
    if (pageData.relativePath === 'index.md' && pageData.frontmatter?.hero?.actions) {
      for (const action of pageData.frontmatter.hero.actions) {
        if (action.link === '@guide') {
          action.link = heroLinkFor(`${guideBase}index.html`)
        } else if (action.link === '@app') {
          action.link = heroLinkFor(`${appUrl}login.html`)
        }
      }
    }
    return pageData
  },
  transformHtml(code) {
    return code
      .replace(
        /href="(?:\.\/)?\.\.\/\.\.\/([A-Z_]+)\.html(#[^"]*)?"/g,
        (match, name: string, hash = '') => {
          const target = repositoryDocTargets[name]
          if (!target) return match
          return `href="${basePrefix}/${target}.html${hash}"`
        },
      )
      // Strict docs CSP allows inline styles but not inline scripts. Remove
      // VitePress inline scripts (appearance init, check-mac-os, hash map).
      .replace(/<script(?![^>]*\bsrc\s*=)[^>]*>[\s\S]*?<\/script>/gi, '')
  },
  vite: {
    plugins: [copyOpenApiDocument()],
    define: {
      __DOCS_GUIDE_BASE__: JSON.stringify(guideBase),
      __DOCS_APP_URL__: JSON.stringify(appUrl),
    },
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
