#include "infrastructure/audit/AuditLog.h"

#include <drogon/orm/DbClient.h>

#include <stdexcept>

#include "domain/common/Serialization.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"

namespace dcms::infrastructure {
namespace {

const char* kGenesisHash =
    "0000000000000000000000000000000000000000000000000000000000000000";

std::string computeHash(const std::string& prevHash,
                        const std::string& organizationId,
                        long long seq,
                        const std::string& actorId,
                        const std::string& eventType,
                        const std::string& referenceType,
                        const std::string& referenceId,
                        const std::string& createdAt,
                        const std::string& payloadText)
{
    return sha256Hex(prevHash + "|" + organizationId + "|" +
                     std::to_string(seq) + "|" + actorId + "|" + eventType +
                     "|" + referenceType + "|" + referenceId + "|" +
                     createdAt + "|" + payloadText);
}

}  // namespace

void appendAuditEvent(drogon::orm::Transaction& transaction,
                      const std::string& organizationId,
                      const std::string& actorMemberId,
                      const std::string& eventType,
                      const std::string& referenceType,
                      const std::string& referenceId,
                      const Json::Value& payload)
{
    auto head = transaction.execSqlSync(
        "SELECT last_seq, last_hash FROM audit_heads "
        "WHERE organization_id = $1 FOR UPDATE",
        organizationId);

    long long lastSeq = 0;
    std::string lastHash = kGenesisHash;
    if (head.empty())
    {
        transaction.execSqlSync(
            "INSERT INTO audit_heads (organization_id, last_seq, last_hash) "
            "VALUES ($1, 0, $2) ON CONFLICT (organization_id) DO NOTHING",
            organizationId,
            std::string(kGenesisHash));
        head = transaction.execSqlSync(
            "SELECT last_seq, last_hash FROM audit_heads "
            "WHERE organization_id = $1 FOR UPDATE",
            organizationId);
        if (head.empty())
            throw std::runtime_error("audit head could not be created");
    }
    lastSeq = head[0]["last_seq"].as<long long>();
    lastHash = head[0]["last_hash"].as<std::string>();

    const long long seq = lastSeq + 1;
    const std::string createdAt = utcNowIso();
    const std::string payloadText = canonicalJson(payload);
    const std::string hash = computeHash(lastHash,
                                         organizationId,
                                         seq,
                                         actorMemberId,
                                         eventType,
                                         referenceType,
                                         referenceId,
                                         createdAt,
                                         payloadText);

    transaction.execSqlSync(
        "INSERT INTO audit_events "
        "(organization_id, seq, actor_member_id, event_type, reference_type, "
        " reference_id, payload, payload_text, occurred_at_text, prev_hash, "
        " hash, created_at) "
        "VALUES ($1, $2, NULLIF($3, '')::uuid, $4, $5, "
        "        NULLIF($6, '')::uuid, $7::jsonb, $8, $9, $10, $11, $12)",
        organizationId,
        seq,
        actorMemberId,
        eventType,
        referenceType,
        referenceId,
        payloadText,
        payloadText,
        createdAt,
        lastHash,
        hash,
        createdAt);

    transaction.execSqlSync(
        "UPDATE audit_heads SET last_seq = $2, last_hash = $3, "
        "updated_at = now() WHERE organization_id = $1",
        organizationId,
        seq,
        hash);

    transaction.execSqlSync(
        "INSERT INTO outbox_events (organization_id, topic, payload) "
        "VALUES ($1, $2, $3::jsonb)",
        organizationId,
        "audit." + eventType,
        payloadText);
}

Json::Value verifyAuditChain(const std::string& organizationId, int limit)
{
    (void)limit;
    // Verify the full chain, not just the requested page. A partially checked
    // chain must never be reported as valid.
    auto result = Database::client()->execSqlSync(
        "SELECT seq, actor_member_id::text AS actor_id, event_type, "
        "reference_type, reference_id::text AS reference_id, payload_text, "
        "occurred_at_text, prev_hash, hash "
        "FROM audit_events WHERE organization_id = $1 "
        "ORDER BY seq ASC",
        organizationId);

    auto headRows = Database::client()->execSqlSync(
        "SELECT last_seq, last_hash FROM audit_heads WHERE organization_id = $1",
        organizationId);
    long long headSeq = 0;
    std::string headHash = kGenesisHash;
    if (!headRows.empty())
    {
        headSeq = headRows[0]["last_seq"].as<long long>();
        headHash = headRows[0]["last_hash"].as<std::string>();
    }

    Json::Value report;
    report["organization_id"] = organizationId;
    report["checked"] = static_cast<Json::Int64>(result.size());
    report["valid"] = true;
    report["first_invalid_seq"] = Json::Value::null;
    report["head_seq"] = static_cast<Json::Int64>(headSeq);

    std::string expectedPrev = kGenesisHash;
    long long expectedSeq = 1;
    long long checkedThrough = 0;
    for (const auto& row : result)
    {
        const auto seq = row["seq"].as<long long>();
        const std::string prev = row["prev_hash"].as<std::string>();
        const std::string storedHash = row["hash"].as<std::string>();
        const std::string payloadText = row["payload_text"].as<std::string>();
        const std::string createdAt = row["occurred_at_text"].as<std::string>();
        const std::string actor = row["actor_id"].isNull()
            ? "" : row["actor_id"].as<std::string>();
        const std::string refId = row["reference_id"].isNull()
            ? "" : row["reference_id"].as<std::string>();
        const std::string refType = row["reference_type"].as<std::string>();
        const std::string eventType = row["event_type"].as<std::string>();

        const std::string computed = computeHash(prev,
                                                 organizationId,
                                                 seq,
                                                 actor,
                                                 eventType,
                                                 refType,
                                                 refId,
                                                 createdAt,
                                                 payloadText);
        if (seq != expectedSeq || prev != expectedPrev ||
            computed != storedHash)
        {
            report["valid"] = false;
            report["first_invalid_seq"] = static_cast<Json::Int64>(seq);
            break;
        }
        expectedPrev = storedHash;
        ++expectedSeq;
        checkedThrough = seq;
    }

    report["checked_through_seq"] = static_cast<Json::Int64>(checkedThrough);
    report["chain_complete"] = checkedThrough == headSeq;
    if (checkedThrough != headSeq)
    {
        report["valid"] = false;
        report["verification_note"] =
            "Chain verification did not reach the recorded audit head";
    }
    else if (expectedPrev != headHash)
    {
        report["valid"] = false;
        report["first_invalid_seq"] =
            static_cast<Json::Int64>(headSeq);
    }
    return report;
}

}  // namespace dcms::infrastructure
