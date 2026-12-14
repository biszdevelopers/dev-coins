#pragma once

#include <string>

namespace dcms::infrastructure {

struct Config
{
    std::string databaseUrl;
    std::string databasePath;
    std::string listenAddress{"127.0.0.1"};
    int listenPort{8080};
    std::string mfaKeyHex;
    std::string auditSigningKeyHex;
    std::string evidenceScannerCommand;
    int sessionTtlHours{12};
    std::string environment{"development"};
    bool cookieSecure{false};
    bool trustProxy{false};
    int databasePoolSize{8};
    int httpThreads{0};

    static Config loadFromEnvironment();
    bool isProduction() const;
    // The __Host- prefix pins the cookie to this exact origin and requires
    // Secure, so a sibling subdomain cannot overwrite the session cookie.
    std::string sessionCookieName() const
    {
        return cookieSecure ? "__Host-dcms_session" : "dcms_session";
    }
};

// Set once during startup, then read-only for the process lifetime.
void setRuntimeConfig(const Config& config);
const Config& runtimeConfig();

}  // namespace dcms::infrastructure
