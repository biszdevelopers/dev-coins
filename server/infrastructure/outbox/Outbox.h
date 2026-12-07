#pragma once

namespace dcms::infrastructure {

// Deliver pending outbox rows to the realtime hub and mark them processed.
// Uses FOR UPDATE SKIP LOCKED, so multiple server instances can run it.
void processOutboxOnce();

}  // namespace dcms::infrastructure
