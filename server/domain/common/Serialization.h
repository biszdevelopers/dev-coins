#pragma once

#include <json/json.h>

#include <string>

namespace dcms {

// Stable JSON text used inside the audit hash chain. Object keys are sorted
// recursively so the same value always produces the same bytes.
std::string canonicalJson(const Json::Value& value);

std::string utcNowIso();

}  // namespace dcms
