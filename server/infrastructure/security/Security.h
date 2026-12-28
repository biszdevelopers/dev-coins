#pragma once

#include <string>

namespace dcms::infrastructure {

// libsodium-backed primitives. All functions throw std::runtime_error on
// failure; call sodium_init() once at process start.
void initializeSecurity();

std::string hashPassword(const std::string& password);
bool verifyPassword(const std::string& storedHash, const std::string& password);

std::string randomHex(std::size_t byteCount);
std::string generateTemporaryPassword(std::size_t length = 20);
std::string sha256Hex(const std::string& input);
bool constantTimeEquals(const std::string& left, const std::string& right);

// TOTP (RFC 6238) with HMAC-SHA256, 6 digits, 30-second steps.
std::string generateTotpSecret();
std::string totpCode(const std::string& base32Secret, long long unixSeconds);
bool verifyTotp(const std::string& base32Secret,
                const std::string& code,
                long long unixSeconds,
                long long* matchedStep = nullptr);

// MFA secrets are encrypted at rest with a key derived from DCMS_MFA_KEY.
std::string encryptMfaSecret(const std::string& plaintext,
                             const std::string& keyHex);
std::string decryptMfaSecret(const std::string& ciphertext,
                             const std::string& keyHex);

std::string base32Encode(const std::string& bytes);
std::string base32Decode(const std::string& text);

}  // namespace dcms::infrastructure
