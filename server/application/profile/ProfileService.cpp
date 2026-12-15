#include "application/profile/ProfileService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "application/notification/NotificationService.h"
#include "domain/progression/XpPolicy.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/ProfileServiceRepository.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
const std::regex kTrackPattern(R"(^[a-z0-9][a-z0-9-]{1,39}$)");

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

std::string nullableText(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? std::string()
                                : row[column].as<std::string>();
}

Json::Value parseJsonText(const std::string& text)
{
    Json::CharReaderBuilder builder;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors))
        return Json::Value(Json::arrayValue);
    return value;
}

std::vector<std::string> readTracks(const dcms::infrastructure::Row& row)
{
    std::vector<std::string> tracks;
    const Json::Value array =
        parseJsonText(nullableText(row, "selected_mastery_tracks"));
    if (array.isArray())
        for (const auto& item : array)
            tracks.push_back(item.asString());
    return tracks;
}

std::string trackLiteral(const std::vector<std::string>& tracks)
{
    Json::Value array(Json::arrayValue);
    for (const auto& track : tracks)
        array.append(track);
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    return Json::writeString(builder, array);
}

dcms::infrastructure::Row loadMember(infrastructure::Transaction& transaction,
                            const std::string& organizationId,
                            const std::string& memberId)
{
    auto rows = infrastructure::repositories::ProfileServiceRepository::selectMembers(transaction, memberId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
    return rows[0];
}

Json::Value masteryJson(infrastructure::Transaction& transaction,
                        const std::string& organizationId,
                        const std::string& memberId,
                        const std::vector<std::string>& selected)
{
    auto rows = infrastructure::repositories::ProfileServiceRepository::selectMasteryTracks(transaction, organizationId, memberId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        const std::string code = row["code"].as<std::string>();
        if (!selected.empty() &&
            std::find(selected.begin(), selected.end(), code) == selected.end())
            continue;
        Json::Value item;
        item["code"] = code;
        item["name"] = row["name"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["stage"] = row["stage"].isNull()
                            ? Json::Value::null
                            : Json::Value(row["stage"].as<int>());
        item["stage_name"] = row["stage_name"].isNull()
                                 ? Json::Value::null
                                 : Json::Value(row["stage_name"].as<std::string>());
        item["criteria"] = row["stage_criteria"].isNull()
                               ? Json::Value::null
                               : Json::Value(row["stage_criteria"].as<std::string>());
        item["awarded_at"] = row["awarded_at"].isNull()
                                 ? Json::Value::null
                                 : Json::Value(row["awarded_at"].as<std::string>());
        items.append(item);
    }
    return items;
}

Json::Value contributionsJson(infrastructure::Transaction& transaction,
                              const std::string& organizationId,
                              const std::string& memberId)
{
    auto totals = infrastructure::repositories::ProfileServiceRepository::selectRewardGrants(transaction, organizationId, memberId);
    auto recent = infrastructure::repositories::ProfileServiceRepository::selectRewardGrants2(transaction, organizationId, memberId);
    Json::Value projects(Json::arrayValue);
    for (const auto& row : recent)
    {
        Json::Value project;
        project["title"] = row["title"].as<std::string>();
        project["category"] = row["category"].as<std::string>();
        project["amount"] = static_cast<Json::Int64>(row["amount"].as<long long>());
        project["accepted_at"] = row["created_at"].as<std::string>();
        projects.append(project);
    }
    Json::Value result;
    result["accepted_contributions"] = static_cast<Json::Int64>(
        totals.empty() ? 0 : totals[0]["grants"].as<long long>());
    result["earned_dc"] = static_cast<Json::Int64>(
        totals.empty() ? 0 : totals[0]["amount"].as<long long>());
    result["projects"] = projects;
    return result;
}

Json::Value collectionJson(infrastructure::Transaction& transaction,
                           const std::string& organizationId,
                           const std::string& memberId,
                           const dcms::infrastructure::Row& member)
{
    auto totals = infrastructure::repositories::ProfileServiceRepository::selectCardInstances(transaction, organizationId, memberId);
    auto recent = infrastructure::repositories::ProfileServiceRepository::selectCardInstances2(transaction, organizationId, memberId);
    Json::Value cards(Json::arrayValue);
    for (const auto& row : recent)
    {
        Json::Value card;
        card["code"] = row["code"].as<std::string>();
        card["name"] = row["name"].as<std::string>();
        card["collection"] = row["collection"].as<std::string>();
        card["rarity"] = row["rarity"].as<std::string>();
        cards.append(card);
    }
    Json::Value result;
    result["distinct_cards"] = static_cast<Json::Int64>(
        totals.empty() ? 0 : totals[0]["distinct_cards"].as<long long>());
    result["favorite_card"] = member["favorite_card_code"].isNull()
                                  ? Json::Value::null
                                  : Json::Value(member["favorite_card_code"].as<std::string>());
    result["favorite_card_name"] = member["favorite_card_name"].isNull()
                                       ? Json::Value::null
                                       : Json::Value(member["favorite_card_name"].as<std::string>());
    result["recent"] = cards;
    return result;
}

Json::Value achievementsJson(infrastructure::Transaction& transaction,
                             const std::string& organizationId,
                             const std::string& memberId)
{
    auto rows = infrastructure::repositories::ProfileServiceRepository::selectMemberAchievements(transaction, organizationId, memberId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["name"] = row["name"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["awarded_at"] = row["awarded_at"].as<std::string>();
        items.append(item);
    }
    return items;
}

Json::Value buildProfile(infrastructure::Transaction& transaction,
                         const AuthContext& context,
                         const dcms::infrastructure::Row& member,
                         bool ownProfile)
{
    const std::string organizationId = context.member.organizationId;
    const std::string memberId = member["id"].as<std::string>();
    const std::string visibility = member["profile_visibility"].as<std::string>();
    const bool self = memberId == context.member.id;
    const bool admin = context.member.hasRole("ADMIN");
    const bool full = self || admin || visibility == "MEMBERS";

    Json::Value result;
    result["id"] = memberId;
    result["username"] = member["username"].as<std::string>();
    result["display_name"] = member["display_name"].as<std::string>();
    result["private"] = !full;
    result["created_at"] = member["created_at"].as<std::string>();
    if (!full)
        return result;

    result["biography"] = member["biography"].as<std::string>();
    result["profile_visibility"] = visibility;
    result["avatar_evidence_id"] = member["avatar_evidence_id"].isNull()
                                       ? Json::Value::null
                                       : Json::Value(member["avatar_evidence_id"].as<std::string>());
    result["avatar_filename"] = member["avatar_filename"].isNull()
                                    ? Json::Value::null
                                    : Json::Value(member["avatar_filename"].as<std::string>());
    const long long verified = member["verified"].as<long long>();
    result["verified_xp"] = static_cast<Json::Int64>(verified);
    result["verified_level"] = domain::verifiedLevel(verified);

    const bool contributions =
        self || member["show_contributions"].as<bool>();
    const bool collection = self || member["show_collection"].as<bool>();
    const bool achievements =
        self || member["show_achievements"].as<bool>();

    if (contributions || collection || achievements || self)
    {
        result["mastery"] = masteryJson(transaction,
                                        organizationId,
                                        memberId,
                                        readTracks(member));
        result["show_contributions"] = member["show_contributions"].as<bool>();
        result["show_collection"] = member["show_collection"].as<bool>();
        result["show_achievements"] = member["show_achievements"].as<bool>();
        result["selected_mastery_tracks"] =
            parseJsonText(nullableText(member, "selected_mastery_tracks"));
    }
    if (contributions)
        result["contributions"] =
            contributionsJson(transaction, organizationId, memberId);
    if (collection)
        result["collection"] =
            collectionJson(transaction, organizationId, memberId, member);
    if (achievements)
        result["achievements"] =
            achievementsJson(transaction, organizationId, memberId);
    if (ownProfile)
    {
        result["own_profile"] = true;
    }
    return result;
}

void requireAdministrator(const AuthContext& context)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may award mastery");
    web::requireVerifiedMfa(context);
}

}  // namespace

Json::Value ProfileService::me(const AuthContext& context)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto member = loadMember(transaction,
                                           context.member.organizationId,
                                           context.member.id);
            return buildProfile(transaction, context, member, true);
        });
}

Json::Value ProfileService::update(const AuthContext& context,
                                   const Json::Value& body)
{
    const bool hasBiography = body.isMember("biography");
    const std::string biography =
        hasBiography ? web::optionalString(body, "biography") : std::string();
    if (biography.size() > 5000)
        throw web::ApiError(400, "INVALID_FIELD", "biography is too long");
    const bool hasAvatar = body.isMember("avatar_evidence_id");
    const std::string avatarId =
        hasAvatar ? web::optionalString(body, "avatar_evidence_id") : std::string();
    const bool hasFavorite = body.isMember("favorite_card_code");
    const std::string favorite =
        hasFavorite ? web::optionalString(body, "favorite_card_code") : std::string();
    if (favorite.size() > 80)
        throw web::ApiError(400, "INVALID_FIELD", "favorite card code is too long");
    std::string providedVisibility;
    if (body.isMember("profile_visibility"))
    {
        providedVisibility =
            upperCopy(web::optionalString(body, "profile_visibility"));
        if (providedVisibility != "PRIVATE" && providedVisibility != "MEMBERS")
            throw web::ApiError(400, "INVALID_FIELD",
                                "profile_visibility must be PRIVATE or MEMBERS");
    }
    if (!avatarId.empty() && !std::regex_match(avatarId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid avatar evidence id");

    std::vector<std::string> selected;
    if (body.isMember("selected_mastery_tracks"))
    {
        if (!body["selected_mastery_tracks"].isArray())
            throw web::ApiError(400, "INVALID_FIELD",
                                "selected_mastery_tracks must be an array");
        std::set<std::string> unique;
        for (const auto& item : body["selected_mastery_tracks"])
        {
            const std::string code = item.asString();
            if (!std::regex_match(code, kTrackPattern))
                throw web::ApiError(400, "INVALID_FIELD", "invalid mastery track");
            if (!unique.insert(code).second)
                throw web::ApiError(400, "INVALID_FIELD",
                                    "duplicate mastery track");
        }
        selected.assign(unique.begin(), unique.end());
    }

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto previous = infrastructure::repositories::ProfileServiceRepository::selectMembers2(transaction, context.member.id, context.member.organizationId);
            if (previous.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
            const auto& current = previous[0];
            const std::string nextBiography =
                hasBiography ? biography : current["biography"].as<std::string>();
            const std::string nextAvatar =
                hasAvatar ? avatarId : nullableText(current, "avatar_id");
            const std::string nextFavorite =
                hasFavorite ? favorite : nullableText(current, "favorite_card_code");
            const std::string nextVisibility =
                body.isMember("profile_visibility")
                    ? providedVisibility
                    : current["profile_visibility"].as<std::string>();

            if (!nextAvatar.empty())
            {
                auto evidence = infrastructure::repositories::ProfileServiceRepository::selectEvidenceItems(transaction, nextAvatar, context.member.organizationId, context.member.id);
                if (evidence.empty())
                    throw web::ApiError(422, "AVATAR_NOT_APPROVED",
                                        "The profile picture must be a verified, organization-visible image");
            }
            if (!nextFavorite.empty())
            {
                auto card = infrastructure::repositories::ProfileServiceRepository::selectCardDefinitions(transaction, nextFavorite);
                if (card.empty())
                    throw web::ApiError(422, "CARD_NOT_FOUND",
                                        "Favorite card not found");
            }

            std::vector<std::string> tracks = selected;
            if (!body.isMember("selected_mastery_tracks"))
            {
                Json::Value array =
                    parseJsonText(current["tracks"].as<std::string>());
                for (const auto& item : array)
                    tracks.push_back(item.asString());
            }
            for (const auto& code : tracks)
            {
                auto track = infrastructure::repositories::ProfileServiceRepository::selectMasteryTracks2(transaction, code);
                if (track.empty())
                    throw web::ApiError(400, "INVALID_FIELD",
                                        "unknown mastery track");
            }
            const bool showContributions =
                body["show_contributions"].isBool()
                    ? body["show_contributions"].asBool()
                    : current["show_contributions"].as<bool>();
            const bool showCollection =
                body["show_collection"].isBool()
                    ? body["show_collection"].asBool()
                    : current["show_collection"].as<bool>();
            const bool showAchievements =
                body["show_achievements"].isBool()
                    ? body["show_achievements"].asBool()
                    : current["show_achievements"].as<bool>();
            infrastructure::repositories::ProfileServiceRepository::updateMembers(transaction, context.member.id, nextBiography, nextAvatar, nextFavorite, nextVisibility, showContributions, showCollection, showAchievements, trackLiteral(tracks), context.member.organizationId);
            Json::Value payload;
            payload["profile_visibility"] = nextVisibility;
            payload["show_contributions"] = showContributions;
            payload["show_collection"] = showCollection;
            payload["show_achievements"] = showAchievements;
            payload["avatar_changed"] = nextAvatar != nullableText(current, "avatar_id");
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PROFILE_UPDATED",
                                             "member",
                                             context.member.id,
                                             payload);
            const auto member = loadMember(transaction,
                                           context.member.organizationId,
                                           context.member.id);
            return buildProfile(transaction, context, member, true);
        });
}

Json::Value ProfileService::profile(const AuthContext& context,
                                    const std::string& username)
{
    if (username.empty() || username.size() > 80)
        throw web::ApiError(400, "INVALID_FIELD", "invalid username");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::ProfileServiceRepository::selectMembers3(transaction, context.member.organizationId, username);
            if (rows.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
            const auto member = loadMember(transaction,
                                           context.member.organizationId,
                                           rows[0]["id"].as<std::string>());
            return buildProfile(transaction, context, member, false);
        });
}

Json::Value ProfileService::leaderboard(const AuthContext& context)
{
    auto rows = infrastructure::repositories::ProfileServiceRepository::selectMemberMastery(infrastructure::Database::client(), context.member.organizationId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        const long long verified = row["verified"].as<long long>();
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["display_name"] = row["display_name"].as<std::string>();
        item["verified_xp"] = static_cast<Json::Int64>(verified);
        item["verified_level"] = domain::verifiedLevel(verified);
        item["mastery_count"] = row["mastery_count"].as<int>();
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ProfileService::awardMastery(const AuthContext& context,
                                         const Json::Value& body)
{
    requireAdministrator(context);
    const std::string memberId = web::requireString(body, "member_id", 36);
    if (!std::regex_match(memberId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid member id");
    const std::string trackCode = web::requireString(body, "track_code", 40);
    if (!std::regex_match(trackCode, kTrackPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid mastery track");
    const std::int64_t stage = web::optionalInt64(body, "stage", 1);
    if (stage < 1 || stage > 5)
        throw web::ApiError(400, "INVALID_FIELD", "stage must be between 1 and 5");
    const std::string evidence = web::requireString(body, "evidence", 5000);
    if (evidence.size() < 20)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The evidence note must be at least 20 characters");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto member = infrastructure::repositories::ProfileServiceRepository::selectMembers4(transaction, memberId, context.member.organizationId);
            if (member.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Active member not found");
            if (member[0]["is_system"].as<bool>())
                throw web::ApiError(422, "SYSTEM_MEMBER",
                                    "System members cannot hold mastery");
            auto track = infrastructure::repositories::ProfileServiceRepository::selectMasteryTracks3(transaction, trackCode);
            if (track.empty())
                throw web::ApiError(400, "INVALID_FIELD", "unknown mastery track");
            auto existing = infrastructure::repositories::ProfileServiceRepository::selectMemberMastery2(transaction, context.member.organizationId, memberId, trackCode);
            auto awarded = infrastructure::repositories::ProfileServiceRepository::insertMemberMastery(transaction, context.member.organizationId, memberId, trackCode, static_cast<int>(stage), evidence, context.member.id);
            Json::Value payload;
            payload["member_id"] = memberId;
            payload["track_code"] = trackCode;
            payload["stage"] = static_cast<Json::Int64>(stage);
            payload["previous_stage"] =
                existing.empty() ? Json::Value::null
                                 : Json::Value(existing[0]["stage"].as<int>());
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "MASTERY_AWARDED",
                                             "member",
                                             memberId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                memberId,
                "MASTERY",
                "Mastery stage recorded",
                track[0]["name"].as<std::string>() + ": " +
                    std::to_string(stage) + ".",
                "member",
                memberId);
            Json::Value result;
            result["member_id"] = memberId;
            result["track_code"] = trackCode;
            result["track_name"] = track[0]["name"].as<std::string>();
            result["stage"] = static_cast<Json::Int64>(stage);
            result["awarded_at"] = awarded.empty()
                                       ? "now"
                                       : awarded[0]["awarded_at"].as<std::string>();
            return result;
        });
}

}  // namespace dcms::application
