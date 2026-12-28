import { initApplication, setEnabledFeatures } from "./core/application";
import type { AppSession } from "./core/application";
import { get } from "./core/api-client";
import { observePasswordToggles } from "./core/forms";
import { isRecord } from "./core/json";
import {
  refreshActiveSection,
  registerSection,
  startNavigation,
} from "./core/navigation";
import { onRealtime, startRealtime } from "./core/realtime";
import { renderDashboard } from "./features/account";
import { renderProfile } from "./features/profile";
import { leaveMarkets, renderMarkets } from "./features/exchange";
import { renderBounties } from "./features/bounty";
import { renderGovernance } from "./features/governance";
import { renderAssets } from "./features/assets";
import { renderReports } from "./features/reports";
import { renderAdmin } from "./features/admin";
import { renderForcedPasswordChange, renderSecurity } from "./features/security";
import { renderWallet } from "./features/wallet";
import { renderArchive } from "./features/archive";
import { renderNotifications } from "./features/notifications";
import { renderBuildLab } from "./features/buildlab";
import { renderAtlas } from "./features/atlas";
import { renderEvidence } from "./features/evidence";
import { renderTreasury } from "./features/treasury";
import { renderPrinting } from "./features/printing";
import { renderServices } from "./features/services";
import { renderSubsidy } from "./features/subsidy";

var featuresDone = false;
var workspaceStarted = false;
var pendingSession: AppSession | null = null;

registerSection({
  id: "dashboard",
  label: "Dashboard",
  group: "start",
  description: "See your balance, what needs attention, and common tasks.",
  keywords: "home start overview balance",
  guide: "/guide/dashboard.html",
  load: renderDashboard,
});
registerSection({
  id: "profile",
  feature: "profiles",
  label: "Profile",
  group: "you",
  description: "Your public profile, details, mastery progress, and leaderboard.",
  keywords: "biography visibility leaderboard mastery public",
  guide: "/guide/profile.html",
  load: renderProfile,
});
registerSection({
  id: "bounties",
  feature: "bounty",
  label: "Bounties",
  group: "contribute",
  description: "Find paid work, submit it, answer review questions, and track rewards.",
  keywords: "bounty job work claim submit team defence reward",
  guide: "/guide/bounties.html",
  simplePrimary: true,
  load: renderBounties,
});
registerSection({
  id: "wallet",
  label: "Wallet",
  group: "money",
  description: "Check your DC and XP balances, transactions, and conversions.",
  keywords: "dc xp balance money send convert transfer",
  guide: "/guide/wallet.html",
  simplePrimary: true,
  load: renderWallet,
});
registerSection({
  id: "archive",
  feature: "archive",
  label: "Archive",
  group: "learn",
  description: "Collect cards, open binders, scratch cards, and track achievements.",
  keywords: "cards pull binder catalog scratch achievements collection",
  guide: "/guide/archive.html",
  load: renderArchive,
});
registerSection({
  id: "build-lab",
  feature: "build_lab",
  label: "Build Lab",
  group: "learn",
  description: "Practice builds, play scenarios, and author learning content.",
  keywords: "scenario play deck session author",
  guide: "/guide/build-lab.html",
  load: renderBuildLab,
});
registerSection({
  id: "atlas",
  feature: "atlas",
  label: "Atlas",
  group: "learn",
  description: "Follow learning campaigns, chapters, challenges, and objectives.",
  keywords: "campaign chapter challenge objective learn",
  guide: "/guide/atlas.html",
  load: renderAtlas,
});
registerSection({
  id: "evidence",
  feature: "evidence",
  label: "Evidence",
  group: "contribute",
  description: "Upload proof for submissions, claims, complaints, or valuations.",
  keywords: "upload proof file quarantine",
  guide: "/guide/evidence.html",
  load: renderEvidence,
});
registerSection({
  id: "ai-subsidy",
  feature: "ai_subsidy",
  label: "AI subsidy",
  group: "contribute",
  description: "Claim support for AI costs and track claims and appeals.",
  keywords: "ai claim appeal subsidy tokens cost",
  guide: "/guide/ai-subsidy.html",
  load: renderSubsidy,
});
registerSection({
  id: "markets",
  feature: "exchange",
  label: "Markets",
  group: "money",
  description: "Buy or sell club items, review the order book, and see trades.",
  keywords: "market buy sell order trade exchange price units",
  guide: "/guide/markets.html",
  simplePrimary: true,
  load: renderMarkets,
  leave: leaveMarkets,
});
registerSection({
  id: "treasury",
  feature: "treasury_shop",
  label: "Treasury",
  group: "money",
  description: "Order club shop items, track orders, and manage requests.",
  keywords: "shop item order procurement budget supplier request",
  guide: "/guide/treasury.html",
  load: renderTreasury,
});
registerSection({
  id: "printing",
  feature: "printing",
  label: "Printing",
  group: "money",
  description: "Browse print editions, place print orders, and track production.",
  keywords: "print edition order card batch shipment defect",
  guide: "/guide/printing.html",
  load: renderPrinting,
});
registerSection({
  id: "services",
  feature: "services",
  label: "Services",
  group: "money",
  description: "Offer or book services with payment held until completion.",
  keywords: "service offer order escrow deliver dispute",
  guide: "/guide/services.html",
  load: renderServices,
});
registerSection({
  id: "governance",
  feature: "governance",
  label: "Governance",
  group: "contribute",
  description: "Read proposals, vote, and follow monetary and club decisions.",
  keywords: "proposal vote quorum threshold envelope policy",
  guide: "/guide/governance.html",
  load: renderGovernance,
});
registerSection({
  id: "assets",
  feature: "assets",
  label: "Assets",
  group: "money",
  description: "See club inventory, valuations, custody, and asset auctions.",
  keywords: "asset inventory valuation custody auction bid",
  guide: "/guide/assets.html",
  load: renderAssets,
});
registerSection({
  id: "analytics",
  feature: "reports",
  label: "Analytics",
  group: "you",
  description: "Review supply, price index, membership, and audit reports.",
  keywords: "reports index supply audit price vwap twap",
  guide: "/guide/analytics.html",
  load: renderReports,
});
registerSection({
  id: "notifications",
  feature: "notifications",
  label: "Notifications",
  group: "you",
  description: "Read updates about your account, work, orders, and reviews.",
  keywords: "alerts unread messages updates",
  guide: "/guide/notifications.html",
  load: renderNotifications,
});
registerSection({
  id: "settings",
  label: "Security",
  group: "you",
  description: "Change your password, set up MFA, and manage your data.",
  keywords: "security password mfa privacy export delete sanction appeal",
  guide: "/guide/security.html",
  load: renderSecurity,
});
registerSection({
  id: "admin",
  label: "Admin",
  group: "staff",
  description: "Manage members, reviews, money, records, and system settings.",
  keywords: "staff manage members roles invitations recovery features audit operations",
  guide: "/guide/admin/index.html",
  roles: ["ADMIN", "EVALUATOR", "AUDITOR"],
  load: renderAdmin,
});

function startWorkspace(session: AppSession): void {
  if (workspaceStarted) {
    return;
  }
  workspaceStarted = true;
  startNavigation();
  var refreshTimer: number | null = null;
  onRealtime(function () {
    if (refreshTimer !== null) {
      return;
    }
    refreshTimer = window.setTimeout(function () {
      refreshTimer = null;
      refreshActiveSection();
    }, 300);
  });
  startRealtime();
  void session;
}

function afterSession(session: AppSession): void {
  if (session.member.password_change_required === true) {
    var view = document.getElementById("app-view");
    if (view) {
      renderForcedPasswordChange(view, function () {
        afterSession(session);
      });
    }
    return;
  }
  pendingSession = session;
  if (featuresDone) {
    startWorkspace(session);
  }
}

get<unknown>("/features", function (error, data) {
  if (!error && isRecord(data) && isRecord(data["features"])) {
    setEnabledFeatures(data["features"]);
  }
  featuresDone = true;
  if (pendingSession) {
    startWorkspace(pendingSession);
  }
});

observePasswordToggles(document.body);
initApplication(afterSession);
