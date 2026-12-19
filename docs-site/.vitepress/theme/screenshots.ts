import login from '../../../docs/screenshots/login.png'
import darkLogin from '../../../docs/screenshots/dark-login.png'
import loginExpired from '../../../docs/screenshots/login-expired.png'
import darkLoginExpired from '../../../docs/screenshots/dark-login-expired.png'
import dashboard from '../../../docs/screenshots/dashboard.png'
import darkDashboard from '../../../docs/screenshots/dark-dashboard.png'
import profile from '../../../docs/screenshots/profile.png'
import darkProfile from '../../../docs/screenshots/dark-profile.png'
import wallet from '../../../docs/screenshots/wallet.png'
import darkWallet from '../../../docs/screenshots/dark-wallet.png'
import archive from '../../../docs/screenshots/archive.png'
import darkArchive from '../../../docs/screenshots/dark-archive.png'
import archiveBinder from '../../../docs/screenshots/archive-binder.png'
import darkArchiveBinder from '../../../docs/screenshots/dark-archive-binder.png'
import archiveCatalog from '../../../docs/screenshots/archive-catalog.png'
import darkArchiveCatalog from '../../../docs/screenshots/dark-archive-catalog.png'
import archiveMarket from '../../../docs/screenshots/archive-market.png'
import darkArchiveMarket from '../../../docs/screenshots/dark-archive-market.png'
import archiveScratch from '../../../docs/screenshots/archive-scratch.png'
import darkArchiveScratch from '../../../docs/screenshots/dark-archive-scratch.png'
import archiveAchievements from '../../../docs/screenshots/archive-achievements.png'
import darkArchiveAchievements from '../../../docs/screenshots/dark-archive-achievements.png'
import buildlab from '../../../docs/screenshots/buildlab.png'
import darkBuildlab from '../../../docs/screenshots/dark-buildlab.png'
import buildlabSessions from '../../../docs/screenshots/buildlab-sessions.png'
import darkBuildlabSessions from '../../../docs/screenshots/dark-buildlab-sessions.png'
import buildlabDeck from '../../../docs/screenshots/buildlab-deck.png'
import darkBuildlabDeck from '../../../docs/screenshots/dark-buildlab-deck.png'
import buildlabAuthor from '../../../docs/screenshots/buildlab-author.png'
import darkBuildlabAuthor from '../../../docs/screenshots/dark-buildlab-author.png'
import buildlabSession from '../../../docs/screenshots/buildlab-session.png'
import darkBuildlabSession from '../../../docs/screenshots/dark-buildlab-session.png'
import atlas from '../../../docs/screenshots/atlas.png'
import darkAtlas from '../../../docs/screenshots/dark-atlas.png'
import evidence from '../../../docs/screenshots/evidence.png'
import darkEvidence from '../../../docs/screenshots/dark-evidence.png'
import treasury from '../../../docs/screenshots/treasury.png'
import darkTreasury from '../../../docs/screenshots/dark-treasury.png'
import treasuryOrders from '../../../docs/screenshots/treasury-orders.png'
import darkTreasuryOrders from '../../../docs/screenshots/dark-treasury-orders.png'
import treasuryRequests from '../../../docs/screenshots/treasury-requests.png'
import darkTreasuryRequests from '../../../docs/screenshots/dark-treasury-requests.png'
import treasuryBudget from '../../../docs/screenshots/treasury-budget.png'
import darkTreasuryBudget from '../../../docs/screenshots/dark-treasury-budget.png'
import treasuryProcurement from '../../../docs/screenshots/treasury-procurement.png'
import darkTreasuryProcurement from '../../../docs/screenshots/dark-treasury-procurement.png'
import treasuryManage from '../../../docs/screenshots/treasury-manage.png'
import darkTreasuryManage from '../../../docs/screenshots/dark-treasury-manage.png'
import printing from '../../../docs/screenshots/printing.png'
import darkPrinting from '../../../docs/screenshots/dark-printing.png'
import printingOrders from '../../../docs/screenshots/printing-orders.png'
import darkPrintingOrders from '../../../docs/screenshots/dark-printing-orders.png'
import printingManage from '../../../docs/screenshots/printing-manage.png'
import darkPrintingManage from '../../../docs/screenshots/dark-printing-manage.png'
import services from '../../../docs/screenshots/services.png'
import darkServices from '../../../docs/screenshots/dark-services.png'
import subsidy from '../../../docs/screenshots/subsidy.png'
import darkSubsidy from '../../../docs/screenshots/dark-subsidy.png'
import bounties from '../../../docs/screenshots/bounties.png'
import darkBounties from '../../../docs/screenshots/dark-bounties.png'
import markets from '../../../docs/screenshots/markets.png'
import darkMarkets from '../../../docs/screenshots/dark-markets.png'
import governance from '../../../docs/screenshots/governance.png'
import darkGovernance from '../../../docs/screenshots/dark-governance.png'
import assets from '../../../docs/screenshots/assets.png'
import darkAssets from '../../../docs/screenshots/dark-assets.png'
import analytics from '../../../docs/screenshots/analytics.png'
import darkAnalytics from '../../../docs/screenshots/dark-analytics.png'
import notifications from '../../../docs/screenshots/notifications.png'
import darkNotifications from '../../../docs/screenshots/dark-notifications.png'
import security from '../../../docs/screenshots/security.png'
import darkSecurity from '../../../docs/screenshots/dark-security.png'
import admin from '../../../docs/screenshots/admin.png'
import darkAdmin from '../../../docs/screenshots/dark-admin.png'
import adminFeatures from '../../../docs/screenshots/admin-features.png'
import darkAdminFeatures from '../../../docs/screenshots/dark-admin-features.png'
import adminMembers from '../../../docs/screenshots/admin-members.png'
import darkAdminMembers from '../../../docs/screenshots/dark-admin-members.png'
import adminSettings from '../../../docs/screenshots/admin-settings.png'
import darkAdminSettings from '../../../docs/screenshots/dark-admin-settings.png'
import adminAudit from '../../../docs/screenshots/admin-audit.png'
import darkAdminAudit from '../../../docs/screenshots/dark-admin-audit.png'

export interface Screenshot {
  src: string
  darkSrc: string
  title: string
  alt: string
  caption: string
  width: number
  height: number
  darkWidth?: number
  darkHeight?: number
}

export const screenshots = {
  login: {
    src: login,
    darkSrc: darkLogin,
    title: 'Login',
    alt: 'DCMS sign-in screen with username, organization and password fields',
    caption:
      'Sign-in includes an optional organization slug so classroom economies stay separate from the live records.',
    width: 1440,
    height: 1102,
  },
  loginExpired: {
    src: loginExpired,
    darkSrc: darkLoginExpired,
    title: 'Login - expired session',
    alt: 'DCMS sign-in screen with the session expired notice, account, invitation and recovery forms',
    caption:
      'An expired or missing session returns to sign-in with an explicit notice while preserving all account recovery paths.',
    width: 1440,
    height: 1149,
  },
  dashboard: {
    src: dashboard,
    darkSrc: darkDashboard,
    title: 'Dashboard',
    alt: 'DCMS member dashboard showing wallet balance, transfer form and recent ledger activity',
    caption:
      'Member dashboard: wallet balance, direct transfers, recent ledger entries, disclosures and complaints.',
    width: 1440,
    height: 1098,
  },
  profile: {
    src: profile,
    darkSrc: darkProfile,
    title: 'Profile and mastery',
    alt: 'DCMS profile page showing privacy settings, biography, selected mastery tracks and the verified-contribution leaderboard',
    caption:
      'Profiles are private by default; members choose which verified sections to publish and which mastery tracks to display.',
    width: 1440,
    height: 1312,
  },
  wallet: {
    src: wallet,
    darkSrc: darkWallet,
    title: 'Wallet and XP',
    alt: 'DCMS wallet page showing earned XP, deterministic-use XP, verified level and a conversion quote',
    caption:
      'Earned XP, deterministic-use XP, verified experience, and a one-way DC conversion with an explicit quote.',
    width: 1440,
    height: 1071,
  },
  archive: {
    src: archive,
    darkSrc: darkArchive,
    title: 'Archive - Pull',
    alt: 'DCMS Archive page with pulls, pity progress, collection progress and recent collectible cards',
    caption:
      'The Archive pull tab: fixed-cost pulls, published guarantees, collection progress, rarity finishes, and recent acquisitions.',
    width: 1440,
    height: 1000,
  },
  archiveBinder: {
    src: archiveBinder,
    darkSrc: darkArchiveBinder,
    title: 'Archive - Binder',
    alt: 'DCMS Archive binder tab listing owned card instances with rarity badges and inspection buttons',
    caption:
      'Binder lists owned card instances, rarity badges, collection metadata, and inspection entry points.',
    width: 1440,
    height: 1000,
  },
  archiveCatalog: {
    src: archiveCatalog,
    darkSrc: darkArchiveCatalog,
    title: 'Archive - Catalog',
    alt: 'DCMS Archive catalog tab with collection, rarity, ownership and search filters and procedural card art',
    caption:
      'Catalog filters the published card pool by collection, rarity, ownership, and search text.',
    width: 1440,
    height: 4295,
  },
  archiveMarket: {
    src: archiveMarket,
    darkSrc: darkArchiveMarket,
    title: 'Archive - Card market',
    alt: 'DCMS Archive card market tab showing active listings, offers, direct swaps and completed sales',
    caption:
      'Card market settles XP trades with a 5% fee, offers, direct swaps, and a completed-sales ledger.',
    width: 1440,
    height: 1000,
  },
  archiveScratch: {
    src: archiveScratch,
    darkSrc: darkArchiveScratch,
    title: 'Archive - Scratch cards',
    alt: 'DCMS Archive scratch cards tab describing weekly entitlement rules and revealed outcomes',
    caption:
      'Scratch cards grant one fixed result per qualifying week and reveal the predetermined outcome.',
    width: 1440,
    height: 1000,
  },
  archiveAchievements: {
    src: archiveAchievements,
    darkSrc: darkArchiveAchievements,
    title: 'Archive - Achievements',
    alt: 'DCMS Archive achievements tab listing unlocked and locked achievements with awarded highlighting',
    caption:
      'Achievements are account-bound records of verified contribution and progression milestones.',
    width: 1440,
    height: 2540,
  },
  buildlab: {
    src: buildlab,
    darkSrc: darkBuildlab,
    title: 'Build Lab scenarios',
    alt: 'Build Lab scenario list with modes, difficulty, rewards, and start controls',
    caption:
      'Twenty server-driven scenarios across incident, architecture, algorithm, research, systems, release, cooperative, competitive, tutorial, and sandbox modes.',
    width: 1440,
    height: 1037,
  },
  buildlabSessions: {
    src: buildlabSessions,
    darkSrc: darkBuildlabSessions,
    title: 'Build Lab - My sessions',
    alt: 'Build Lab My sessions tab showing active and finished scenario sessions',
    caption:
      'My sessions lists active and finished scenarios, current turn, player counts, and reopen controls.',
    width: 1440,
    height: 1000,
  },
  buildlabDeck: {
    src: buildlabDeck,
    darkSrc: darkBuildlabDeck,
    title: 'Build Lab - Deck builder',
    alt: 'Build Lab deck builder tab with a selectable deck and starter deck cards',
    caption:
      'Deck builder selects the scenario deck used when a new Build Lab session starts.',
    width: 1440,
    height: 1000,
  },
  buildlabAuthor: {
    src: buildlabAuthor,
    darkSrc: darkBuildlabAuthor,
    title: 'Build Lab - Author',
    alt: 'Build Lab authoring tab listing published scenarios and a scenario definition editor',
    caption:
      'Authoring validates scenario definitions, drafts versions, previews sandbox sessions, and publishes changes.',
    width: 1440,
    height: 1570,
  },
  buildlabSession: {
    src: buildlabSession,
    darkSrc: darkBuildlabSession,
    title: 'Build Lab session',
    alt: 'Build Lab session showing resources, components, objectives, discovered defects, hand, and log',
    caption:
      'A live session: resources, components, objectives, discovered defects, a functional hand, and the action log.',
    width: 1440,
    height: 1451,
    darkWidth: 1440,
    darkHeight: 1474,
  },
  atlas: {
    src: atlas,
    darkSrc: darkAtlas,
    title: 'Atlas campaign',
    alt: 'Atlas campaign page with regions, chapter status, knowledge entries, and challenge submissions',
    caption:
      'The Atlas connects verified Build Lab results, reviewed challenges, and readings into a first-completion campaign.',
    width: 1440,
    height: 2042,
  },
  evidence: {
    src: evidence,
    darkSrc: darkEvidence,
    title: 'Evidence',
    alt: 'Evidence page with chunked upload form, association and visibility controls, and a review queue',
    caption:
      'Chunked uploads are content-addressed and quarantined. Visibility, associations, and review are explicit.',
    width: 1440,
    height: 1000,
  },
  treasury: {
    src: treasury,
    darkSrc: darkTreasury,
    title: 'Treasury and shop',
    alt: 'Treasury page with club shop, orders, member requests, budget and procurement tabs',
    caption:
      'Real inventory, a separate USD procurement budget, supplier records, member demand, and DC shop orders.',
    width: 1440,
    height: 1000,
  },
  treasuryOrders: {
    src: treasuryOrders,
    darkSrc: darkTreasuryOrders,
    title: 'Treasury - My orders',
    alt: 'Treasury My orders tab listing member shop orders and fulfillment statuses',
    caption:
      'Member shop order history shows quantities, totals, timestamps, and statuses.',
    width: 1440,
    height: 1000,
  },
  treasuryRequests: {
    src: treasuryRequests,
    darkSrc: darkTreasuryRequests,
    title: 'Treasury - Requests',
    alt: 'Treasury procurement requests tab with a request form for member-requested goods',
    caption:
      'Members record requested goods with category, quantity, description, and estimated cost.',
    width: 1440,
    height: 1000,
  },
  treasuryBudget: {
    src: treasuryBudget,
    darkSrc: darkTreasuryBudget,
    title: 'Treasury - Budget',
    alt: 'Treasury budget tab showing procurement categories with budget, committed, spent and remaining USD amounts',
    caption:
      'The procurement budget tracks category budgets, commitments, spending, and remaining USD balances.',
    width: 1440,
    height: 1000,
  },
  treasuryProcurement: {
    src: treasuryProcurement,
    darkSrc: darkTreasuryProcurement,
    title: 'Treasury - Procurement',
    alt: 'Treasury procurement tab with supplier registration, procurement proposal form and action controls',
    caption:
      'Procurement records suppliers, proposals, approvals, receipts, and inventory chain events.',
    width: 1440,
    height: 1269,
  },
  treasuryManage: {
    src: treasuryManage,
    darkSrc: darkTreasuryManage,
    title: 'Treasury - Manage shop',
    alt: 'Treasury manage shop tab with shop inventory listing and item withdrawal controls',
    caption:
      'Administrators list real inventory in the club shop, set DC prices and quantities, and withdraw listings.',
    width: 1440,
    height: 1000,
  },
  printing: {
    src: printing,
    darkSrc: darkPrinting,
    title: 'Physical printing',
    alt: 'Printing page with print editions, delivery order form, order history and production controls',
    caption:
      'Print editions use a defined physical specification, DC payment, treasury approval, batch production, and delivery.',
    width: 1440,
    height: 1000,
  },
  printingOrders: {
    src: printingOrders,
    darkSrc: darkPrintingOrders,
    title: 'Printing - My print orders',
    alt: 'Printing My print orders tab listing print orders with statuses, batches and defect actions',
    caption:
      'Member print orders show editions, quantities, totals, production batch state, shipment details, and defect reporting.',
    width: 1440,
    height: 1000,
  },
  printingManage: {
    src: printingManage,
    darkSrc: darkPrintingManage,
    title: 'Printing - Manage',
    alt: 'Printing manage tab with edition creation, edition status transitions, and order action forms',
    caption:
      'Administrators create draft editions, activate production, approve orders, start batches, and resolve defects.',
    width: 1440,
    height: 1140,
  },
  services: {
    src: services,
    darkSrc: darkServices,
    title: 'Service marketplace',
    alt: 'Service marketplace with a listing form, service listings and escrowed orders',
    caption:
      'Service listings state scope, deliverable, price, and completion conditions; DC is held in escrow until completion or an independent refund.',
    width: 1440,
    height: 1000,
  },
  subsidy: {
    src: subsidy,
    darkSrc: darkSubsidy,
    title: 'AI subsidy',
    alt: 'AI subsidy claim form with accepted submission, model, comparator, usage, rubric scores, evidence, and claim history',
    caption:
      'Usage claims use official model prices, a lower-cost comparator, rubric quality, and an approved funding envelope.',
    width: 1440,
    height: 1000,
  },
  bounties: {
    src: bounties,
    darkSrc: darkBounties,
    title: 'Bounties',
    alt: 'Bounties page with bounty filters, details, submissions, teams, rewards, and defence scheduling',
    caption:
      'Bounties define objectives, acceptance criteria, reward envelopes, teams, submissions, reviews, and defences.',
    width: 1440,
    height: 2284,
  },
  markets: {
    src: markets,
    darkSrc: darkMarkets,
    title: 'Markets',
    alt: 'DCMS market page with order book, recent trades and buy and sell forms',
    caption:
      'Limit-order market for a club-recognized good: order book, recent trades, holdings and order entry.',
    width: 1440,
    height: 1120,
  },
  governance: {
    src: governance,
    darkSrc: darkGovernance,
    title: 'Governance',
    alt: 'DCMS governance page showing DMC thresholds, proposals, rationale, tally and votes',
    caption:
      'Proposal review: thresholds, rationale, financial impact, quorum checks, tally and recorded votes.',
    width: 1440,
    height: 1967,
  },
  assets: {
    src: assets,
    darkSrc: darkAssets,
    title: 'Assets and auctions',
    alt: 'DCMS assets page showing club inventory, valuations, auctions, bids and a bid form',
    caption:
      'Club inventory, comparable-based valuations, asset auctions and bid history.',
    width: 1440,
    height: 1000,
  },
  analytics: {
    src: analytics,
    darkSrc: darkAnalytics,
    title: 'Analytics',
    alt: 'DCMS analytics page showing index snapshot, basket and observations',
    caption:
      'Price-index snapshot, basket weights, observations and stale-data indicators.',
    width: 1440,
    height: 1000,
  },
  notifications: {
    src: notifications,
    darkSrc: darkNotifications,
    title: 'Notifications',
    alt: 'DCMS notifications page with unread archive, contribution, market and governance updates',
    caption:
      'In-application notifications for contributions, pulls, sales, achievements, and conversions.',
    width: 1440,
    height: 1088,
  },
  security: {
    src: security,
    darkSrc: darkSecurity,
    title: 'Security and privacy',
    alt: 'DCMS security page with MFA status, password change, data export and deletion request',
    caption:
      'Account security: MFA, password change, personal data export and deletion requests.',
    width: 1440,
    height: 1523,
  },
  admin: {
    src: admin,
    darkSrc: darkAdmin,
    title: 'Administration - Overview',
    alt: 'DCMS administration overview with deployment statistics, recent audit activity and control-plane tabs',
    caption:
      'Administration overview: engine, database, members, ledger, audit counts, recent activity and control-plane tabs.',
    width: 1440,
    height: 1000,
  },
  adminFeatures: {
    src: adminFeatures,
    darkSrc: darkAdminFeatures,
    title: 'Administration - Features',
    alt: 'DCMS admin features tab grouped by category with feature flags, scope and enable toggles',
    caption:
      'Feature control plane: module flags grouped by category, maintenance mode, scoped toggles, and reason recording.',
    width: 1440,
    height: 1762,
  },
  adminMembers: {
    src: adminMembers,
    darkSrc: darkAdminMembers,
    title: 'Administration - Members',
    alt: 'DCMS admin members tab with search, status and role filters and member role actions',
    caption:
      'Member administration: search and filter by status or role, suspend or reactivate, and edit assigned roles.',
    width: 1440,
    height: 1000,
  },
  adminSettings: {
    src: adminSettings,
    darkSrc: darkAdminSettings,
    title: 'Administration - Settings',
    alt: 'DCMS admin settings tab with editable organization threshold and budget settings',
    caption:
      'Organization settings for budget, index, voting thresholds, and XP conversion with audit logging.',
    width: 1440,
    height: 1000,
  },
  adminAudit: {
    src: adminAudit,
    darkSrc: darkAdminAudit,
    title: 'Administration - Audit',
    alt: 'DCMS admin audit tab listing append-only audit events with actor, payload and reference',
    caption:
      'Audit trail view with refresh, actors, humanized event types, payload summaries, and references.',
    width: 1440,
    height: 3292,
  },
} satisfies Record<string, Screenshot>

export type ScreenshotName = keyof typeof screenshots
