#include "application/report/AuditSnapshotService.h"

#include <drogon/drogon.h>
#include <drogon/orm/DbClient.h>
#include <sodium.h>

#include <cstdlib>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/auth/AuthContext.h"
#include "domain/common/Serialization.h"
#include "infrastructure/configuration/Config.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

std::string env(const char* name, const std::string& fallback)
{
    const char* value = std::getenv(name);
    return value != nullptr && *value != '\0' ? std::string(value) : fallback;
}

std::vector<unsigned char> hexBytes(const std::string& hex)
{
    std::vector<unsigned char> bytes;
    bytes.reserve(hex.size() / 2);
    for (std::size_t index = 0; index + 1 < hex.size(); index += 2)
        bytes.push_back(static_cast<unsigned char>(
            std::stoi(hex.substr(index, 2), nullptr, 16)));
    return bytes;
}

std::string signingSeedHex()
{
    // A dedicated key can be supplied so signing is not tied to MFA
    // encryption. The derived default keeps existing deployments working.
    const std::string& configured =
        infrastructure::runtimeConfig().auditSigningKeyHex;
    if (configured.size() == 64)
        return configured;
    return infrastructure::sha256Hex(
        "dcms-audit-snapshot:" +
        infrastructure::runtimeConfig().mfaKeyHex);
}

void deriveKeypair(std::string& publicKeyHex)
{
    const auto seed = hexBytes(signingSeedHex());
    if (seed.size() != crypto_sign_SEEDBYTES)
        throw std::runtime_error("audit snapshot seed length is invalid");
    unsigned char publicBytes[crypto_sign_PUBLICKEYBYTES];
    unsigned char secretBytes[crypto_sign_SECRETKEYBYTES];
    crypto_sign_seed_keypair(publicBytes, secretBytes, seed.data());
    char publicHex[crypto_sign_PUBLICKEYBYTES * 2 + 1];
    sodium_bin2hex(publicHex, sizeof(publicHex), publicBytes, sizeof(publicBytes));
    publicKeyHex = publicHex;
}

std::string signMessage(const std::string& message, std::string& publicKey)
{
    const auto seed = hexBytes(signingSeedHex());
    if (seed.size() != crypto_sign_SEEDBYTES)
        throw std::runtime_error("audit snapshot seed length is invalid");

    unsigned char publicBytes[crypto_sign_PUBLICKEYBYTES];
    unsigned char secretBytes[crypto_sign_SECRETKEYBYTES];
    crypto_sign_seed_keypair(publicBytes, secretBytes, seed.data());

    unsigned char signature[crypto_sign_BYTES];
    unsigned long long signatureLength = 0;
    if (crypto_sign_detached(signature,
                             &signatureLength,
                             reinterpret_cast<const unsigned char*>(
                                 message.data()),
                             message.size(),
                             secretBytes) != 0)
        throw std::runtime_error("audit snapshot signing failed");

    char publicHex[crypto_sign_PUBLICKEYBYTES * 2 + 1];
    char signatureHex[crypto_sign_BYTES * 2 + 1];
    sodium_bin2hex(publicHex, sizeof(publicHex), publicBytes, sizeof(publicBytes));
    sodium_bin2hex(signatureHex, sizeof(signatureHex), signature, signatureLength);
    publicKey = publicHex;
    return signatureHex;
}

std::string anchorRecord(const Json::Value& record)
{
    const std::string path = env("DCMS_AUDIT_ANCHOR_FILE", "");
    if (path.empty())
        return "";
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    std::ofstream stream(path, std::ios::app);
    if (!stream)
        return "";
    stream << Json::writeString(builder, record) << '\n';
    stream.flush();
    return path;
}

Json::Value createForOrganization(const std::string& organizationId,
                                  const std::optional<std::string>& actorId)
{
    return infrastructure::inTransaction(
        [&](drogon::orm::Transaction& transaction) {
            auto head = transaction.execSqlSync(
                "SELECT last_seq, last_hash FROM audit_heads "
                "WHERE organization_id = $1 FOR UPDATE",
                organizationId);
            if (head.empty())
                throw web::ApiError(409,
                                    "AUDIT_HEAD_MISSING",
                                    "The audit chain has no head");
            const auto seq = head[0]["last_seq"].as<long long>();
            const std::string headHash =
                head[0]["last_hash"].as<std::string>();
            const std::string createdAt = utcNowIso();
            const std::string message = organizationId + "|" +
                                        std::to_string(seq) + "|" + headHash +
                                        "|" + createdAt;
            std::string publicKey;
            const std::string signature = signMessage(message, publicKey);

            Json::Value anchorRecordValue;
            anchorRecordValue["organization_id"] = organizationId;
            anchorRecordValue["through_seq"] = static_cast<Json::Int64>(seq);
            anchorRecordValue["head_hash"] = headHash;
            anchorRecordValue["message"] = message;
            anchorRecordValue["signature"] = signature;
            anchorRecordValue["public_key"] = publicKey;
            anchorRecordValue["created_at"] = createdAt;
            // The anchor is written before the insert because the row is
            // append-only and can never be updated afterwards.
            const std::string anchor = anchorRecord(anchorRecordValue);

            auto inserted = transaction.execSqlSync(
                "INSERT INTO audit_snapshots "
                "(organization_id, through_seq, head_hash, message, signature, "
                " public_key, created_by, anchor, created_at) "
                "VALUES ($1, $2, $3, $4, $5, $6, NULLIF($7, '')::uuid, "
                "        NULLIF($8, ''), $9::timestamptz) "
                "ON CONFLICT (organization_id, through_seq) DO NOTHING "
                "RETURNING id::text",
                organizationId,
                seq,
                headHash,
                message,
                signature,
                publicKey,
                actorId.value_or(""),
                anchor,
                createdAt);
            if (inserted.empty())
                throw web::ApiError(
                    409,
                    "SNAPSHOT_ALREADY_EXISTS",
                    "A snapshot already exists for this audit head");

            Json::Value record;
            record["id"] = inserted[0]["id"].as<std::string>();
            record["organization_id"] = organizationId;
            record["through_seq"] = static_cast<Json::Int64>(seq);
            record["head_hash"] = headHash;
            record["message"] = message;
            record["signature"] = signature;
            record["public_key"] = publicKey;
            record["created_at"] = createdAt;
            record["anchor"] = anchor;
            return record;
        });
}

Json::Value snapshotJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["through_seq"] =
        static_cast<Json::Int64>(row["through_seq"].as<long long>());
    item["head_hash"] = row["head_hash"].as<std::string>();
    item["message"] = row["message"].as<std::string>();
    item["signature"] = row["signature"].as<std::string>();
    item["public_key"] = row["public_key"].as<std::string>();
    item["anchor"] = row["anchor"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

void requireSnapshotRole(const AuthContext& context)
{
    web::requireAnyRole(context,
                        {"AUDITOR", "EVALUATOR", "DMC_MEMBER", "ADMIN"});
}

}  // namespace

Json::Value createAuditSnapshot(const AuthContext& context)
{
    web::requireVerifiedMfa(context);
    requireSnapshotRole(context);
    return createForOrganization(context.member.organizationId,
                                 context.member.id);
}

Json::Value listAuditSnapshots(const AuthContext& context, int limit)
{
    requireSnapshotRole(context);
    auto rows = infrastructure::Database::client()->execSqlSync(
        "SELECT id::text AS id, through_seq, head_hash, message, signature, "
        "       public_key, anchor, " +
            web::sqlUtc("created_at") +
            " AS created_at FROM audit_snapshots "
            "WHERE organization_id = $1 ORDER BY through_seq DESC "
            "LIMIT $2::int",
        context.member.organizationId,
        limit);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(snapshotJson(row));
    Json::Value response;
    response["items"] = items;
    return response;
}

Json::Value verifyAuditSnapshot(const AuthContext& context,
                                const std::string& snapshotId)
{
    requireSnapshotRole(context);
    auto rows = infrastructure::Database::client()->execSqlSync(
        "SELECT id::text AS id, organization_id::text AS organization_id, "
        "       through_seq, head_hash, message, signature, "
        "       public_key, anchor, " +
            web::sqlUtc("created_at") +
            " AS created_at FROM audit_snapshots "
            "WHERE id = $1 AND organization_id = $2",
        snapshotId,
        context.member.organizationId);
    if (rows.empty())
        throw web::ApiError(404, "NOT_FOUND", "Snapshot not found");

    const auto publicKey = hexBytes(rows[0]["public_key"].as<std::string>());
    const auto signature = hexBytes(rows[0]["signature"].as<std::string>());
    const std::string message = rows[0]["message"].as<std::string>();

    std::string expectedPublicKey;
    deriveKeypair(expectedPublicKey);
    const std::string expectedMessage =
        rows[0]["organization_id"].as<std::string>() + "|" +
        std::to_string(rows[0]["through_seq"].as<long long>()) + "|" +
        rows[0]["head_hash"].as<std::string>() + "|" +
        rows[0]["created_at"].as<std::string>();

    const bool signedByThisDeployment =
        expectedPublicKey == rows[0]["public_key"].as<std::string>();
    const bool messageIntact = expectedMessage == message;
    const bool valid =
        publicKey.size() == crypto_sign_PUBLICKEYBYTES &&
        signature.size() == crypto_sign_BYTES &&
        crypto_sign_verify_detached(
            signature.data(),
            reinterpret_cast<const unsigned char*>(message.data()),
            message.size(),
            publicKey.data()) == 0;

    Json::Value report = snapshotJson(rows[0]);
    report["signature_valid"] = valid;
    report["signed_by_this_deployment"] = signedByThisDeployment;
    report["message_intact"] = messageIntact;
    report["valid"] = valid && signedByThisDeployment && messageIntact;
    return report;
}

void createDueAuditSnapshots()
{
    const int hours = std::stoi(env("DCMS_AUDIT_SNAPSHOT_HOURS", "24"));
    if (hours <= 0)
        return;
    auto organizations = infrastructure::Database::client()->execSqlSync(
        "SELECT o.id::text AS id FROM organizations o "
        "WHERE NOT EXISTS ("
        "  SELECT 1 FROM audit_snapshots s "
        "  WHERE s.organization_id = o.id "
        "    AND s.created_at > now() - ($1 || ' hours')::interval"
        ") ORDER BY o.id",
        hours);
    for (const auto& row : organizations)
    {
        try
        {
            createForOrganization(row["id"].as<std::string>(), std::nullopt);
        }
        catch (const std::exception& error)
        {
            LOG_WARN << "audit snapshot failed for "
                     << row["id"].as<std::string>() << ": " << error.what();
        }
    }
}

}  // namespace dcms::application
