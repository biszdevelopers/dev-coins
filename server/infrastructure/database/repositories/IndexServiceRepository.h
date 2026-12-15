#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class IndexServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexBaskets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, version, name, active, " + infrastructure::sqlUtc("effective_from") + " AS effective_from FROM index_baskets " "WHERE organization_id = $1 AND active " "ORDER BY version DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexBasketItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT i.market_id::text AS market_id, m.title AS market_title, " " m.category, i.weight_bps, i.reference_usd_cents " "FROM index_basket_items i JOIN markets m ON m.id = i.market_id " "WHERE i.basket_id = $1 ORDER BY m.category, m.title";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT index_window_days FROM organization_settings " "WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, slug, name, deployment_profile " "FROM organizations WHERE slug = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, slug, name, deployment_profile " "FROM organizations ORDER BY created_at ASC LIMIT 2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, " + infrastructure::sqlUtc("computed_at") + " AS computed_at, observation_count, category_count, member_count, " " stale, dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, " " fisher_index_bps, vwap_minor::text AS vwap_minor, " " twap_minor::text AS twap_minor, details::text AS details " "FROM index_snapshots WHERE organization_id = $1 AND basket_id = $2 " "ORDER BY computed_at DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexObservations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT SUM(CASE WHEN included THEN 1 ELSE 0 END) AS included_count, " " SUM(CASE WHEN NOT included THEN 1 ELSE 0 END) AS excluded_count " "FROM index_observations WHERE organization_id = $1 " "AND basket_id = $2 " "AND observed_at >= now() - make_interval(days => $3::int)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexObservations2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT exclusion_reason, COUNT(*) AS count FROM index_observations " "WHERE organization_id = $1 AND basket_id = $2 " "AND observed_at >= now() - make_interval(days => $3::int) " "AND NOT included GROUP BY exclusion_reason";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexObservations3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT t.market_id::text AS market_id, " " m.title AS market_title, m.category, o.usd_value_cents, " " o.dc_price_minor, o.ratio::text AS ratio, o.weight_bps, " " o.included, o.exclusion_reason, " + infrastructure::sqlUtc("o.observed_at") + " AS observed_at " "FROM index_observations o " "JOIN trades t ON t.id = o.trade_id " "JOIN index_basket_items i ON i.market_id = t.market_id " "AND i.basket_id = o.basket_id " "JOIN markets m ON m.id = i.market_id " "WHERE o.organization_id = $1 AND o.basket_id = $2 " "AND o.observed_at >= now() - make_interval(days => $3::int) " "ORDER BY o.observed_at DESC LIMIT $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, b.version AS basket_version, " + infrastructure::sqlUtc("s.computed_at") + " AS computed_at, s.observation_count, s.category_count, " " s.member_count, s.stale, " " s.dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, " " s.fisher_index_bps, s.vwap_minor::text AS vwap_minor, " " s.twap_minor::text AS twap_minor " "FROM index_snapshots s " "JOIN index_baskets b ON b.id = s.basket_id " "WHERE s.organization_id = $1 " "ORDER BY s.computed_at DESC LIMIT $2::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexBaskets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, version, name, active, " + infrastructure::sqlUtc("effective_from") + " AS effective_from FROM index_baskets " "WHERE organization_id = $1 ORDER BY version DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexBaskets3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT b.id::text AS basket_id, i.market_id::text AS market_id, " " m.title AS market_title, m.category, i.weight_bps, " " i.reference_usd_cents " "FROM index_baskets b " "JOIN index_basket_items i ON i.basket_id = b.id " "JOIN markets m ON m.id = i.market_id " "WHERE b.organization_id = $1 ORDER BY b.version DESC, m.title";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id FROM organizations WHERE id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexBaskets4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(MAX(version), 0) + 1 AS version " "FROM index_baskets WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMarkets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT title, category, reference_usd_cents, active " "FROM markets WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateIndexBaskets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE index_baskets SET active = false " "WHERE organization_id = $1 AND active";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIndexBaskets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO index_baskets " "(organization_id, version, name, active, created_by) " "VALUES ($1, $2, $3, true, $4) " "RETURNING id::text AS id, " + infrastructure::sqlUtc("effective_from") + " AS effective_from";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIndexBasketItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO index_basket_items " "(basket_id, market_id, weight_bps, reference_usd_cents) " "VALUES ($1, $2, $3, $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexBaskets5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, version, name FROM index_baskets " "WHERE organization_id = $1 AND active " "ORDER BY version DESC LIMIT 1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT index_window_days, index_min_trades, " " index_min_categories, index_min_members " "FROM organization_settings WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexBasketItems2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT i.market_id::text AS market_id, m.title AS market_title, " " m.category, i.weight_bps, i.reference_usd_cents " "FROM index_basket_items i " "JOIN markets m ON m.id = i.market_id " "WHERE i.basket_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectNow(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT extract(epoch FROM now())::double precision AS epoch";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectT(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT t.id::text AS trade_id, t.market_id::text AS market_id, " " t.buyer_id::text AS buyer_id, " " t.seller_id::text AS seller_id, t.price, t.quantity, " " i.reference_usd_cents, i.weight_bps, " " m.title AS market_title, m.category, " " extract(epoch FROM t.created_at)::double precision " " AS traded_epoch " "FROM trades t " "JOIN index_basket_items i ON i.basket_id = $2 " "AND i.market_id = t.market_id " "JOIN markets m ON m.id = t.market_id " "WHERE t.organization_id = $1 AND t.price > 0 " "AND t.quantity > 0 " "AND t.created_at >= now() - make_interval(days => $3::int) " "ORDER BY t.created_at ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIndexObservations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO index_observations " "(organization_id, basket_id, trade_id, usd_value_cents, " " dc_price_minor, ratio, weight_bps, included, " " exclusion_reason, observed_at) " "VALUES ($1, $2, $3, $4, $5, $6::numeric, $7, $8, $9, " " to_timestamp($10::double precision)) " "ON CONFLICT (basket_id, trade_id) DO UPDATE SET " "usd_value_cents = EXCLUDED.usd_value_cents, " "dc_price_minor = EXCLUDED.dc_price_minor, " "ratio = EXCLUDED.ratio, " "weight_bps = EXCLUDED.weight_bps, " "included = EXCLUDED.included, " "exclusion_reason = EXCLUDED.exclusion_reason, " "observed_at = EXCLUDED.observed_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, " " dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, " " fisher_index_bps, vwap_minor::text AS vwap_minor, " " twap_minor::text AS twap_minor, details::text AS details " "FROM index_snapshots WHERE organization_id = $1 " "AND basket_id = $2 AND stale = false " "ORDER BY computed_at DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO index_snapshots " "(organization_id, basket_id, observation_count, " " category_count, member_count, stale, " " dcpi_usd_cents_per_dc, fisher_index_bps, vwap_minor, " " twap_minor, details) " "VALUES ($1, $2, $3, $4, $5, true, " " NULLIF($6, '')::numeric, NULLIF($7, 0), " " NULLIF($8, '')::numeric, NULLIF($9, '')::numeric, " " $10::jsonb) " "RETURNING id::text AS id, " + infrastructure::sqlUtc("computed_at") + " AS computed_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, details::text AS details " "FROM index_snapshots WHERE organization_id = $1 " "AND basket_id = $2 ORDER BY computed_at DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIndexSnapshots2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO index_snapshots " "(organization_id, basket_id, observation_count, " " category_count, member_count, stale, dcpi_usd_cents_per_dc, " " fisher_index_bps, vwap_minor, twap_minor, details) " "VALUES ($1, $2, $3, $4, $5, false, $6::numeric, $7, " " $8::numeric, $9::numeric, $10::jsonb) " "RETURNING id::text AS id, " + infrastructure::sqlUtc("computed_at") + " AS computed_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
