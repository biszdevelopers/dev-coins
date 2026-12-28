#include <drogon/drogon.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "infrastructure/configuration/Config.h"
#include "infrastructure/content/GameContent.h"
#include "infrastructure/database/ClassroomSeed.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/database/DevelopmentSeed.h"
#include "infrastructure/database/MemberAdmin.h"
#include "infrastructure/database/Migrations.h"
#include "infrastructure/outbox/Outbox.h"
#include "infrastructure/security/Security.h"
#include "application/treasury/AuctionService.h"
#include "application/admin/FeatureService.h"
#include "application/ai/AiSubsidyService.h"
#include "application/auth/AuthContext.h"
#include "application/game/BuildLabService.h"
#include "application/governance/GovernanceService.h"
#include "application/report/AuditSnapshotService.h"
#include "application/abuse/AbuseFlagService.h"
#include "application/community/CommunityObjectiveService.h"
#include "application/evidence/EvidenceService.h"
#include "application/sanction/SanctionService.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/MaintenanceRepository.h"

namespace {

std::string envOr(const char* name, const std::string& fallback)
{
    const char* value = std::getenv(name);
    return value != nullptr && *value != '\0' ? std::string(value) : fallback;
}

std::vector<std::string> splitList(const std::string& text)
{
    std::vector<std::string> items;
    std::size_t start = 0;
    while (start <= text.size())
    {
        const std::size_t separator = text.find(',', start);
        std::string item = text.substr(
            start,
            separator == std::string::npos ? std::string::npos
                                           : separator - start);
        const std::size_t begin = item.find_first_not_of(" \t");
        const std::size_t end = item.find_last_not_of(" \t");
        if (begin != std::string::npos)
            items.push_back(item.substr(begin, end - begin + 1));
        if (separator == std::string::npos)
            break;
        start = separator + 1;
    }
    return items;
}

std::string adminPassword()
{
    const std::string password = envOr("DCMS_ADMIN_PASSWORD", "");
    if (password.empty())
        throw std::runtime_error(
            "DCMS_ADMIN_PASSWORD is not set (minimum 12 characters)");
    return password;
}

void printJson(const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "  ";
    std::cout << Json::writeString(builder, value) << '\n';
}

void setEnvironmentVariable(const std::string& name, const std::string& value)
{
#ifdef _WIN32
    _putenv_s(name.c_str(), value.c_str());
#else
    setenv(name.c_str(), value.c_str(), 0);
#endif
}

bool environmentIsSet(const std::string& name)
{
    const char* value = std::getenv(name.c_str());
    return value != nullptr && *value != '\0';
}

void loadDotEnv(const std::string& path)
{
    if (envOr("DCMS_ENV", "development") == "production")
        return;
    std::ifstream stream(path);
    if (!stream)
        return;
    std::string line;
    while (std::getline(stream, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        const auto separator = line.find('=');
        if (separator == std::string::npos)
            continue;
        std::string name = line.substr(0, separator);
        std::string value = line.substr(separator + 1);
        while (!name.empty() &&
               (name.back() == ' ' || name.back() == '\r'))
            name.pop_back();
        while (!value.empty() && (value.back() == '\r'))
            value.pop_back();
        if (!name.empty() && !environmentIsSet(name))
            setEnvironmentVariable(name, value);
    }
}

dcms::infrastructure::Config databaseOnlyConfig()
{
    dcms::infrastructure::Config config;
    config.databaseUrl = envOr("DCMS_DATABASE_URL", "");
    config.databasePath = envOr("DCMS_DATABASE_PATH", "");
    if (config.databaseUrl.empty() && config.databasePath.empty())
        throw std::runtime_error(
            "Set DCMS_DATABASE_URL or DCMS_DATABASE_PATH");
    config.databasePoolSize =
        std::max(1, std::stoi(envOr("DCMS_DATABASE_POOL_SIZE", "4")));
    config.environment = envOr("DCMS_ENV", "development");
    config.mfaKeyHex = envOr("DCMS_MFA_KEY", "");
    return config;
}

void printHelp()
{
    std::cout
        << "DCMS server\n\n"
        << "  dcms-server                 start the HTTP server\n"
        << "  dcms-server --migrate       apply database migrations\n"
        << "  dcms-server --seed-dev      create the development demo data\n"
        << "  dcms-server --bootstrap-member <username> <display-name> [roles]\n"
        << "                              create an administrator or council seat\n"
        << "  dcms-server --add-admin <username> <display-name>\n"
        << "                              create another administrator\n"
        << "  dcms-server --create-member <username> <display-name> [roles]\n"
        << "                              create a member (default role: MEMBER)\n"
        << "  dcms-server --list-members  print members and roles as JSON\n"
        << "  dcms-server --set-member-status <username> <ACTIVE|SUSPENDED>\n"
        << "  dcms-server --set-member-roles <username> <role,...>\n"
        << "  dcms-server --reset-member-password <username>\n"
        << "  dcms-server --create-classroom <slug> <name>\n"
        << "                              create an isolated simulation classroom\n"
        << "  dcms-server --load-content  load Build Lab scenarios from content\n"
        << "  dcms-server --scan-evidence [command]\n"
        << "                              scan unscanned evidence objects\n"
        << "  dcms-server --collect-evidence-garbage\n"
        << "                              expire uploads and purge retained evidence\n"
        << "  dcms-server --help          show this help\n\n"
        << "Member commands read the password from DCMS_ADMIN_PASSWORD.\n"
        << "Interactive alternative: pnpm run db:tui\n";
}

drogon::HttpResponsePtr healthHandler(const drogon::HttpRequestPtr&)
{
    static std::mutex mutex;
    static std::chrono::steady_clock::time_point checkedAt;
    static bool checked = false;
    static bool healthy = false;

    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex);
    if (!checked || now - checkedAt >= std::chrono::seconds(2))
    {
        checkedAt = now;
        checked = true;
        try
        {
            dcms::infrastructure::repositories::MaintenanceRepository::probe(
                dcms::infrastructure::Database::client());
            healthy = true;
        }
        catch (const std::exception& error)
        {
            LOG_ERROR << "health check failed: " << error.what();
            healthy = false;
        }
    }

    Json::Value body;
    if (!healthy)
    {
        body["status"] = "degraded";
        return dcms::web::jsonResponse(body, 503);
    }
    body["status"] = "ok";
    return dcms::web::jsonResponse(body);
}

const std::set<std::string>& defaultStaffRoles()
{
    static const std::set<std::string> roles = {
        "ADMIN", "EVALUATOR", "AUDITOR", "DMC_MEMBER", "MARKET_ADMIN",
        "BOUNTY_REVIEWER", "ARCHIVE_ADMIN", "TREASURY_ADMIN",
        "APPEAL_REVIEWER", "MODERATOR"};
    return roles;
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) {
                       return static_cast<char>(std::toupper(c));
                   });
    return value;
}

std::string trimCopy(std::string value)
{
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return "";
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

std::string urlEncodeComponent(const std::string& value)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string encoded;
    encoded.reserve(value.size() * 3);
    for (const unsigned char character : value)
    {
        const bool unreserved =
            (character >= 'A' && character <= 'Z') ||
            (character >= 'a' && character <= 'z') ||
            (character >= '0' && character <= '9') ||
            character == '-' || character == '_' || character == '.' ||
            character == '~';
        if (unreserved)
        {
            encoded.push_back(static_cast<char>(character));
            continue;
        }
        encoded.push_back('%');
        encoded.push_back(hex[character >> 4]);
        encoded.push_back(hex[character & 0x0f]);
    }
    return encoded;
}

int hexDigit(char character)
{
    if (character >= '0' && character <= '9')
        return character - '0';
    if (character >= 'a' && character <= 'f')
        return character - 'a' + 10;
    if (character >= 'A' && character <= 'F')
        return character - 'A' + 10;
    return -1;
}

bool percentDecode(const std::string& input, std::string& output)
{
    output.clear();
    output.reserve(input.size());
    for (std::size_t index = 0; index < input.size(); ++index)
    {
        const unsigned char character =
            static_cast<unsigned char>(input[index]);
        if (character == '%')
        {
            if (index + 2 >= input.size())
                return false;
            const int high = hexDigit(input[index + 1]);
            const int low = hexDigit(input[index + 2]);
            if (high < 0 || low < 0)
                return false;
            const unsigned char decoded =
                static_cast<unsigned char>((high << 4) | low);
            if (decoded == 0 || decoded < 0x20 || decoded == 0x7f)
                return false;
            output.push_back(static_cast<char>(decoded));
            index += 2;
            continue;
        }
        if (character == 0 || character < 0x20 || character == 0x7f)
            return false;
        output.push_back(static_cast<char>(character));
    }
    return true;
}

std::string contentSecurityPolicy(const std::string& path)
{
    const bool docs = path == "/docs" || path.rfind("/docs/", 0) == 0;
    std::string policy =
        "default-src 'self'; script-src 'self' "
        "https://static.cloudflareinsights.com; style-src 'self'";
    if (docs)
        policy += " 'unsafe-inline'";
    policy +=
        "; img-src 'self' data:; media-src 'self'; connect-src 'self' "
        "https://cloudflareinsights.com; frame-ancestors 'none'; "
        "base-uri 'self'; form-action 'self'; object-src 'none'";
    return policy;
}

void applyGuideSecurityHeaders(const drogon::HttpResponsePtr& response,
                               const std::string& cacheControl)
{
    if (!response)
        return;
    response->addHeader("X-Content-Type-Options", "nosniff");
    response->addHeader("X-Frame-Options", "DENY");
    response->addHeader("Referrer-Policy", "same-origin");
    response->addHeader("Cross-Origin-Opener-Policy", "same-origin");
    response->addHeader("Cross-Origin-Resource-Policy", "same-origin");
    response->addHeader(
        "Permissions-Policy",
        "camera=(), microphone=(), geolocation=(), payment=(), usb=()");
    response->addHeader("Cache-Control", cacheControl);
    response->addHeader("Content-Security-Policy",
                        contentSecurityPolicy("/guide/admin"));
    if (dcms::infrastructure::runtimeConfig().cookieSecure)
        response->addHeader("Strict-Transport-Security",
                            "max-age=31536000; includeSubDomains");
}

drogon::HttpResponsePtr guideErrorResponse(int status,
                                           const std::string& code,
                                           const std::string& message)
{
    auto response = dcms::web::errorResponse(status, code, message);
    applyGuideSecurityHeaders(response, "no-cache, no-transform");
    return response;
}

std::optional<Json::Value> readJsonFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return std::nullopt;
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    if (!Json::parseFromStream(builder, input, &value, &errors))
        return std::nullopt;
    return value;
}

std::string normalizePageKey(std::string value)
{
    const auto cut = value.find_first_of("?#");
    if (cut != std::string::npos)
        value.erase(cut);
    bool changed = true;
    while (changed)
    {
        changed = false;
        for (const char* prefix : {"./", "/", "guide/admin/"})
        {
            const std::string text(prefix);
            if (value.rfind(text, 0) == 0)
            {
                value.erase(0, text.size());
                changed = true;
            }
        }
    }
    if (!value.empty() && value.back() == '/')
        value += "index.html";
    return value;
}

std::string guideContentType(const std::string& extension)
{
    if (extension == "html" || extension == "htm")
        return "text/html; charset=utf-8";
    if (extension == "css")
        return "text/css; charset=utf-8";
    if (extension == "js")
        return "application/javascript; charset=utf-8";
    if (extension == "json")
        return "application/json; charset=utf-8";
    if (extension == "svg")
        return "image/svg+xml";
    if (extension == "png")
        return "image/png";
    if (extension == "jpg" || extension == "jpeg")
        return "image/jpeg";
    if (extension == "gif")
        return "image/gif";
    if (extension == "webp")
        return "image/webp";
    if (extension == "ico")
        return "image/x-icon";
    if (extension == "mp4")
        return "video/mp4";
    if (extension == "webm")
        return "video/webm";
    if (extension == "vtt")
        return "text/vtt; charset=utf-8";
    if (extension == "woff")
        return "font/woff";
    if (extension == "woff2")
        return "font/woff2";
    if (extension == "ttf")
        return "font/ttf";
    if (extension == "txt")
        return "text/plain; charset=utf-8";
    return "";
}

std::set<std::string> staffRolesFromManifest(const Json::Value* manifest)
{
    if (manifest != nullptr && manifest->isObject() &&
        manifest->isMember("staffRoles") &&
        (*manifest)["staffRoles"].isArray())
    {
        std::set<std::string> roles;
        for (const auto& role : (*manifest)["staffRoles"])
        {
            if (!role.isString())
                continue;
            const std::string code = upperCopy(role.asString());
            if (!code.empty())
                roles.insert(code);
        }
        if (!roles.empty())
            return roles;
    }
    return defaultStaffRoles();
}

bool memberHasAnyRole(const std::vector<std::string>& memberRoles,
                      const std::set<std::string>& allowedRoles)
{
    for (const auto& role : memberRoles)
    {
        if (allowedRoles.count(upperCopy(role)) > 0)
            return true;
    }
    return false;
}

bool rolesAllowNode(const Json::Value& node,
                    const std::vector<std::string>& memberRoles)
{
    if (!node.isObject() || !node.isMember("roles"))
        return true;
    const Json::Value& roles = node["roles"];
    if (!roles.isArray())
        return false;
    for (const auto& role : roles)
    {
        if (!role.isString())
            continue;
        const std::string code = upperCopy(role.asString());
        for (const auto& memberRole : memberRoles)
        {
            if (upperCopy(memberRole) == code)
                return true;
        }
    }
    return false;
}

bool nodePageAllowed(const Json::Value& node,
                     const std::set<std::string>& allowedPages,
                     bool& hadPage)
{
    hadPage = false;
    static const char* const fields[] = {
        "page", "path", "url", "href", "page_path", "pagePath",
        "document", "documentPath", "source", "route"};
    for (const char* field : fields)
    {
        if (!node.isMember(field) || !node[field].isString())
            continue;
        const std::string candidate =
            normalizePageKey(node[field].asString());
        if (candidate.empty())
            continue;
        hadPage = true;
        if (allowedPages.count(candidate) == 0)
            return false;
    }
    return true;
}

bool searchEntryAllowed(const Json::Value& entry,
                        const std::set<std::string>& allowedPages,
                        const std::vector<std::string>& memberRoles,
                        bool parentPageAllowed)
{
    if (!entry.isObject())
        return false;
    if (!rolesAllowNode(entry, memberRoles))
        return false;
    bool hadPage = false;
    if (!nodePageAllowed(entry, allowedPages, hadPage))
        return false;
    return hadPage || parentPageAllowed;
}

bool searchPageAllowed(const Json::Value& page,
                       const std::set<std::string>& allowedPages,
                       const std::vector<std::string>& memberRoles)
{
    if (!page.isObject())
        return false;
    if (!rolesAllowNode(page, memberRoles))
        return false;
    bool hadPage = false;
    if (!nodePageAllowed(page, allowedPages, hadPage))
        return false;
    return hadPage;
}

void filterEntryArray(Json::Value& array,
                      const std::set<std::string>& allowedPages,
                      const std::vector<std::string>& memberRoles,
                      bool parentPageAllowed)
{
    Json::Value filtered(Json::arrayValue);
    for (const auto& entry : array)
    {
        if (searchEntryAllowed(entry, allowedPages, memberRoles,
                               parentPageAllowed))
            filtered.append(entry);
    }
    array = filtered;
}

void filterPageArray(Json::Value& array,
                     const std::set<std::string>& allowedPages,
                     const std::vector<std::string>& memberRoles)
{
    Json::Value filtered(Json::arrayValue);
    for (const auto& page : array)
    {
        if (!searchPageAllowed(page, allowedPages, memberRoles))
            continue;
        Json::Value copy = page;
        if (copy.isObject() && copy.isMember("entries") &&
            copy["entries"].isArray())
            filterEntryArray(copy["entries"], allowedPages, memberRoles,
                             true);
        filtered.append(copy);
    }
    array = filtered;
}

void filterPagesMap(Json::Value& map,
                    const std::set<std::string>& allowedPages,
                    const std::vector<std::string>& memberRoles)
{
    Json::Value filtered(Json::objectValue);
    for (auto it = map.begin(); it != map.end(); ++it)
    {
        const std::string normalized = normalizePageKey(it.name());
        if (allowedPages.count(normalized) == 0)
            continue;
        Json::Value value = *it;
        if (value.isObject())
        {
            if (!rolesAllowNode(value, memberRoles))
                continue;
            if (value.isMember("entries") && value["entries"].isArray())
                filterEntryArray(value["entries"], allowedPages, memberRoles,
                                 true);
        }
        filtered[it.name()] = value;
    }
    map = filtered;
}

void filterEntriesMap(Json::Value& map,
                      const std::set<std::string>& allowedPages,
                      const std::vector<std::string>& memberRoles)
{
    bool keyedByPage = false;
    for (auto it = map.begin(); it != map.end(); ++it)
    {
        const std::string normalized = normalizePageKey(it.name());
        if (normalized.size() >= 5 &&
            normalized.compare(normalized.size() - 5, 5, ".html") == 0)
        {
            keyedByPage = true;
            break;
        }
    }
    if (keyedByPage)
    {
        filterPagesMap(map, allowedPages, memberRoles);
        return;
    }
    Json::Value filtered(Json::objectValue);
    for (auto it = map.begin(); it != map.end(); ++it)
    {
        if (!searchEntryAllowed(*it, allowedPages, memberRoles, false))
            continue;
        filtered[it.name()] = *it;
    }
    map = filtered;
}

void filterSearchIndex(Json::Value& root,
                       const std::set<std::string>& allowedPages,
                       const std::vector<std::string>& memberRoles)
{
    if (root.isArray())
    {
        Json::Value filtered(Json::arrayValue);
        for (const auto& item : root)
        {
            const bool isPage = item.isObject() &&
                                item.isMember("entries") &&
                                item["entries"].isArray();
            if (isPage)
            {
                if (!searchPageAllowed(item, allowedPages, memberRoles))
                    continue;
                Json::Value copy = item;
                filterEntryArray(copy["entries"], allowedPages, memberRoles,
                                 true);
                filtered.append(copy);
            }
            else if (searchEntryAllowed(item, allowedPages, memberRoles,
                                        false))
            {
                filtered.append(item);
            }
        }
        root = filtered;
        return;
    }
    if (!root.isObject())
        return;
    if (root.isMember("pages"))
    {
        if (root["pages"].isArray())
            filterPageArray(root["pages"], allowedPages, memberRoles);
        else if (root["pages"].isObject())
            filterPagesMap(root["pages"], allowedPages, memberRoles);
    }
    for (const char* key :
         {"entries", "documents", "items", "records", "results", "sections",
          "index"})
    {
        if (!root.isMember(key))
            continue;
        if (root[key].isArray())
            filterEntryArray(root[key], allowedPages, memberRoles, false);
        else if (root[key].isObject())
            filterEntriesMap(root[key], allowedPages, memberRoles);
    }
}

bool collectAllowedPages(const Json::Value& manifest,
                         const std::vector<std::string>& memberRoles,
                         std::set<std::string>& allowedPages)
{
    allowedPages.clear();
    if (!manifest.isObject())
        return false;
    const Json::Value& pages = manifest["pages"];
    if (!pages.isObject())
        return false;
    for (auto it = pages.begin(); it != pages.end(); ++it)
    {
        const Json::Value& page = *it;
        if (!page.isObject())
            continue;
        const Json::Value& roles = page["roles"];
        if (!roles.isArray())
            continue;
        bool matched = false;
        for (const auto& role : roles)
        {
            if (!role.isString())
                continue;
            const std::string code = upperCopy(role.asString());
            for (const auto& memberRole : memberRoles)
            {
                if (upperCopy(memberRole) == code)
                {
                    matched = true;
                    break;
                }
            }
            if (matched)
                break;
        }
        if (matched)
            allowedPages.insert(normalizePageKey(it.name()));
    }
    return true;
}

bool pageAllowedForMember(const Json::Value& manifest,
                          const std::string& relative,
                          const std::vector<std::string>& memberRoles)
{
    if (!manifest.isObject())
        return false;
    const Json::Value& pages = manifest["pages"];
    if (!pages.isObject())
        return false;
    for (auto it = pages.begin(); it != pages.end(); ++it)
    {
        if (normalizePageKey(it.name()) != relative)
            continue;
        const Json::Value& page = *it;
        if (!page.isObject())
            return false;
        const Json::Value& roles = page["roles"];
        if (!roles.isArray())
            return false;
        for (const auto& role : roles)
        {
            if (!role.isString())
                continue;
            const std::string code = upperCopy(role.asString());
            for (const auto& memberRole : memberRoles)
            {
                if (upperCopy(memberRole) == code)
                    return true;
            }
        }
        return false;
    }
    return false;
}

struct ByteRange
{
    bool requested{false};
    bool satisfiable{false};
    std::size_t start{0};
    std::size_t end{0};
};

bool parseSizeT(const std::string& text, std::size_t& value)
{
    if (text.empty())
        return false;
    for (const unsigned char character : text)
    {
        if (!std::isdigit(character))
            return false;
    }
    std::size_t parsed = 0;
    const auto result =
        std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() ||
        result.ptr != text.data() + text.size())
        return false;
    value = parsed;
    return true;
}

ByteRange parseRangeHeader(const std::string& header, std::size_t size)
{
    ByteRange result;
    const std::string value = trimCopy(header);
    if (value.empty())
        return result;
    if (value.rfind("bytes=", 0) != 0)
        return result;
    result.requested = true;
    std::string spec = trimCopy(value.substr(6));
    if (spec.empty() || spec.find(',') != std::string::npos)
        return result;
    const auto dash = spec.find('-');
    if (dash == std::string::npos)
        return result;
    const std::string startText = trimCopy(spec.substr(0, dash));
    const std::string endText = trimCopy(spec.substr(dash + 1));
    if (startText.empty())
    {
        std::size_t suffix = 0;
        if (!parseSizeT(endText, suffix) || suffix == 0 || size == 0)
            return result;
        result.start = suffix >= size ? 0 : size - suffix;
        result.end = size - 1;
        result.satisfiable = true;
        return result;
    }
    std::size_t start = 0;
    if (!parseSizeT(startText, start) || start >= size)
        return result;
    std::size_t end = size - 1;
    if (!endText.empty())
    {
        if (!parseSizeT(endText, end) || end < start)
            return result;
        if (end >= size)
            end = size - 1;
    }
    result.start = start;
    result.end = end;
    result.satisfiable = true;
    return result;
}

drogon::HttpResponsePtr serveGuideFile(
    const std::filesystem::path& filePath,
    const std::string& extension,
    const drogon::HttpRequestPtr& request)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(filePath, error))
        return guideErrorResponse(404, "NOT_FOUND", "Not found");
    const auto rawSize = std::filesystem::file_size(filePath, error);
    if (error)
        return guideErrorResponse(404, "NOT_FOUND", "Not found");
    const std::size_t size = static_cast<std::size_t>(rawSize);
    const std::string mime = guideContentType(extension);
    const std::string cacheControl =
        (extension == "html" || extension == "json")
            ? "no-cache, no-transform"
            : "private, max-age=3600";
    const ByteRange range =
        parseRangeHeader(request->getHeader("range"), size);
    if (range.requested && !range.satisfiable)
    {
        auto response = drogon::HttpResponse::newHttpResponse();
        response->setStatusCode(
            drogon::k416RequestedRangeNotSatisfiable);
        response->setContentTypeString(mime);
        response->addHeader("Content-Range",
                            "bytes */" + std::to_string(size));
        response->addHeader("Accept-Ranges", "bytes");
        applyGuideSecurityHeaders(response, cacheControl);
        return response;
    }
    drogon::HttpResponsePtr response;
    if (range.requested)
    {
        const std::size_t offset = range.start;
        const std::size_t length = range.end - range.start + 1;
        response = drogon::HttpResponse::newFileResponse(
            filePath.string(), offset, length, false, "", drogon::CT_NONE,
            "", request);
        if (response->statusCode() ==
            drogon::k416RequestedRangeNotSatisfiable)
        {
            response->setContentTypeString(mime);
            response->addHeader("Content-Range",
                                "bytes */" + std::to_string(size));
            response->addHeader("Accept-Ranges", "bytes");
            applyGuideSecurityHeaders(response, cacheControl);
            return response;
        }
        response->setStatusCode(drogon::k206PartialContent);
        response->addHeader("Content-Range",
                            "bytes " + std::to_string(offset) + "-" +
                                std::to_string(offset + length - 1) + "/" +
                                std::to_string(size));
    }
    else
    {
        response = drogon::HttpResponse::newFileResponse(
            filePath.string(), 0, 0, false, "", drogon::CT_NONE, "",
            request);
    }
    response->setContentTypeString(mime);
    response->addHeader("Accept-Ranges", "bytes");
    applyGuideSecurityHeaders(response, cacheControl);
    return response;
}

bool pathWithinRoot(const std::filesystem::path& root,
                    const std::filesystem::path& candidate)
{
    auto rootPart = root.begin();
    auto candidatePart = candidate.begin();
    for (; rootPart != root.end(); ++rootPart, ++candidatePart)
    {
        if (candidatePart == candidate.end() ||
            rootPart->string() != candidatePart->string())
            return false;
    }
    return candidatePart != candidate.end();
}

drogon::HttpResponsePtr handleGuideRequest(
    const drogon::HttpRequestPtr& request,
    const std::filesystem::path& adminGuideRoot)
{
    static const std::string prefix = "/guide/admin";
    const std::string& rawPath = request->path();
    if (rawPath != prefix && rawPath.rfind(prefix + "/", 0) != 0)
        return nullptr;

    if (request->method() != drogon::Get &&
        request->method() != drogon::Head)
    {
        auto response = dcms::web::errorResponse(
            405, "METHOD_NOT_ALLOWED", "Method not allowed");
        response->addHeader("Allow", "GET, HEAD");
        applyGuideSecurityHeaders(response, "no-cache, no-transform");
        return response;
    }

    std::string decodedPath;
    if (!percentDecode(rawPath, decodedPath) ||
        (decodedPath != prefix &&
         decodedPath.rfind(prefix + "/", 0) != 0))
        return guideErrorResponse(404, "NOT_FOUND", "Not found");

    std::string relative;
    if (decodedPath == prefix || decodedPath == prefix + "/")
        relative = "index.html";
    else
    {
        relative = decodedPath.substr(prefix.size() + 1);
        if (relative.empty())
            relative = "index.html";
        else if (relative.back() == '/')
            relative += "index.html";
    }

    std::vector<std::string> segments;
    std::size_t start = 0;
    while (start <= relative.size())
    {
        const auto slash = relative.find('/', start);
        const std::string segment = relative.substr(
            start, slash == std::string::npos ? std::string::npos
                                              : slash - start);
        if (segment.empty() || segment == "." || segment == "..")
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        for (const unsigned char character : segment)
        {
            if (character == '\\' || character == ':' ||
                character < 0x20 || character == 0x7f)
                return guideErrorResponse(404, "NOT_FOUND", "Not found");
        }
        segments.push_back(segment);
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    if (segments.empty())
        return guideErrorResponse(404, "NOT_FOUND", "Not found");

    const std::string& fileName = segments.back();
    const auto dot = fileName.rfind('.');
    if (dot == std::string::npos)
        return guideErrorResponse(404, "NOT_FOUND", "Not found");
    std::string extension = fileName.substr(dot + 1);
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) {
                       return static_cast<char>(std::tolower(c));
                   });
    static const std::set<std::string> allowedExtensions = {
        "html", "css", "js", "json", "svg", "png", "jpg", "jpeg", "gif",
        "webp", "ico", "mp4", "webm", "vtt", "woff", "woff2", "ttf", "txt"};
    if (allowedExtensions.count(extension) == 0)
        return guideErrorResponse(404, "NOT_FOUND", "Not found");
    const bool isHtml = extension == "html";
    const bool isSearchIndex = relative == "search-index.json";

    std::optional<dcms::application::AuthContext> context;
    try
    {
        context = dcms::application::findAuthContext(request);
    }
    catch (const std::exception& error)
    {
        LOG_ERROR << "guide auth lookup failed: " << error.what();
        return guideErrorResponse(500, "INTERNAL_ERROR",
                                  "The operation could not be completed");
    }

    const std::optional<Json::Value> manifest =
        readJsonFile(adminGuideRoot / "manifest.json");

    if (isSearchIndex)
    {
        if (!context)
            return guideErrorResponse(401, "UNAUTHENTICATED",
                                      "A valid session is required");
        if (!manifest || !manifest->isObject())
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        const auto staffRoles = staffRolesFromManifest(&*manifest);
        if (!memberHasAnyRole(context->member.roles, staffRoles))
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        std::set<std::string> allowedPages;
        if (!collectAllowedPages(*manifest, context->member.roles,
                                 allowedPages))
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        auto searchIndex =
            readJsonFile(adminGuideRoot / "search-index.json");
        if (!searchIndex ||
            (!searchIndex->isObject() && !searchIndex->isArray()))
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        filterSearchIndex(*searchIndex, allowedPages,
                          context->member.roles);
        auto response = dcms::web::jsonResponse(*searchIndex);
        applyGuideSecurityHeaders(response, "no-cache, no-transform");
        return response;
    }

    if (isHtml)
    {
        if (!context)
        {
            std::string next = decodedPath;
            const std::string query = request->query();
            if (!query.empty())
                next += "?" + query;
            auto response = drogon::HttpResponse::newHttpResponse();
            response->setStatusCode(drogon::k302Found);
            response->addHeader(
                "Location",
                "/login.html?expired=1&next=" + urlEncodeComponent(next));
            applyGuideSecurityHeaders(response, "no-cache, no-transform");
            return response;
        }
        if (!manifest || !manifest->isObject())
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        const auto staffRoles = staffRolesFromManifest(&*manifest);
        if (!memberHasAnyRole(context->member.roles, staffRoles))
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        if (!pageAllowedForMember(*manifest, relative,
                                  context->member.roles))
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
    }
    else
    {
        if (!context)
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
        const auto staffRoles =
            staffRolesFromManifest(manifest ? &*manifest : nullptr);
        if (!memberHasAnyRole(context->member.roles, staffRoles))
            return guideErrorResponse(404, "NOT_FOUND", "Not found");
    }

    std::filesystem::path candidate = adminGuideRoot;
    for (const auto& segment : segments)
        candidate /= segment;
    std::error_code error;
    const auto canonicalRoot =
        std::filesystem::weakly_canonical(adminGuideRoot, error);
    if (error)
        return guideErrorResponse(404, "NOT_FOUND", "Not found");
    const auto canonicalCandidate =
        std::filesystem::weakly_canonical(candidate, error);
    if (error || !pathWithinRoot(canonicalRoot, canonicalCandidate) ||
        !std::filesystem::is_regular_file(canonicalCandidate, error))
        return guideErrorResponse(404, "NOT_FOUND", "Not found");
    return serveGuideFile(canonicalCandidate, extension, request);
}

int runServer()
{
    auto config = dcms::infrastructure::Config::loadFromEnvironment();
    dcms::infrastructure::setRuntimeConfig(config);
    dcms::infrastructure::Database::initialize(config);

    std::thread([] {
        int ticks = 0;
        while (true)
        {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            try
            {
                dcms::infrastructure::processOutboxOnce();
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "outbox worker: " << error.what();
            }
            ++ticks;
            if (ticks % 3600 == 0)
            {
                try
                {
                    dcms::application::createDueAuditSnapshots();
                }
                catch (const std::exception& error)
                {
                    LOG_WARN << "audit snapshot worker: " << error.what();
                }
                try
                {
                    auto& client = dcms::infrastructure::Database::client();
                    dcms::infrastructure::repositories::MaintenanceRepository::
                        deleteExpiredSessions(client);
                    dcms::infrastructure::repositories::MaintenanceRepository::
                        deleteStaleIdempotencyKeys(client);
                    dcms::application::EvidenceService::collectGarbage();
                }
                catch (const std::exception& error)
                {
                    LOG_WARN << "retention worker: " << error.what();
                }
            }
            if (ticks % 15 != 0)
                continue;
            try
            {
                dcms::application::closeExpiredAuctions();
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "auction scheduler: " << error.what();
            }
            try
            {
                dcms::application::GovernanceService::settleDueProposals();
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "governance scheduler: " << error.what();
            }
            try
            {
                dcms::application::BuildLabService::expireGameTurns();
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "build lab scheduler: " << error.what();
            }
            try
            {
                dcms::application::SanctionService::expireSanctions();
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "sanction scheduler: " << error.what();
            }
            try
            {
                dcms::application::CommunityObjectiveService::settleDue();
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "community objective scheduler: " << error.what();
            }
            try
            {
                dcms::application::AbuseFlagService::scanDue();
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "abuse scan scheduler: " << error.what();
            }
            if (!dcms::infrastructure::runtimeConfig().evidenceScannerCommand.empty())
            {
                try
                {
                    dcms::application::EvidenceService::scanPending(
                        dcms::infrastructure::runtimeConfig().evidenceScannerCommand,
                        10);
                }
                catch (const std::exception& error)
                {
                    LOG_WARN << "evidence scanner: " << error.what();
                }
            }
        }
    }).detach();

    const auto webRoot =
        std::filesystem::absolute(envOr("DCMS_STATIC_DIR", "frontend/public"))
            .lexically_normal();
    const std::string adminGuideSetting =
        envOr("DCMS_ADMIN_GUIDE_DIR", "");
    const auto adminGuideRoot =
        std::filesystem::absolute(
            adminGuideSetting.empty()
                ? webRoot.parent_path() / "guide-admin"
                : std::filesystem::path(adminGuideSetting))
            .lexically_normal();
    std::vector<const char*> requiredStatic = {"index.html", "login.html"};
    if (config.environment != "test")
    {
        // Generated browser bundles are absent in API-only CI test jobs.
        for (const char* asset :
             {"assets/app.js", "assets/login.js", "css/app.css",
              "guide/index.html", "guide/manifest.json", "docs/index.html"})
            requiredStatic.push_back(asset);
    }
    for (const char* required : requiredStatic)
    {
        if (!std::filesystem::is_regular_file(webRoot / required))
            throw std::runtime_error(
                "frontend asset missing: " + (webRoot / required).string() +
                "; set DCMS_STATIC_DIR to the installed frontend directory");
    }
    if (config.environment != "test")
    {
        for (const char* asset : {"index.html", "manifest.json"})
        {
            if (!std::filesystem::is_regular_file(adminGuideRoot / asset))
                throw std::runtime_error(
                    "admin guide asset missing: " +
                    (adminGuideRoot / asset).string() +
                    "; set DCMS_ADMIN_GUIDE_DIR to the installed admin guide "
                    "directory or install guide-admin beside DCMS_STATIC_DIR");
        }
    }
    drogon::app().setDocumentRoot(webRoot.string());
    drogon::app().registerCustomExtensionMime("vtt", "text/vtt");

    drogon::app().setClientMaxBodySize(1024 * 1024);
    drogon::app().enableServerHeader(false);
    std::vector<std::pair<std::string, std::string>> staticHeaders = {
        // Cloudflare injects a per-request inline JS-detections script into HTML
        // unless the response forbids transforms; a static CSP hash cannot match it.
        {"Cache-Control", "no-cache, no-transform"},
        {"X-Content-Type-Options", "nosniff"},
        {"X-Frame-Options", "DENY"},
        {"Referrer-Policy", "same-origin"},
        {"Cross-Origin-Opener-Policy", "same-origin"},
        {"Cross-Origin-Resource-Policy", "same-origin"},
        {"Permissions-Policy",
         "camera=(), microphone=(), geolocation=(), payment=(), usb=()"},
        // Cloudflare Web Analytics may load its beacon from this origin.
        {"Content-Security-Policy", contentSecurityPolicy("/")}};
    if (config.cookieSecure)
        staticHeaders.emplace_back("Strict-Transport-Security",
                                   "max-age=31536000; includeSubDomains");
    drogon::app().setStaticFileHeaders(staticHeaders);
    // Only serve real frontend assets. Without this allow-list a misplaced
    // document root would hand out .env, backups, or source files.
    drogon::app().setFileTypes({"html", "css", "js", "json", "txt", "svg",
                                "png", "jpg", "jpeg", "gif", "ico", "webp",
                                "woff", "woff2", "ttf", "map", "mp4", "webm",
                                "vtt"});
    const unsigned int threads =
        config.httpThreads > 0
            ? static_cast<unsigned int>(config.httpThreads)
            : std::max(4u, std::thread::hardware_concurrency());
    drogon::app().setThreadNum(threads);
    drogon::app().addListener(config.listenAddress, config.listenPort);
    drogon::app().registerHandler(
        "/api/v1/health",
        [](const drogon::HttpRequestPtr& request,
           std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
            callback(healthHandler(request));
        },
        {drogon::Get});

    struct ApiWindow
    {
        std::chrono::steady_clock::time_point start;
        int requests{0};
    };
    auto requestWindows = std::make_shared<std::unordered_map<std::string, ApiWindow>>();
    auto requestMutex = std::make_shared<std::mutex>();
    const bool rateLimitDisabled =
        envOr("DCMS_DISABLE_RATE_LIMIT", "") == "1" &&
        config.environment != "production";
    drogon::app().registerSyncAdvice(
        [requestWindows, requestMutex, rateLimitDisabled](const drogon::HttpRequestPtr& request)
            -> drogon::HttpResponsePtr {
            if (rateLimitDisabled)
                return nullptr;
            const std::string path = request->path();
            if (path.rfind("/api/", 0) != 0)
                return nullptr;
            const auto now = std::chrono::steady_clock::now();
            std::lock_guard<std::mutex> lock(*requestMutex);
            const std::string key = dcms::web::clientIp(request);
            auto& window = (*requestWindows)[key];
            if (window.requests == 0 ||
                now - window.start >= std::chrono::minutes(1))
            {
                window.start = now;
                window.requests = 0;
            }
            ++window.requests;
            if (requestWindows->size() > 10000)
            {
                // Evict only idle windows. Clearing the map would reset every
                // other client's budget and let a unique-IP flood lift limits.
                for (auto iterator = requestWindows->begin();
                     iterator != requestWindows->end();)
                {
                    if (now - iterator->second.start >= std::chrono::minutes(1))
                        iterator = requestWindows->erase(iterator);
                    else
                        ++iterator;
                }
                if (requestWindows->size() > 20000)
                    return dcms::web::errorResponse(
                        429,
                        "TOO_MANY_REQUESTS",
                        "Too many requests; retry later");
            }
            if (window.requests > 600)
                return dcms::web::errorResponse(
                    429,
                    "TOO_MANY_REQUESTS",
                    "Too many requests; retry later");
            return nullptr;
        });

    drogon::app().registerPreRoutingAdvice(
        [adminGuideRoot](const drogon::HttpRequestPtr& request,
                         drogon::AdviceCallback&& callback,
                         drogon::AdviceChainCallback&& chain) {
            if (auto response =
                    handleGuideRequest(request, adminGuideRoot))
            {
                callback(std::move(response));
                return;
            }
            chain();
        });

    drogon::app().registerPreRoutingAdvice(
        [](const drogon::HttpRequestPtr& request,
           drogon::AdviceCallback&& callback,
           drogon::AdviceChainCallback&& chain) {
            if (dcms::application::FeatureService::allows(request->path()))
            {
                chain();
                return;
            }
            if (dcms::application::FeatureService::maintenanceMode())
                callback(dcms::web::errorResponse(
                    503,
                    "SERVICE_UNAVAILABLE",
                    "The deployment is in maintenance mode"));
            else
                callback(dcms::web::errorResponse(
                    403,
                    "FEATURE_DISABLED",
                    "This feature is disabled for this deployment"));
        });

    drogon::app().registerPostHandlingAdvice(
        [](const drogon::HttpRequestPtr& request,
           const drogon::HttpResponsePtr& response) {
            if (!response)
                return;
            response->addHeader("X-Content-Type-Options", "nosniff");
            response->addHeader("X-Frame-Options", "DENY");
            response->addHeader("Referrer-Policy", "same-origin");
            response->addHeader(
                "Content-Security-Policy",
                contentSecurityPolicy(request ? request->path()
                                              : std::string()));
            if (dcms::infrastructure::runtimeConfig().cookieSecure)
                response->addHeader(
                    "Strict-Transport-Security",
                    "max-age=31536000; includeSubDomains");
        });

    drogon::app().registerPreSendingAdvice(
        [](const drogon::HttpRequestPtr& request,
           const drogon::HttpResponsePtr& response) {
            if (!request || !response)
                return;
            response->addHeader(
                "Content-Security-Policy",
                contentSecurityPolicy(request->path()));
        });

    LOG_INFO << "DCMS listening on " << config.listenAddress << ':'
             << config.listenPort;
    drogon::app().run();
    return 0;
}

}  // namespace

int main(int argc, char* argv[])
{
    loadDotEnv(".env");
    dcms::infrastructure::initializeSecurity();

    bool migrate = false;
    bool seed = false;
    bool loadContent = false;
    bool classroom = false;
    bool scanEvidence = false;
    bool collectEvidenceGarbage = false;
    std::string scanCommand;
    std::string classroomSlug;
    std::string classroomName;
    std::string aiPriceFile;

    enum class MemberCommand
    {
        None,
        Create,
        List,
        Status,
        Roles,
        ResetPassword
    };
    MemberCommand memberCommand = MemberCommand::None;
    std::string memberUsername;
    std::string memberDisplayName;
    std::string memberRoles;
    std::string memberStatus;

    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];
        if (argument == "--migrate")
            migrate = true;
        else if (argument == "--seed-dev")
            seed = true;
        else if (argument == "--load-content")
            loadContent = true;
        else if (argument == "--import-ai-prices")
        {
            if (i + 1 >= argc)
            {
                std::cerr << "--import-ai-prices requires <json-file>\n";
                return 2;
            }
            aiPriceFile = argv[++i];
        }
        else if (argument == "--scan-evidence")
        {
            scanEvidence = true;
            if (i + 1 < argc && argv[i + 1][0] != '-')
                scanCommand = argv[++i];
        }
        else if (argument == "--collect-evidence-garbage")
            collectEvidenceGarbage = true;
        else if (argument == "--bootstrap-member")
        {
            if (i + 2 >= argc)
            {
                std::cerr << "--bootstrap-member requires <username> "
                             "<display-name> [roles]\n";
                return 2;
            }
            memberCommand = MemberCommand::Create;
            memberUsername = argv[++i];
            memberDisplayName = argv[++i];
            memberRoles = "ADMIN,DMC_MEMBER,MARKET_ADMIN,BOUNTY_REVIEWER";
            if (i + 1 < argc && argv[i + 1][0] != '-')
                memberRoles = argv[++i];
        }
        else if (argument == "--add-admin")
        {
            if (i + 2 >= argc)
            {
                std::cerr << "--add-admin requires <username> <display-name>\n";
                return 2;
            }
            memberCommand = MemberCommand::Create;
            memberUsername = argv[++i];
            memberDisplayName = argv[++i];
            memberRoles = "ADMIN,DMC_MEMBER,MARKET_ADMIN,BOUNTY_REVIEWER";
        }
        else if (argument == "--create-member")
        {
            if (i + 2 >= argc)
            {
                std::cerr << "--create-member requires <username> "
                             "<display-name> [roles]\n";
                return 2;
            }
            memberCommand = MemberCommand::Create;
            memberUsername = argv[++i];
            memberDisplayName = argv[++i];
            memberRoles = "MEMBER";
            if (i + 1 < argc && argv[i + 1][0] != '-')
                memberRoles = argv[++i];
        }
        else if (argument == "--list-members")
            memberCommand = MemberCommand::List;
        else if (argument == "--set-member-status")
        {
            if (i + 2 >= argc)
            {
                std::cerr << "--set-member-status requires <username> "
                             "<ACTIVE|SUSPENDED>\n";
                return 2;
            }
            memberCommand = MemberCommand::Status;
            memberUsername = argv[++i];
            memberStatus = argv[++i];
        }
        else if (argument == "--set-member-roles")
        {
            if (i + 2 >= argc)
            {
                std::cerr << "--set-member-roles requires <username> <role,...>\n";
                return 2;
            }
            memberCommand = MemberCommand::Roles;
            memberUsername = argv[++i];
            memberRoles = argv[++i];
        }
        else if (argument == "--reset-member-password")
        {
            if (i + 1 >= argc)
            {
                std::cerr << "--reset-member-password requires <username>\n";
                return 2;
            }
            memberCommand = MemberCommand::ResetPassword;
            memberUsername = argv[++i];
        }
        else if (argument == "--create-classroom")
        {
            if (i + 2 >= argc)
            {
                std::cerr << "--create-classroom requires <slug> <name>\n";
                return 2;
            }
            classroom = true;
            classroomSlug = argv[++i];
            classroomName = argv[++i];
        }
        else if (argument == "--help" || argument == "-h")
        {
            printHelp();
            return 0;
        }
        else
        {
            std::cerr << "Unknown argument: " << argument << '\n';
            printHelp();
            return 2;
        }
    }

    try
    {
        if (migrate)
        {
            const auto config = databaseOnlyConfig();
            const std::string directory = envOr(
                "DCMS_MIGRATIONS_DIR",
                config.databasePath.empty() ? "database/migrations-postgres"
                                            : "database/migrations-sqlite");
            dcms::infrastructure::runMigrations(config, directory);
            std::cout << "Migrations complete.\n";
            return 0;
        }
        if (seed)
        {
            if (envOr("DCMS_ENV", "development") == "production")
            {
                std::cerr << "Refusing to seed development data in production.\n";
                return 1;
            }
            const auto config = databaseOnlyConfig();
            Json::Value summary = dcms::infrastructure::seedDevelopment(config);
            summary["game_content"] = dcms::infrastructure::loadGameContent(
                envOr("DCMS_CONTENT_DIR", "content"));
            printJson(summary);
            return 0;
        }
        if (scanEvidence)
        {
            const auto config = databaseOnlyConfig();
            dcms::infrastructure::Database::initialize(config);
            const std::string command =
                scanCommand.empty()
                    ? envOr("DCMS_EVIDENCE_SCANNER", "")
                    : scanCommand;
            if (command.empty())
            {
                std::cerr << "--scan-evidence requires a command or "
                             "DCMS_EVIDENCE_SCANNER\n";
                return 2;
            }
            const int scanned =
                dcms::application::EvidenceService::scanPending(command, 200);
            Json::Value summary;
            summary["scanned"] = scanned;
            printJson(summary);
            return 0;
        }
        if (collectEvidenceGarbage)
        {
            const auto config = databaseOnlyConfig();
            dcms::infrastructure::Database::initialize(config);
            printJson(dcms::application::EvidenceService::collectGarbage());
            return 0;
        }
        if (!aiPriceFile.empty())
        {
            const auto config = databaseOnlyConfig();
            dcms::infrastructure::Database::initialize(config);
            std::ifstream input(aiPriceFile, std::ios::binary);
            if (!input)
            {
                std::cerr << "Could not open AI price file: " << aiPriceFile << '\n';
                return 2;
            }
            Json::CharReaderBuilder builder;
            builder["collectComments"] = false;
            Json::Value document;
            std::string errors;
            if (!Json::parseFromStream(builder, input, &document, &errors))
            {
                std::cerr << "Invalid AI price JSON: " << errors << '\n';
                return 2;
            }
            const Json::Value models =
                document.isArray() ? document : document["models"];
            if (!models.isArray())
            {
                std::cerr << "AI price file must be an array or {models: []}\n";
                return 2;
            }
            auto adminRows =
                dcms::infrastructure::repositories::MaintenanceRepository::
                    firstActiveAdministrator(
                        dcms::infrastructure::Database::client());
            if (adminRows.empty())
            {
                std::cerr << "No active administrator is available for the import\n";
                return 2;
            }
            dcms::application::AuthContext context;
            context.member.id = adminRows[0]["member_id"].as<std::string>();
            context.member.organizationId =
                adminRows[0]["organization_id"].as<std::string>();
            context.member.roles = {"ADMIN"};

            Json::Value summary;
            Json::Value imported(Json::arrayValue);
            int count = 0;
            for (const auto& model : models)
            {
                dcms::application::AiSubsidyService::createModel(context, model);
                imported.append(model.get("provider", "").asString() + "/" +
                                model.get("model_name", "").asString() + "@" +
                                model.get("model_version", "").asString());
                ++count;
            }
            summary["imported"] = count;
            summary["models"] = imported;
            printJson(summary);
            return 0;
        }
        if (loadContent)
        {
            const auto config = databaseOnlyConfig();
            dcms::infrastructure::Database::initialize(config);
            printJson(dcms::infrastructure::loadGameContent(
                envOr("DCMS_CONTENT_DIR", "content")));
            return 0;
        }
        if (memberCommand != MemberCommand::None)
        {
            const auto config = databaseOnlyConfig();
            Json::Value summary;
            switch (memberCommand)
            {
                case MemberCommand::Create:
                    summary = dcms::infrastructure::createMember(
                        config,
                        memberUsername,
                        memberDisplayName,
                        splitList(memberRoles),
                        adminPassword());
                    break;
                case MemberCommand::List:
                    summary = dcms::infrastructure::listMembers(config);
                    break;
                case MemberCommand::Status:
                    summary = dcms::infrastructure::setMemberStatus(
                        config, memberUsername, memberStatus);
                    break;
                case MemberCommand::Roles:
                    summary = dcms::infrastructure::setMemberRoles(
                        config, memberUsername, splitList(memberRoles));
                    break;
                case MemberCommand::ResetPassword:
                    summary = dcms::infrastructure::resetMemberPassword(
                        config, memberUsername, adminPassword());
                    break;
                case MemberCommand::None:
                    break;
            }
            printJson(summary);
            return 0;
        }
        if (classroom)
        {
            const auto config = databaseOnlyConfig();
            printJson(dcms::infrastructure::createClassroomOrganization(
                config, classroomSlug, classroomName));
            return 0;
        }
        return runServer();
    }
    catch (const std::exception& error)
    {
        std::cerr << "dcms-server: " << error.what() << '\n';
        return 1;
    }
}

