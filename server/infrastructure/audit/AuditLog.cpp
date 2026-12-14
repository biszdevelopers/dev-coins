#include "infrastructure/audit/AuditLog.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>

#include "domain/common/Serialization.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "infrastructure/database/repositories/AuditLogRepository.h"

namespace dcms::infrastructure {
namespace {

const char* kGenesisHash =
    "0000000000000000000000000000000000000000000000000000000000000000";

struct ChainCursor
{
    long long checkedThrough{0};
    std::string hash{kGenesisHash};
};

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

void appendAuditEvent(infrastructure::Transaction& transaction,
                      const std::string& organizationId,
                      const std::string& actorMemberId,
                      const std::string& eventType,
                      const std::string& referenceType,
                      const std::string& referenceId,
                      const Json::Value& payload)
{
    auto head = infrastructure::repositories::AuditLogRepository::selectAuditHeads(transaction, organizationId);

    long long lastSeq = 0;
    std::string lastHash = kGenesisHash;
    if (head.empty())
    {
        infrastructure::repositories::AuditLogRepository::insertAuditHeads(transaction, organizationId, std::string(kGenesisHash));
        head = infrastructure::repositories::AuditLogRepository::selectAuditHeads2(transaction, organizationId);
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

    infrastructure::repositories::AuditLogRepository::insertAuditEvents(transaction, organizationId, seq, actorMemberId, eventType, referenceType, referenceId, payloadText, payloadText, createdAt, lastHash, hash, createdAt);

    infrastructure::repositories::AuditLogRepository::updateAuditHeads(transaction, organizationId, seq, hash);

    infrastructure::repositories::AuditLogRepository::insertOutboxEvents(transaction, organizationId, "audit." + eventType, payloadText);
}

Json::Value verifyAuditChain(const std::string& organizationId, int limit)
{
    if (limit <= 0)
        limit = 1000;
    if (limit > 10000)
        limit = 10000;

    // Verification advances a per-process cursor instead of loading the whole
    // history. A large chain is therefore checked in bounded slices and can
    // never be reported valid before the cursor reaches the recorded head.
    static std::mutex cursorMutex;
    static std::map<std::string, ChainCursor> cursors;
    std::lock_guard<std::mutex> lock(cursorMutex);
    ChainCursor& cursor = cursors[organizationId];

    auto headRows = infrastructure::repositories::AuditLogRepository::selectAuditHeads3(Database::client(), organizationId);
    long long headSeq = 0;
    std::string headHash = kGenesisHash;
    if (!headRows.empty())
    {
        headSeq = headRows[0]["last_seq"].as<long long>();
        headHash = headRows[0]["last_hash"].as<std::string>();
    }

    Json::Value report;
    report["organization_id"] = organizationId;
    report["head_seq"] = static_cast<Json::Int64>(headSeq);

    if (cursor.checkedThrough > headSeq)
    {
        // The head went backwards: re-verify from the start rather than trust
        // a cursor that no longer describes this chain.
        cursor = ChainCursor{};
    }

    auto result = infrastructure::repositories::AuditLogRepository::selectAuditEvents(Database::client(), organizationId, cursor.checkedThrough + 1, limit);

    std::string expectedPrev = cursor.hash;
    long long expectedSeq = cursor.checkedThrough + 1;
    bool broken = false;
    long long firstInvalid = 0;
    std::size_t checked = 0;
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
        ++checked;
        if (seq != expectedSeq || prev != expectedPrev ||
            computed != storedHash)
        {
            broken = true;
            firstInvalid = seq;
            break;
        }
        expectedPrev = storedHash;
        expectedSeq = seq + 1;
        cursor.checkedThrough = seq;
        cursor.hash = storedHash;
    }

    const bool chainComplete = cursor.checkedThrough == headSeq;
    bool valid = chainComplete && !broken && cursor.hash == headHash;
    if (chainComplete && !broken && cursor.hash != headHash)
    {
        valid = false;
        firstInvalid = headSeq;
    }

    report["checked"] = static_cast<Json::Int64>(checked);
    report["valid"] = valid;
    report["first_invalid_seq"] = broken || (chainComplete && !valid)
        ? Json::Value(static_cast<Json::Int64>(firstInvalid))
        : Json::Value::null;
    report["checked_through_seq"] =
        static_cast<Json::Int64>(cursor.checkedThrough);
    report["chain_complete"] = chainComplete;
    report["remaining"] =
        static_cast<Json::Int64>(std::max(0LL, headSeq - cursor.checkedThrough));
    if (broken)
        report["verification_note"] = "The audit chain is not intact";
    else if (!chainComplete)
        report["verification_note"] =
            "Chain verification is partial; request the endpoint again to "
            "continue from checked_through_seq";
    return report;
}

}  // namespace dcms::infrastructure
