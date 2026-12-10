import login from '../../../docs/screenshots/login.png'
import dashboard from '../../../docs/screenshots/dashboard.png'
import profile from '../../../docs/screenshots/profile.png'
import wallet from '../../../docs/screenshots/wallet.png'
import archive from '../../../docs/screenshots/archive.png'
import buildlab from '../../../docs/screenshots/buildlab.png'
import buildlabSession from '../../../docs/screenshots/buildlab-session.png'
import atlas from '../../../docs/screenshots/atlas.png'
import evidence from '../../../docs/screenshots/evidence.png'
import treasury from '../../../docs/screenshots/treasury.png'
import printing from '../../../docs/screenshots/printing.png'
import services from '../../../docs/screenshots/services.png'
import subsidy from '../../../docs/screenshots/subsidy.png'
import markets from '../../../docs/screenshots/markets.png'
import governance from '../../../docs/screenshots/governance.png'
import assets from '../../../docs/screenshots/assets.png'
import analytics from '../../../docs/screenshots/analytics.png'
import notifications from '../../../docs/screenshots/notifications.png'
import security from '../../../docs/screenshots/security.png'
import admin from '../../../docs/screenshots/admin.png'

export interface Screenshot {
  src: string
  title: string
  alt: string
  caption: string
  width: number
  height: number
}

export const screenshots = {
  login: {
    src: login,
    title: 'Login',
    alt: 'DCMS sign-in screen with username, organization and password fields',
    caption:
      'Sign-in includes an optional organization slug so classroom economies stay separate from the live records.',
    width: 1440,
    height: 1000,
  },
  dashboard: {
    src: dashboard,
    title: 'Dashboard',
    alt: 'DCMS member dashboard showing wallet balance, transfer form and recent ledger activity',
    caption:
      'Member dashboard: wallet balance, direct transfers, recent ledger entries, disclosures and complaints.',
    width: 1440,
    height: 1629,
  },
  profile: {
    src: profile,
    title: 'Profile and mastery',
    alt: 'DCMS profile page showing privacy settings, biography, selected mastery tracks and the verified-contribution leaderboard',
    caption:
      'Profiles are private by default; members choose which verified sections to publish and which mastery tracks to display.',
    width: 1440,
    height: 1000,
  },
  wallet: {
    src: wallet,
    title: 'Wallet and XP',
    alt: 'DCMS wallet page showing earned XP, deterministic-use XP, verified level and a conversion quote',
    caption:
      'Earned XP, deterministic-use XP, verified experience, and a one-way DC conversion with an explicit quote.',
    width: 1440,
    height: 1000,
  },
  archive: {
    src: archive,
    title: 'Archive',
    alt: 'DCMS Archive page with pulls, pity progress, collection progress and collectible cards',
    caption:
      'The Archive: fixed-cost pulls, published guarantees, collection progress, and procedural card art.',
    width: 1440,
    height: 1000,
  },
  buildlab: {
    src: buildlab,
    title: 'Build Lab scenarios',
    alt: 'Build Lab scenario list with modes, difficulty, rewards, and start controls',
    caption:
      'Twenty server-driven scenarios across incident, architecture, algorithm, research, systems, release, cooperative, competitive, tutorial, and sandbox modes.',
    width: 1440,
    height: 1000,
  },
  buildlabSession: {
    src: buildlabSession,
    title: 'Build Lab session',
    alt: 'Build Lab session showing resources, components, objectives, discovered defects, hand, and log',
    caption:
      'A live session: resources, components, objectives, discovered defects, a functional hand, and the action log.',
    width: 1280,
    height: 900,
  },
  atlas: {
    src: atlas,
    title: 'Atlas campaign',
    alt: 'Atlas campaign page with regions, chapter status, knowledge entries, and challenge submissions',
    caption:
      'The Atlas connects verified Build Lab results, reviewed challenges, and readings into a first-completion campaign.',
    width: 1440,
    height: 1784,
  },
  evidence: {
    src: evidence,
    title: 'Evidence',
    alt: 'Evidence page with chunked upload form, association and visibility controls, and a review queue',
    caption:
      'Chunked uploads are content-addressed and quarantined. Visibility, associations, and review are explicit.',
    width: 1440,
    height: 1000,
  },
  treasury: {
    src: treasury,
    title: 'Treasury and shop',
    alt: 'Treasury page with club shop, orders, member requests, budget and procurement tabs',
    caption:
      'Real inventory, a separate USD procurement budget, supplier records, member demand, and DC shop orders.',
    width: 1440,
    height: 1000,
  },
  printing: {
    src: printing,
    title: 'Physical printing',
    alt: 'Printing page with print editions, delivery order form, order history and production controls',
    caption:
      'Print editions use a defined physical specification, DC payment, treasury approval, batch production, and delivery.',
    width: 1440,
    height: 1000,
  },
  services: {
    src: services,
    title: 'Service marketplace',
    alt: 'Service marketplace with a listing form, service listings and escrowed orders',
    caption:
      'Service listings state scope, deliverable, price, and completion conditions; DC is held in escrow until completion or an independent refund.',
    width: 1440,
    height: 1000,
  },
  subsidy: {
    src: subsidy,
    title: 'AI subsidy',
    alt: 'AI subsidy claim form with accepted submission, model, comparator, usage, rubric scores, evidence, and claim history',
    caption:
      'Usage claims use official model prices, a lower-cost comparator, rubric quality, and an approved funding envelope.',
    width: 1440,
    height: 1000,
  },
  markets: {
    src: markets,
    title: 'Markets',
    alt: 'DCMS market page with order book, recent trades and buy and sell forms',
    caption:
      'Limit-order market for a club-recognized good: order book, recent trades, holdings and order entry.',
    width: 1440,
    height: 1526,
  },
  governance: {
    src: governance,
    title: 'Governance',
    alt: 'DCMS governance page showing DMC thresholds, proposals, rationale, tally and votes',
    caption:
      'Proposal review: thresholds, rationale, financial impact, quorum checks, tally and recorded votes.',
    width: 1440,
    height: 2468,
  },
  assets: {
    src: assets,
    title: 'Assets and auctions',
    alt: 'DCMS assets page showing club inventory, valuations, auctions, bids and a bid form',
    caption:
      'Club inventory, comparable-based valuations, asset auctions and bid history.',
    width: 1440,
    height: 1385,
  },
  analytics: {
    src: analytics,
    title: 'Analytics',
    alt: 'DCMS analytics page showing index snapshot, basket and observations',
    caption:
      'Price-index snapshot, basket weights, observations and stale-data indicators.',
    width: 1440,
    height: 1018,
  },
  security: {    src: security,
    title: 'Security and privacy',
    alt: 'DCMS security page with MFA status, password change, data export and deletion request',
    caption:
      'Account security: MFA, password change, personal data export and deletion requests.',
    width: 1440,
    height: 1271,
  },
  notifications: {
    src: notifications,
    title: 'Notifications',
    alt: 'DCMS notifications page showing unread account and Archive updates',
    caption:
      'In-application notifications for contributions, pulls, sales, achievements, and conversions.',
    width: 1440,
    height: 1000,
  },
  admin: {
    src: admin,
    title: 'Administration',
    alt: 'DCMS administration page listing member complaints and resolution details',
    caption:
      'Administration: complaint queue and resolution records, scoped by role.',
    width: 1440,
    height: 1000,
  },
} satisfies Record<string, Screenshot>

export type ScreenshotName = keyof typeof screenshots
