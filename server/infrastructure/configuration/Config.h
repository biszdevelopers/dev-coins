#pragma once

#include <string>

namespace dcms::infrastructure {

struct Config
{
    std::string databaseUrl;
    std::string listenAddress{"127.0.0.1"};
    int listenPort{8080};
    std::string mfaKeyHex;
    int sessionTtlHours{12};
    std::string environment{"development"};
    bool cookieSecure{false};
    bool trustProxy{false};
    int databasePoolSize{8};
    int httpThreads{0};

    static Config loadFromEnvironment();
    bool isProduction() const;
};

// Set once during startup, then read-only for the process lifetime.
void setRuntimeConfig(const Config& config);
const Config& runtimeConfig();

}  // namespace dcms::infrastructure
