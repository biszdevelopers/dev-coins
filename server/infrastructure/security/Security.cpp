#include "infrastructure/security/Security.h"

#include <sodium.h>

#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dcms::infrastructure {
namespace {

std::vector<unsigned char> hexToBytes(const std::string& hex)
{
    if (hex.size() % 2 != 0)
        throw std::runtime_error("invalid hexadecimal input");
    std::vector<unsigned char> bytes(hex.size() / 2);
    std::size_t written = 0;
    if (sodium_hex2bin(bytes.data(),
                       bytes.size(),
                       hex.c_str(),
                       hex.size(),
                       nullptr,
                       &written,
                       nullptr) != 0 ||
        written != bytes.size())
        throw std::runtime_error("invalid hexadecimal input");
    return bytes;
}

std::string bytesToHex(const unsigned char* data, std::size_t size)
{
    std::string hex(size * 2 + 1, '\0');
    sodium_bin2hex(hex.data(), hex.size(), data, size);
    hex.resize(size * 2);
    return hex;
}

constexpr char kBase32Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
constexpr char kTemporaryUpper[] = "ABCDEFGHJKLMNPQRSTUVWXYZ";
constexpr char kTemporaryLower[] = "abcdefghijkmnopqrstuvwxyz";
constexpr char kTemporaryDigit[] = "23456789";
constexpr char kTemporaryAll[] =
    "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";

}  // namespace

void initializeSecurity()
{
    if (sodium_init() < 0)
        throw std::runtime_error("libsodium initialization failed");
}

std::string hashPassword(const std::string& password)
{
    char hash[crypto_pwhash_STRBYTES];
    if (crypto_pwhash_str(hash,
                          password.c_str(),
                          password.size(),
                          crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
        throw std::runtime_error("password hashing failed");
    return std::string(hash);
}

bool verifyPassword(const std::string& storedHash, const std::string& password)
{
    if (storedHash.empty())
        return false;
    return crypto_pwhash_str_verify(storedHash.c_str(),
                                    password.c_str(),
                                    password.size()) == 0;
}

std::string randomHex(std::size_t byteCount)
{
    if (byteCount == 0 || byteCount > 1024)
        throw std::runtime_error("invalid random byte count");
    std::vector<unsigned char> bytes(byteCount);
    randombytes_buf(bytes.data(), bytes.size());
    return bytesToHex(bytes.data(), bytes.size());
}

std::string generateTemporaryPassword(std::size_t length)
{
    if (length < 3 || length > 256)
        throw std::runtime_error("invalid temporary password length");
    auto pick = [](const char* alphabet, std::size_t size) {
        return alphabet[randombytes_uniform(static_cast<std::uint32_t>(size))];
    };
    std::string password;
    password.reserve(length);
    password.push_back(pick(kTemporaryUpper, sizeof(kTemporaryUpper) - 1));
    password.push_back(pick(kTemporaryLower, sizeof(kTemporaryLower) - 1));
    password.push_back(pick(kTemporaryDigit, sizeof(kTemporaryDigit) - 1));
    while (password.size() < length)
        password.push_back(pick(kTemporaryAll, sizeof(kTemporaryAll) - 1));
    for (std::size_t index = password.size() - 1; index > 0; --index)
    {
        const std::size_t other = randombytes_uniform(
            static_cast<std::uint32_t>(index + 1));
        std::swap(password[index], password[other]);
    }
    return password;
}

std::string sha256Hex(const std::string& input)
{
    unsigned char hash[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(hash,
                       reinterpret_cast<const unsigned char*>(input.data()),
                       input.size());
    return bytesToHex(hash, sizeof(hash));
}

bool constantTimeEquals(const std::string& left, const std::string& right)
{
    if (left.empty() || right.empty() || left.size() != right.size())
        return false;
    return sodium_memcmp(left.data(), right.data(), left.size()) == 0;
}

std::string base32Encode(const std::string& bytes)
{
    std::string output;
    output.reserve((bytes.size() * 8 + 4) / 5);
    unsigned int buffer = 0;
    int bits = 0;
    for (unsigned char byte : bytes)
    {
        buffer = (buffer << 8) | byte;
        bits += 8;
        while (bits >= 5)
        {
            output.push_back(kBase32Alphabet[(buffer >> (bits - 5)) & 0x1f]);
            bits -= 5;
        }
    }
    if (bits > 0)
        output.push_back(kBase32Alphabet[(buffer << (5 - bits)) & 0x1f]);
    return output;
}

std::string base32Decode(const std::string& text)
{
    std::string normalized;
    normalized.reserve(text.size());
    for (char c : text)
    {
        if (c == ' ' || c == '-')
            continue;
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
        const char* found = std::char_traits<char>::find(
            kBase32Alphabet, 32, c);
        if (found == nullptr)
            throw std::runtime_error("invalid base32 character");
        normalized.push_back(c);
    }

    std::string output;
    output.reserve(normalized.size() * 5 / 8);
    unsigned int buffer = 0;
    int bits = 0;
    for (char c : normalized)
    {
        const auto index = static_cast<unsigned int>(
            std::char_traits<char>::find(kBase32Alphabet, 32, c) -
            kBase32Alphabet);
        buffer = (buffer << 5) | index;
        bits += 5;
        if (bits >= 8)
        {
            output.push_back(
                static_cast<char>((buffer >> (bits - 8)) & 0xff));
            bits -= 8;
        }
    }
    return output;
}

std::string generateTotpSecret()
{
    constexpr std::size_t kSecretBytes = 20;
    std::vector<unsigned char> bytes(kSecretBytes);
    randombytes_buf(bytes.data(), bytes.size());
    return base32Encode(
        std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
}

std::string totpCode(const std::string& base32Secret, long long unixSeconds)
{
    const std::string key = base32Decode(base32Secret);
    if (key.empty())
        throw std::runtime_error("empty TOTP secret");

    const std::uint64_t counter =
        static_cast<std::uint64_t>(unixSeconds / 30);
    unsigned char message[8];
    for (int i = 0; i < 8; ++i)
        message[7 - i] = static_cast<unsigned char>((counter >> (i * 8)) & 0xff);

    unsigned char digest[crypto_auth_hmacsha256_BYTES];
    crypto_auth_hmacsha256_state state;
    crypto_auth_hmacsha256_init(
        &state,
        reinterpret_cast<const unsigned char*>(key.data()),
        key.size());
    crypto_auth_hmacsha256_update(&state, message, sizeof(message));
    crypto_auth_hmacsha256_final(&state, digest);

    const int offset = digest[crypto_auth_hmacsha256_BYTES - 1] & 0x0f;
    const std::uint32_t binary =
        (static_cast<std::uint32_t>(digest[offset] & 0x7f) << 24) |
        (static_cast<std::uint32_t>(digest[offset + 1]) << 16) |
        (static_cast<std::uint32_t>(digest[offset + 2]) << 8) |
        static_cast<std::uint32_t>(digest[offset + 3]);
    const std::uint32_t code = binary % 1000000u;

    std::string result = std::to_string(code);
    while (result.size() < 6)
        result.insert(result.begin(), '0');
    return result;
}

bool verifyTotp(const std::string& base32Secret,
                const std::string& code,
                long long unixSeconds,
                long long* matchedStep)
{
    if (code.size() != 6)
        return false;
    for (int offset = -1; offset <= 1; ++offset)
    {
        const long long candidateSeconds = unixSeconds + offset * 30;
        if (constantTimeEquals(totpCode(base32Secret, candidateSeconds),
                               code))
        {
            if (matchedStep != nullptr)
                *matchedStep = candidateSeconds / 30;
            return true;
        }
    }
    return false;
}

std::string encryptMfaSecret(const std::string& plaintext,
                             const std::string& keyHex)
{
    const auto key = hexToBytes(keyHex);
    if (key.size() != crypto_secretbox_KEYBYTES)
        throw std::runtime_error("MFA key must be 32 bytes");

    std::vector<unsigned char> nonce(crypto_secretbox_NONCEBYTES);
    randombytes_buf(nonce.data(), nonce.size());
    std::vector<unsigned char> ciphertext(plaintext.size() +
                                          crypto_secretbox_MACBYTES);
    crypto_secretbox_easy(
        ciphertext.data(),
        reinterpret_cast<const unsigned char*>(plaintext.data()),
        plaintext.size(),
        nonce.data(),
        key.data());

    std::vector<unsigned char> combined;
    combined.reserve(nonce.size() + ciphertext.size());
    combined.insert(combined.end(), nonce.begin(), nonce.end());
    combined.insert(combined.end(), ciphertext.begin(), ciphertext.end());
    return bytesToHex(combined.data(), combined.size());
}

std::string decryptMfaSecret(const std::string& ciphertext,
                             const std::string& keyHex)
{
    const auto key = hexToBytes(keyHex);
    const auto combined = hexToBytes(ciphertext);
    if (key.size() != crypto_secretbox_KEYBYTES ||
        combined.size() < crypto_secretbox_NONCEBYTES +
                              crypto_secretbox_MACBYTES)
        throw std::runtime_error("invalid encrypted MFA secret");

    std::vector<unsigned char> plaintext(combined.size() -
                                         crypto_secretbox_NONCEBYTES -
                                         crypto_secretbox_MACBYTES);
    if (crypto_secretbox_open_easy(
            plaintext.data(),
            combined.data() + crypto_secretbox_NONCEBYTES,
            combined.size() - crypto_secretbox_NONCEBYTES,
            combined.data(),
            key.data()) != 0)
        throw std::runtime_error("MFA secret decryption failed");

    return std::string(reinterpret_cast<const char*>(plaintext.data()),
                       plaintext.size());
}

}  // namespace dcms::infrastructure
