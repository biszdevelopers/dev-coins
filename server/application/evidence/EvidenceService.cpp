#include "application/evidence/EvidenceService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "application/notification/NotificationService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
const std::regex kIsoTimestampPattern(
    R"(^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])([T ]([01]\d|2[0-3]):[0-5]\d(:[0-5]\d(\.\d{1,9})?)?(Z|[+-]([01]\d|2[0-3]):?[0-5]\d)?)?$)");

const std::set<std::string> kCategories = {
    "SOURCE_CODE", "REPOSITORY", "EXECUTABLE", "DOCUMENT", "IMAGE",
    "VIDEO",       "AUDIO",      "DATA",       "TESTING",  "AI_EVIDENCE",
    "CREATIVE",    "EXTERNAL",   "OTHER"};

const std::set<std::string> kContentTypes = {
    "application/pdf",
    "application/zip",
    "application/json",
    "application/octet-stream",
    "application/x-tar",
    "application/gzip",
    "text/plain",
    "text/markdown",
    "text/csv",
    "image/png",
    "image/jpeg",
    "image/gif",
    "image/webp",
    "video/mp4",
    "video/webm",
    "audio/mpeg",
    "audio/ogg",
    "audio/wav"};

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

std::int64_t envInt(const char* name, std::int64_t fallback)
{
    const char* value = std::getenv(name);
    if (!value || !*value)
        return fallback;
    try
    {
        return std::stoll(value);
    }
    catch (...)
    {
        return fallback;
    }
}

std::filesystem::path rootPath()
{
    const char* configured = std::getenv("DCMS_EVIDENCE_ROOT");
    auto root = std::filesystem::absolute(
        configured && *configured ? configured : "runtime-data");
    std::filesystem::create_directories(root / "objects");
    std::filesystem::create_directories(root / "temporary-uploads");
    std::filesystem::create_directories(root / "quarantine");
    return root;
}

std::filesystem::path uploadDirectory(const std::string& uploadId)
{
    return rootPath() / "temporary-uploads" / uploadId;
}

std::filesystem::path objectPath(const std::string& sha256)
{
    return rootPath() / "objects" / sha256.substr(0, 2) / sha256;
}

std::string sanitizeFilename(const std::string& value)
{
    if (value.find('/') != std::string::npos ||
        value.find('\\') != std::string::npos ||
        value.find("..") != std::string::npos)
        throw web::ApiError(422, "INVALID_FILENAME",
                            "The filename must not contain a path");
    const std::string& name = value;
    if (name.empty() || name == "." || name.size() > 200)
        throw web::ApiError(422, "INVALID_FILENAME",
                            "A filename of 1-200 characters is required");
    for (unsigned char c : name)
    {
        if (c < 32 || c == 127)
            throw web::ApiError(422, "INVALID_FILENAME",
                                "The filename contains invalid characters");
    }
    return name;
}

std::size_t receivedChunks(const std::filesystem::path& directory)
{
    if (!std::filesystem::exists(directory))
        return 0;
    std::size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(directory))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".chunk")
            ++count;
    }
    return count;
}

void writeFile(const std::filesystem::path& path, const std::string& bytes)
{
    std::filesystem::create_directories(path.parent_path());
    const auto temporary = path.string() + ".part";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output)
            throw std::runtime_error("evidence temporary file could not be opened");
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!output)
            throw std::runtime_error("evidence temporary file could not be written");
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error)
    {
        std::filesystem::remove(path, error);
        std::filesystem::rename(temporary, path, error);
        if (error)
            throw std::runtime_error("evidence chunk could not be stored");
    }
}

std::int64_t tableSize(infrastructure::Transaction& transaction,
                       const std::string& organizationId,
                       const std::string& memberId)
{
    auto rows = transaction.execSqlSync(
        "SELECT COALESCE(SUM(size_bytes), 0) AS total "
        "FROM evidence_items WHERE organization_id = $1 AND uploader_member_id = $2 "
        "AND status <> 'DELETED'",
        organizationId,
        memberId);
    return rows.empty() ? 0 : rows[0]["total"].as<std::int64_t>();
}

bool privileged(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") || context.member.hasRole("AUDITOR");
}

bool reviewer(const AuthContext& context)
{
    return context.member.hasRole("EVALUATOR") ||
           context.member.hasRole("BOUNTY_REVIEWER") || privileged(context);
}

void requireAssociationAccess(infrastructure::Transaction& transaction,
                              const AuthContext& context,
                              const std::string& type,
                              const std::string& id)
{
    if (type == "GENERAL")
        return;
    if (id.empty() || !std::regex_match(id, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD",
                            "association_id must be a UUID");

    if (type == "SUBMISSION")
    {
        auto rows = transaction.execSqlSync(
            "SELECT s.member_id::text AS member_id, b.claimed_by::text AS claimed_by, "
            "       EXISTS (SELECT 1 FROM bounty_team_members t "
            "               WHERE t.bounty_id = b.id AND t.member_id = $3 "
            "               AND t.status = 'ACTIVE') AS is_team "
            "FROM submissions s JOIN bounties b ON b.id = s.bounty_id "
            "WHERE s.id = $1 AND s.organization_id = $2",
            id,
            context.member.organizationId,
            context.member.id);
        if (rows.empty())
            throw web::ApiError(404, "SUBMISSION_NOT_FOUND",
                                "Submission not found");
        const bool allowed =
            rows[0]["member_id"].as<std::string>() == context.member.id ||
            (!rows[0]["claimed_by"].isNull() &&
             rows[0]["claimed_by"].as<std::string>() == context.member.id) ||
            rows[0]["is_team"].as<bool>() || reviewer(context);
        if (!allowed)
            throw web::ApiError(403, "FORBIDDEN",
                                "You may not attach evidence to this submission");
        return;
    }

    if (type == "AI_CLAIM")
    {
        auto rows = transaction.execSqlSync(
            "SELECT member_id::text AS member_id, reviewer_member_id::text AS reviewer_id "
            "FROM ai_claims WHERE id = $1 AND organization_id = $2",
            id,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");
        const bool allowed =
            rows[0]["member_id"].as<std::string>() == context.member.id ||
            (!rows[0]["reviewer_id"].isNull() &&
             rows[0]["reviewer_id"].as<std::string>() == context.member.id) ||
            reviewer(context);
        if (!allowed)
            throw web::ApiError(403, "FORBIDDEN",
                                "You may not attach evidence to this claim");
        return;
    }

    if (type == "COMPLAINT")
    {
        auto rows = transaction.execSqlSync(
            "SELECT member_id::text AS member_id FROM complaints "
            "WHERE id = $1 AND organization_id = $2",
            id,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(404, "COMPLAINT_NOT_FOUND",
                                "Complaint not found");
        if (rows[0]["member_id"].as<std::string>() != context.member.id &&
            !privileged(context))
            throw web::ApiError(403, "FORBIDDEN",
                                "You may not attach evidence to this complaint");
        return;
    }

    if (type == "ATLAS_SUBMISSION")
    {
        auto rows = transaction.execSqlSync(
            "SELECT member_id::text AS member_id FROM atlas_challenge_submissions "
            "WHERE id = $1 AND organization_id = $2",
            id,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(404, "SUBMISSION_NOT_FOUND",
                                "Challenge submission not found");
        if (rows[0]["member_id"].as<std::string>() != context.member.id &&
            !reviewer(context))
            throw web::ApiError(403, "FORBIDDEN",
                                "You may not attach evidence to this submission");
        return;
    }

    if (type == "ASSET_VALUATION")
    {
        if (!context.member.hasRole("DMC_MEMBER") &&
            !context.member.hasRole("ADMIN") &&
            !context.member.hasRole("AUDITOR"))
            throw web::ApiError(403, "FORBIDDEN",
                                "A monetary or audit role is required");
        auto rows = transaction.execSqlSync(
            "SELECT 1 FROM assets WHERE id = $1 AND organization_id = $2",
            id,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(404, "ASSET_NOT_FOUND", "Asset not found");
        return;
    }

    throw web::ApiError(400, "INVALID_FIELD", "Unknown association type");
}

Json::Value itemJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["filename"] = row["filename"].as<std::string>();
    item["content_type"] = row["content_type"].as<std::string>();
    item["category"] = row["category"].as<std::string>();
    item["visibility"] = row["visibility"].as<std::string>();
    item["size_bytes"] = static_cast<Json::Int64>(row["size_bytes"].as<std::int64_t>());
    item["sha256"] = row["sha256"].as<std::string>();
    item["association_type"] = row["association_type"].as<std::string>();
    item["association_id"] = row["association_id"].isNull()
                                 ? Json::Value::null
                                 : Json::Value(row["association_id"].as<std::string>());
    item["status"] = row["status"].as<std::string>();
    item["scan_status"] = row["scan_status"].as<std::string>();
    item["rejection_reason"] = row["rejection_reason"].as<std::string>();
    item["uploader_member_id"] = row["uploader_member_id"].as<std::string>();
    item["uploader_username"] = row["uploader_username"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["reviewed_at"] = row["reviewed_at"].isNull()
                              ? Json::Value::null
                              : Json::Value(row["reviewed_at"].as<std::string>());
    item["download_url"] = "/api/v1/evidence/" + item["id"].asString() + "/download";
    return item;
}

}  // namespace

Json::Value EvidenceService::createUpload(const AuthContext& context,
                                          const Json::Value& body)
{
    const std::string filename =
        sanitizeFilename(web::requireString(body, "filename", 200));
    const std::string contentType =
        lowerCopy(web::requireString(body, "content_type", 100));
    if (kContentTypes.count(contentType) == 0)
        throw web::ApiError(422, "UNSUPPORTED_FILE_TYPE",
                            "This content type is not allowed");
    const std::string category =
        upperCopy(web::optionalString(body, "category", "OTHER"));
    if (kCategories.count(category) == 0)
        throw web::ApiError(422, "INVALID_FIELD", "Unknown evidence category");
    std::string visibility =
        upperCopy(web::optionalString(body, "visibility", "PRIVATE"));
    if (visibility != "PRIVATE" && visibility != "REVIEWERS" &&
        visibility != "ORGANIZATION")
        throw web::ApiError(422, "INVALID_FIELD", "Unknown visibility");
    if (category == "AI_EVIDENCE")
        visibility = "PRIVATE";

    const std::string associationType =
        upperCopy(web::optionalString(body, "association_type", "GENERAL"));
    const std::string associationId =
        web::optionalString(body, "association_id", "");

    const std::int64_t expectedSize =
        web::requireInt64(body, "expected_size", 1);
    const std::int64_t maximum =
        std::min<std::int64_t>(envInt("DCMS_EVIDENCE_MAX_BYTES", 20 * 1024 * 1024),
                               100LL * 1024 * 1024);
    if (expectedSize > maximum)
        throw web::ApiError(413, "EVIDENCE_TOO_LARGE",
                            "The file exceeds the configured evidence limit");
    std::int64_t chunkSize = web::optionalInt64(body, "chunk_size", 524288);
    chunkSize = std::max<std::int64_t>(65536, std::min<std::int64_t>(chunkSize, 900000));
    const std::int64_t totalChunks =
        (expectedSize + chunkSize - 1) / chunkSize;
    if (totalChunks > 2000)
        throw web::ApiError(422, "INVALID_FIELD", "Too many upload chunks");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            requireAssociationAccess(transaction, context, associationType, associationId);

            const std::int64_t used = tableSize(transaction,
                                                context.member.organizationId,
                                                context.member.id);
            if (used + expectedSize > 500LL * 1024 * 1024)
                throw web::ApiError(413, "MEMBER_QUOTA_EXCEEDED",
                                    "The member evidence quota would be exceeded");
            auto organizationUse = transaction.execSqlSync(
                "SELECT COALESCE(SUM(size_bytes), 0) AS total FROM evidence_items "
                "WHERE organization_id = $1 AND status <> 'DELETED'",
                context.member.organizationId);
            const std::int64_t organizationUsed =
                organizationUse.empty() ? 0
                                        : organizationUse[0]["total"].as<std::int64_t>();
            if (organizationUsed + expectedSize > 5LL * 1024 * 1024 * 1024)
                throw web::ApiError(413, "ORGANIZATION_QUOTA_EXCEEDED",
                                    "The organization evidence quota would be exceeded");
            std::error_code spaceError;
            const auto space = std::filesystem::space(rootPath(), spaceError);
            if (!spaceError && space.available <
                                    static_cast<std::uintmax_t>(expectedSize + 512LL * 1024 * 1024))
                throw web::ApiError(503, "INSUFFICIENT_STORAGE",
                                    "The evidence store does not have enough space");

            auto inserted = transaction.execSqlSync(
                "INSERT INTO evidence_uploads "
                "(organization_id, member_id, filename, content_type, category, "
                " visibility, association_type, association_id, expected_size, "
                " chunk_size, total_chunks) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, NULLIF($8, '')::uuid, "
                "        $9::bigint, $10::int, $11::int) "
                "RETURNING id::text AS id, expires_at",
                context.member.organizationId,
                context.member.id,
                filename,
                contentType,
                category,
                visibility,
                associationType,
                associationId,
                std::to_string(expectedSize),
                static_cast<int>(chunkSize),
                static_cast<int>(totalChunks));
            if (inserted.empty())
                throw web::ApiError(500, "UPLOAD_FAILED",
                                    "Could not create the upload");

            const std::string uploadId = inserted[0]["id"].as<std::string>();
            std::filesystem::create_directories(uploadDirectory(uploadId));

            Json::Value payload;
            payload["upload_id"] = uploadId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "EVIDENCE_UPLOAD_STARTED",
                                             "evidence_upload",
                                             uploadId,
                                             payload);

            Json::Value result;
            result["upload_id"] = uploadId;
            result["filename"] = filename;
            result["chunk_size"] = static_cast<Json::Int64>(chunkSize);
            result["total_chunks"] = static_cast<Json::Int64>(totalChunks);
            result["expires_at"] = inserted[0]["expires_at"].as<std::string>();
            return result;
        });
}

Json::Value EvidenceService::uploadChunk(const AuthContext& context,
                                         const std::string& uploadId,
                                         int index,
                                         const std::string& bytes)
{
    if (!std::regex_match(uploadId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid upload id");
    if (bytes.empty())
        throw web::ApiError(400, "INVALID_FIELD", "chunk is empty");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, member_id::text AS member_id, "
                "       expected_size, chunk_size, total_chunks, status, "
                "       (expires_at <= now()) AS is_expired "
                "FROM evidence_uploads WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                uploadId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "UPLOAD_NOT_FOUND", "Upload not found");
            const auto& row = rows[0];
            if (row["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "This upload belongs to another member");
            if (row["status"].as<std::string>() != "UPLOADING")
                throw web::ApiError(409, "UPLOAD_NOT_ACTIVE",
                                    "The upload is not accepting chunks");
            if (row["is_expired"].as<bool>())
                throw web::ApiError(410, "UPLOAD_EXPIRED", "The upload expired");
            const int total = row["total_chunks"].as<int>();
            if (index < 0 || index >= total)
                throw web::ApiError(422, "INVALID_FIELD", "chunk index is out of range");
            const std::int64_t expectedSize = row["expected_size"].as<std::int64_t>();
            const std::int64_t chunkSize = row["chunk_size"].as<std::int64_t>();
            const std::int64_t remaining =
                expectedSize - static_cast<std::int64_t>(index) * chunkSize;
            const std::int64_t allowed = std::min<std::int64_t>(chunkSize, remaining);
            if (static_cast<std::int64_t>(bytes.size()) > allowed)
                throw web::ApiError(413, "CHUNK_TOO_LARGE",
                                    "The chunk exceeds the declared chunk size");

            const auto directory = uploadDirectory(uploadId);
            std::filesystem::create_directories(directory);
            writeFile(directory / (std::to_string(index) + ".chunk"), bytes);
            const std::size_t received = receivedChunks(directory);
            transaction.execSqlSync(
                "UPDATE evidence_uploads SET received_chunks = $2 WHERE id = $1",
                uploadId,
                static_cast<int>(received));

            Json::Value result;
            result["upload_id"] = uploadId;
            result["received_chunks"] = static_cast<Json::Int64>(received);
            result["total_chunks"] = total;
            return result;
        });
}

Json::Value EvidenceService::completeUpload(const AuthContext& context,
                                            const std::string& uploadId)
{
    if (!std::regex_match(uploadId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid upload id");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, member_id::text AS member_id, filename, "
                "       content_type, category, visibility, association_type, "
                "       association_id::text AS association_id, expected_size, "
                "       chunk_size, total_chunks, status, "
                "       (expires_at <= now()) AS is_expired "
                "FROM evidence_uploads WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                uploadId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "UPLOAD_NOT_FOUND", "Upload not found");
            const auto& row = rows[0];
            if (row["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "This upload belongs to another member");
            if (row["status"].as<std::string>() != "UPLOADING")
                throw web::ApiError(409, "UPLOAD_NOT_ACTIVE",
                                    "The upload is not active");
            if (row["is_expired"].as<bool>())
                throw web::ApiError(410, "UPLOAD_EXPIRED", "The upload expired");

            const auto directory = uploadDirectory(uploadId);
            const int total = row["total_chunks"].as<int>();
            if (receivedChunks(directory) != static_cast<std::size_t>(total))
                throw web::ApiError(409, "UPLOAD_INCOMPLETE",
                                    "Not every chunk has been received");

            const auto assembled = directory / "assembled.bin";
            {
                std::ofstream output(assembled, std::ios::binary | std::ios::trunc);
                if (!output)
                    throw std::runtime_error("assembled evidence could not be opened");
                for (int index = 0; index < total; ++index)
                {
                    std::ifstream input(directory / (std::to_string(index) + ".chunk"),
                                        std::ios::binary);
                    if (!input)
                        throw web::ApiError(409, "UPLOAD_INCOMPLETE",
                                            "A chunk is missing or unreadable");
                    output << input.rdbuf();
                }
                if (!output)
                    throw std::runtime_error("assembled evidence could not be written");
            }
            const auto size = std::filesystem::file_size(assembled);
            if (size != static_cast<std::uintmax_t>(row["expected_size"].as<std::int64_t>()))
                throw web::ApiError(409, "UPLOAD_SIZE_MISMATCH",
                                    "The assembled file does not match the declared size");

            std::string bytes;
            bytes.resize(static_cast<std::size_t>(size));
            {
                std::ifstream input(assembled, std::ios::binary);
                input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                if (!input)
                    throw std::runtime_error("assembled evidence could not be read");
            }
            const std::string sha256 = infrastructure::sha256Hex(bytes);
            const auto object = objectPath(sha256);
            std::filesystem::create_directories(object.parent_path());
            std::error_code error;
            if (!std::filesystem::exists(object))
                std::filesystem::rename(assembled, object, error);
            if (error)
                throw std::runtime_error("evidence object could not be stored");

            auto inserted = transaction.execSqlSync(
                "INSERT INTO evidence_items "
                "(organization_id, uploader_member_id, filename, content_type, "
                " category, visibility, size_bytes, sha256, storage_key, "
                " association_type, association_id) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7::bigint, $8::text, $8::text, $9, "
                "        NULLIF($10, '')::uuid) "
                "RETURNING id::text AS id, created_at",
                context.member.organizationId,
                context.member.id,
                row["filename"].as<std::string>(),
                row["content_type"].as<std::string>(),
                row["category"].as<std::string>(),
                row["visibility"].as<std::string>(),
                std::to_string(row["expected_size"].as<std::int64_t>()),
                sha256,
                row["association_type"].as<std::string>(),
                row["association_id"].isNull()
                    ? std::string()
                    : row["association_id"].as<std::string>());
            if (inserted.empty())
                throw web::ApiError(500, "UPLOAD_FAILED",
                                    "Could not record the evidence");

            transaction.execSqlSync(
                "UPDATE evidence_uploads SET status = 'COMPLETED', "
                "completed_at = now(), received_chunks = $2 WHERE id = $1",
                uploadId,
                total);
            std::filesystem::remove_all(directory, error);

            const std::string evidenceId = inserted[0]["id"].as<std::string>();
            Json::Value payload;
            payload["evidence_id"] = evidenceId;
            payload["sha256"] = sha256;
            payload["size_bytes"] = static_cast<Json::Int64>(
                row["expected_size"].as<std::int64_t>());
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "EVIDENCE_UPLOADED",
                                             "evidence",
                                             evidenceId,
                                             payload);

            Json::Value result;
            result["id"] = evidenceId;
            result["filename"] = row["filename"].as<std::string>();
            result["content_type"] = row["content_type"].as<std::string>();
            result["size_bytes"] = static_cast<Json::Int64>(
                row["expected_size"].as<std::int64_t>());
            result["sha256"] = sha256;
            result["status"] = "QUARANTINED";
            result["scan_status"] = "NOT_SCANNED";
            result["created_at"] = inserted[0]["created_at"].as<std::string>();
            return result;
        });
}

Json::Value EvidenceService::cancelUpload(const AuthContext& context,
                                          const std::string& uploadId)
{
    if (!std::regex_match(uploadId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid upload id");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT member_id::text AS member_id, status FROM evidence_uploads "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                uploadId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "UPLOAD_NOT_FOUND", "Upload not found");
            if (rows[0]["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "This upload belongs to another member");
            if (rows[0]["status"].as<std::string>() == "UPLOADING")
                transaction.execSqlSync(
                    "UPDATE evidence_uploads SET status = 'CANCELLED' WHERE id = $1",
                    uploadId);
            std::error_code error;
            std::filesystem::remove_all(uploadDirectory(uploadId), error);

            Json::Value result;
            result["upload_id"] = uploadId;
            result["status"] = "CANCELLED";
            return result;
        });
}

Json::Value EvidenceService::list(const AuthContext& context,
                                  const std::string& associationType,
                                  const std::string& associationId,
                                  int limit)
{
    const std::string type = upperCopy(associationType);
    if (!type.empty() && type != "GENERAL" && type != "SUBMISSION" &&
        type != "AI_CLAIM" && type != "COMPLAINT" &&
        type != "ASSET_VALUATION" && type != "ATLAS_SUBMISSION")
        throw web::ApiError(400, "INVALID_FIELD", "unknown association type");
    if (!associationId.empty() && !std::regex_match(associationId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "association_id must be a UUID");
    if (type == "GENERAL" && !associationId.empty())
        throw web::ApiError(400, "INVALID_FIELD",
                            "GENERAL evidence has no association id");
    if (!type.empty() && type != "GENERAL" && associationId.empty())
        throw web::ApiError(400, "INVALID_FIELD",
                            "association_id is required for this type");

    const bool canReview = reviewer(context);
    const bool privilegedUser = privileged(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT e.id::text AS id, e.filename, e.content_type, e.category, "
        "       e.visibility, e.size_bytes, e.sha256, e.association_type, "
        "       e.association_id::text AS association_id, e.status, e.scan_status, "
        "       e.rejection_reason, e.uploader_member_id::text AS uploader_member_id, "
        "       m.username AS uploader_username, e.created_at, e.reviewed_at "
        "FROM evidence_items e JOIN members m ON m.id = e.uploader_member_id "
        "WHERE e.organization_id = $1 AND e.status <> 'DELETED' "
        "AND ($2 = '' OR e.association_type = $2) "
        "AND ($3 = '' OR e.association_id = NULLIF($3, '')::uuid) "
        "AND (e.uploader_member_id = $4 OR $5::bool OR "
        "     (e.status = 'VERIFIED' AND "
        "      (e.visibility = 'ORGANIZATION' OR "
        "       (e.visibility = 'REVIEWERS' AND $6::bool))) ) "
        "AND (e.category <> 'AI_EVIDENCE' OR e.uploader_member_id = $4 "
        "     OR $5::bool OR $6::bool) "
        "ORDER BY e.created_at DESC LIMIT $7::int",
        context.member.organizationId,
        type,
        associationId,
        context.member.id,
        privilegedUser,
        canReview,
        std::max(1, std::min(limit, 200)));

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(itemJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

EvidenceService::Download EvidenceService::download(
    const AuthContext& context, const std::string& evidenceId)
{
    if (!std::regex_match(evidenceId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid evidence id");
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT id::text AS id, uploader_member_id::text AS uploader_member_id, "
        "       filename, content_type, category, visibility, status, sha256 "
        "FROM evidence_items WHERE id = $1 AND organization_id = $2 "
        "AND status <> 'DELETED'",
        evidenceId,
        context.member.organizationId);
    if (rows.empty())
        throw web::ApiError(404, "EVIDENCE_NOT_FOUND", "Evidence not found");
    const auto& row = rows[0];
    const bool uploader =
        row["uploader_member_id"].as<std::string>() == context.member.id;
    const bool privilegedUser = privileged(context);
    const std::string status = row["status"].as<std::string>();
    const std::string visibility = row["visibility"].as<std::string>();
    const std::string category = row["category"].as<std::string>();

    bool allowed = uploader || privilegedUser;
    if (!allowed && status == "VERIFIED")
    {
        if (visibility == "ORGANIZATION")
            allowed = true;
        else if (visibility == "REVIEWERS")
            allowed = reviewer(context);
    }
    if (!allowed)
        throw web::ApiError(403, "FORBIDDEN",
                            "You may not download this evidence");
    if (category == "AI_EVIDENCE" && !uploader && !privilegedUser &&
        !context.member.hasRole("EVALUATOR"))
        throw web::ApiError(403, "FORBIDDEN",
                            "This evidence has restricted visibility");

    const auto path = objectPath(row["sha256"].as<std::string>());
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw web::ApiError(404, "EVIDENCE_FILE_MISSING",
                            "The stored evidence file is missing");
    std::string bytes((std::istreambuf_iterator<char>(input)),
                      std::istreambuf_iterator<char>());

    Download result;
    result.filename = row["filename"].as<std::string>();
    result.contentType = row["content_type"].as<std::string>();
    result.bytes = std::move(bytes);
    return result;
}

Json::Value EvidenceService::review(const AuthContext& context,
                                    const std::string& evidenceId,
                                    const Json::Value& body)
{
    if (!privileged(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator or auditor may review evidence");
    if (!std::regex_match(evidenceId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid evidence id");

    const std::string decision = upperCopy(web::requireString(body, "status", 40));
    const std::set<std::string> allowed = {
        "VERIFIED", "INSUFFICIENT", "IRRELEVANT", "DISPUTED", "REJECTED",
        "CLARIFICATION_REQUIRED"};
    if (allowed.count(decision) == 0)
        throw web::ApiError(400, "INVALID_FIELD", "invalid evidence status");
    const std::string reason = web::optionalString(body, "reason", "");
    if (decision != "VERIFIED" && reason.size() < 3)
        throw web::ApiError(422, "REASON_REQUIRED",
                            "A reason is required for this decision");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, uploader_member_id::text AS member_id, "
                "       filename, status FROM evidence_items "
                "WHERE id = $1 AND organization_id = $2 AND status <> 'DELETED' "
                "FOR UPDATE",
                evidenceId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "EVIDENCE_NOT_FOUND",
                                    "Evidence not found");

            const std::string storedReason =
                decision == "VERIFIED" ? std::string() : reason;
            transaction.execSqlSync(
                "UPDATE evidence_items SET status = $2, rejection_reason = $3, "
                "reviewer_id = $4, reviewed_at = now(), "
                "deleted_at = CASE WHEN $2 = 'DELETED' THEN COALESCE(deleted_at, now()) "
                "                  ELSE deleted_at END WHERE id = $1",
                evidenceId,
                decision,
                storedReason,
                context.member.id);

            Json::Value payload;
            payload["evidence_id"] = evidenceId;
            payload["status"] = decision;
            if (!reason.empty())
                payload["reason"] = reason;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "EVIDENCE_REVIEWED",
                                             "evidence",
                                             evidenceId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                rows[0]["member_id"].as<std::string>(),
                "EVIDENCE",
                "Evidence review complete",
                rows[0]["filename"].as<std::string>() + " is now " +
                    lowerCopy(decision) + "." +
                    (reason.empty() ? "" : " " + reason),
                "evidence",
                evidenceId);

            Json::Value result;
            result["id"] = evidenceId;
            result["status"] = decision;
            result["reason"] = reason;
            return result;
        });
}

Json::Value EvidenceService::setRetention(const AuthContext& context,
                                          const std::string& evidenceId,
                                          const Json::Value& body)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may set retention");
    if (!std::regex_match(evidenceId, kIdPattern))
        throw web::ApiError(404, "EVIDENCE_NOT_FOUND", "Evidence not found");
    const bool hasHold = body.isMember("retention_hold");
    if (hasHold && !body["retention_hold"].isBool())
        throw web::ApiError(400, "INVALID_FIELD",
                            "retention_hold must be a boolean");
    const bool hasUntil = body.isMember("retention_until");
    const std::string until =
        hasUntil ? web::optionalString(body, "retention_until") : std::string();
    if (hasUntil && !until.empty() &&
        !std::regex_match(until, kIsoTimestampPattern))
        throw web::ApiError(400, "INVALID_FIELD",
                            "retention_until must use ISO 8601");
    if (!hasHold && !hasUntil)
        throw web::ApiError(400, "INVALID_FIELD",
                            "retention_hold or retention_until is required");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id FROM evidence_items "
                "WHERE id = $1 AND organization_id = $2 AND status <> 'DELETED' "
                "FOR UPDATE",
                evidenceId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "EVIDENCE_NOT_FOUND",
                                    "Evidence not found");
            transaction.execSqlSync(
                "UPDATE evidence_items SET "
                "retention_hold = CASE WHEN $2::bool THEN $3::boolean "
                "                       ELSE retention_hold END, "
                "retention_until = COALESCE(NULLIF($4, '')::timestamptz, "
                "                           retention_until) "
                "WHERE id = $1",
                evidenceId,
                hasHold,
                hasHold ? body["retention_hold"].asBool() : false,
                until);
            Json::Value payload;
            payload["evidence_id"] = evidenceId;
            payload["retention_hold"] = hasHold
                                            ? body["retention_hold"].asBool()
                                            : Json::Value::null;
            payload["retention_until"] = until.empty()
                                             ? Json::Value::null
                                             : Json::Value(until);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "EVIDENCE_RETENTION_SET",
                                             "evidence",
                                             evidenceId,
                                             payload);
            auto updated = transaction.execSqlSync(
                "SELECT retention_hold, retention_until::text AS retention_until "
                "FROM evidence_items WHERE id = $1",
                evidenceId);
            Json::Value result;
            result["id"] = evidenceId;
            result["retention_hold"] = updated[0]["retention_hold"].as<bool>();
            result["retention_until"] =
                updated[0]["retention_until"].isNull()
                    ? Json::Value::null
                    : Json::Value(updated[0]["retention_until"].as<std::string>());
            return result;
        });
}

int EvidenceService::scanPending(const std::string& command, int limit)
{
    if (command.empty())
        return 0;
    std::vector<std::pair<std::string, std::string>> items;
    {
        auto rows = infrastructure::Database::client().execSqlSync(
            "SELECT id::text AS id, sha256 FROM evidence_items "
            "WHERE scan_status = 'NOT_SCANNED' AND status <> 'DELETED' "
            "ORDER BY created_at LIMIT $1::int",
            std::max(1, std::min(limit, 100)));
        for (const auto& row : rows)
            items.emplace_back(row["id"].as<std::string>(),
                               row["sha256"].as<std::string>());
    }
    int scanned = 0;
    for (const auto& item : items)
    {
        const std::string& id = item.first;
        const auto path = objectPath(item.second);
        if (!std::filesystem::exists(path))
        {
            infrastructure::Database::client().execSqlSync(
                "UPDATE evidence_items SET scan_status = 'FAILED' WHERE id = $1",
                id);
            ++scanned;
            continue;
        }
        infrastructure::Database::client().execSqlSync(
            "UPDATE evidence_items SET scan_status = 'PENDING' WHERE id = $1",
            id);
        const std::string fullCommand =
            command + " \"" + path.string() + "\"";
        const int exitCode = std::system(fullCommand.c_str());
        infrastructure::Database::client().execSqlSync(
            "UPDATE evidence_items SET scan_status = $2 WHERE id = $1",
            id,
            exitCode == 0 ? "PASSED" : "FAILED");
        ++scanned;
    }
    return scanned;
}

Json::Value EvidenceService::collectGarbage()
{
    auto client = infrastructure::Database::client();
    Json::Value result;

    auto expiredUploads = client.execSqlSync(
        "UPDATE evidence_uploads SET status = 'EXPIRED' "
        "WHERE status = 'UPLOADING' AND expires_at <= now() "
        "RETURNING id::text AS id");
    for (const auto& row : expiredUploads)
    {
        std::error_code error;
        std::filesystem::remove_all(uploadDirectory(row["id"].as<std::string>()),
                                    error);
    }

    client.execSqlSync(
        "UPDATE members SET avatar_evidence_id = NULL "
        "WHERE avatar_evidence_id IN ("
        "  SELECT id FROM evidence_items "
        "  WHERE status <> 'DELETED' AND NOT retention_hold "
        "  AND retention_until <= now())");

    auto deleted = client.execSqlSync(
        "UPDATE evidence_items SET status = 'DELETED', deleted_at = now() "
        "WHERE status <> 'DELETED' AND NOT retention_hold "
        "AND retention_until <= now() RETURNING id::text AS id");
    result["uploads_expired"] = static_cast<Json::Int64>(expiredUploads.size());
    result["items_marked_deleted"] = static_cast<Json::Int64>(deleted.size());

    auto purgeHashes = client.execSqlSync(
        "SELECT sha256 FROM evidence_items "
        "WHERE status = 'DELETED' AND deleted_at <= now() - interval '30 days' "
        "AND NOT EXISTS (SELECT 1 FROM evidence_items live "
        "                WHERE live.sha256 = evidence_items.sha256 "
        "                AND live.status <> 'DELETED') "
        "GROUP BY sha256");
    for (const auto& row : purgeHashes)
    {
        const std::string sha = row["sha256"].as<std::string>();
        std::error_code error;
        std::filesystem::remove(objectPath(sha), error);
        client.execSqlSync(
            "DELETE FROM evidence_items WHERE sha256 = $1 "
            "AND status = 'DELETED' AND deleted_at <= now() - interval '30 days'",
            sha);
    }
    result["objects_purged"] = static_cast<Json::Int64>(purgeHashes.size());
    return result;
}

}  // namespace dcms::application
