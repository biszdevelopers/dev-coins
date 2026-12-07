#pragma once

#include <json/json.h>

#include <string>

namespace dcms::application {

struct AuthContext;

// Signed snapshots of the audit-chain head. The signature is Ed25519 over
// "<organization>|<seq>|<head_hash>|<created_at>", with a key derived from
// DCMS_MFA_KEY. Snapshots are append-only and can be exported for anchoring.
Json::Value createAuditSnapshot(const AuthContext& context);
Json::Value listAuditSnapshots(const AuthContext& context, int limit);
Json::Value verifyAuditSnapshot(const AuthContext& context,
                                const std::string& snapshotId);

// Create one snapshot per organisation when the latest one is older than the
// configured interval. Called by the periodic worker.
void createDueAuditSnapshots();

}  // namespace dcms::application
