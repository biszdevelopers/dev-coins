#include "application/admin/FeatureRegistry.h"

namespace dcms::application {
namespace {

const std::vector<FeatureDefinition>& registry()
{
    static const std::vector<FeatureDefinition> definitions = {
        {"exchange", "Exchange", "Order book, matching, and secondary trades.",
         "Economy", true, true,
         {"/api/v1/markets", "/api/v1/orders", "/api/v1/trades"}},
        {"auction", "Auctions", "Treasury lots, bidding, and settlement.",
         "Economy", true, true, {"/api/v1/auctions"}},
        {"treasury_shop", "Treasury and shop",
         "Procurement, inventory, and direct sales.", "Economy", true, true,
         {"/api/v1/treasury", "/api/v1/shop", "/api/v1/inventory"}},
        {"assets", "Assets", "Asset acquisition, valuation, and lifecycle.",
         "Economy", true, true, {"/api/v1/assets"}},
        {"archive", "Archive", "Archive packs, pulls, and collections.",
         "Knowledge", true, true, {"/api/v1/archive"}},
        {"card_market", "Card market", "Card listings, offers, and swaps.",
         "Knowledge", true, true, {"/api/v1/card-market"}},
        {"bounty", "Bounties", "Bounties, submissions, and rewards.",
         "Knowledge", true, true,
         {"/api/v1/bounties", "/api/v1/submissions", "/api/v1/rewards",
          "/api/v1/defences"}},
        {"evidence", "Evidence", "Evidence upload, review, and retention.",
         "Knowledge", true, true, {"/api/v1/evidence"}},
        {"atlas", "Atlas", "Atlas regions, chapters, and challenges.",
         "Knowledge", true, true, {"/api/v1/atlas"}},
        {"build_lab", "Build Lab", "Scenario sessions and multiplayer games.",
         "Knowledge", true, true, {"/api/v1/build-lab"}},
        {"governance", "Governance", "Proposals, votes, and deadlines.",
         "Governance", true, true,
         {"/api/v1/governance", "/api/v1/deadlines"}},
        {"sanctions", "Sanctions", "Sanctions, penalties, and appeals.",
         "Governance", true, true, {"/api/v1/sanctions"}},
        {"community", "Community objectives", "Cooperative objectives.",
         "Governance", true, true, {"/api/v1/community"}},
        {"content_proposals", "Content proposals", "Member content queue.",
         "Governance", true, true, {"/api/v1/content"}},
        {"ai_subsidy", "AI subsidy", "AI claims and subsidy review.",
         "Governance", true, true, {"/api/v1/ai"}},
        {"printing", "Printing", "Print editions and order fulfilment.",
         "Services", true, true, {"/api/v1/print"}},
        {"services", "Service marketplace", "Listings, orders, and disputes.",
         "Services", true, true, {"/api/v1/services"}},
        {"profiles", "Profiles and XP", "Profiles, mastery, and XP.",
         "Services", true, true, {"/api/v1/profiles", "/api/v1/xp"}},
        {"notifications", "Notifications", "In-app notification feed.",
         "Services", true, true, {"/api/v1/notifications"}},
        {"reports", "Reports and index", "Analytics, index snapshots, reports.",
         "Operations", true, true, {"/api/v1/reports", "/api/v1/index"}},
        {"realtime", "Realtime", "WebSocket event stream.",
         "Operations", true, true, {"/api/v1/ws"}},
        {"maintenance_mode", "Maintenance mode",
         "Reject non-administrative API traffic with 503.",
         "Operations", true, false, {}},
    };
    return definitions;
}

}  // namespace

const std::vector<FeatureDefinition>& featureDefinitions()
{
    return registry();
}

const FeatureDefinition* findFeature(const std::string& code)
{
    for (const auto& feature : registry())
    {
        if (feature.code == code)
            return &feature;
    }
    return nullptr;
}

const FeatureDefinition* featureForPath(const std::string& path)
{
    for (const auto& feature : registry())
    {
        for (const auto& prefix : feature.prefixes)
        {
            if (path.rfind(prefix, 0) == 0)
                return &feature;
        }
    }
    return nullptr;
}

}  // namespace dcms::application
