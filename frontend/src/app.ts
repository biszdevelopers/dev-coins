import { initApplication } from "./core/application";
import { refreshActiveSection, registerSection, startNavigation } from "./core/navigation";
import { onRealtime, startRealtime } from "./core/realtime";
import { renderDashboard } from "./features/account";
import { leaveMarkets, renderMarkets } from "./features/exchange";
import { renderBounties } from "./features/bounty";
import { renderGovernance } from "./features/governance";
import { renderAssets } from "./features/assets";
import { renderReports } from "./features/reports";
import { renderAdmin } from "./features/utilities";
import { renderSecurity } from "./features/security";

initApplication(function () {
  registerSection({
    id: "dashboard",
    label: "Dashboard",
    load: renderDashboard,
  });
  registerSection({
    id: "markets",
    label: "Markets",
    load: renderMarkets,
    leave: leaveMarkets,
  });
  registerSection({
    id: "bounties",
    label: "Bounties",
    load: renderBounties,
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
