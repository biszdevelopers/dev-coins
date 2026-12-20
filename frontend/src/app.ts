import { initApplication, setEnabledFeatures } from "./core/application";
import { get } from "./core/api-client";
import { isRecord } from "./core/json";
import { refreshActiveSection, registerSection, startNavigation } from "./core/navigation";
import { onRealtime, startRealtime } from "./core/realtime";
import { renderDashboard } from "./features/account";
import { renderProfile } from "./features/profile";
import { leaveMarkets, renderMarkets } from "./features/exchange";
import { renderBounties } from "./features/bounty";
import { renderGovernance } from "./features/governance";
import { renderAssets } from "./features/assets";
import { renderReports } from "./features/reports";
import { renderAdmin } from "./features/admin";
import { renderSecurity } from "./features/security";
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

initApplication(function () {
  registerSection({
    id: "dashboard",
    label: "Dashboard",
    load: renderDashboard,
  });
  registerSection({
    id: "profile",
    feature: "profiles",
    label: "Profile",
    load: renderProfile,
  });
  registerSection({
    id: "bounties",
    feature: "bounty",
    label: "Bounties",
    load: renderBounties,
  });
  registerSection({
    id: "wallet",
    label: "Wallet",
    load: renderWallet,
  });
  registerSection({
    id: "archive",
    feature: "archive",
    label: "Archive",
    load: renderArchive,
  });
  registerSection({
    id: "build-lab",
    feature: "build_lab",
    label: "Build Lab",
    load: renderBuildLab,
  });
  registerSection({
    id: "atlas",
    feature: "atlas",
    label: "Atlas",
    load: renderAtlas,
  });
  registerSection({
    id: "evidence",
    feature: "evidence",
    label: "Evidence",
    load: renderEvidence,
  });
  registerSection({
    id: "ai-subsidy",
    feature: "ai_subsidy",
    label: "AI subsidy",
    load: renderSubsidy,
  });
  registerSection({
    id: "markets",
    feature: "exchange",
    label: "Markets",
    load: renderMarkets,
    leave: leaveMarkets,
  });
  registerSection({
    id: "treasury",
    feature: "treasury_shop",
    label: "Treasury",
    load: renderTreasury,
  });
  registerSection({
    id: "printing",
    feature: "printing",
    label: "Printing",
    load: renderPrinting,
  });
  registerSection({
    id: "services",
    feature: "services",
    label: "Services",
    load: renderServices,
  });
  registerSection({
    id: "governance",
    feature: "governance",
    label: "Governance",
    load: renderGovernance,
  });
  registerSection({
    id: "assets",
    feature: "assets",
    label: "Assets",
    load: renderAssets,
  });
  registerSection({
    id: "analytics",
    feature: "reports",
    label: "Analytics",
    load: renderReports,
  });
  registerSection({
    id: "notifications",
    feature: "notifications",
    label: "Notifications",
    load: renderNotifications,
  });
  registerSection({
    id: "settings",
    label: "Security",
    load: renderSecurity,
  });
  registerSection({
    id: "admin",
    label: "Admin",
    roles: ["ADMIN", "EVALUATOR", "AUDITOR"],
    load: renderAdmin,
  });

  get<unknown>("/features", function (error, data) {
    if (!error && isRecord(data) && isRecord(data["features"])) {
      setEnabledFeatures(data["features"]);
    }
    startNavigation();
  });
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
});
