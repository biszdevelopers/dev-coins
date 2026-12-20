#include <drogon/drogon.h>

#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>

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
        std::filesystem::absolute(envOr("DCMS_STATIC_DIR", "frontend/public"));
    std::vector<const char*> requiredStatic = {"index.html", "login.html"};
    if (config.environment != "test")
    {
        // Generated browser bundles are absent in API-only CI test jobs.
        for (const char* asset :
             {"assets/app.js", "assets/login.js", "css/app.css"})
            requiredStatic.push_back(asset);
    }
    for (const char* required : requiredStatic)
    {
        if (!std::filesystem::is_regular_file(webRoot / required))
            throw std::runtime_error(
                "frontend asset missing: " + (webRoot / required).string() +
                "; set DCMS_STATIC_DIR to the installed frontend directory");
    }
    drogon::app().setDocumentRoot(webRoot.string());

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
        {"Content-Security-Policy",
         "default-src 'self'; script-src 'self' "
         "https://static.cloudflareinsights.com; "
         "style-src 'self'; img-src 'self' data:; connect-src 'self' https://cloudflareinsights.com; "
         "frame-ancestors 'none'; base-uri 'self'; form-action 'self'; "
         "object-src 'none'"}};
    if (config.cookieSecure)
        staticHeaders.emplace_back("Strict-Transport-Security",
                                   "max-age=31536000; includeSubDomains");
    drogon::app().setStaticFileHeaders(staticHeaders);
    // Only serve real frontend assets. Without this allow-list a misplaced
    // document root would hand out .env, backups, or source files.
    drogon::app().setFileTypes({"html", "css", "js", "json", "txt", "svg",
                                "png", "jpg", "jpeg", "gif", "ico", "webp",
                                "woff", "woff2", "ttf", "map"});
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
        [](const drogon::HttpRequestPtr&, const drogon::HttpResponsePtr& response) {
            if (!response)
                return;
            response->addHeader("X-Content-Type-Options", "nosniff");
            response->addHeader("X-Frame-Options", "DENY");
            response->addHeader("Referrer-Policy", "same-origin");
            response->addHeader(
                "Content-Security-Policy",
                "default-src 'self'; script-src 'self' "
                "https://static.cloudflareinsights.com; "
                "style-src 'self'; img-src 'self' data:; connect-src 'self' https://cloudflareinsights.com; "
                "frame-ancestors 'none'; base-uri 'self'; form-action 'self'; "
                "object-src 'none'");
            if (dcms::infrastructure::runtimeConfig().cookieSecure)
                response->addHeader(
                    "Strict-Transport-Security",
                    "max-age=31536000; includeSubDomains");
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

