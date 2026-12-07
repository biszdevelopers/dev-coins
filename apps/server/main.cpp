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
#include "infrastructure/database/ClassroomSeed.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/database/DevelopmentSeed.h"
#include "infrastructure/database/Migrations.h"
#include "infrastructure/outbox/Outbox.h"
#include "infrastructure/security/Security.h"
#include "application/treasury/AuctionService.h"
#include "application/report/AuditSnapshotService.h"
#include "web/HttpSupport.h"

namespace {

std::string envOr(const char* name, const std::string& fallback)
{
    const char* value = std::getenv(name);
    return value != nullptr && *value != '\0' ? std::string(value) : fallback;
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
    if (config.databaseUrl.empty())
        throw std::runtime_error("DCMS_DATABASE_URL is not set");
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
        << "  dcms-server --create-classroom <slug> <name>\n"
        << "                              create an isolated simulation classroom\n"
        << "  dcms-server --help          show this help\n";
}

drogon::HttpResponsePtr healthHandler(const drogon::HttpRequestPtr&)
{
    Json::Value body;
    try
    {
        dcms::infrastructure::Database::client()->execSqlSync("SELECT 1");
        body["status"] = "ok";
    }
    catch (const std::exception& error)
    {
        LOG_ERROR << "health check failed: " << error.what();
        body["status"] = "degraded";
        return dcms::web::jsonResponse(body, 503);
    }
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
        }
    }).detach();

    const auto webRoot =
        std::filesystem::absolute(envOr("DCMS_STATIC_DIR", "frontend/public"));
    if (std::filesystem::exists(webRoot))
        drogon::app().setDocumentRoot(webRoot.string());
    else
        LOG_WARN << "frontend/public not found; serving API only";

    drogon::app().setClientMaxBodySize(1024 * 1024);
    drogon::app().enableServerHeader(false);
    std::vector<std::pair<std::string, std::string>> staticHeaders = {
        {"X-Content-Type-Options", "nosniff"},
        {"X-Frame-Options", "DENY"},
        {"Referrer-Policy", "same-origin"},
        {"Permissions-Policy",
         "camera=(), microphone=(), geolocation=(), payment=()"},
        {"Content-Security-Policy",
         "default-src 'self'; script-src 'self'; style-src 'self'; "
         "img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'; "
         "base-uri 'self'; form-action 'self'; object-src 'none'"}};
    if (config.cookieSecure)
        staticHeaders.emplace_back("Strict-Transport-Security",
                                   "max-age=31536000; includeSubDomains");
    drogon::app().setStaticFileHeaders(staticHeaders);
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
    drogon::app().registerSyncAdvice(
        [requestWindows, requestMutex](const drogon::HttpRequestPtr& request)
            -> drogon::HttpResponsePtr {
            const std::string path = request->path();
            if (path.rfind("/api/", 0) != 0)
                return nullptr;
            const auto now = std::chrono::steady_clock::now();
            std::lock_guard<std::mutex> lock(*requestMutex);
            auto& window = (*requestWindows)[request->peerAddr().toIp()];
            if (window.requests == 0 ||
                now - window.start >= std::chrono::minutes(1))
            {
                window.start = now;
                window.requests = 0;
            }
            ++window.requests;
            if (requestWindows->size() > 10000)
                requestWindows->clear();
            if (window.requests > 600)
                return dcms::web::errorResponse(
                    429,
                    "TOO_MANY_REQUESTS",
                    "Too many requests; retry later");
            return nullptr;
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
                "default-src 'self'; script-src 'self'; style-src 'self'; "
                "img-src 'self' data:; connect-src 'self'; "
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
    bool classroom = false;
    std::string classroomSlug;
    std::string classroomName;
    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];
        if (argument == "--migrate")
            migrate = true;
        else if (argument == "--seed-dev")
            seed = true;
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
            const std::string directory =
                envOr("DCMS_MIGRATIONS_DIR", "database/migrations");
            dcms::infrastructure::runMigrations(config.databaseUrl, directory);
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
            const auto summary = dcms::infrastructure::seedDevelopment(config);
            Json::StreamWriterBuilder builder;
            builder["indentation"] = "  ";
            std::cout << Json::writeString(builder, summary) << '\n';
            return 0;
        }
        if (classroom)
        {
            const auto config = databaseOnlyConfig();
            const auto summary = dcms::infrastructure::createClassroomOrganization(
                config, classroomSlug, classroomName);
            Json::StreamWriterBuilder builder;
            builder["indentation"] = "  ";
            std::cout << Json::writeString(builder, summary) << '\n';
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

