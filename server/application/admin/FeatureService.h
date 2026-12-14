#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

class FeatureService
{
  public:
    // Full catalogue with live state, for administrators and auditors.
    static Json::Value list();

    // Flyweight map used by the browser to hide disabled sections.
    static Json::Value publicMap();

    static Json::Value update(const AuthContext& context,
                              const std::string& code,
                              bool enabled,
                              const std::string& reason);

    static bool isEnabled(const std::string& code);
    static bool maintenanceMode();

    // Returns false when the request targets a disabled module or the
    // deployment is in maintenance mode and the path is not exempt.
    static bool allows(const std::string& path);

    static void invalidate();
};

}  // namespace dcms::application
