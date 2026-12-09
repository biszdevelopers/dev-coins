#include "infrastructure/content/GameContent.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "domain/game/BuildLab.h"
#include "infrastructure/database/Database.h"

namespace dcms::infrastructure {
namespace {

using namespace dcms::domain;

std::string jsonText(const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    return Json::writeString(builder, value);
}

Json::Value readJsonFile(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        throw std::runtime_error("cannot open scenario file " + path.string());
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    if (!Json::parseFromStream(builder, stream, &value, &errors))
        throw std::runtime_error(path.string() + ": " + errors);
    return value;
}

void requireText(const Json::Value& item,
                 const std::string& field,
                 const std::string& code)
{
    if (!item.isMember(field) || !item[field].isString() ||
        item[field].asString().empty())
        throw std::runtime_error(code + ": missing " + field);
}

void validateScenario(const Json::Value& item)
{
    if (!item.isObject())
        throw std::runtime_error("scenario must be an object");
    requireText(item, "code", "scenario");
    const std::string code = item["code"].asString();
    requireText(item, "title", code);
    requireText(item, "mode", code);
    requireText(item, "difficulty", code);
    const std::set<std::string> modes = {
        "INCIDENT", "ARCHITECTURE", "ALGORITHM", "RESEARCH", "SYSTEMS",
        "RELEASE", "COOPERATIVE", "COMPETITIVE", "SANDBOX", "TUTORIAL"};
    if (modes.count(item["mode"].asString()) == 0)
        throw std::runtime_error(code + ": invalid mode");
    const std::set<std::string> difficulties = {
        "INTRO", "STANDARD", "ADVANCED", "EXPERT"};
    if (difficulties.count(item["difficulty"].asString()) == 0)
        throw std::runtime_error(code + ": invalid difficulty");

    const auto& definition = item["definition"].isObject() ? item["definition"]
                                                            : item;
    if (!definition["rules"].isObject())
        throw std::runtime_error(code + ": missing rules");
    if (!definition["initial"].isObject())
        throw std::runtime_error(code + ": missing initial resources");
    if (!definition["components"].isArray() || definition["components"].empty())
        throw std::runtime_error(code + ": missing components");
    if (!definition["defects"].isArray() || definition["defects"].empty())
        throw std::runtime_error(code + ": missing defects");
    if (!definition["objectives"].isArray() ||
        definition["objectives"].empty())
        throw std::runtime_error(code + ": missing objectives");
    if (!definition["deck"].isArray())
        throw std::runtime_error(code + ": missing deck");

    std::set<std::string> componentIds;
    for (const auto& component : definition["components"])
    {
        if (!component.isObject() || !component["id"].isString())
            throw std::runtime_error(code + ": component needs an id");
        componentIds.insert(component["id"].asString());
    }
    std::set<std::string> defectIds;
    for (const auto& defect : definition["defects"])
    {
        if (!defect.isObject() || !defect["id"].isString() ||
            !defect["component"].isString() || !defect["kind"].isString())
            throw std::runtime_error(code + ": invalid defect");
        if (componentIds.count(defect["component"].asString()) == 0)
            throw std::runtime_error(code + ": defect has unknown component");
        if (!defect["critical"].isBool())
            throw std::runtime_error(code + ": defect needs critical flag");
        defectIds.insert(defect["id"].asString());
    }
    if (definition["deck"].size() != 12)
        throw std::runtime_error(code + ": deck must contain 12 cards");
    std::set<std::string> deckCodes;
    for (const auto& card : definition["deck"])
    {
        if (!card.isString() || findFunctionalCard(card.asString()) == nullptr)
            throw std::runtime_error(code + ": unknown functional card");
        if (!deckCodes.insert(card.asString()).second)
            throw std::runtime_error(code + ": duplicate card in deck");
    }
    for (const auto& objective : definition["objectives"])
    {
        if (!objective.isObject() || !objective["type"].isString())
            throw std::runtime_error(code + ": invalid objective");
    }
}

void upsertScenario(const Json::Value& item)
{
    const std::string code = item["code"].asString();
    const auto& definition = item["definition"].isObject() ? item["definition"]
                                                            : item;
    auto result = Database::client()->execSqlSync(
        "INSERT INTO game_scenarios "
        "(code, title, mode, difficulty, description, content_version, "
        " definition, reward_xp, published) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7::jsonb, $8, true) "
        "ON CONFLICT (code) DO UPDATE SET "
        "title = EXCLUDED.title, mode = EXCLUDED.mode, "
        "difficulty = EXCLUDED.difficulty, "
        "description = EXCLUDED.description, "
        "content_version = EXCLUDED.content_version, "
        "definition = EXCLUDED.definition, reward_xp = EXCLUDED.reward_xp, "
        "published = true RETURNING id::text",
        code,
        item["title"].asString(),
        item["mode"].asString(),
        item["difficulty"].asString(),
        item.get("description", "").asString(),
        item.get("content_version", 1).asInt(),
        jsonText(definition),
        item.get("reward_xp", 0).asInt());
    (void)result;
}

}  // namespace

void validateGameScenario(const Json::Value& item)
{
    validateScenario(item);
}

Json::Value loadGameContent(const std::string& directory)
{
    const std::filesystem::path root(directory);
    if (!std::filesystem::exists(root))
        throw std::runtime_error("content directory not found: " + directory);

    std::vector<std::filesystem::path> files;
    for (const auto& entry :
         std::filesystem::recursive_directory_iterator(root))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".json")
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    if (files.empty())
        throw std::runtime_error("no scenario files in " + directory);

    int loaded = 0;
    Json::Value codes(Json::arrayValue);
    for (const auto& file : files)
    {
        const Json::Value document = readJsonFile(file);
        std::vector<Json::Value> items;
        if (document.isArray())
        {
            for (const auto& item : document)
                items.push_back(item);
        }
        else
        {
            items.push_back(document);
        }
        for (const auto& item : items)
        {
            validateScenario(item);
            upsertScenario(item);
            codes.append(item["code"].asString());
            ++loaded;
        }
    }

    Json::Value summary;
    summary["loaded"] = loaded;
    summary["files"] = static_cast<Json::Int64>(files.size());
    summary["codes"] = codes;
    return summary;
}

}  // namespace dcms::infrastructure
