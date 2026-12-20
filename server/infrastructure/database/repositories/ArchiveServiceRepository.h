#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class ArchiveServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows query1(const Db& db, Args&&... args)
    {
        static const std::string sql = instanceSelect() + "WHERE i.id = $1 AND i.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpBalances(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT COALESCE(earned, 0) AS earned, " "COALESCE(deterministic, 0) AS deterministic " "FROM xp_balances WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertPullCounters(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO pull_counters (organization_id, member_id) " "VALUES ($1, $2) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectPullCounters(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT rare_misses, epic_misses, legendary_misses, " "pending_featured_common, pending_featured_uncommon, " "pending_featured_rare, pending_featured_epic, " "pending_featured_legendary, ordinary_pulls " "FROM pull_counters WHERE organization_id = $1 AND member_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePullCounters(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE pull_counters SET rare_misses = $3, epic_misses = $4, " "legendary_misses = $5, pending_featured_common = $6, " "pending_featured_uncommon = $7, pending_featured_rare = $8, " "pending_featured_epic = $9, pending_featured_legendary = $10, " "ordinary_pulls = $11, updated_at = now() " "WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, rarity, featured FROM card_definitions " "WHERE pool_eligible ORDER BY code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstances(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO card_instances " "(organization_id, definition_id, owner_member_id, edition, treatment, " " inscription, acquired_via, acquisition_reference) " "VALUES ($1, $2, $3, $4, $5, $6, $7, NULLIF($8, '')::uuid) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstanceEvents(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO card_instance_events " "(organization_id, instance_id, event_type, actor_member_id, note) " "VALUES ($1, $2, 'ACQUIRED', $3, $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberAchievements(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO member_achievements " "(organization_id, member_id, code, evidence) " "VALUES ($1, $2, $3, $4) " "ON CONFLICT (organization_id, member_id, code) DO NOTHING " "RETURNING code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAchievements(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT d.id::text AS id, d.edition, d.name " "FROM achievements a JOIN card_definitions d ON d.code = a.card_code " "WHERE a.code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT d.collection_id::text AS collection_id, c.code, c.name " "FROM card_definitions d JOIN archive_collections c " " ON c.id = d.collection_id " "WHERE d.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions3(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT " "(SELECT count(*) FROM card_definitions d " " WHERE d.collection_id = $1 AND d.pool_eligible) AS total, " "(SELECT count(DISTINCT i.definition_id) FROM card_instances i " " JOIN card_definitions d ON d.id = i.definition_id " " WHERE i.organization_id = $2 AND i.owner_member_id = $3 " " AND i.destroyed_at IS NULL AND d.collection_id = $1 " " AND d.pool_eligible) AS owned";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCollectionMilestones(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO collection_milestones " "(organization_id, member_id, collection_id, percent, xp_awarded) " "VALUES ($1, $2, $3, $4, $5) " "ON CONFLICT DO NOTHING RETURNING percent";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberDecorations(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO member_decorations " "(organization_id, member_id, code, label, source) " "VALUES ($1, $2, $3, $4, 'COLLECTION_MILESTONE') " "ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions4(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, edition FROM card_definitions " "WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCollectionMilestones(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE collection_milestones SET instance_id = $4 " "WHERE organization_id = $1 AND member_id = $2 " "AND collection_id = $3 AND percent = $5";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectArchivePulls(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT p.id::text AS id, p.batch_size, p.xp_cost, " + infrastructure::sqlUtc("p.created_at") + " AS created_at FROM archive_pulls p " "WHERE p.id = $1 AND p.organization_id = $2 AND p.member_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectArchivePullOutcomes(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT o.ordinal, o.rarity, o.featured, o.guarantee, " "o.card_instance_id::text AS instance_id, d.id::text AS id, d.code, " "d.name, d.series, d.category, d.flavor_text, d.knowledge_entry, " "d.illustrator, d.edition, d.art_style, d.accent_color, d.featured AS " "definition_featured, d.pool_eligible, d.tradable, d.purchasable, " "d.achievement_only, d.creator_edition, d.print_eligible, " "d.physical_enabled, d.direct_price_xp, d.fragment_yield, " "d.craft_fragments, d.craft_xp, d.content_version, " + infrastructure::sqlUtc("d.published_at") + " AS published_at, c.id::text AS collection_id, " "c.code AS collection_code, c.name AS collection_name " "FROM archive_pull_outcomes o " "JOIN card_definitions d ON d.id = o.card_definition_id " "JOIN archive_collections c ON c.id = d.collection_id " "WHERE o.pull_id = $1 ORDER BY o.ordinal";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectPullCounters2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT rare_misses, epic_misses, legendary_misses, ordinary_pulls, " "pending_featured_common, pending_featured_uncommon, " "pending_featured_rare, pending_featured_epic, " "pending_featured_legendary " "FROM pull_counters WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSelectionVouchers(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT count(*) AS available FROM selection_vouchers " "WHERE organization_id = $1 AND member_id = $2 " "AND redeemed_at IS NULL";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertScratchEntitlements(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO scratch_entitlements " "(organization_id, member_id, week_start) " "VALUES ($1, $2, date_trunc('week', now())::date) " "ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions5(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT c.code, c.name, c.description, c.binder_theme, " "(SELECT count(*) FROM card_definitions d WHERE d.collection_id = c.id " " AND d.pool_eligible) AS total, " "(SELECT count(DISTINCT i.definition_id) FROM card_instances i " " JOIN card_definitions d ON d.id = i.definition_id " " WHERE i.organization_id = $1 AND i.owner_member_id = $2 " " AND i.destroyed_at IS NULL AND d.collection_id = c.id " " AND d.pool_eligible) AS owned " "FROM archive_collections c WHERE c.active ORDER BY c.sort_order";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectPullCounters3(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT rare_misses, epic_misses, legendary_misses, ordinary_pulls, " "pending_featured_common, pending_featured_uncommon, " "pending_featured_rare, pending_featured_epic, " "pending_featured_legendary FROM pull_counters " "WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query24(const Db& db, Args&&... args)
    {
        static const std::string sql =  instanceSelect() + "WHERE i.organization_id = $1 AND i.owner_member_id = $2 " "AND i.destroyed_at IS NULL ORDER BY i.acquired_at DESC LIMIT 12";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberAchievements(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT count(*) AS total FROM member_achievements " "WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectScratchEntitlements(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT count(*) AS total FROM scratch_entitlements " "WHERE organization_id = $1 AND member_id = $2 AND status = 'ISSUED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.id::text AS id, c.code, c.name, c.description, c.subject, " "c.binder_theme, c.sort_order, " "(SELECT count(*) FROM card_definitions d WHERE d.collection_id = c.id " " AND d.pool_eligible) AS total, " "(SELECT count(*) FROM card_definitions d WHERE d.collection_id = c.id) " " AS definitions, " "(SELECT count(DISTINCT i.definition_id) FROM card_instances i " " JOIN card_definitions d ON d.id = i.definition_id " " WHERE i.organization_id = $1 AND i.owner_member_id = $2 " " AND i.destroyed_at IS NULL AND d.collection_id = c.id " " AND d.pool_eligible) AS owned " "FROM archive_collections c WHERE c.active ORDER BY c.sort_order";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT " + cardColumns() + ", (SELECT count(*) FROM card_instances i " " WHERE i.definition_id = d.id AND i.organization_id = $2 " " AND i.owner_member_id = $3 AND i.destroyed_at IS NULL) " " AS owned_count, " "EXISTS (SELECT 1 FROM wishlists w WHERE w.card_definition_id = d.id " " AND w.organization_id = $2 AND w.member_id = $3) AS wishlisted " + cardFrom() + "WHERE d.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query29(const Db& db, Args&&... args)
    {
        static const std::string sql =  instanceSelect() + "WHERE i.organization_id = $1 AND i.owner_member_id = $2 " "AND i.definition_id = $3 AND i.destroyed_at IS NULL " "ORDER BY i.acquired_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT l.id::text AS id, l.price_xp, m.username AS seller, " + infrastructure::sqlUtc("l.created_at") + " AS created_at FROM card_listings l " "JOIN card_instances i ON i.id = l.instance_id " "JOIN members m ON m.id = l.seller_member_id " "WHERE l.organization_id = $1 AND i.definition_id = $2 " "AND l.status = 'ACTIVE' ORDER BY l.price_xp";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query31(const Db& db, Args&&... args)
    {
        static const std::string sql =  instanceSelect() + "WHERE i.organization_id = $1 AND i.owner_member_id = $2 " "AND i.destroyed_at IS NULL " "ORDER BY i.acquired_at DESC LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT count(*) AS total FROM card_instances " "WHERE organization_id = $1 AND owner_member_id = $2 " "AND destroyed_at IS NULL";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectArchivePulls2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT batch_size FROM archive_pulls WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertArchivePulls(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO archive_pulls " "(organization_id, member_id, batch_size, xp_cost) " "VALUES ($1, $2, $3, $4) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions7(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, edition FROM card_definitions " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertArchivePullOutcomes(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO archive_pull_outcomes " "(organization_id, pull_id, ordinal, card_definition_id, " " card_instance_id, rarity, featured, guarantee, " " rare_misses_after, epic_misses_after, " " legendary_misses_after) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertSelectionVouchers(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO selection_vouchers " "(organization_id, member_id, milestone_pull_count) " "VALUES ($1, $2, $3) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances3(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT definition_id::text AS definition_id " "FROM card_instances WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions8(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, edition, name, direct_price_xp, " "purchasable, achievement_only FROM card_definitions " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances4(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT i.id::text AS id, i.destroyed_at, i.locked, " "d.name, d.rarity, d.fragment_yield, d.tradable, " "d.achievement_only " "FROM card_instances i JOIN card_definitions d " " ON d.id = i.definition_id " "WHERE i.id = $1 AND i.organization_id = $2 " "AND i.owner_member_id = $3 FOR UPDATE OF i";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertFragmentEvents(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO fragment_events " "(organization_id, member_id, delta, kind, " " reference_type, reference_id) " "VALUES ($1, $2, $3, 'DISMANTLE', 'CARD_INSTANCE', $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardInstances(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_instances SET destroyed_at = now() " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstanceEvents2(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO card_instance_events " "(organization_id, instance_id, event_type, " " actor_member_id, note) " "VALUES ($1, $2, 'DISMANTLED', $3, $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectFragmentBalances(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT COALESCE(fragments, 0) AS fragments " "FROM fragment_balances WHERE organization_id = $1 " "AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances5(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT definition_id::text AS definition_id " "FROM card_instances WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions9(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, edition, name, craft_fragments, " "craft_xp, achievement_only FROM card_definitions " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectFragmentBalances2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT COALESCE(fragments, 0) AS fragments " "FROM fragment_balances WHERE organization_id = $1 " "AND member_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertFragmentEvents2(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO fragment_events " "(organization_id, member_id, delta, kind, reference_type, " " reference_id) " "VALUES ($1, $2, $3, 'CRAFT', 'CARD_DEFINITION', $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSelectionVouchers2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, milestone_pull_count, " + infrastructure::sqlUtc("issued_at") + " AS issued_at, " + infrastructure::sqlUtc("redeemed_at") + " AS redeemed_at FROM selection_vouchers " "WHERE organization_id = $1 AND member_id = $2 " "ORDER BY issued_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances6(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT definition_id::text AS definition_id, " " acquisition_reference::text AS voucher_id " "FROM card_instances WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSelectionVouchers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, redeemed_at FROM selection_vouchers " "WHERE id = $1 AND organization_id = $2 AND member_id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions10(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, edition, name FROM card_definitions " "WHERE id = $1 AND NOT achievement_only AND pool_eligible";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateSelectionVouchers(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE selection_vouchers SET redeemed_at = now(), " "redeemed_instance_id = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT i.id::text AS id, i.treatment, i.destroyed_at, " "i.locked FROM card_instances i WHERE i.id = $1 " "AND i.organization_id = $2 AND i.owner_member_id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardInstances2(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_instances SET treatment = $2, inscription = $3 " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstanceEvents3(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO card_instance_events " "(organization_id, instance_id, event_type, actor_member_id, " " note) VALUES ($1, $2, 'CUSTOMIZED', $3, $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions11(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM card_definitions WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertWishlists(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO wishlists " "(organization_id, member_id, card_definition_id) " "VALUES ($1, $2, $3) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteWishlists(const Db& db, Args&&... args)
    {
        static const std::string sql = "DELETE FROM wishlists WHERE organization_id = $1 " "AND member_id = $2 AND card_definition_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectScratchEntitlements2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, s.week_start::text, s.status, " "s.outcome_type, s.outcome_xp, s.outcome_fragments, " "s.outcome_treatment, " + infrastructure::sqlUtc("s.revealed_at") + " AS revealed_at, " + infrastructure::sqlUtc("s.created_at") + " AS created_at, " "(s.outcome_instance_id IS NOT NULL) AS has_instance " "FROM scratch_entitlements s " "WHERE s.organization_id = $1 AND s.member_id = $2 " "ORDER BY s.week_start DESC LIMIT 12";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectScratchEntitlements3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status, week_start::text, " "outcome_type, outcome_xp, outcome_fragments, " "outcome_treatment, outcome_instance_id::text, " + infrastructure::sqlUtc("revealed_at") + " AS revealed_at FROM scratch_entitlements " "WHERE id = $1 AND organization_id = $2 AND member_id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertFragmentEvents3(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO fragment_events " "(organization_id, member_id, delta, kind, " " reference_type, reference_id) " "VALUES ($1, $2, $3, 'SCRATCH', 'SCRATCH_ENTITLEMENT', $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions12(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT count(*) AS total FROM card_definitions " "WHERE pool_eligible AND rarity = 'COMMON'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions13(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, edition FROM card_definitions " "WHERE pool_eligible AND rarity = 'COMMON' " "ORDER BY code LIMIT 1 OFFSET $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberDecorations2(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO member_decorations " "(organization_id, member_id, code, label, source) " "VALUES ($1, $2, 'SCRATCH_DECORATION', " "'Scratch-card decoration', 'SCRATCH') " "ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions14(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, edition FROM card_definitions " "WHERE achievement_only AND code LIKE 'comm-%' " "ORDER BY random() LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateScratchEntitlements(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE scratch_entitlements SET status = 'REVEALED', " "outcome_type = $2, outcome_xp = $3, outcome_fragments = $4, " "outcome_treatment = $5, outcome_instance_id = " "NULLIF($6, '')::uuid, revealed_at = now() WHERE id = $1 " "RETURNING " + infrastructure::sqlUtc("revealed_at") + " AS revealed_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAchievements2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.code, a.name, a.description, a.category, a.auto_type, " "a.threshold, a.card_code, d.name AS card_name, d.rarity AS card_rarity, " "ma.awarded_at IS NOT NULL AS awarded, ma.evidence " "FROM achievements a " "LEFT JOIN card_definitions d ON d.code = a.card_code " "LEFT JOIN member_achievements ma ON ma.code = a.code " " AND ma.organization_id = $1 AND ma.member_id = $2 " "WHERE a.active ORDER BY awarded DESC, a.category, a.name";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM members " "WHERE organization_id = $1 AND lower(username) = lower($2) " "AND is_system = false";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAchievements3(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT code, name FROM achievements WHERE code = $1 " "AND active";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows browseCards(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT " + cardColumns() +
            ", (SELECT count(*) FROM card_instances i "
            "   WHERE i.definition_id = d.id AND i.organization_id = $6 "
            "   AND i.owner_member_id = $7 AND i.destroyed_at IS NULL) "
            "   AS owned_count, "
            "EXISTS (SELECT 1 FROM wishlists w WHERE w.card_definition_id = d.id "
            "  AND w.organization_id = $6 AND w.member_id = $7) AS wishlisted " +
            cardFrom() + cardFilter() +
            " ORDER BY c.sort_order, d.rarity, d.name "
            "LIMIT $8::int OFFSET $9::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows countCards(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT count(*) AS total FROM card_definitions d "
            "JOIN archive_collections c ON c.id = d.collection_id " +
            cardFilter();
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string cardFilter()
    {
        return " WHERE ($1 = '' OR c.code = $1) "
               " AND ($2 = '' OR d.rarity = $2) "
               " AND ($3 = '' OR d.name ILIKE '%' || $3 || '%' "
               "      OR d.knowledge_entry ILIKE '%' || $3 || '%') "
               " AND ($4 = 'all' OR ($4 = 'owned' AND EXISTS ("
               "   SELECT 1 FROM card_instances i WHERE i.definition_id = d.id "
               "   AND i.organization_id = $6 AND i.owner_member_id = $7 "
               "   AND i.destroyed_at IS NULL)) OR ($4 = 'missing' AND NOT EXISTS ("
               "   SELECT 1 FROM card_instances i WHERE i.definition_id = d.id "
               "   AND i.organization_id = $6 AND i.owner_member_id = $7 "
               "   AND i.destroyed_at IS NULL))) "
               " AND ($5 = 'all' "
               "   OR ($5 = 'ordinary' AND d.pool_eligible) "
               "   OR ($5 = 'achievement' AND d.achievement_only) "
               "   OR ($5 = 'commemorative' AND d.code LIKE 'comm-%')) ";
    }


    static std::string instanceSelect()
    {
        return "SELECT i.id::text AS instance_id, i.treatment, i.inscription, "
               "i.acquired_via, i.locked, " +
               infrastructure::sqlUtc("i.acquired_at") + " AS acquired_at, " + infrastructure::sqlUtc("i.destroyed_at") +
               " AS destroyed_at, " +
               "i.definition_id::text AS definition_id, "
               "d.id::text AS id, d.code, d.name, d.rarity, d.series, d.category, "
               "d.flavor_text, d.knowledge_entry, d.illustrator, d.edition, "
               "d.art_style, d.accent_color, d.featured, d.pool_eligible, "
               "d.tradable, d.purchasable, d.achievement_only, d.creator_edition, "
               "d.print_eligible, d.physical_enabled, d.direct_price_xp, "
               "d.fragment_yield, d.craft_fragments, d.craft_xp, d.content_version, " +
               infrastructure::sqlUtc("d.published_at") +
               " AS published_at, c.id::text AS collection_id, "
               "c.code AS collection_code, c.name AS collection_name "
               "FROM card_instances i "
               "JOIN card_definitions d ON d.id = i.definition_id "
               "JOIN archive_collections c ON c.id = d.collection_id ";
    }

    static std::string cardFrom()
    {
        return " FROM card_definitions d "
               "JOIN archive_collections c ON c.id = d.collection_id ";
    }

    static std::string cardColumns()
    {
        return "d.id::text AS id, d.code, d.name, d.rarity, d.series, "
               "d.category, d.flavor_text, d.knowledge_entry, d.illustrator, "
               "d.edition, d.art_style, d.accent_color, d.featured, "
               "d.pool_eligible, d.tradable, d.purchasable, d.achievement_only, "
               "d.creator_edition, d.print_eligible, d.physical_enabled, "
               "d.direct_price_xp, d.fragment_yield, d.craft_fragments, d.craft_xp, "
               "d.content_version, " +
               infrastructure::sqlUtc("d.published_at") +
               " AS published_at, c.id::text AS collection_id, "
               "c.code AS collection_code, c.name AS collection_name";
    }

};

}  // namespace dcms::infrastructure::repositories
