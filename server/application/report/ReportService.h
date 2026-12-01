#pragma once

#include <json/json.h>

#include <string>

#include "application/index/IndexService.h"

namespace dcms::application {

// Supply, reconciliation, and last-30-day issuance/retirement.
Json::Value supplyReport(const std::string& organizationId);

// Descriptive analytics. Values are derived from stored rows only.
Json::Value analyticsReport(const std::string& organizationId);

// Read-only, paginated audit history plus a chain verification of the first
// page's window.
Json::Value auditReport(const std::string& organizationId,
                        int limit,
                        int offset);

// Public aggregates only: no member balances or identities.
Json::Value publicStatistics(const PublicOrganization& organization);

Json::Value auditVerification(const std::string& organizationId, int limit);

}  // namespace dcms::application
