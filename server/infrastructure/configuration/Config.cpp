#include "infrastructure/configuration/Config.h"

#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace dcms::infrastructure {
namespace {

std::string envOr(const char* name, const std::string& fallback){
    const char* value = std::getenv(name);
    return value != nullptr && *value != '\0' ? std::string(value) : fallback;
}

int envInt(const char* name, int fallback)
{
    const std::string value = envOr(name, "");
    if (value.empty())
        return fallback;
    try
    {
        return std::stoi(value);
    }
    catch (const std::exception&)
    {
        throw std::runtime_error(std::string(name) + " must be an integer");
    }
}

bool envBool(const char* name, bool fallback)
{
    const std::string value = envOr(name, "");
    if (value.empty())
        return fallback;
    return value == "1" || value == "true" || value == "TRUE" || value == "yes";
}

bool isHexKey64(const std::string& value)
{
    if (value.size() != 64)
        return false;
    for (const unsigned char character : value)
    {
        if (!std::isxdigit(character))
            return false;
    }
    return true;
}

bool isPlaceholderMfaKey(const std::string& value)
{
    if (value.empty())
        return true;
    std::string lower = value;
    for (char& character : lower)
        character =
            static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    for (std::size_t period = 1; period <= lower.size() / 2; ++period)
    {
        if (lower.size() % period != 0)
            continue;
        bool periodic = true;
        for (std::size_t index = period; index < lower.size(); ++index)
        {
            if (lower[index] != lower[index - period])
            {
                periodic = false;
                break;
            }
        }
        if (periodic)
            return true;
    }
    return lower ==
           "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
}

}  // namespace

Config Config::loadFromEnvironment()
{
    Config config;
    config.databaseUrl = envOr("DCMS_DATABASE_URL", "");
    config.databasePath = envOr("DCMS_DATABASE_PATH", "");
    config.listenAddress = envOr("DCMS_LISTEN_ADDRESS", "127.0.0.1");
    config.listenPort = envInt("DCMS_LISTEN_PORT", 8080);
    config.mfaKeyHex = envOr("DCMS_MFA_KEY", "");
    config.auditSigningKeyHex = envOr("DCMS_AUDIT_SIGNING_KEY", "");
    config.evidenceScannerCommand = envOr("DCMS_EVIDENCE_SCANNER", "");
    config.sessionTtlHours = envInt("DCMS_SESSION_TTL_HOURS", 12);
    config.environment = envOr("DCMS_ENV", "development");
    config.cookieSecure = envBool("DCMS_COOKIE_SECURE", false);
    config.trustProxy = envBool("DCMS_TRUST_PROXY", false);
    config.databasePoolSize = envInt("DCMS_DATABASE_POOL_SIZE", 8);
    config.httpThreads = envInt("DCMS_HTTP_THREADS", 0);

    if (config.databaseUrl.empty() && config.databasePath.empty())
        throw std::runtime_error(
            "Set DCMS_DATABASE_URL (postgresql://...) or DCMS_DATABASE_PATH "
            "(sqlite file). Example: DCMS_DATABASE_PATH=runtime-data/dcms.db");
    if (!isHexKey64(config.mfaKeyHex))
        throw std::runtime_error(
            "DCMS_MFA_KEY must be 64 hexadecimal characters (32 bytes)");
    if (config.environment == "production" &&
        isPlaceholderMfaKey(config.mfaKeyHex))
        throw std::runtime_error(
            "DCMS_MFA_KEY must not be a placeholder or repeated key in "
            "production");
    if (!config.auditSigningKeyHex.empty() &&
        config.auditSigningKeyHex.size() != 64)
        throw std::runtime_error(
            "DCMS_AUDIT_SIGNING_KEY must be 64 hexadecimal characters "
            "(32 bytes) when set");
    if (config.sessionTtlHours <= 0 || config.sessionTtlHours > 24 * 30)
        throw std::runtime_error("DCMS_SESSION_TTL_HOURS must be between 1 and 720");
    if (config.environment != "development" && config.environment != "test" &&
        config.environment != "production")
        throw std::runtime_error(
            "DCMS_ENV must be development, test, or production");
    if (config.isProduction() && !config.cookieSecure)
        throw std::runtime_error(
            "DCMS_COOKIE_SECURE must be true in production; terminate TLS in "
            "front of the server and enable secure cookies");
    if (config.databasePoolSize <= 0 || config.databasePoolSize > 64)
        throw std::runtime_error("DCMS_DATABASE_POOL_SIZE must be between 1 and 64");
    return config;
}

bool Config::isProduction() const
{
    return environment == "production";
}

namespace {
Config gRuntimeConfig;
bool gRuntimeConfigSet = false;
}  // namespace

void setRuntimeConfig(const Config& config)
{
    gRuntimeConfig = config;
    gRuntimeConfigSet = true;
}

const Config& runtimeConfig()
{
    if (!gRuntimeConfigSet)
        throw std::runtime_error("runtime configuration has not been set");
    return gRuntimeConfig;
}

}  // namespace dcms::infrastructure
