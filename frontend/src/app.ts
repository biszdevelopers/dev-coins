import { initApplication } from "./core/application";
import { refreshActiveSection, registerSection, startNavigation } from "./core/navigation";
import { onRealtime, startRealtime } from "./core/realtime";
import { renderDashboard } from "./features/account";
import { renderProfile } from "./features/profile";
import { leaveMarkets, renderMarkets } from "./features/exchange";
import { renderBounties } from "./features/bounty";
import { renderGovernance } from "./features/governance";
import { renderAssets } from "./features/assets";
import { renderReports } from "./features/reports";
import { renderAdmin } from "./features/utilities";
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
    label: "Profile",
    load: renderProfile,
  });
  registerSection({
    id: "bounties",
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
    label: "Archive",
    load: renderArchive,
  });
  registerSection({
    id: "build-lab",
    label: "Build Lab",
    load: renderBuildLab,
  });
  registerSection({
    id: "atlas",
    label: "Atlas",
    load: renderAtlas,
  });
  registerSection({
    id: "evidence",
    label: "Evidence",
    load: renderEvidence,
  });
  registerSection({
    id: "ai-subsidy",
    label: "AI subsidy",
    load: renderSubsidy,
  });
  registerSection({
    id: "markets",
    label: "Markets",
    load: renderMarkets,
    leave: leaveMarkets,
  });
  registerSection({
    id: "treasury",
    label: "Treasury",
    load: renderTreasury,
  });
  registerSection({
    id: "printing",
    label: "Printing",
    load: renderPrinting,
  });
  registerSection({
    id: "services",
    label: "Services",
    load: renderServices,
  });
  registerSection({
    id: "governance",
    label: "Governance",
    load: renderGovernance,
  });
  registerSection({
    id: "assets",
    label: "Assets",
    load: renderAssets,
  });
  registerSection({
    id: "analytics",
    label: "Analytics",
    load: renderReports,
  });
  registerSection({
    id: "notifications",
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

  startNavigation();
  onRealtime(function () {
    refreshActiveSection();
  });
  startRealtime();
});
